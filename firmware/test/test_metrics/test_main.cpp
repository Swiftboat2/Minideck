#include <unity.h>
#include <string.h>

#include "metrics.h"

void setUp() {}
void tearDown() {}

static bool parse(const char* s, Metrics& m, uint32_t now) { return parseMetricsLine(s, strlen(s), m, now); }

void test_full_line() {
  Metrics m;
  TEST_ASSERT_TRUE(parse("{\"cpu\":23,\"gpu\":10,\"gpu_t\":48,\"ram\":61,\"vol\":40,\"mute\":false}", m, 1234));
  TEST_ASSERT_EQUAL(23, m.cpu);
  TEST_ASSERT_EQUAL(10, m.gpu);
  TEST_ASSERT_EQUAL(48, m.gpuT);
  TEST_ASSERT_EQUAL(61, m.ram);
  TEST_ASSERT_EQUAL(40, m.vol);
  TEST_ASSERT_EQUAL(0, m.mute);
  TEST_ASSERT_EQUAL(-1, m.cpuT);
  TEST_ASSERT_EQUAL(1234, m.receivedMs);
}

void test_missing_field_is_minus_one() {
  Metrics m;
  m.gpuT = 55;  // un valor viejo no debe quedar pegado
  TEST_ASSERT_TRUE(parse("{\"cpu\":5,\"mute\":true}", m, 10));
  TEST_ASSERT_EQUAL(-1, m.gpuT);
  TEST_ASSERT_EQUAL(1, m.mute);
}

void test_broken_json_leaves_out() {
  Metrics m;
  m.cpu = 7;
  m.receivedMs = 99;
  TEST_ASSERT_FALSE(parse("{\"cpu\":", m, 500));
  TEST_ASSERT_EQUAL(7, m.cpu);
  TEST_ASSERT_EQUAL(99, m.receivedMs);
}

void test_out_of_range_clamped() {
  Metrics m;
  TEST_ASSERT_TRUE(parse("{\"cpu\":250,\"ram\":-5}", m, 1));
  TEST_ASSERT_EQUAL(100, m.cpu);
  TEST_ASSERT_EQUAL(-1, m.ram);
}

void test_freshness() {
  Metrics m;
  parse("{\"cpu\":1}", m, 1000);
  TEST_ASSERT_TRUE(metricsFresh(m, 1000 + 2999));
  TEST_ASSERT_FALSE(metricsFresh(m, 1000 + 3000));
}

void test_never_received_not_fresh() {
  Metrics m;
  TEST_ASSERT_FALSE(metricsFresh(m, 100));
}

void test_agent_hello() {
  auto hello = [](const char* s) { return isAgentHello(s, strlen(s)); };
  TEST_ASSERT_TRUE(hello("{\"hello\":\"minideck-agent\"}"));
  TEST_ASSERT_FALSE(hello("{\"cpu\":5}"));
  TEST_ASSERT_FALSE(hello("{\"hello\":"));
  TEST_ASSERT_FALSE(hello("{\"hello\":\"otro\"}"));
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_full_line);
  RUN_TEST(test_missing_field_is_minus_one);
  RUN_TEST(test_broken_json_leaves_out);
  RUN_TEST(test_out_of_range_clamped);
  RUN_TEST(test_freshness);
  RUN_TEST(test_never_received_not_fresh);
  RUN_TEST(test_agent_hello);
  return UNITY_END();
}
