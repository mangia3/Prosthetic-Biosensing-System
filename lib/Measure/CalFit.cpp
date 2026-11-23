#include "CalFit.h"
#include <math.h>

namespace measure {

bool CalFit::add(float ohms, float raw) {
  if (n_ >= MAX_POINTS || !(ohms > 0.0f) || isnan(raw)) return false;
  pts_[n_++] = {ohms, raw};
  return true;
}

Calibration CalFit::fit() const {
  Calibration c;  // valid = false by default
  if (n_ == 0) return c;

  if (n_ == 1) {
    // One resistor: assume the line passes through zero (no offset).
    if (pts_[0].raw == 0.0f) return c;
    c.gain = expectedMicrosiemens(pts_[0].ohms) / pts_[0].raw;
    c.offset = 0.0f;
    c.valid = true;
    return c;
  }

  // Ordinary least squares, x = raw, y = expected µS.
  // Doubles: µS values and small voltages mixed in sums lose precision in float.
  double sx = 0, sy = 0, sxx = 0, sxy = 0;
  for (size_t i = 0; i < n_; ++i) {
    const double x = pts_[i].raw;
    const double y = expectedMicrosiemens(pts_[i].ohms);
    sx += x; sy += y; sxx += x * x; sxy += x * y;
  }
  const double n = static_cast<double>(n_);
  const double denom = n * sxx - sx * sx;
  // denom ~ 0 means every raw is (almost) the same: the slope is undefined.
  if (fabs(denom) < 1e-12 * (n * sxx + 1e-30)) return c;
  c.gain = static_cast<float>((n * sxy - sx * sy) / denom);
  c.offset = static_cast<float>((sy - c.gain * sx) / n);
  c.valid = true;
  return c;
}

float CalFit::rSquared(const Calibration& cal) const {
  if (n_ < 2) return NAN;
  double mean = 0;
  for (size_t i = 0; i < n_; ++i) mean += expectedMicrosiemens(pts_[i].ohms);
  mean /= n_;
  double ssRes = 0, ssTot = 0;
  for (size_t i = 0; i < n_; ++i) {
    const double y = expectedMicrosiemens(pts_[i].ohms);
    const double e = y - conductanceUs(pts_[i].raw, cal);
    ssRes += e * e;
    ssTot += (y - mean) * (y - mean);
  }
  return ssTot > 0 ? static_cast<float>(1.0 - ssRes / ssTot) : NAN;
}

}  // namespace measure
