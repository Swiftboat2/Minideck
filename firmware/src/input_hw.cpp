#include "input_hw.h"

#include <Arduino.h>

#include "debounce.h"
#include "pins.h"
#include "quadrature.h"

static Debouncer debouncer(5);
static QuadratureDecoder quad(4);

void inputBegin() {
  // la línea que se maneja queda en alta impedancia; la que se lee, con pull-up
  for (uint8_t r : pins::ROWS) pinMode(r, pins::DIODES_TO_COLS ? INPUT_PULLUP : INPUT);
  for (uint8_t c : pins::COLS) pinMode(c, pins::DIODES_TO_COLS ? INPUT : INPUT_PULLUP);
  pinMode(pins::ENC_A, INPUT_PULLUP);
  pinMode(pins::ENC_B, INPUT_PULLUP);
  pinMode(pins::ENC_SW, INPUT_PULLUP);
  quad.update(uint8_t((digitalRead(pins::ENC_A) << 1) | digitalRead(pins::ENC_B)));
}

void inputSetStepsPerDetent(uint8_t s) { quad.setStepsPerDetent(s); }

// Una línea por vez en LOW (las demás en alta impedancia) y se leen las otras con pull-up.
static uint16_t scanMatrix() {
  uint16_t raw = 0;
  if (pins::DIODES_TO_COLS) {  // corriente de fila a columna: se manejan columnas, se leen filas
    for (int c = 0; c < 3; ++c) {
      pinMode(pins::COLS[c], OUTPUT);
      digitalWrite(pins::COLS[c], LOW);
      delayMicroseconds(5);
      for (int r = 0; r < 3; ++r)
        if (digitalRead(pins::ROWS[r]) == LOW) raw |= uint16_t(1u << (r * 3 + c));
      pinMode(pins::COLS[c], INPUT);
    }
    return raw;
  }
  for (int r = 0; r < 3; ++r) {
    pinMode(pins::ROWS[r], OUTPUT);
    digitalWrite(pins::ROWS[r], LOW);
    delayMicroseconds(5);
    for (int c = 0; c < 3; ++c)
      if (digitalRead(pins::COLS[c]) == LOW) raw |= uint16_t(1u << (r * 3 + c));
    pinMode(pins::ROWS[r], INPUT);
  }
  return raw;
}

InputEvents inputPoll(uint32_t nowMs) {
  uint16_t raw = scanMatrix();
  if (digitalRead(pins::ENC_SW) == LOW) raw |= uint16_t(1u << kEncSwBit);
  const uint16_t changed = debouncer.update(raw, nowMs);
  const uint16_t state = debouncer.state();

  InputEvents ev{};
  ev.changed = changed & 0x01FF;
  ev.state = state & 0x01FF;
  ev.encSwChanged = changed & (1u << kEncSwBit);
  ev.encSwDown = state & (1u << kEncSwBit);
  ev.detents = quad.update(uint8_t((digitalRead(pins::ENC_A) << 1) | digitalRead(pins::ENC_B)));
  return ev;
}
