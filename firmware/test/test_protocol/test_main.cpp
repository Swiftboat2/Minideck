#include <unity.h>
#include <string.h>

#include <string>
#include <vector>

#include "protocol.h"

struct Frame {
  uint8_t b[kFrameSize];
  uint8_t cmd() const { return b[0]; }
  uint8_t seq() const { return b[1]; }
  uint8_t len() const { return b[2]; }
  uint8_t status() const { return b[3]; }
  uint8_t more() const { return b[4]; }
  std::string data() const { return std::string(reinterpret_cast<const char*>(b + 5), len() - 2); }
};

struct FakeBackend : ProtocolBackend {
  std::vector<Frame> sent;
  std::string config = "{}";
  std::vector<std::string> written;
  std::vector<std::pair<std::string, std::vector<uint8_t>>> icons;
  Status writeResult = OK;
  bool rebooted = false, bootloader = false;
  void send(const uint8_t f[kFrameSize]) override { Frame fr; memcpy(fr.b, f, kFrameSize); sent.push_back(fr); }
  std::string firmwareVersion() override { return "0.1.0"; }
  std::string readConfigJson() override { return config; }
  Status writeConfigJson(const std::string& j) override { written.push_back(j); return writeResult; }
  Status writeIcon(const std::string& n, const std::vector<uint8_t>& d) override { icons.push_back({n, d}); return OK; }
  std::vector<std::string> listIcons() override { return {"copy", "paste"}; }
  Status deleteIcon(const std::string&) override { return OK; }
  Status setProfile(uint8_t i) override { return i < 3 ? OK : ERR_INVALID; }
  std::string log() override { return "log"; }
  void reboot() override { rebooted = true; }
  void enterBootloader() override { bootloader = true; }
  Status factoryReset() override { return OK; }
  std::vector<std::pair<std::string, std::vector<uint8_t>>> media;
  std::vector<std::string> deletedMedia;
  Status writeMedia(const std::string& n, const std::vector<uint8_t>& d) override { media.push_back({n, d}); return OK; }
  std::vector<std::string> listMedia() override { return {"gato.gif", "foto.img"}; }
  Status deleteMedia(const std::string& n) override { deletedMedia.push_back(n); return OK; }
};

static void frame(ProtocolHandler& h, uint8_t cmd, uint8_t seq, const std::vector<uint8_t>& payload) {
  uint8_t f[kFrameSize] = {};
  f[0] = cmd; f[1] = seq; f[2] = uint8_t(payload.size());
  memcpy(f + 3, payload.data(), payload.size());
  h.onFrame(f);
}

static std::vector<uint8_t> u32le(uint32_t v) { return {uint8_t(v), uint8_t(v >> 8), uint8_t(v >> 16), uint8_t(v >> 24)}; }

static std::vector<uint8_t> beginPayload(uint8_t target, uint32_t total, const std::string& name = "") {
  std::vector<uint8_t> p{target};
  auto t = u32le(total);
  p.insert(p.end(), t.begin(), t.end());
  p.insert(p.end(), name.begin(), name.end());
  return p;
}

static void upload(ProtocolHandler& h, uint8_t target, const std::string& name, const std::vector<uint8_t>& data, uint32_t crc) {
  frame(h, BEGIN_UPLOAD, 1, beginPayload(target, uint32_t(data.size()), name));
  for (size_t off = 0; off < data.size(); off += kMaxPayload) {
    size_t n = std::min(kMaxPayload, data.size() - off);
    frame(h, DATA, 2, std::vector<uint8_t>(data.begin() + off, data.begin() + off + n));
  }
  frame(h, COMMIT, 3, u32le(crc));
}

static std::vector<uint8_t> bytes(const std::string& s) { return std::vector<uint8_t>(s.begin(), s.end()); }

void setUp() {}
void tearDown() {}

void test_crc_check_value() {
  TEST_ASSERT_EQUAL_HEX32(0xCBF43926, crc32(reinterpret_cast<const uint8_t*>("123456789"), 9));
}

void test_crc_incremental() {
  const uint8_t* s = reinterpret_cast<const uint8_t*>("123456789");
  TEST_ASSERT_EQUAL_HEX32(0xCBF43926, crc32(s + 4, 5, crc32(s, 4)));
}

void test_hello() {
  FakeBackend b; ProtocolHandler h(b);
  frame(h, HELLO, 7, {});
  TEST_ASSERT_EQUAL(1, b.sent.size());
  TEST_ASSERT_EQUAL_HEX8(0x81, b.sent[0].cmd());
  TEST_ASSERT_EQUAL(7, b.sent[0].seq());
  TEST_ASSERT_EQUAL(OK, b.sent[0].status());
  TEST_ASSERT_EQUAL(1, b.sent[0].data()[0]);
  TEST_ASSERT_EQUAL_STRING("0.1.0", b.sent[0].data().substr(1).c_str());
}

void test_upload_config_ok() {
  FakeBackend b; ProtocolHandler h(b);
  std::string json(150, 'x');
  auto d = bytes(json);
  upload(h, TARGET_CONFIG, "", d, crc32(d.data(), d.size()));
  TEST_ASSERT_EQUAL(1, b.written.size());
  TEST_ASSERT_EQUAL_STRING(json.c_str(), b.written[0].c_str());
  TEST_ASSERT_EQUAL(OK, b.sent.back().status());
  TEST_ASSERT_EQUAL_HEX8(COMMIT | 0x80, b.sent.back().cmd());
}

void test_upload_bad_crc() {
  FakeBackend b; ProtocolHandler h(b);
  auto d = bytes("{\"a\":1}");
  upload(h, TARGET_CONFIG, "", d, 0xDEADBEEF);
  TEST_ASSERT_EQUAL(ERR_CRC, b.sent.back().status());
  TEST_ASSERT_EQUAL(0, b.written.size());
}

void test_data_without_begin() {
  FakeBackend b; ProtocolHandler h(b);
  frame(h, DATA, 1, {1, 2, 3});
  TEST_ASSERT_EQUAL(ERR_STATE, b.sent.back().status());
}

void test_overflow() {
  FakeBackend b; ProtocolHandler h(b);
  frame(h, BEGIN_UPLOAD, 1, beginPayload(TARGET_CONFIG, 10));
  frame(h, DATA, 2, std::vector<uint8_t>(20, 'x'));
  TEST_ASSERT_EQUAL(ERR_TOO_LARGE, b.sent.back().status());
  frame(h, COMMIT, 3, u32le(0));
  TEST_ASSERT_EQUAL(ERR_STATE, b.sent.back().status());
  TEST_ASSERT_EQUAL(0, b.written.size());
}

void test_commit_incomplete() {
  FakeBackend b; ProtocolHandler h(b);
  frame(h, BEGIN_UPLOAD, 1, beginPayload(TARGET_CONFIG, 10));
  frame(h, DATA, 2, std::vector<uint8_t>(5, 'x'));
  frame(h, COMMIT, 3, u32le(0));
  TEST_ASSERT_EQUAL(ERR_STATE, b.sent.back().status());
  TEST_ASSERT_EQUAL(0, b.written.size());
}

void test_new_begin_resets() {
  FakeBackend b; ProtocolHandler h(b);
  frame(h, BEGIN_UPLOAD, 1, beginPayload(TARGET_CONFIG, 100));
  frame(h, DATA, 2, std::vector<uint8_t>(30, 'z'));
  auto d = bytes("{\"ok\":true}");
  upload(h, TARGET_CONFIG, "", d, crc32(d.data(), d.size()));
  TEST_ASSERT_EQUAL(OK, b.sent.back().status());
  TEST_ASSERT_EQUAL_STRING("{\"ok\":true}", b.written.back().c_str());
}

void test_icon_upload_ok() {
  FakeBackend b; ProtocolHandler h(b);
  std::vector<uint8_t> d(kIconBytes, 0xAB);
  upload(h, TARGET_ICON, "copy", d, crc32(d.data(), d.size()));
  TEST_ASSERT_EQUAL(OK, b.sent.back().status());
  TEST_ASSERT_EQUAL(1, b.icons.size());
  TEST_ASSERT_EQUAL_STRING("copy", b.icons[0].first.c_str());
  TEST_ASSERT_EQUAL(kIconBytes, b.icons[0].second.size());
}

void test_icon_wrong_size() {
  FakeBackend b; ProtocolHandler h(b);
  frame(h, BEGIN_UPLOAD, 1, beginPayload(TARGET_ICON, 4000, "x"));
  TEST_ASSERT_EQUAL(ERR_INVALID, b.sent.back().status());
}

void test_icon_bad_name() {
  FakeBackend b; ProtocolHandler h(b);
  frame(h, BEGIN_UPLOAD, 1, beginPayload(TARGET_ICON, kIconBytes, "../x"));
  TEST_ASSERT_EQUAL(ERR_INVALID, b.sent.back().status());
}

void test_config_too_large() {
  FakeBackend b; ProtocolHandler h(b);
  frame(h, BEGIN_UPLOAD, 1, beginPayload(TARGET_CONFIG, 40000));
  TEST_ASSERT_EQUAL(ERR_TOO_LARGE, b.sent.back().status());
}

void test_invalid_json_propagates() {
  FakeBackend b; ProtocolHandler h(b);
  b.writeResult = ERR_INVALID;
  auto d = bytes("{broken");
  upload(h, TARGET_CONFIG, "", d, crc32(d.data(), d.size()));
  TEST_ASSERT_EQUAL(ERR_INVALID, b.sent.back().status());
}

void test_get_config_multiframe() {
  FakeBackend b; ProtocolHandler h(b);
  b.config = std::string(150, 'c');
  frame(h, GET_CONFIG, 9, {});
  TEST_ASSERT_EQUAL(3, b.sent.size());
  TEST_ASSERT_EQUAL(1, b.sent[0].more());
  TEST_ASSERT_EQUAL(1, b.sent[1].more());
  TEST_ASSERT_EQUAL(0, b.sent[2].more());
  std::string all = b.sent[0].data() + b.sent[1].data() + b.sent[2].data();
  TEST_ASSERT_EQUAL_STRING(b.config.c_str(), all.c_str());
}

void test_list_icons() {
  FakeBackend b; ProtocolHandler h(b);
  frame(h, LIST_ICONS, 1, {});
  TEST_ASSERT_EQUAL_STRING("copy\npaste", b.sent.back().data().c_str());
}

void test_set_profile() {
  FakeBackend b; ProtocolHandler h(b);
  frame(h, SET_PROFILE, 1, {2});
  TEST_ASSERT_EQUAL(OK, b.sent.back().status());
  frame(h, SET_PROFILE, 1, {5});
  TEST_ASSERT_EQUAL(ERR_INVALID, b.sent.back().status());
}

void test_bootloader_responds_first() {
  FakeBackend b; ProtocolHandler h(b);
  frame(h, ENTER_BOOTLOADER, 1, {});
  TEST_ASSERT_EQUAL(1, b.sent.size());
  TEST_ASSERT_EQUAL(OK, b.sent[0].status());
  TEST_ASSERT_TRUE(b.bootloader);
}

void test_unknown_cmd() {
  FakeBackend b; ProtocolHandler h(b);
  frame(h, 0x7F, 1, {});
  TEST_ASSERT_EQUAL(ERR_UNKNOWN_CMD, b.sent.back().status());
}

void test_len_too_big() {
  FakeBackend b; ProtocolHandler h(b);
  uint8_t f[kFrameSize] = {HELLO, 1, 61};
  h.onFrame(f);
  TEST_ASSERT_EQUAL(ERR_INVALID, b.sent.back().status());
}

void test_media_upload() {
  FakeBackend b; ProtocolHandler h(b);
  std::vector<uint8_t> data(1000);
  for (size_t i = 0; i < data.size(); ++i) data[i] = uint8_t(i * 7);
  upload(h, TARGET_MEDIA, "gato.gif", data, crc32(data.data(), data.size()));
  TEST_ASSERT_EQUAL(OK, b.sent.back().status());
  TEST_ASSERT_EQUAL(1, b.media.size());
  TEST_ASSERT_EQUAL_STRING("gato.gif", b.media[0].first.c_str());
  TEST_ASSERT(b.media[0].second == data);
}

void test_media_upload_rejects_bad_name_and_size() {
  FakeBackend b; ProtocolHandler h(b);
  frame(h, BEGIN_UPLOAD, 1, beginPayload(TARGET_MEDIA, 100, "Gato.GIF"));
  TEST_ASSERT_EQUAL(ERR_INVALID, b.sent.back().status());
  frame(h, BEGIN_UPLOAD, 2, beginPayload(TARGET_MEDIA, 0, "gato.gif"));
  TEST_ASSERT_EQUAL(ERR_INVALID, b.sent.back().status());
  frame(h, BEGIN_UPLOAD, 3, beginPayload(TARGET_MEDIA, uint32_t(kMaxMediaBytes) + 1, "gato.gif"));
  TEST_ASSERT_EQUAL(ERR_TOO_LARGE, b.sent.back().status());
  frame(h, BEGIN_UPLOAD, 4, beginPayload(TARGET_MEDIA, uint32_t(kMaxMediaBytes), "gato.gif"));
  TEST_ASSERT_EQUAL(OK, b.sent.back().status());
}

void test_list_media() {
  FakeBackend b; ProtocolHandler h(b);
  frame(h, LIST_MEDIA, 9, {});
  TEST_ASSERT_EQUAL(OK, b.sent.back().status());
  TEST_ASSERT_EQUAL_STRING("gato.gif\nfoto.img", b.sent.back().data().c_str());
}

void test_delete_media() {
  FakeBackend b; ProtocolHandler h(b);
  frame(h, DELETE_MEDIA, 1, bytes("gato.gif"));
  TEST_ASSERT_EQUAL(OK, b.sent.back().status());
  TEST_ASSERT_EQUAL(1, b.deletedMedia.size());
  frame(h, DELETE_MEDIA, 2, bytes("../config.json"));
  TEST_ASSERT_EQUAL(ERR_INVALID, b.sent.back().status());
  TEST_ASSERT_EQUAL(1, b.deletedMedia.size());
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_crc_check_value);
  RUN_TEST(test_crc_incremental);
  RUN_TEST(test_hello);
  RUN_TEST(test_upload_config_ok);
  RUN_TEST(test_upload_bad_crc);
  RUN_TEST(test_data_without_begin);
  RUN_TEST(test_overflow);
  RUN_TEST(test_commit_incomplete);
  RUN_TEST(test_new_begin_resets);
  RUN_TEST(test_icon_upload_ok);
  RUN_TEST(test_icon_wrong_size);
  RUN_TEST(test_icon_bad_name);
  RUN_TEST(test_config_too_large);
  RUN_TEST(test_invalid_json_propagates);
  RUN_TEST(test_get_config_multiframe);
  RUN_TEST(test_list_icons);
  RUN_TEST(test_set_profile);
  RUN_TEST(test_bootloader_responds_first);
  RUN_TEST(test_unknown_cmd);
  RUN_TEST(test_len_too_big);
  RUN_TEST(test_media_upload);
  RUN_TEST(test_media_upload_rejects_bad_name_and_size);
  RUN_TEST(test_list_media);
  RUN_TEST(test_delete_media);
  return UNITY_END();
}
