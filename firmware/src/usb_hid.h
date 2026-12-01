#pragma once
#include <stdint.h>

#include "engine.h"

constexpr size_t kVendorFrame = 63;

// Dispositivo USB compuesto: teclado + consumer + mouse (rueda) + HID vendor (0xFF00) + CDC (Serial).
class UsbHid : public HidSink {
 public:
  void begin();
  void keyboard(uint8_t mods, const uint8_t codes[6]) override;
  void consumerTap(uint16_t usage) override;
  void scroll(int8_t v, int8_t h) override;
  bool vendorRead(uint8_t out[kVendorFrame]);        // true si llegó una trama completa
  void vendorWrite(const uint8_t in[kVendorFrame]);
};
