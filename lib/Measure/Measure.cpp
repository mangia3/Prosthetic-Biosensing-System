#include "Measure.h"
#include <stdio.h>

namespace measure {

// ---- Conductance -----------------------------------------------------------

float rawSignal(float iEnvV, float vEnvV, bool useVsense) {
  if (!useVsense) return iEnvV;
  // The TIA output is proportional to current, V-sense to applied voltage;
  // their ratio is proportional to G and independent of excitation amplitude.
  if (isnan(vEnvV) || fabsf(vEnvV) < MIN_VENV_V) return NAN;
  return iEnvV / vEnvV;
}

float conductanceUs(float raw, const Calibration& cal) {
  return cal.gain * raw + cal.offset;  // NAN in -> NAN out
}

// ---- ADC saturation ---------------------------------------------------------

bool nearFullScale(float volts, float fullScaleV, float marginFraction) {
  if (isnan(volts)) return false;
  const float margin = fullScaleV * marginFraction;
  return volts >= fullScaleV - margin || volts <= 0.0f;
}

// ---- Baseline --------------------------------------------------------------

void Baseline::start(uint32_t nowMs, uint32_t windowMs) {
  for (int i = 0; i < B_COUNT; ++i) { sum_[i] = 0; n_[i] = 0; }
  startMs_ = nowMs;
  windowMs_ = windowMs;
  started_ = true;
  ready_ = false;
}

void Baseline::add(uint32_t nowMs, float gCov, float gRef, float tCov, float tRef) {
  if (!started_ || ready_) return;  // frozen once captured
  const float v[B_COUNT] = {gCov, gRef, tCov, tRef};
  for (int i = 0; i < B_COUNT; ++i) {
    if (!isnan(v[i])) { sum_[i] += v[i]; ++n_[i]; }
  }
  // Unsigned subtraction stays correct when millis() wraps (every ~49 days).
  const bool elapsed = (uint32_t)(nowMs - startMs_) >= windowMs_;
  if (elapsed && n_[B_G_COV] > 0 && n_[B_G_REF] > 0) ready_ = true;
}

float Baseline::value(BaselineChannel ch) const {
  if (!ready_ || n_[ch] == 0) return NAN;
  return static_cast<float>(sum_[ch] / n_[ch]);
}

float Baseline::progress(uint32_t nowMs) const {
  if (ready_) return 1.0f;
  if (!started_ || windowMs_ == 0) return 0.0f;
  const float p = static_cast<float>((uint32_t)(nowMs - startMs_)) / windowMs_;
  return p > 1.0f ? 1.0f : p;
}

// ---- Alerts and flags ------------------------------------------------------

uint16_t alertFlags(float tCov, float tRef, float fsrPct, const Thresholds& th) {
  uint16_t f = 0;
  // Comparisons with NAN are always false, so a missing sensor never alarms.
  if (tCov > th.tempMaxC || tRef > th.tempMaxC) f |= FLAG_TEMP_ALERT;
  if (fsrPct > th.fsrMaxPct) f |= FLAG_PRESSURE_ALERT;
  return f;
}

// ---- Record ----------------------------------------------------------------

void finishRecord(Record& r, const Baseline& b, const Thresholds& th, uint16_t extraFlags) {
  r.flags = extraFlags | alertFlags(r.tCov, r.tRef, r.fsrPct, th);
  if (!b.ready()) {
    r.flags |= FLAG_BASELINE_NOT_READY;
    r.dGcov = r.dGref = r.dGdiff = NAN;
    return;
  }
  // Each probe relative to its own start, then covered minus reference:
  // changes shared by both sites (general sweating, room temperature) cancel,
  // leaving the moisture that is local to the liner.
  r.dGcov = r.gCov - b.value(B_G_COV);
  r.dGref = r.gRef - b.value(B_G_REF);
  r.dGdiff = r.dGcov - r.dGref;
}

const char* const CSV_HEADER =
    "t_ms,G_cov,G_ref,dG_cov,dG_ref,dG_diff,T_cov,T_ref,FSR_pct,f_Hz,flags";

// Append one float field (empty if NAN) to the buffer.
static size_t putField(char* out, size_t size, size_t pos, float v, int decimals) {
  if (pos >= size) return pos;
  int n = isnan(v) ? snprintf(out + pos, size - pos, ",")
                   : snprintf(out + pos, size - pos, ",%.*f", decimals, v);
  return pos + (n > 0 ? n : 0);
}

int formatCsv(const Record& r, char* out, size_t outSize) {
  if (outSize == 0) return 0;
  size_t pos = snprintf(out, outSize, "%lu", (unsigned long)r.tMs);
  pos = putField(out, outSize, pos, r.gCov, 3);
  pos = putField(out, outSize, pos, r.gRef, 3);
  pos = putField(out, outSize, pos, r.dGcov, 3);
  pos = putField(out, outSize, pos, r.dGref, 3);
  pos = putField(out, outSize, pos, r.dGdiff, 3);
  pos = putField(out, outSize, pos, r.tCov, 2);
  pos = putField(out, outSize, pos, r.tRef, 2);
  pos = putField(out, outSize, pos, r.fsrPct, 1);
  if (pos < outSize) pos += snprintf(out + pos, outSize - pos, ",%lu,%u",
                                     (unsigned long)r.fHz, (unsigned)r.flags);
  return static_cast<int>(pos);
}

}  // namespace measure
