#include <unity.h>
#include <string>
#include "config.h"

void setUp() {}
void tearDown() {}

static bool parse(const std::string& s, DeckConfig& d, std::string& e) { return parseConfig(s.c_str(), s.size(), d, e); }

// Config mínima válida con un perfil; `keysJson` reemplaza el array de teclas.
static std::string cfgWith(const std::string& profiles, const std::string& extra = "") {
  return std::string("{\"version\":1,\"layout\":\"es-la\",\"brightness\":80,\"sleep_min\":10,\"steps_per_detent\":4") +
         extra + ",\"profiles\":[" + profiles + "]}";
}
static std::string keys(int n, const std::string& action = "{\"type\":\"none\"}") {
  std::string s = "[";
  for (int i = 0; i < n; ++i) s += std::string(i ? "," : "") + "{\"label\":\"\",\"icon\":\"\",\"action\":" + action + "}";
  return s + "]";
}
static std::string profile(const std::string& keysJson) {
  return "{\"name\":\"P\",\"keys\":" + keysJson +
         ",\"encoder\":{\"cw\":{\"type\":\"none\"},\"ccw\":{\"type\":\"none\"},\"press\":{\"type\":\"none\"},\"long_press\":{\"type\":\"none\"}}}";
}

void test_defaults() {
  auto c = defaultConfig();
  TEST_ASSERT_EQUAL(3, c.profiles.size());
  TEST_ASSERT_EQUAL_STRING("General", c.profiles[0].name.c_str());
  TEST_ASSERT_EQUAL_STRING("Multimedia", c.profiles[1].name.c_str());
  TEST_ASSERT_EQUAL_STRING("Libre", c.profiles[2].name.c_str());
  for (auto& p : c.profiles) {
    TEST_ASSERT(p.keys[8].action.type == ActionType::Profile && p.keys[8].action.op == ProfileOp::Next);
    TEST_ASSERT_EQUAL_HEX16(0xE9, p.cw.usage);
    TEST_ASSERT_EQUAL_HEX16(0xEA, p.ccw.usage);
    TEST_ASSERT_EQUAL_HEX16(0xE2, p.press.usage);
    TEST_ASSERT(p.longPress.type == ActionType::ProfileMenu);
  }
  TEST_ASSERT(c.layout == Layout::EsLa);
  // General: tecla 0 = Ctrl+C
  TEST_ASSERT(c.profiles[0].keys[0].action.type == ActionType::Keys);
  TEST_ASSERT_EQUAL_HEX8(MOD_LCTRL, c.profiles[0].keys[0].action.mods);
  TEST_ASSERT_EQUAL_HEX8(0x06, c.profiles[0].keys[0].action.codes[0]);
}

void test_roundtrip() {
  auto c = defaultConfig();
  auto s = serializeConfig(c);
  DeckConfig d; std::string e;
  TEST_ASSERT_TRUE_MESSAGE(parse(s, d, e), e.c_str());
  TEST_ASSERT_EQUAL_STRING(s.c_str(), serializeConfig(d).c_str());
}

void test_roundtrip_sequence_and_text() {
  std::string seq = "{\"type\":\"sequence\",\"steps\":[{\"keys\":{\"mods\":1,\"codes\":[6]}},{\"text\":\"hola\"},{\"delay\":50}]}";
  std::string k = "[" + std::string("{\"label\":\"a\",\"icon\":\"b\",\"action\":") + seq + "}";
  for (int i = 1; i < 9; ++i) k += ",{\"label\":\"\",\"icon\":\"\",\"action\":{\"type\":\"text\",\"text\":\"x\"}}";
  k += "]";
  DeckConfig d; std::string e;
  TEST_ASSERT_TRUE_MESSAGE(parse(cfgWith(profile(k)), d, e), e.c_str());
  auto& st = d.profiles[0].keys[0].action.steps;
  TEST_ASSERT_EQUAL(3, st.size());
  TEST_ASSERT(st[0].kind == SeqStep::Keys); TEST_ASSERT_EQUAL_HEX8(0x06, st[0].codes[0]);
  TEST_ASSERT(st[1].kind == SeqStep::Text); TEST_ASSERT_EQUAL_STRING("hola", st[1].text.c_str());
  TEST_ASSERT(st[2].kind == SeqStep::Delay); TEST_ASSERT_EQUAL(50, st[2].delayMs);
  DeckConfig d2;
  auto s = serializeConfig(d);
  TEST_ASSERT_TRUE(parse(s, d2, e));
  TEST_ASSERT_EQUAL_STRING(s.c_str(), serializeConfig(d2).c_str());
}

void test_accepts_minimal() {
  DeckConfig d; std::string e;
  TEST_ASSERT_TRUE_MESSAGE(parse(cfgWith(profile(keys(9))), d, e), e.c_str());
  TEST_ASSERT_EQUAL(1, d.profiles.size());
}

void test_rejects_9_profiles() {
  std::string ps;
  for (int i = 0; i < 9; ++i) ps += std::string(i ? "," : "") + profile(keys(9));
  DeckConfig d; std::string e;
  TEST_ASSERT_FALSE(parse(cfgWith(ps), d, e));
  TEST_ASSERT_TRUE(e.size() > 0);
}
void test_rejects_0_profiles() { DeckConfig d; std::string e; TEST_ASSERT_FALSE(parse(cfgWith(""), d, e)); }
void test_rejects_8_keys() { DeckConfig d; std::string e; TEST_ASSERT_FALSE(parse(cfgWith(profile(keys(8))), d, e)); }
void test_rejects_unknown_type() {
  DeckConfig d; std::string e;
  TEST_ASSERT_FALSE(parse(cfgWith(profile(keys(9, "{\"type\":\"foo\"}"))), d, e));
}
void test_rejects_7_codes() {
  DeckConfig d; std::string e;
  TEST_ASSERT_FALSE(parse(cfgWith(profile(keys(9, "{\"type\":\"keys\",\"mods\":0,\"codes\":[4,5,6,7,8,9,10]}"))), d, e));
}
void test_rejects_broken_json() { DeckConfig d; std::string e; TEST_ASSERT_FALSE(parse("{\"version\":", d, e)); }
void test_rejects_brightness_101() {
  std::string s = cfgWith(profile(keys(9)));
  s.replace(s.find("\"brightness\":80"), 15, "\"brightness\":101");
  DeckConfig d; std::string e;
  TEST_ASSERT_FALSE(parse(s, d, e));
}
void test_failed_parse_leaves_out_untouched() {
  DeckConfig d = defaultConfig(); std::string e;
  TEST_ASSERT_FALSE(parse(cfgWith(profile(keys(8))), d, e));
  TEST_ASSERT_EQUAL(3, d.profiles.size());
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_defaults);
  RUN_TEST(test_roundtrip);
  RUN_TEST(test_roundtrip_sequence_and_text);
  RUN_TEST(test_accepts_minimal);
  RUN_TEST(test_rejects_9_profiles);
  RUN_TEST(test_rejects_0_profiles);
  RUN_TEST(test_rejects_8_keys);
  RUN_TEST(test_rejects_unknown_type);
  RUN_TEST(test_rejects_7_codes);
  RUN_TEST(test_rejects_broken_json);
  RUN_TEST(test_rejects_brightness_101);
  RUN_TEST(test_failed_parse_leaves_out_untouched);
  return UNITY_END();
}
