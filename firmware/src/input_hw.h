#pragma once
#include <stdint.h>

struct InputEvents {
  uint16_t changed;   // bits 0..8 teclas que cambiaron
  uint16_t state;     // bits 0..8 teclas presionadas
  int8_t detents;     // giro del encoder en este ciclo
  bool encSwChanged;
  bool encSwDown;
};

void inputBegin();
void inputSetStepsPerDetent(uint8_t s);
InputEvents inputPoll(uint32_t nowMs);  // llamar cada 1 ms
