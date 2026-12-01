#include <unity.h>

#include <string>
#include <vector>

#include "engine.h"

struct Report {
  uint8_t mods;
  std::vector<uint8_t> codes;  // sin ceros
};

struct FakeSink : HidSink {
  std::vector<Report> reports;
  std::vector<uint16_t> taps;
  std::vector<std::pair<int8_t, int8_t>> scrolls;
  void keyboard(uint8_t mods, const uint8_t codes[6]) override {
    Report r{mods, {}};
    for (int i = 0; i < 6; ++i) if (codes[i]) r.codes.push_back(codes[i]);
    reports.push_back(r);
  }
  void consumerTap(uint16_t u) override { taps.push_back(u); }
  void scroll(int8_t v, int8_t h) override { scrolls.push_back({v, h}); }
};

static std::vector<UiEvent> events;
static void onUi(const UiEvent& e) { events.push_back(e); }

static Action keys(uint8_t mods, uint8_t code) {
  Action a; a.type = ActionType::Keys; a.mods = mods; a.codes[0] = code; a.ncodes = 1; return a;
}
static Action media(uint16_t u) { Action a; a.type = ActionType::Media; a.usage = u; return a; }
static Action text(const char* t) { Action a; a.type = ActionType::Text; a.text = t; return a; }

static DeckConfig cfg3() {
  DeckConfig c = defaultConfig();  // 3 perfiles, encoder vol/mute/menú
  c.layout = Layout::Us;
  return c;
}

static void runTicks(ActionEngine& e, uint32_t from, uint32_t to) {
  for (uint32_t t = from; t <= to; t += 1) e.tick(t);
}

static void assertReport(const Report& r, uint8_t mods, std::vector<uint8_t> codes) {
  TEST_ASSERT_EQUAL_HEX8(mods, r.mods);
  TEST_ASSERT_EQUAL(codes.size(), r.codes.size());
  for (size_t i = 0; i < codes.size(); ++i) TEST_ASSERT_EQUAL_HEX8(codes[i], r.codes[i]);
}

void setUp() { events.clear(); }
void tearDown() {}

void test_keys_mirror() {
  FakeSink s; ActionEngine e(s, onUi); DeckConfig c = cfg3();
  c.profiles[0].keys[0].action = keys(0x01, 0x06);
  e.setConfig(&c);
  e.keyDown(0, 0);
  assertReport(s.reports.back(), 0x01, {0x06});
  e.keyUp(0, 50);
  assertReport(s.reports.back(), 0x00, {});
}

void test_shared_modifier() {
  FakeSink s; ActionEngine e(s, onUi); DeckConfig c = cfg3();
  c.profiles[0].keys[0].action = keys(0x01, 0x06);
  c.profiles[0].keys[1].action = keys(0x01, 0x19);
  e.setConfig(&c);
  e.keyDown(0, 0); e.keyDown(1, 1);
  assertReport(s.reports.back(), 0x01, {0x06, 0x19});
  e.keyUp(0, 2);
  assertReport(s.reports.back(), 0x01, {0x19});
}

void test_release_after_profile_change() {
  FakeSink s; ActionEngine e(s, onUi); DeckConfig c = cfg3();
  c.profiles[0].keys[0].action = keys(0x01, 0x06);
  c.profiles[1].keys[0].action = Action{};
  e.setConfig(&c);
  e.keyDown(0, 0);
  e.setActiveProfile(1);
  e.keyUp(0, 10);
  assertReport(s.reports.back(), 0x00, {});
}

void test_media_one_shot() {
  FakeSink s; ActionEngine e(s, onUi); DeckConfig c = cfg3();
  c.profiles[0].keys[0].action = media(0xCD);
  e.setConfig(&c);
  e.keyDown(0, 0);
  TEST_ASSERT_EQUAL(1, s.taps.size());
  TEST_ASSERT_EQUAL_HEX16(0xCD, s.taps[0]);
  e.keyUp(0, 10);
  TEST_ASSERT_EQUAL(1, s.taps.size());
}

void test_text_queue() {
  FakeSink s; ActionEngine e(s, onUi); DeckConfig c = cfg3();
  c.profiles[0].keys[0].action = text("ab");
  e.setConfig(&c);
  e.keyDown(0, 0);
  runTicks(e, 0, 200);
  TEST_ASSERT_EQUAL(4, s.reports.size());
  assertReport(s.reports[0], 0, {0x04});
  assertReport(s.reports[1], 0, {});
  assertReport(s.reports[2], 0, {0x05});
  assertReport(s.reports[3], 0, {});
}

void test_text_skips_unsupported() {
  FakeSink s; ActionEngine e(s, onUi); DeckConfig c = cfg3();
  c.profiles[0].keys[0].action = text("a\xF0\x9F\x98\x80" "b");
  e.setConfig(&c);
  e.keyDown(0, 0);
  runTicks(e, 0, 200);
  TEST_ASSERT_EQUAL(4, s.reports.size());
  assertReport(s.reports[0], 0, {0x04});
  assertReport(s.reports[2], 0, {0x05});
}

void test_encoder_volume() {
  FakeSink s; ActionEngine e(s, onUi); DeckConfig c = cfg3();
  e.setConfig(&c);
  e.encoderTurn(+1, 0);
  TEST_ASSERT_EQUAL(1, s.taps.size());
  TEST_ASSERT_EQUAL_HEX16(0xE9, s.taps[0]);
  e.encoderTurn(-2, 5);
  TEST_ASSERT_EQUAL(3, s.taps.size());
  TEST_ASSERT_EQUAL_HEX16(0xEA, s.taps[1]);
  TEST_ASSERT_EQUAL_HEX16(0xEA, s.taps[2]);
}

void test_encoder_short_press_mute() {
  FakeSink s; ActionEngine e(s, onUi); DeckConfig c = cfg3();
  e.setConfig(&c);
  e.encoderButton(true, 0);
  runTicks(e, 0, 299);
  TEST_ASSERT_EQUAL(0, s.taps.size());
  e.encoderButton(false, 300);
  TEST_ASSERT_EQUAL(1, s.taps.size());
  TEST_ASSERT_EQUAL_HEX16(0xE2, s.taps[0]);
}

void test_encoder_long_press_menu() {
  FakeSink s; ActionEngine e(s, onUi); DeckConfig c = cfg3();
  e.setConfig(&c);
  e.encoderButton(true, 0);
  e.tick(599);
  TEST_ASSERT_FALSE(e.menuOpen());
  e.tick(600);
  TEST_ASSERT_TRUE(e.menuOpen());
  e.encoderTurn(+1, 700);
  TEST_ASSERT_EQUAL(1, e.menuSelection());
  TEST_ASSERT_EQUAL(0, s.taps.size());
  e.encoderButton(false, 800);
  TEST_ASSERT_EQUAL(1, e.activeProfile());
  TEST_ASSERT_FALSE(e.menuOpen());
  TEST_ASSERT_EQUAL(0, s.taps.size());
}

void test_menu_wraps_backwards() {
  FakeSink s; ActionEngine e(s, onUi); DeckConfig c = cfg3();
  e.setConfig(&c);
  e.encoderButton(true, 0);
  e.tick(600);
  e.encoderTurn(-1, 700);
  TEST_ASSERT_EQUAL(2, e.menuSelection());
}

void test_profile_next_wraps() {
  FakeSink s; ActionEngine e(s, onUi); DeckConfig c = cfg3();
  e.setConfig(&c);
  e.setActiveProfile(2);
  events.clear();
  e.keyDown(8, 0);  // "perfil siguiente" en todos los perfiles por defecto
  TEST_ASSERT_EQUAL(0, e.activeProfile());
  bool sawChange = false;
  for (auto& ev : events) if (ev.kind == UiEvent::ProfileChanged && ev.value == 0) sawChange = true;
  TEST_ASSERT_TRUE(sawChange);
}

void test_launch() {
  FakeSink s; ActionEngine e(s, onUi); DeckConfig c = cfg3();
  Action a; a.type = ActionType::Launch; a.text = "calc";
  c.profiles[0].keys[0].action = a;
  e.setConfig(&c);
  e.keyDown(0, 0);
  runTicks(e, 0, 7);
  assertReport(s.reports[0], 0x08, {0x15});
  runTicks(e, 8, 299);
  size_t before = s.reports.size();  // Win+R presionado y soltado
  TEST_ASSERT_EQUAL(2, before);
  runTicks(e, 300, 1000);
  // c a l c + Enter, cada uno presionado y soltado
  TEST_ASSERT_EQUAL(2 + 10, s.reports.size());
  assertReport(s.reports[2], 0, {0x06});
  assertReport(s.reports[4], 0, {0x04});
  assertReport(s.reports[10], 0, {0x28});
  assertReport(s.reports[11], 0, {});
}

void test_key_pressed_event() {
  FakeSink s; ActionEngine e(s, onUi); DeckConfig c = cfg3();
  e.setConfig(&c);
  e.keyDown(4, 0);
  TEST_ASSERT_TRUE(events.size() >= 1);
  TEST_ASSERT_EQUAL(UiEvent::KeyPressed, events[0].kind);
  TEST_ASSERT_EQUAL(4, events[0].value);
}

void test_queue_after_long_uptime() {
  FakeSink s; ActionEngine e(s, onUi); DeckConfig c = cfg3();
  c.profiles[0].keys[0].action = text("ab");
  e.setConfig(&c);
  const uint32_t t0 = 0x80000010u;  // ~24,8 días encendido
  e.keyDown(0, t0);
  for (uint32_t t = t0; t <= t0 + 200; ++t) e.tick(t);
  TEST_ASSERT_EQUAL(4, s.reports.size());
}

void test_queue_is_bounded() {
  FakeSink s; ActionEngine e(s, onUi); DeckConfig c = cfg3();
  c.profiles[0].keys[0].action = text(std::string(256, 'a').c_str());
  e.setConfig(&c);
  for (int i = 0; i < 20; ++i) { e.keyDown(0, 0); e.keyUp(0, 0); }
  for (uint32_t t = 0; t <= 200000; t += 4) e.tick(t);
  TEST_ASSERT_TRUE(s.reports.size() >= 512);           // la primera pulsación se escribe entera
  TEST_ASSERT_TRUE(s.reports.size() <= kMaxQueuedItems);  // el resto se descarta
}

void test_turning_while_pressed_cancels_press() {
  FakeSink s; ActionEngine e(s, onUi); DeckConfig c = cfg3();
  e.setConfig(&c);
  e.encoderButton(true, 0);
  e.encoderTurn(+1, 100);
  e.encoderButton(false, 200);
  TEST_ASSERT_EQUAL(1, s.taps.size());  // solo el volumen, sin mute
  TEST_ASSERT_EQUAL_HEX16(0xE9, s.taps[0]);
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_keys_mirror);
  RUN_TEST(test_shared_modifier);
  RUN_TEST(test_release_after_profile_change);
  RUN_TEST(test_media_one_shot);
  RUN_TEST(test_text_queue);
  RUN_TEST(test_text_skips_unsupported);
  RUN_TEST(test_encoder_volume);
  RUN_TEST(test_encoder_short_press_mute);
  RUN_TEST(test_encoder_long_press_menu);
  RUN_TEST(test_menu_wraps_backwards);
  RUN_TEST(test_profile_next_wraps);
  RUN_TEST(test_launch);
  RUN_TEST(test_key_pressed_event);
  RUN_TEST(test_queue_after_long_uptime);
  RUN_TEST(test_queue_is_bounded);
  RUN_TEST(test_turning_while_pressed_cancels_press);
  return UNITY_END();
}
