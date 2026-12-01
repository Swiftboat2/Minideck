#pragma once
#include <stdint.h>

// Decodificador de cuadratura por tabla de transiciones. ab = (A << 1) | B.
class QuadratureDecoder {
 public:
  explicit QuadratureDecoder(uint8_t stepsPerDetent = 4);
  // Devuelve +1 / -1 al completar un detent, 0 en otro caso.
  int8_t update(uint8_t ab);
  void setStepsPerDetent(uint8_t s);

 private:
  uint8_t steps_;
  uint8_t prev_ = 0xFF;  // sin lectura previa
  int8_t acc_ = 0;
};
