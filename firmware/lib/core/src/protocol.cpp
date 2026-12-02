#include "protocol.h"

#include <string.h>

#include "config.h"  // validMediaName

uint32_t crc32(const uint8_t* d, size_t n, uint32_t seed) {
  uint32_t c = ~seed;
  for (size_t i = 0; i < n; ++i) {
    c ^= d[i];
    for (int k = 0; k < 8; ++k) c = (c >> 1) ^ (0xEDB88320u & (0u - (c & 1u)));
  }
  return ~c;
}

bool validIconName(const std::string& n) {
  if (n.empty() || n.size() > 32) return false;
  for (char ch : n)
    if (!((ch >= 'a' && ch <= 'z') || (ch >= '0' && ch <= '9') || ch == '_' || ch == '-')) return false;
  return true;
}

static uint32_t readU32(const uint8_t* p) { return uint32_t(p[0]) | uint32_t(p[1]) << 8 | uint32_t(p[2]) << 16 | uint32_t(p[3]) << 24; }

void ProtocolHandler::respond(uint8_t cmd, uint8_t seq, Status st, const uint8_t* data, size_t len, bool more) {
  uint8_t f[kFrameSize] = {};
  if (len > kMaxRespData) len = kMaxRespData;
  f[0] = uint8_t(cmd | 0x80);
  f[1] = seq;
  f[2] = uint8_t(2 + len);
  f[3] = st;
  f[4] = more ? 1 : 0;
  if (len) memcpy(f + 5, data, len);
  b_.send(f);
}

void ProtocolHandler::respondStream(uint8_t cmd, uint8_t seq, const std::string& data) {
  const uint8_t* p = reinterpret_cast<const uint8_t*>(data.data());
  size_t left = data.size();
  do {
    const size_t n = left < kMaxRespData ? left : kMaxRespData;
    left -= n;
    respond(cmd, seq, OK, p, n, left > 0);
    p += n;
  } while (left > 0);
}

void ProtocolHandler::abortUpload() {
  uploading_ = false;
  buf_.clear();
  buf_.shrink_to_fit();
  name_.clear();
  total_ = 0;
}

void ProtocolHandler::onFrame(const uint8_t f[kFrameSize]) {
  const uint8_t cmd = f[0], seq = f[1], len = f[2];
  const uint8_t* pl = f + 3;
  if (len > kMaxPayload) { respond(cmd, seq, ERR_INVALID); return; }

  switch (cmd) {
    case HELLO: {
      std::string d(1, char(kProtocolVersion));
      d += b_.firmwareVersion();
      respond(cmd, seq, OK, reinterpret_cast<const uint8_t*>(d.data()), d.size());
      return;
    }
    case GET_CONFIG: respondStream(cmd, seq, b_.readConfigJson()); return;
    case GET_LOG: respondStream(cmd, seq, b_.log()); return;
    case LIST_ICONS: {
      std::string d;
      for (const auto& n : b_.listIcons()) d += (d.empty() ? "" : "\n") + n;
      respondStream(cmd, seq, d);
      return;
    }
    case BEGIN_UPLOAD: {
      abortUpload();
      if (len < 5) { respond(cmd, seq, ERR_INVALID); return; }
      const uint8_t target = pl[0];
      const uint32_t total = readU32(pl + 1);
      std::string name(reinterpret_cast<const char*>(pl + 5), len - 5);
      if (target == TARGET_CONFIG) {
        if (total == 0) { respond(cmd, seq, ERR_INVALID); return; }
        if (total > kMaxConfigBytes) { respond(cmd, seq, ERR_TOO_LARGE); return; }
      } else if (target == TARGET_ICON) {
        if (total != kIconBytes || !validIconName(name)) { respond(cmd, seq, ERR_INVALID); return; }
      } else if (target == TARGET_MEDIA) {
        if (total == 0 || !validMediaName(name)) { respond(cmd, seq, ERR_INVALID); return; }
        if (total > kMaxMediaBytes) { respond(cmd, seq, ERR_TOO_LARGE); return; }
      } else {
        respond(cmd, seq, ERR_INVALID);
        return;
      }
      uploading_ = true;
      target_ = target;
      name_ = name;
      total_ = total;
      buf_.reserve(total);
      respond(cmd, seq, OK);
      return;
    }
    case DATA: {
      if (!uploading_) { respond(cmd, seq, ERR_STATE); return; }
      if (buf_.size() + len > total_) { abortUpload(); respond(cmd, seq, ERR_TOO_LARGE); return; }
      buf_.insert(buf_.end(), pl, pl + len);
      respond(cmd, seq, OK);
      return;
    }
    case COMMIT: {
      if (!uploading_ || buf_.size() != total_ || len < 4) { abortUpload(); respond(cmd, seq, ERR_STATE); return; }
      if (crc32(buf_.data(), buf_.size()) != readU32(pl)) { abortUpload(); respond(cmd, seq, ERR_CRC); return; }
      Status st;
      if (target_ == TARGET_CONFIG) st = b_.writeConfigJson(std::string(buf_.begin(), buf_.end()));
      else if (target_ == TARGET_ICON) st = b_.writeIcon(name_, buf_);
      else st = b_.writeMedia(name_, buf_);
      abortUpload();
      respond(cmd, seq, st);
      return;
    }
    case DELETE_ICON: {
      std::string name(reinterpret_cast<const char*>(pl), len);
      respond(cmd, seq, validIconName(name) ? b_.deleteIcon(name) : ERR_INVALID);
      return;
    }
    case LIST_MEDIA: {
      std::string d;
      for (const auto& n : b_.listMedia()) d += (d.empty() ? "" : "\n") + n;
      respondStream(cmd, seq, d);
      return;
    }
    case DELETE_MEDIA: {
      std::string name(reinterpret_cast<const char*>(pl), len);
      respond(cmd, seq, validMediaName(name) ? b_.deleteMedia(name) : ERR_INVALID);
      return;
    }
    case SET_PROFILE:
      respond(cmd, seq, len >= 1 ? b_.setProfile(pl[0]) : ERR_INVALID);
      return;
    case REBOOT:
      respond(cmd, seq, OK);
      b_.reboot();
      return;
    case ENTER_BOOTLOADER:
      respond(cmd, seq, OK);
      b_.enterBootloader();
      return;
    case FACTORY_RESET:
      respond(cmd, seq, b_.factoryReset());
      return;
    default:
      respond(cmd, seq, ERR_UNKNOWN_CMD);
      return;
  }
}
