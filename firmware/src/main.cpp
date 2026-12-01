// Task 3: firmware de prueba de hardware (matriz + encoder por el monitor serie).
#include <Arduino.h>

#include "input_hw.h"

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
