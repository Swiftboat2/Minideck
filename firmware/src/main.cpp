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
#include "engine.h"
#include "usb_hid.h"

static UsbHid usb;
static DeckConfig config = defaultConfig();
static ActionEngine engine(usb, nullptr);

void setup() {
  Serial.begin(115200);
  usb.begin();
  inputBegin();
  inputSetStepsPerDetent(config.stepsPerDetent);
  engine.setConfig(&config);
}

void loop() {
  static uint32_t last = 0;
  const uint32_t now = millis();
  if (now != last) {
    last = now;
    InputEvents ev = inputPoll(now);
    for (uint8_t k = 0; k < 9; ++k) {
      if (!(ev.changed & (1u << k))) continue;
      if (ev.state & (1u << k)) engine.keyDown(k, now);
      else engine.keyUp(k, now);
    }
    if (ev.detents) engine.encoderTurn(ev.detents, now);
    if (ev.encSwChanged) engine.encoderButton(ev.encSwDown, now);
    engine.tick(now);
  }
}

#endif
