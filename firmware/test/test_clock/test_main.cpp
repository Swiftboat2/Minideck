#include <unity.h>
#include "clock.h"

void setUp() {}
void tearDown() {}

void test_civil_from_epoch() {
  CivilTime t = civilFromEpoch(1764677107);  // 2025-12-02 12:05:07, martes
  TEST_ASSERT_EQUAL(2025, t.year);
  TEST_ASSERT_EQUAL(12, t.month);
  TEST_ASSERT_EQUAL(2, t.day);
  TEST_ASSERT_EQUAL(2, t.weekday);
  TEST_ASSERT_EQUAL(12, t.hour);
  TEST_ASSERT_EQUAL(5, t.minute);
  TEST_ASSERT_EQUAL(7, t.second);
}

void test_leap_day() {
  CivilTime t = civilFromEpoch(951782400);  // 2000-02-29 00:00:00
  TEST_ASSERT_EQUAL(2000, t.year);
  TEST_ASSERT_EQUAL(2, t.month);
  TEST_ASSERT_EQUAL(29, t.day);
}

void test_clock_invalid_until_set() {
  WallClock c;
  TEST_ASSERT_FALSE(c.valid());
  c.set(1000, 5000);
  TEST_ASSERT_TRUE(c.valid());
  TEST_ASSERT_EQUAL_UINT32(1003, c.epochAt(8500));
}

void test_clock_survives_millis_wrap() {
  WallClock c;
  c.set(1000, 0xFFFFF000u);
  TEST_ASSERT_EQUAL_UINT32(1008, c.epochAt(0x00000FA0u));  // 4096 + 4000 ms después
}

void test_format_time() {
  CivilTime t = civilFromEpoch(1764677107 - 3 * 3600 - 7 * 60);  // 08:58:07
  TEST_ASSERT_EQUAL_STRING("08:58", formatTime(t, false, false).c_str());
  TEST_ASSERT_EQUAL_STRING("08:58:07", formatTime(t, false, true).c_str());
  TEST_ASSERT_EQUAL_STRING("8:58 am", formatTime(t, true, false).c_str());
  CivilTime pm = civilFromEpoch(1764677107 + 9 * 3600);  // 21:05:07
  TEST_ASSERT_EQUAL_STRING("9:05 pm", formatTime(pm, true, false).c_str());
  TEST_ASSERT_EQUAL_STRING("9:05:07 pm", formatTime(pm, true, true).c_str());
  CivilTime mid = civilFromEpoch(1764633600 + 30 * 60);  // 00:30
  TEST_ASSERT_EQUAL_STRING("12:30 am", formatTime(mid, true, false).c_str());
  CivilTime noon = civilFromEpoch(1764633600 + 12 * 3600);
  TEST_ASSERT_EQUAL_STRING("12:00 pm", formatTime(noon, true, false).c_str());
}

void test_format_date() {
  TEST_ASSERT_EQUAL_STRING("mar 2 dic", formatDate(civilFromEpoch(1764677107)).c_str());
  TEST_ASSERT_EQUAL_STRING("jue 1 ene", formatDate(civilFromEpoch(1767225600)).c_str());  // 2026-01-01 es jueves
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_civil_from_epoch);
  RUN_TEST(test_leap_day);
  RUN_TEST(test_clock_invalid_until_set);
  RUN_TEST(test_clock_survives_millis_wrap);
  RUN_TEST(test_format_time);
  RUN_TEST(test_format_date);
  return UNITY_END();
}
