#include "quadrature.h"

// índice = (prev << 2) | cur. Sentido horario: 3 -> 2 -> 0 -> 1 -> 3.
static const int8_t kTable[16] = {
    0, +1, -1, 0,   // prev 0
    -1, 0, 0, +1,   // prev 1
    +1, 0, 0, -1,   // prev 2
    0, -1, +1, 0,   // prev 3
};

QuadratureDecoder::QuadratureDecoder(uint8_t s) : steps_(s) {}

void QuadratureDecoder::setStepsPerDetent(uint8_t s) {
  steps_ = s ? s : 1;
  acc_ = 0;
}

int8_t QuadratureDecoder::update(uint8_t ab) {
  ab &= 3;
  if (prev_ > 3) { prev_ = ab; return 0; }
  acc_ += kTable[(prev_ << 2) | ab];
  prev_ = ab;
  if (acc_ >= steps_) { acc_ -= steps_; return 1; }
  if (acc_ <= -steps_) { acc_ += steps_; return -1; }
  return 0;
}
