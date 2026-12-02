#include <Arduino.h>

#include "input_hw.h"

#ifdef BRINGUP
// Firmware de prueba de hardware (pio run -e bringup): imprime teclas y encoder por el monitor serie.
void setup() {
  Serial.begin(115200);
  inputBegin();
}

void loop() {
  static uint32_t last = 0;
  const uint32_t now = millis();
  if (now == last) return;
  last = now;

  InputEvents ev = inputPoll(now);
  for (int k = 0; k < 9; ++k)
    if (ev.changed & (1u << k)) Serial.printf("KEY %d %s\n", k, (ev.state & (1u << k)) ? "DOWN" : "UP");
  if (ev.detents) Serial.printf("ENC %+d\n", ev.detents);
  if (ev.encSwChanged) Serial.printf("ENC_SW %s\n", ev.encSwDown ? "DOWN" : "UP");
}

#else

#include "config.h"
#include "device_backend.h"
#include "devlog.h"
#include "engine.h"
#include "metrics.h"
#include "protocol.h"
#include "storage.h"
#include "ui.h"
#include "usb_hid.h"

static constexpr uint32_t kSaveProfileDelayMs = 2000;

static UsbHid usb;
static DeckConfig config;
static uint32_t profileDirtyAt = 0;
static bool profileDirty = false;
static Metrics metrics;

// Lee líneas del CDC (agente de métricas). Descarta líneas de más de 255 bytes.
static void pollMetrics(uint32_t now) {
  static char line[256];
  static size_t len = 0;
  static bool overflow = false;
  while (Serial.available()) {
    const int c = Serial.read();
    if (c < 0) break;
    if (c == '\n') {
      if (!overflow && len > 0) {
        if (isAgentHello(line, len)) Serial.println(kAgentHelloReply);
        else parseMetricsLine(line, len, metrics, now);
      }
      len = 0;
      overflow = false;
    } else if (c != '\r') {
      if (len < sizeof(line)) line[len++] = char(c);
      else overflow = true;
    }
  }
}

static void onUi(const UiEvent& e) {
  uiOnEvent(e, millis());
  if (e.kind == UiEvent::ProfileChanged) {
    profileDirty = true;
    profileDirtyAt = millis();
  }
}

// Escaneo de teclas y encoder en su propia tarea (1 ms, prioridad alta): dibujar la pantalla o escribir
// en flash desde loop() no hace perder pasos del encoder. loop() consume los eventos de la cola.
struct TimedInput {
  InputEvents ev;
  uint32_t ms;
};
static QueueHandle_t inputQueue;

static void inputTask(void*) {
  TickType_t wake = xTaskGetTickCount();
  for (;;) {
    TimedInput ti{inputPoll(millis()), millis()};
    if (ti.ev.changed || ti.ev.detents || ti.ev.encSwChanged) xQueueSend(inputQueue, &ti, 0);
    vTaskDelayUntil(&wake, pdMS_TO_TICKS(1));
  }
}

static ActionEngine engine(usb, onUi);
static DeviceBackend backend(usb, config, engine, [] { uiSetConfig(&config); });
static ProtocolHandler protocol(backend);

// La config (vectores de perfiles con strings) es pesada: 16 KB de pila para loopTask (default 8 KB).
SET_LOOP_TASK_STACK_SIZE(16 * 1024);

// Diagnóstico (env diag): USB de programación activo y un paso por línea, para ver dónde se cae.
#ifdef MINIDECK_DIAG
#define DIAG_STEP(msg) do { Serial.println("[diag] " msg); Serial.flush(); delay(50); } while (0)
#else
#define DIAG_STEP(msg) do { } while (0)
#endif

void setup() {
  Serial.begin(115200);
#ifdef MINIDECK_DIAG
  delay(4000);  // tiempo para abrir el monitor
#endif
  DIAG_STEP("usb");
  usb.begin();
  DIAG_STEP("storage");
  storageBegin();
  DIAG_STEP("config");
  config = loadConfigOrDefault();
  DIAG_STEP("input");
  inputBegin();
  inputSetStepsPerDetent(config.stepsPerDetent);
  engine.setConfig(&config);
  engine.setActiveProfile(loadActiveProfile());
  profileDirty = false;
  DIAG_STEP("ui");
  uiBegin(&engine, &metrics);
  DIAG_STEP("ui ok");
  uiSetConfig(&config);
  inputQueue = xQueueCreate(64, sizeof(TimedInput));
  xTaskCreatePinnedToCore(inputTask, "input", 4096, nullptr, 5, nullptr, 0);
  enableLoopWDT();  // si loop() se cuelga más de ~5 s, el ESP32 se reinicia
  logf("%s", logDump().substr(0, logDump().find('\n')).c_str());  // motivo del último reinicio
  logf("Minideck %s listo: %u perfiles", MINIDECK_FW_VERSION, unsigned(config.profiles.size()));
}

void loop() {
  const uint32_t now = millis();
  TimedInput ti;
  while (xQueueReceive(inputQueue, &ti, 0) == pdTRUE) {
    const InputEvents& ev = ti.ev;
    for (uint8_t k = 0; k < 9; ++k) {
      if (!(ev.changed & (1u << k))) continue;
      if (ev.state & (1u << k)) engine.keyDown(k, ti.ms);
      else engine.keyUp(k, ti.ms);
    }
    if (ev.detents) engine.encoderTurn(ev.detents, ti.ms);
    if (ev.encSwChanged) engine.encoderButton(ev.encSwDown, ti.ms);
    uiWake(ti.ms);
  }
  engine.tick(now);

  pollMetrics(now);

  uint8_t frame[kFrameSize];
  while (usb.vendorRead(frame)) protocol.onFrame(frame);

  uiTick(now);

  if (profileDirty && now - profileDirtyAt >= kSaveProfileDelayMs) {
    profileDirty = false;
    saveActiveProfile(engine.activeProfile());
  }
}

#endif
