#include "device_backend.h"

#include <Arduino.h>
#include <esp_system.h>
#include <esp32-hal-tinyusb.h>

#include "devlog.h"
#include "input_hw.h"
#include "storage.h"

void DeviceBackend::send(const uint8_t frame[kFrameSize]) { usb_.vendorWrite(frame); }

std::string DeviceBackend::readConfigJson() { return serializeConfig(config_); }

Status DeviceBackend::writeConfigJson(const std::string& json) {
  DeckConfig parsed;
  std::string err;
  if (!parseConfig(json.data(), json.size(), parsed, err)) {
    logf("config rechazada: %s", err.c_str());
    return ERR_INVALID;
  }
  if (!saveConfigJson(json)) return ERR_NOSPACE;
  config_ = std::move(parsed);
  engine_.setConfig(&config_);
  inputSetStepsPerDetent(config_.stepsPerDetent);
  if (onConfigChanged_) onConfigChanged_();
  logf("config nueva: %u perfiles", unsigned(config_.profiles.size()));
  return OK;
}

Status DeviceBackend::writeIcon(const std::string& name, const std::vector<uint8_t>& rgb565) {
  if (!writeIconFile(name, rgb565)) return ERR_NOSPACE;
  if (onConfigChanged_) onConfigChanged_();  // la UI recarga los iconos
  return OK;
}

std::vector<std::string> DeviceBackend::listIcons() { return listIconFiles(); }

Status DeviceBackend::deleteIcon(const std::string& name) {
  if (!deleteIconFile(name)) return ERR_INVALID;
  if (onConfigChanged_) onConfigChanged_();
  return OK;
}

Status DeviceBackend::setProfile(uint8_t idx) {
  if (idx >= config_.profiles.size()) return ERR_INVALID;
  engine_.setActiveProfile(idx);
  return OK;
}

std::string DeviceBackend::log() { return logDump(); }

void DeviceBackend::reboot() {
  delay(100);  // deja salir la respuesta
  esp_restart();
}

void DeviceBackend::enterBootloader() {
  delay(100);
  // Igual que el core: devuelve el PHY USB al USB-Serial/JTAG y reinicia en modo descarga.
  usb_persist_restart(RESTART_BOOTLOADER);
}

Status DeviceBackend::factoryReset() {
  wipeUserData();
  logf("restablecido de fábrica");
  config_ = defaultConfig();
  engine_.setConfig(&config_);
  engine_.setActiveProfile(0);
  if (onConfigChanged_) onConfigChanged_();
  return OK;
}

Status DeviceBackend::writeMedia(const std::string& name, const std::vector<uint8_t>& data) {
  if (!writeMediaFile(name, data)) return ERR_NOSPACE;
  if (onConfigChanged_) onConfigChanged_();  // la UI recarga los medios
  return OK;
}

std::vector<std::string> DeviceBackend::listMedia() { return listMediaFiles(); }

Status DeviceBackend::deleteMedia(const std::string& name) {
  if (!deleteMediaFile(name)) return ERR_INVALID;
  if (onConfigChanged_) onConfigChanged_();
  return OK;
}
