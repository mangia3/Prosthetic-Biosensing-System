// PC unit tests for lib/Measure. Run with:  pio test -e native
#include <unity.h>
#include <string.h>
#include <Measure.h>
#include <CalFit.h>

using namespace measure;

void setUp() {}
void tearDown() {}

// ---- Conductance -----------------------------------------------------------

void test_raw_without_vsense_is_current_envelope() {
  TEST_ASSERT_EQUAL_FLOAT(0.42f, rawSignal(0.42f, NAN, false));
}

void test_raw_with_vsense_is_ratio() {
  TEST_ASSERT_FLOAT_WITHIN(1e-6f, 0.5f, rawSignal(0.25f, 0.5f, true));
}

void test_raw_with_tiny_vsense_is_nan() {
  // Excitation off: dividing by ~0 V must not produce a huge fake conductance.
  TEST_ASSERT_TRUE(isnan(rawSignal(0.25f, 0.001f, true)));
  TEST_ASSERT_TRUE(isnan(rawSignal(0.25f, NAN, true)));
}

void test_conductance_applies_gain_and_offset() {
  Calibration c; c.gain = 100.0f; c.offset = 2.0f; c.valid = true;
  TEST_ASSERT_FLOAT_WITHIN(1e-4f, 52.0f, conductanceUs(0.5f, c));
  TEST_ASSERT_TRUE(isnan(conductanceUs(NAN, c)));
}

// ---- Saturation ------------------------------------------------------------

void test_near_full_scale() {
  TEST_ASSERT_TRUE(nearFullScale(4.08f, 4.096f));   // within 2 %
  TEST_ASSERT_FALSE(nearFullScale(2.0f, 4.096f));
  TEST_ASSERT_TRUE(nearFullScale(0.0f, 4.096f));    // railed low
  TEST_ASSERT_FALSE(nearFullScale(NAN, 4.096f));
}

// ---- Calibration -----------------------------------------------------------

void test_cal_two_points_exact_line() {
  // Simulate a system where raw = 0.01 * G_uS + 0.05 (gain 100, offset -5).
  CalFit f;
  const float r1 = 10000.0f, r2 = 100000.0f;  // 100 µS, 10 µS
  f.add(r1, 0.01f * 100.0f + 0.05f);
  f.add(r2, 0.01f * 10.0f + 0.05f);
  const Calibration c = f.fit();
  TEST_ASSERT_TRUE(c.valid);
  TEST_ASSERT_FLOAT_WITHIN(1e-2f, 100.0f, c.gain);
  TEST_ASSERT_FLOAT_WITHIN(1e-2f, -5.0f, c.offset);
  TEST_ASSERT_FLOAT_WITHIN(1e-4f, 1.0f, f.rSquared(c));
}

void test_cal_least_squares_with_noise() {
  // Three points not exactly on a line: fit must be between them, R² < 1.
  CalFit f;
  f.add(10000.0f, 1.00f);    // 100 µS
  f.add(20000.0f, 0.52f);    // 50 µS
  f.add(100000.0f, 0.10f);   // 10 µS
  const Calibration c = f.fit();
  TEST_ASSERT_TRUE(c.valid);
  TEST_ASSERT_FLOAT_WITHIN(2.0f, 100.0f, conductanceUs(1.00f, c));
  const float r2 = f.rSquared(c);
  TEST_ASSERT_TRUE(r2 > 0.99f && r2 < 1.0f);
}

void test_cal_single_point_gain_only() {
  CalFit f;
  f.add(10000.0f, 0.5f);  // 100 µS
  const Calibration c = f.fit();
  TEST_ASSERT_TRUE(c.valid);
  TEST_ASSERT_FLOAT_WITHIN(1e-3f, 200.0f, c.gain);
  TEST_ASSERT_EQUAL_FLOAT(0.0f, c.offset);
}

void test_cal_rejects_bad_input() {
  CalFit f;
  TEST_ASSERT_FALSE(f.fit().valid);           // no points
  TEST_ASSERT_FALSE(f.add(0.0f, 1.0f));       // R = 0
  TEST_ASSERT_FALSE(f.add(-10.0f, 1.0f));     // negative R
  TEST_ASSERT_FALSE(f.add(1000.0f, NAN));     // no reading
  f.add(1000.0f, 0.3f);
  f.add(2000.0f, 0.3f);                       // same raw: no slope
  TEST_ASSERT_FALSE(f.fit().valid);
}

void test_cal_capacity() {
  CalFit f;
  for (size_t i = 0; i < CalFit::MAX_POINTS; ++i) TEST_ASSERT_TRUE(f.add(1000.0f * (i + 1), 0.1f * (i + 1)));
  TEST_ASSERT_FALSE(f.add(99999.0f, 1.0f));
}

void test_percent_error() {
  TEST_ASSERT_FLOAT_WITHIN(1e-3f, 5.0f, percentError(105.0f, 10000.0f));  // 105 vs 100 µS
}

// ---- Baseline --------------------------------------------------------------

void test_baseline_not_ready_until_window_elapses() {
  Baseline b;
  b.start(1000, 30000);
  b.add(1000, 10, 20, 33, 32);
  b.add(15000, 12, 22, 33, 32);
  TEST_ASSERT_FALSE(b.ready());
  TEST_ASSERT_TRUE(isnan(b.value(B_G_COV)));
  TEST_ASSERT_FLOAT_WITHIN(1e-3f, 0.4667f, b.progress(15000));
  b.add(31000, 14, 24, 35, 34);
  TEST_ASSERT_TRUE(b.ready());
  TEST_ASSERT_FLOAT_WITHIN(1e-4f, 12.0f, b.value(B_G_COV));
  TEST_ASSERT_FLOAT_WITHIN(1e-4f, 22.0f, b.value(B_G_REF));
  TEST_ASSERT_FLOAT_WITHIN(1e-4f, 33.6667f, b.value(B_T_COV));
}

void test_baseline_skips_nan_and_needs_both_probes() {
  Baseline b;
  b.start(0, 100);
  b.add(50, 10, NAN, NAN, NAN);
  b.add(200, 20, NAN, NAN, NAN);   // window over, but no reference sample yet
  TEST_ASSERT_FALSE(b.ready());
  b.add(300, NAN, 5, NAN, NAN);
  TEST_ASSERT_TRUE(b.ready());
  TEST_ASSERT_FLOAT_WITHIN(1e-4f, 15.0f, b.value(B_G_COV));  // NAN not averaged in
  TEST_ASSERT_TRUE(isnan(b.value(B_T_COV)));                 // temp missing is allowed
}

void test_baseline_freezes_after_ready_and_restarts() {
  Baseline b;
  b.start(0, 0);
  b.add(0, 10, 10, NAN, NAN);
  TEST_ASSERT_TRUE(b.ready());
  b.add(10, 999, 999, NAN, NAN);  // ignored
  TEST_ASSERT_EQUAL_FLOAT(10.0f, b.value(B_G_COV));
  b.start(20, 100);
  TEST_ASSERT_FALSE(b.ready());
}

void test_baseline_millis_wraparound() {
  Baseline b;
  b.start(0xFFFFFF00u, 0x200);
  b.add(0xFFFFFFF0u, 1, 1, NAN, NAN);
  TEST_ASSERT_FALSE(b.ready());
  b.add(0x00000110u, 3, 3, NAN, NAN);  // millis() wrapped; 0x210 ms elapsed
  TEST_ASSERT_TRUE(b.ready());
  TEST_ASSERT_EQUAL_FLOAT(2.0f, b.value(B_G_COV));
}

// ---- Record ----------------------------------------------------------------

void test_record_differential() {
  Baseline b;
  b.start(0, 0);
  b.add(0, 10, 20, 33, 33);
  Record r;
  r.gCov = 15; r.gRef = 21;  // covered +5, reference +1
  r.tCov = 34; r.tRef = 33; r.fsrPct = 10;
  finishRecord(r, b, Thresholds{}, 0);
  TEST_ASSERT_EQUAL_FLOAT(5.0f, r.dGcov);
  TEST_ASSERT_EQUAL_FLOAT(1.0f, r.dGref);
  TEST_ASSERT_EQUAL_FLOAT(4.0f, r.dGdiff);  // only the local change remains
  TEST_ASSERT_EQUAL_UINT16(0, r.flags);
}

void test_record_before_baseline_is_flagged() {
  Baseline b;
  b.start(0, 30000);
  Record r; r.gCov = 1; r.gRef = 1;
  finishRecord(r, b, Thresholds{}, FLAG_UNCALIBRATED);
  TEST_ASSERT_TRUE(r.flags & FLAG_BASELINE_NOT_READY);
  TEST_ASSERT_TRUE(r.flags & FLAG_UNCALIBRATED);
  TEST_ASSERT_TRUE(isnan(r.dGdiff));
}

void test_alert_flags() {
  Thresholds th; th.tempMaxC = 37.0f; th.fsrMaxPct = 80.0f;
  TEST_ASSERT_EQUAL_UINT16(0, alertFlags(36, 36, 50, th));
  TEST_ASSERT_EQUAL_UINT16(FLAG_TEMP_ALERT, alertFlags(36, 37.5f, 50, th));
  TEST_ASSERT_EQUAL_UINT16(FLAG_PRESSURE_ALERT, alertFlags(36, 36, 90, th));
  TEST_ASSERT_EQUAL_UINT16(0, alertFlags(NAN, NAN, NAN, th));  // missing never alarms
}

void test_csv_format() {
  Record r;
  r.tMs = 12345; r.gCov = 12.3456f; r.gRef = 10.0f;
  r.tCov = 33.456f; r.fsrPct = 42.25f; r.fHz = 5000;
  r.flags = FLAG_BASELINE_NOT_READY | FLAG_SENSOR_MISSING;
  char buf[160];
  formatCsv(r, buf, sizeof(buf));
  // NAN fields (dG*, T_ref) are empty.
  TEST_ASSERT_EQUAL_STRING("12345,12.346,10.000,,,,33.46,,42.2,5000,17", buf);
}

void test_csv_fits_one_ble_notification() {
  // Worst case widths; must stay under the ~180 B usable in a 185 B MTU.
  Record r;
  r.tMs = 4294967295u;
  r.gCov = r.gRef = r.dGcov = r.dGref = r.dGdiff = -99999.999f;
  r.tCov = r.tRef = -40.0f; r.fsrPct = 100.0f; r.fHz = 10000; r.flags = 0xFFFF;
  char buf[256];
  const int n = formatCsv(r, buf, sizeof(buf));
  TEST_ASSERT_TRUE(n < 180);
  int commas = 0;
  for (const char* p = buf; *p; ++p) commas += (*p == ',');
  TEST_ASSERT_EQUAL(10, commas);  // 11 columns, same as the header
}

void test_csv_truncation_is_safe() {
  Record r; r.tMs = 1; r.gCov = 1; r.gRef = 1; r.fHz = 5000;
  char buf[8];
  const int n = formatCsv(r, buf, sizeof(buf));
  TEST_ASSERT_TRUE(n >= (int)sizeof(buf));     // caller can detect truncation
  TEST_ASSERT_EQUAL('\0', buf[sizeof(buf) - 1]);  // still a valid C string
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_raw_without_vsense_is_current_envelope);
  RUN_TEST(test_raw_with_vsense_is_ratio);
  RUN_TEST(test_raw_with_tiny_vsense_is_nan);
  RUN_TEST(test_conductance_applies_gain_and_offset);
  RUN_TEST(test_near_full_scale);
  RUN_TEST(test_cal_two_points_exact_line);
  RUN_TEST(test_cal_least_squares_with_noise);
  RUN_TEST(test_cal_single_point_gain_only);
  RUN_TEST(test_cal_rejects_bad_input);
  RUN_TEST(test_cal_capacity);
  RUN_TEST(test_percent_error);
  RUN_TEST(test_baseline_not_ready_until_window_elapses);
  RUN_TEST(test_baseline_skips_nan_and_needs_both_probes);
  RUN_TEST(test_baseline_freezes_after_ready_and_restarts);
  RUN_TEST(test_baseline_millis_wraparound);
  RUN_TEST(test_record_differential);
  RUN_TEST(test_record_before_baseline_is_flagged);
  RUN_TEST(test_alert_flags);
  RUN_TEST(test_csv_format);
  RUN_TEST(test_csv_fits_one_ble_notification);
  RUN_TEST(test_csv_truncation_is_safe);
  return UNITY_END();
}
