#include "devlog.h"

#include <Arduino.h>
#include <esp_system.h>
#include <stdarg.h>

static constexpr size_t kLogSize = 2048;
static char ring[kLogSize];
static size_t head = 0;
static bool wrapped = false;
static portMUX_TYPE mux = portMUX_INITIALIZER_UNLOCKED;

void logf(const char* fmt, ...) {
  char line[160];
  va_list ap;
  va_start(ap, fmt);
  int n = vsnprintf(line, sizeof(line) - 1, fmt, ap);
  va_end(ap);
  if (n < 0) return;
  if (n > int(sizeof(line) - 2)) n = sizeof(line) - 2;
  line[n++] = '\n';
  Serial.write(reinterpret_cast<const uint8_t*>(line), n);
  portENTER_CRITICAL(&mux);
  for (int i = 0; i < n; ++i) {
    ring[head] = line[i];
    head = (head + 1) % kLogSize;
    if (head == 0) wrapped = true;
  }
  portEXIT_CRITICAL(&mux);
}

static const char* resetReason() {
  switch (esp_reset_reason()) {
    case ESP_RST_POWERON: return "encendido";
    case ESP_RST_SW: return "software";
    case ESP_RST_PANIC: return "panic";
    case ESP_RST_INT_WDT:
    case ESP_RST_TASK_WDT:
    case ESP_RST_WDT: return "watchdog";
    case ESP_RST_BROWNOUT: return "brownout";
    case ESP_RST_USB: return "usb";
    default: return "otro";
  }
}

std::string logDump() {
  std::string out = std::string("reset: ") + resetReason() + "\n";
  portENTER_CRITICAL(&mux);
  if (wrapped) out.append(ring + head, kLogSize - head);
  out.append(ring, head);
  portEXIT_CRITICAL(&mux);
  return out;
}
