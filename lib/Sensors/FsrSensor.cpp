#include "FsrSensor.h"
#include "AnalogIn.h"
#include <math.h>

const char* toString(FsrLevel level) {
  switch (level) {
    case FsrLevel::Light:  return "light";
    case FsrLevel::Medium: return "medium";
    case FsrLevel::Hard:   return "hard";
    default:               return "none";
  }
}

FsrSensor::FsrSensor(uint8_t pin, const FsrParams& params, uint8_t oversample)
    : pin_(pin), p_(params), oversample_(oversample) {}

FsrLevel FsrSensor::classify(int raw) const {
  if (raw < p_.lightFromRaw) return FsrLevel::None;
  if (raw < p_.mediumFromRaw) return FsrLevel::Light;
  if (raw < p_.hardFromRaw) return FsrLevel::Medium;
  return FsrLevel::Hard;
}

FsrReading FsrSensor::read() {
  const int raw = analog::readRaw(pin_, oversample_);
  const float mv = analog::readMillivolts(pin_, oversample_);
  filtered_ = isnan(filtered_) ? mv : p_.smoothing * filtered_ + (1.0f - p_.smoothing) * mv;

  const float span = p_.fullScaleMv - p_.zeroMv;
  float pct = span > 1.0f ? (filtered_ - p_.zeroMv) / span * 100.0f : 0.0f;
  pct = constrain(pct, 0.0f, 100.0f);
  return {mv, filtered_, pct, raw, classify(raw)};
}

bool FsrSensor::tare(float minSpanMv) {
  const float mv = analog::readMillivolts(pin_, oversample_);
  // Taring while pressed would put 0 % at/above full scale and pin every
  // later reading at 0 %. Keep the old zero instead.
  if (p_.fullScaleMv - mv < minSpanMv) return false;
  p_.zeroMv = mv;
  filtered_ = mv;
  return true;
}
