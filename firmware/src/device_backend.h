#pragma once
#include <functional>

#include "engine.h"
#include "protocol.h"
#include "usb_hid.h"

#define MINIDECK_FW_VERSION "0.1.0"

// Backend real del protocolo: LittleFS + USB. Se usa desde loop(), el mismo hilo que el motor.
class DeviceBackend : public ProtocolBackend {
 public:
  DeviceBackend(UsbHid& usb, DeckConfig& config, ActionEngine& engine, std::function<void()> onConfigChanged)
      : usb_(usb), config_(config), engine_(engine), onConfigChanged_(onConfigChanged) {}

  void send(const uint8_t frame[kFrameSize]) override;
  std::string firmwareVersion() override { return MINIDECK_FW_VERSION; }
  std::string readConfigJson() override;
  Status writeConfigJson(const std::string& json) override;
  Status writeIcon(const std::string& name, const std::vector<uint8_t>& rgb565) override;
  std::vector<std::string> listIcons() override;
  Status deleteIcon(const std::string& name) override;
  Status setProfile(uint8_t idx) override;
  std::string log() override;
  void reboot() override;
  void enterBootloader() override;
  Status factoryReset() override;
  Status writeMedia(const std::string& name, const std::vector<uint8_t>& data) override;
  std::vector<std::string> listMedia() override;
  Status deleteMedia(const std::string& name) override;

 private:
  UsbHid& usb_;
  DeckConfig& config_;
  ActionEngine& engine_;
  std::function<void()> onConfigChanged_;
};
