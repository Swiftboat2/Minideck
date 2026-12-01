#include <unity.h>
#include <string.h>

#include "layout.h"
#include "utf8.h"

void setUp() {}
void tearDown() {}

static void expectOne(char32_t c, Layout l, uint8_t mods, uint8_t code) {
  Stroke s[2];
  TEST_ASSERT_EQUAL(1, strokesFor(c, l, s));
  TEST_ASSERT_EQUAL_HEX8(mods, s[0].mods);
  TEST_ASSERT_EQUAL_HEX8(code, s[0].code);
}

void test_esla_basic() {
  expectOne(U'@', Layout::EsLa, 0x40, 0x14);
  expectOne(U'/', Layout::EsLa, 0x02, 0x24);
  expectOne(U':', Layout::EsLa, 0x02, 0x37);
  expectOne(U'ñ', Layout::EsLa, 0x00, 0x33);
  expectOne(U'A', Layout::EsLa, 0x02, 0x04);
  expectOne(U'a', Layout::EsLa, 0x00, 0x04);
  expectOne(U'1', Layout::EsLa, 0x00, 0x1E);
  expectOne(U'\\', Layout::EsLa, 0x40, 0x2D);
  expectOne(U'\n', Layout::EsLa, 0x00, 0x28);
}

void test_esla_accent_is_dead_key() {
  Stroke s[2];
  TEST_ASSERT_EQUAL(2, strokesFor(U'á', Layout::EsLa, s));
  TEST_ASSERT_EQUAL_HEX8(0x2F, s[0].code);
  TEST_ASSERT_EQUAL_HEX8(0x00, s[1].mods);
  TEST_ASSERT_EQUAL_HEX8(0x04, s[1].code);
}

void test_us_basic() {
  expectOne(U'@', Layout::Us, 0x02, 0x1F);
  expectOne(U'/', Layout::Us, 0x00, 0x38);
  expectOne(U'"', Layout::Us, 0x02, 0x34);
}

void test_usintl_dead_quote() {
  Stroke s[2];
  TEST_ASSERT_EQUAL(2, strokesFor(U'\'', Layout::UsIntl, s));
  TEST_ASSERT_EQUAL_HEX8(0x34, s[0].code);
  TEST_ASSERT_EQUAL_HEX8(0x2C, s[1].code);
  expectOne(U'a', Layout::UsIntl, 0x00, 0x04);
}

void test_unsupported() {
  Stroke s[2];
  TEST_ASSERT_EQUAL(0, strokesFor(U'\U0001F600', Layout::EsLa, s));
  TEST_ASSERT_EQUAL(0, strokesFor(U'ñ', Layout::Us, s));
}

void test_utf8_next() {
  const char* str = "a\xC3\xB1\xF0\x9F\x98\x80";  // "añ😀"
  const char* p = str;
  const char* end = str + strlen(str);
  char32_t c;
  TEST_ASSERT_TRUE(utf8Next(p, end, c)); TEST_ASSERT_EQUAL_HEX32(0x61, c);
  TEST_ASSERT_TRUE(utf8Next(p, end, c)); TEST_ASSERT_EQUAL_HEX32(0xF1, c);
  TEST_ASSERT_TRUE(utf8Next(p, end, c)); TEST_ASSERT_EQUAL_HEX32(0x1F600, c);
  TEST_ASSERT_FALSE(utf8Next(p, end, c));
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_esla_basic);
  RUN_TEST(test_esla_accent_is_dead_key);
  RUN_TEST(test_us_basic);
  RUN_TEST(test_usintl_dead_quote);
  RUN_TEST(test_unsupported);
  RUN_TEST(test_utf8_next);
  return UNITY_END();
}
