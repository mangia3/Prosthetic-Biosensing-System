#include <SensorData.h>
#include <cstring>
#include <unity.h>

void setUp() {}
void tearDown() {}

static void test_snapshot_json_timestamps_and_nulls() {
  SensorReadings r;
  r.timestampMs = 4294967800ULL;
  r.probeMs[0] = r.timestampMs - 1000;
  r.tempMs[0] = r.timestampMs;
  r.tempMs[1] = r.timestampMs - 20;
  r.forceMs = r.timestampMs - 10;
  r.temperatureC[0] = 27.125f;
  r.temperatureC[1] = INFINITY;
  r.conductanceMillivolts[0] = -1234;
  r.saturated[1] = true;
  r.fsrPercent = 100;
  r.fsrMillivolts = 3300;
  r.fsrRaw = 4095;
  r.fsrLevel = "hard";
  r.forceSaturated = true;
  r.boot = UINT32_MAX;
  r.excitationRevision = UINT32_MAX;
  r.tareRevision = UINT32_MAX;
  r.hz = 10000;
  r.enabled = r.autoProbe = true;
  char json[READING_JSON_SIZE];
  const size_t length = toJson(r, json, sizeof json);
  TEST_ASSERT_EQUAL_UINT(std::strlen(json), length);
  TEST_ASSERT_TRUE(length < sizeof json);
  TEST_ASSERT_NOT_NULL(std::strstr(json, "\"t\":4294967.800"));
  TEST_ASSERT_NOT_NULL(std::strstr(json, "\"tempT\":[4294967.800,4294967.780]"));
  TEST_ASSERT_NOT_NULL(std::strstr(json, "\"temp\":[27.12,null]"));
  TEST_ASSERT_NOT_NULL(std::strstr(json, "\"boot\":4294967295"));
  TEST_ASSERT_NOT_NULL(std::strstr(json, "\"cond\":[{\"mv\":-1234,\"us\":null,\"t\":4294966.800,\"sat\":false},"
                                        "{\"mv\":null,\"us\":null,\"t\":0.000,\"sat\":true}]}"));
  char small[24];
  TEST_ASSERT_EQUAL_UINT(0, toJson(r, small, sizeof small));
  TEST_ASSERT_EQUAL_STRING("", small);
}

static void test_history_wrap_retains_newest_in_order() {
  ReadingHistory history(3);
  for (uint64_t t = 1; t <= 5; ++t) {
    SensorReadings r;
    r.timestampMs = t;
    history.push(r);
  }
  TEST_ASSERT_EQUAL_UINT(3, history.size());
  TEST_ASSERT_EQUAL_UINT64(3, history.at(0).timestampMs);
  TEST_ASSERT_EQUAL_UINT64(5, history.at(2).timestampMs);
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_snapshot_json_timestamps_and_nulls);
  RUN_TEST(test_history_wrap_retains_newest_in_order);
  return UNITY_END();
}
