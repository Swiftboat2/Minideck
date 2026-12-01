#include <unity.h>
#include "debounce.h"

void setUp() {}
void tearDown() {}

void test_press_needs_5ms_stable() {
  Debouncer d(5);
  TEST_ASSERT_EQUAL_HEX16(0, d.update(0x0001, 0));
  TEST_ASSERT_EQUAL_HEX16(0, d.update(0x0001, 4));
  TEST_ASSERT_EQUAL_HEX16(0x0001, d.update(0x0001, 5));
  TEST_ASSERT_EQUAL_HEX16(0x0001, d.state());
}

void test_bounce_restarts_timer() {
  Debouncer d(5);
  d.update(1, 0); d.update(0, 2); d.update(1, 3);
  TEST_ASSERT_EQUAL_HEX16(0, d.update(1, 7));
  TEST_ASSERT_EQUAL_HEX16(1, d.update(1, 8));
}

void test_keys_independent() {
  Debouncer d(5);
  d.update(0x0001, 0); d.update(0x0101, 3);
  TEST_ASSERT_EQUAL_HEX16(0x0001, d.update(0x0101, 5));
  TEST_ASSERT_EQUAL_HEX16(0x0100, d.update(0x0101, 8));
}

void test_release_debounced() {
  Debouncer d(5);
  d.update(1, 0); d.update(1, 5);
  d.update(0, 10);
  TEST_ASSERT_EQUAL_HEX16(0, d.update(0, 14));
  TEST_ASSERT_EQUAL_HEX16(1, d.update(0, 15));
  TEST_ASSERT_EQUAL_HEX16(0, d.state());
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_press_needs_5ms_stable);
  RUN_TEST(test_bounce_restarts_timer);
  RUN_TEST(test_keys_independent);
  RUN_TEST(test_release_debounced);
  return UNITY_END();
}
