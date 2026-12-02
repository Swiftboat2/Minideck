#include "usb_hid.h"

#include <Arduino.h>
#include <USB.h>
#include <USBHIDConsumerControl.h>
#include <USBHIDKeyboard.h>
#include <USBHIDMouse.h>
#include <USBHIDVendor.h>

static USBHIDKeyboard kb;
static USBHIDConsumerControl cc;
static USBHIDMouse mouse;
static USBHIDVendor vendor(kVendorFrame, false);

void UsbHid::begin() {
#ifdef MINIDECK_DIAG
  return;  // en diagnóstico el USB queda como puerto de programación
#endif
  USB.productName("Minideck");
  USB.manufacturerName("DIY");
  kb.begin();
  cc.begin();
  mouse.begin();
  vendor.setRxBufferSize(kVendorFrame * 16);  // antes de begin(); si no, queda en 256 bytes
  vendor.begin();
  USB.begin();
}

void UsbHid::keyboard(uint8_t mods, const uint8_t codes[6]) {
  KeyReport r{};
  r.modifiers = mods;
  for (int i = 0; i < 6; ++i) r.keys[i] = codes[i];
  kb.sendReport(&r);
}

void UsbHid::consumerTap(uint16_t usage) {
  cc.press(usage);
  cc.release();
}

void UsbHid::scroll(int8_t v, int8_t h) { mouse.move(0, 0, v, h); }

bool UsbHid::vendorRead(uint8_t out[kVendorFrame]) {
  // Resincroniza: si quedó una trama a medias (desborde) y no llega nada más en 50 ms, se descarta.
  static int lastAvail = 0;
  static uint32_t lastChange = 0;
  const int avail = vendor.available();
  const uint32_t now = millis();
  if (avail != lastAvail) { lastAvail = avail; lastChange = now; }
  if (avail >= int(kVendorFrame)) {
    const bool ok = vendor.read(out, kVendorFrame) == kVendorFrame;
    lastAvail = vendor.available();
    return ok;
  }
  if (avail > 0 && now - lastChange > 50) {
    while (vendor.available()) vendor.read();
    lastAvail = 0;
  }
  return false;
}

void UsbHid::vendorWrite(const uint8_t in[kVendorFrame]) { vendor.write(in, kVendorFrame); }
