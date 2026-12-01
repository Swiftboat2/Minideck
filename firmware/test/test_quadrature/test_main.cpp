#include <unity.h>
#include <initializer_list>
#include "quadrature.h"

void setUp() {}
void tearDown() {}

static int feed(QuadratureDecoder& q, std::initializer_list<uint8_t> s) {
  int t = 0;
  for (auto v : s) t += q.update(v);
  return t;
}

void test_cw_full_cycle()   { QuadratureDecoder q(4); q.update(3); TEST_ASSERT_EQUAL(1,  feed(q, {2, 0, 1, 3})); }
void test_ccw_full_cycle()  { QuadratureDecoder q(4); q.update(3); TEST_ASSERT_EQUAL(-1, feed(q, {1, 0, 2, 3})); }
void test_bounce_no_extra() { QuadratureDecoder q(4); q.update(3); TEST_ASSERT_EQUAL(1,  feed(q, {2, 3, 2, 0, 2, 0, 1, 3})); }
void test_invalid_jump_ignored() { QuadratureDecoder q(4); q.update(3); TEST_ASSERT_EQUAL(0, feed(q, {0, 3})); }
void test_half_cycle_detent() {
  QuadratureDecoder q(2); q.update(3);
  TEST_ASSERT_EQUAL(1, feed(q, {2, 0}));
  TEST_ASSERT_EQUAL(1, feed(q, {1, 3}));
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_cw_full_cycle);
  RUN_TEST(test_ccw_full_cycle);
  RUN_TEST(test_bounce_no_extra);
  RUN_TEST(test_invalid_jump_ignored);
  RUN_TEST(test_half_cycle_detent);
  return UNITY_END();
}
