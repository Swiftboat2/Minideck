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

// ---- Pantalla ----
static std::string withScreen(const std::string& screen) { return cfgWith(profile(keys(9)), ",\"screen\":" + screen); }
static bool parseScreen(const std::string& screen, DeckConfig& d) { std::string e; return parse(withScreen(screen), d, e); }

void test_screen_default_when_missing() {
  DeckConfig d; std::string e;
  TEST_ASSERT_TRUE(parse(cfgWith(profile(keys(9))), d, e));
  TEST_ASSERT(d.screen.tmpl == ScreenTemplate::Mitades);
  TEST_ASSERT_EQUAL(2, d.screen.slots.size());
  TEST_ASSERT(d.screen.slots[0].type == WidgetType::Keys);
  TEST_ASSERT(d.screen.slots[1].type == WidgetType::Metrics);
  TEST_ASSERT_EQUAL_HEX8(METRIC_CPU | METRIC_GPU | METRIC_RAM, d.screen.slots[1].items);
  TEST_ASSERT_EQUAL_HEX32(0x000000, d.screen.bg);
  TEST_ASSERT_EQUAL_HEX32(0xFFFFFF, d.screen.fg);
}

void test_template_slots() {
  auto una = templateSlots(ScreenTemplate::Una);
  TEST_ASSERT_EQUAL(1, una.size());
  TEST_ASSERT_EQUAL(320, una[0].w); TEST_ASSERT_EQUAL(172, una[0].h);
  auto m = templateSlots(ScreenTemplate::Mitades);
  TEST_ASSERT_EQUAL(2, m.size());
  TEST_ASSERT_EQUAL(160, m[1].x); TEST_ASSERT_EQUAL(160, m[1].w); TEST_ASSERT_EQUAL(172, m[1].h);
  auto f = templateSlots(ScreenTemplate::Franja);
  TEST_ASSERT_EQUAL(2, f.size());
  TEST_ASSERT_EQUAL(128, f[0].h); TEST_ASSERT_EQUAL(128, f[1].y); TEST_ASSERT_EQUAL(44, f[1].h);
}

void test_screen_roundtrip() {
  const char* screens[] = {
    "{\"template\":\"una\",\"bg\":\"#102030\",\"fg\":\"#ffcc00\",\"slots\":[{\"type\":\"gif\",\"name\":\"gato.gif\"}]}",
    "{\"template\":\"mitades\",\"bg\":\"#000000\",\"fg\":\"#ffffff\",\"slots\":[{\"type\":\"gif\",\"name\":\"gato.gif\"},{\"type\":\"image\",\"name\":\"foto.img\"}]}",
    "{\"template\":\"franja\",\"bg\":\"#000000\",\"fg\":\"#ffffff\",\"slots\":[{\"type\":\"image\",\"name\":\"fondo.img\"},{\"type\":\"metrics\",\"items\":[\"cpu\",\"vol\"]}]}",
    "{\"template\":\"mitades\",\"bg\":\"#000000\",\"fg\":\"#ffffff\",\"slots\":[{\"type\":\"keys\"},{\"type\":\"metrics\",\"items\":[\"cpu\",\"gpu\",\"ram\",\"vol\"]}]}",
  };
  for (const char* sc : screens) {
    DeckConfig a, b; std::string e;
    TEST_ASSERT_TRUE_MESSAGE(parse(withScreen(sc), a, e), e.c_str());
    const std::string j = serializeConfig(a);
    TEST_ASSERT_TRUE_MESSAGE(parse(j, b, e), e.c_str());
    TEST_ASSERT_EQUAL_STRING(j.c_str(), serializeConfig(b).c_str());
  }
  DeckConfig d;
  TEST_ASSERT_TRUE(parseScreen(screens[0], d));
  TEST_ASSERT(d.screen.tmpl == ScreenTemplate::Una);
  TEST_ASSERT_EQUAL_HEX32(0x102030, d.screen.bg);
  TEST_ASSERT_EQUAL_HEX32(0xFFCC00, d.screen.fg);
  TEST_ASSERT(d.screen.slots[0].type == WidgetType::Gif);
  TEST_ASSERT_TRUE(parseScreen(screens[2], d));
  TEST_ASSERT_EQUAL_STRING("fondo.img", d.screen.slots[0].name.c_str());
  TEST_ASSERT_EQUAL_HEX8(METRIC_CPU | METRIC_VOL, d.screen.slots[1].items);
}

void test_screen_rejects() {
  const char* bad[] = {
    "{\"template\":\"tres\",\"slots\":[{\"type\":\"gif\",\"name\":\"a.gif\"}]}",                                          // plantilla desconocida
    "{\"template\":\"una\",\"slots\":[{\"type\":\"gif\",\"name\":\"a.gif\"},{\"type\":\"gif\",\"name\":\"b.gif\"}]}",                        // huecos de más
    "{\"template\":\"mitades\",\"slots\":[{\"type\":\"gif\",\"name\":\"a.gif\"}]}",                                        // huecos de menos
    "{\"template\":\"franja\",\"slots\":[{\"type\":\"gif\",\"name\":\"a.gif\"},{\"type\":\"keys\"}]}",                     // teclas en 44 px
    "{\"template\":\"una\",\"slots\":[{\"type\":\"metrics\",\"items\":[]}]}",                             // sin métricas
    "{\"template\":\"una\",\"slots\":[{\"type\":\"metrics\",\"items\":[\"cpu\",\"disco\"]}]}",            // métrica desconocida
    "{\"template\":\"una\",\"slots\":[{\"type\":\"image\",\"name\":\"Foto.PNG\"}]}",                      // nombre inválido
    "{\"template\":\"una\",\"slots\":[{\"type\":\"gif\"}]}",                                              // sin nombre
    "{\"template\":\"una\",\"slots\":[{\"type\":\"gif\",\"name\":\"a.img\"}]}",                           // gif con extensión de imagen
    "{\"template\":\"una\",\"bg\":\"rojo\",\"slots\":[{\"type\":\"gif\",\"name\":\"a.gif\"}]}",                            // color inválido
    "{\"template\":\"una\",\"slots\":[{\"type\":\"image\",\"name\":\"a.gif\"}]}",                                 // imagen con extensión de gif
    "{\"template\":\"una\",\"slots\":[{\"type\":\"clock\"}]}",                                            // tipo desconocido
  };
  for (const char* sc : bad) {
    DeckConfig d;
    TEST_ASSERT_FALSE_MESSAGE(parseScreen(sc, d), sc);
  }
}

void test_valid_media_name() {
  TEST_ASSERT_TRUE(validMediaName("gato.gif"));
  TEST_ASSERT_TRUE(validMediaName("fondo_1-a.img"));
  TEST_ASSERT_FALSE(validMediaName("gato"));
  TEST_ASSERT_FALSE(validMediaName("Gato.gif"));
  TEST_ASSERT_FALSE(validMediaName(".gif"));
  TEST_ASSERT_FALSE(validMediaName("a.png"));
  TEST_ASSERT_FALSE(validMediaName(std::string(33, 'a') + ".gif"));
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
  RUN_TEST(test_screen_default_when_missing);
  RUN_TEST(test_template_slots);
  RUN_TEST(test_screen_roundtrip);
  RUN_TEST(test_screen_rejects);
  RUN_TEST(test_valid_media_name);
  return UNITY_END();
}
