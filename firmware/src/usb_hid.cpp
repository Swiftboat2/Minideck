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
  USB.productName("Minideck");
  USB.manufacturerName("DIY");
  kb.begin();
  cc.begin();
  mouse.begin();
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
  if (vendor.available() < int(kVendorFrame)) return false;
  return vendor.read(out, kVendorFrame) == kVendorFrame;
}

void UsbHid::vendorWrite(const uint8_t in[kVendorFrame]) { vendor.write(in, kVendorFrame); }
