#pragma once
#include <stddef.h>
#include <stdint.h>

#include <string>
#include <vector>

#include "crc32.h"

// Protocolo de configuración sobre HID vendor (tramas de 63 bytes).
// Trama:     [0]=cmd [1]=seq [2]=len (<= 60) [3..62]=payload
// Respuesta: [0]=cmd|0x80 [1]=seq [2]=len  payload: [0]=status [1]=more [2..]=datos (<= 58)
constexpr size_t kFrameSize = 63;
constexpr size_t kMaxPayload = 60;
constexpr size_t kMaxRespData = 58;
constexpr uint8_t kProtocolVersion = 1;
constexpr size_t kMaxConfigBytes = 32768;
constexpr size_t kIconBytes = 48 * 48 * 2;

enum Cmd : uint8_t {
  HELLO = 0x01, GET_CONFIG = 0x02, BEGIN_UPLOAD = 0x03, DATA = 0x04, COMMIT = 0x05, LIST_ICONS = 0x06,
  DELETE_ICON = 0x07, SET_PROFILE = 0x08, GET_LOG = 0x09, REBOOT = 0x0A, ENTER_BOOTLOADER = 0x0B, FACTORY_RESET = 0x0C,
  LIST_MEDIA = 0x0E, DELETE_MEDIA = 0x0F  // 0x0D quedó reservado (SET_TIME, cancelado)
};
enum Status : uint8_t { OK = 0, ERR_CRC = 1, ERR_INVALID = 2, ERR_NOSPACE = 3, ERR_STATE = 4, ERR_UNKNOWN_CMD = 5, ERR_TOO_LARGE = 6 };
enum UploadTarget : uint8_t { TARGET_CONFIG = 0, TARGET_ICON = 1, TARGET_MEDIA = 2 };
constexpr size_t kMaxMediaBytes = 1048576;  // por archivo de /media (imagen o GIF)

struct ProtocolBackend {
  virtual ~ProtocolBackend() = default;
  virtual void send(const uint8_t frame[kFrameSize]) = 0;
  virtual std::string firmwareVersion() = 0;
  virtual std::string readConfigJson() = 0;
  virtual Status writeConfigJson(const std::string& json) = 0;  // valida; inválido -> ERR_INVALID sin tocar nada
  virtual Status writeIcon(const std::string& name, const std::vector<uint8_t>& rgb565) = 0;
  virtual std::vector<std::string> listIcons() = 0;
  virtual Status deleteIcon(const std::string& name) = 0;
  virtual Status setProfile(uint8_t idx) = 0;
  virtual std::string log() = 0;
  virtual void reboot() = 0;
  virtual void enterBootloader() = 0;
  virtual Status factoryReset() = 0;
  virtual Status writeMedia(const std::string& name, const std::vector<uint8_t>& data) = 0;
  virtual std::vector<std::string> listMedia() = 0;
  virtual Status deleteMedia(const std::string& name) = 0;
};

class ProtocolHandler {
 public:
  explicit ProtocolHandler(ProtocolBackend& b) : b_(b) {}
  void onFrame(const uint8_t frame[kFrameSize]);

 private:
  void respond(uint8_t cmd, uint8_t seq, Status st, const uint8_t* data = nullptr, size_t len = 0, bool more = false);
  void respondStream(uint8_t cmd, uint8_t seq, const std::string& data);
  void abortUpload();

  ProtocolBackend& b_;
  bool uploading_ = false;
  uint8_t target_ = 0;
  std::string name_;
  uint32_t total_ = 0;
  std::vector<uint8_t> buf_;
};

// Nombre de icono válido: 1..32 caracteres [a-z0-9_-]
bool validIconName(const std::string& n);
