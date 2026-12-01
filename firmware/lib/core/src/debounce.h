#pragma once
#include <stdint.h>

// Antirrebote por tecla. Bit i = tecla i, 1 = presionada.
class Debouncer {
 public:
  explicit Debouncer(uint32_t ms = 5);
  // Devuelve los bits cuyo estado estable cambió en esta llamada.
  uint16_t update(uint16_t raw, uint32_t nowMs);
  uint16_t state() const { return stable_; }

 private:
  uint32_t ms_;
  uint16_t stable_ = 0;
  uint16_t lastRaw_ = 0;
  uint32_t changedAt_[16] = {};
};
