// Measurement math: conductance, baseline, ΔG, alert flags, CSV record.
//
// PURE CODE: no Arduino, no pins, no timing calls. Every input arrives as an
// argument (voltages, timestamps in ms), so all of this runs and is unit-tested
// on a laptop (`pio test -e native`). The hardware modules (ADC, mux, TMP117)
// only have to produce the numbers that go in.
//
// Signal model (see CLAUDE.md):
//   I_env = A0 - Vmid      current-channel envelope, volts
//   V_env = A1 - Vmid      excitation-voltage envelope, volts (optional path)
//   raw   = I_env / V_env  with V-sense  (cancels excitation-amplitude drift)
//   raw   = I_env          without it    (assumes the amplitude is constant)
//   G     = gain * raw + offset          gain/offset come from calibration (Calibration.h)
#pragma once
#include <math.h>
#include <stddef.h>
#include <stdint.h>

namespace measure {

// ---- Conductance -----------------------------------------------------------

// Below this |V_env| the ratio I/V is meaningless (excitation off or V-sense
// disconnected), so conductance is reported as NAN instead of a huge number.
constexpr float MIN_VENV_V = 0.005f;

// The number calibration maps to conductance. NAN if V-sense is in use and
// the voltage envelope is too small to divide by.
float rawSignal(float iEnvV, float vEnvV, bool useVsense);

// Linear calibration: G[µS] = gain * raw + offset.
struct Calibration {
  float gain = 1.0f;
  float offset = 0.0f;
  bool valid = false;  // false = never fitted; G is then just `raw` in arbitrary units
};

// Conductance in µS (NAN propagates).
float conductanceUs(float raw, const Calibration& cal);

// ---- ADC saturation ---------------------------------------------------------

// True if a single-ended reading is within `marginFraction` of the ADC's full
// scale (or at/below zero). Clipped readings would silently under-report G,
// so they're flagged instead.
bool nearFullScale(float volts, float fullScaleV, float marginFraction = 0.02f);

// ---- Baseline --------------------------------------------------------------

// Averages G (both probes) and temperature (both sites) over a time window.
// Each probe's later readings are reported relative to its own baseline,
// which removes the probes' different starting values (skin, contact, gel).
enum BaselineChannel : uint8_t { B_G_COV = 0, B_G_REF, B_T_COV, B_T_REF, B_COUNT };

class Baseline {
 public:
  // Start (or restart) a capture window at time nowMs.
  void start(uint32_t nowMs, uint32_t windowMs);
  // Feed one cycle's values. NAN values are skipped (they don't count as samples).
  void add(uint32_t nowMs, float gCov, float gRef, float tCov, float tRef);

  // Ready once the window has elapsed AND both probes have at least one valid
  // G sample. Temperatures may be missing (sensor absent) without blocking it.
  bool ready() const { return ready_; }
  bool capturing() const { return started_ && !ready_; }
  // Mean of a channel over the window; NAN if not ready or no samples.
  float value(BaselineChannel ch) const;
  // Progress for status/UI, 0-1.
  float progress(uint32_t nowMs) const;

 private:
  double sum_[B_COUNT] = {0, 0, 0, 0};
  uint32_t n_[B_COUNT] = {0, 0, 0, 0};
  uint32_t startMs_ = 0;
  uint32_t windowMs_ = 0;
  bool started_ = false;
  bool ready_ = false;
};

// ---- Alerts and flags ------------------------------------------------------

// Record flag bits. Kept stable: the Python logger decodes these.
enum Flag : uint16_t {
  FLAG_BASELINE_NOT_READY = 1 << 0,
  FLAG_TEMP_ALERT         = 1 << 1,
  FLAG_PRESSURE_ALERT     = 1 << 2,
  FLAG_ADC_SATURATED      = 1 << 3,
  FLAG_SENSOR_MISSING     = 1 << 4,
  FLAG_UNCALIBRATED       = 1 << 5,  // extra: G not in real µS yet
};

// EXPERIMENTAL thresholds chosen by the team for bench/prototype testing.
// They are NOT clinical limits and have not been validated on patients.
struct Thresholds {
  float tempMaxC = 37.5f;   // either site
  float fsrMaxPct = 80.0f;  // relative FSR pressure, %
};

// Returns FLAG_TEMP_ALERT / FLAG_PRESSURE_ALERT bits. NAN inputs never alarm
// (a missing sensor is reported by FLAG_SENSOR_MISSING instead).
uint16_t alertFlags(float tCov, float tRef, float fsrPct, const Thresholds& th);

// ---- One output record per cycle -------------------------------------------

struct Record {
  uint32_t tMs = 0;
  float gCov = NAN, gRef = NAN;      // µS
  float dGcov = NAN, dGref = NAN;    // µS, change from own baseline
  float dGdiff = NAN;                // µS, dGcov - dGref
  float tCov = NAN, tRef = NAN;      // °C
  float fsrPct = NAN;                // relative pressure, %
  uint32_t fHz = 0;
  uint16_t flags = 0;
};

// Fill the derived fields (dG*, baseline/alert flags) from the measured ones.
// `extraFlags` = flags the hardware layer already knows (saturated, missing,
// uncalibrated); they're OR-ed in.
void finishRecord(Record& r, const Baseline& b, const Thresholds& th, uint16_t extraFlags);

// CSV header, no trailing newline.
extern const char* const CSV_HEADER;  // "t_ms,G_cov,G_ref,dG_cov,dG_ref,dG_diff,T_cov,T_ref,FSR_pct,f_Hz,flags"

// One CSV line (no trailing newline). NAN fields are left empty so pandas/Excel
// read them as missing. Returns the snprintf length (>= outSize means truncated).
int formatCsv(const Record& r, char* out, size_t outSize);

}  // namespace measure
