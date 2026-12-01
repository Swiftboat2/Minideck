#include "debounce.h"

Debouncer::Debouncer(uint32_t ms) : ms_(ms) {}

uint16_t Debouncer::update(uint16_t raw, uint32_t nowMs) {
  uint16_t changed = 0;
  for (int i = 0; i < 16; ++i) {
    const uint16_t bit = uint16_t(1u << i);
    if ((raw ^ lastRaw_) & bit) changedAt_[i] = nowMs;  // el crudo cambió: reinicia el tiempo
    if (((raw ^ stable_) & bit) && (nowMs - changedAt_[i] >= ms_)) {
      stable_ ^= bit;
      changed |= bit;
    }
  }
  lastRaw_ = raw;
  return changed;
}
