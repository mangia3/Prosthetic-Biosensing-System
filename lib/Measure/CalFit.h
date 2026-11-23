// Calibration fit: known resistors -> gain and offset (pure, PC-testable).
//
// Bench procedure (the `cal` commands will drive this once the ADC exists):
//   put a known resistor R in place of the skin, measure `raw`,
//   expected conductance G = 1/R (in µS: 1e6 / R).
// After 2+ resistors, a least-squares line  G = gain * raw + offset  is fitted.
// One calibration is kept per probe path and TIA gain, since the paths can differ.
//
// Storage in NVS (so it survives reboot) is a separate, hardware-side layer.
#pragma once
#include <stddef.h>
#include "Measure.h"

namespace measure {

struct CalPoint {
  float ohms;   // known resistor
  float raw;    // measured rawSignal()
};

class CalFit {
 public:
  static constexpr size_t MAX_POINTS = 8;

  // Returns false if full, or if the point is unusable (R <= 0, NAN raw).
  bool add(float ohms, float raw);
  void clear() { n_ = 0; }
  size_t size() const { return n_; }
  const CalPoint& point(size_t i) const { return pts_[i]; }

  // Least-squares fit. With 1 point: gain only (line through zero), as a
  // stop-gap. With 2+: gain and offset. Returns a Calibration with valid=false
  // if there are no points or all raw values are equal (no slope to fit).
  Calibration fit() const;

  // How well a calibration explains the stored points: R² (1 = perfect).
  float rSquared(const Calibration& cal) const;

 private:
  CalPoint pts_[MAX_POINTS];
  size_t n_ = 0;
};

inline float expectedMicrosiemens(float ohms) { return 1e6f / ohms; }

// % error of a measured G against a known resistor (for `selfcheck`).
inline float percentError(float measuredUs, float ohms) {
  const float expected = expectedMicrosiemens(ohms);
  return (measuredUs - expected) / expected * 100.0f;
}

}  // namespace measure
