#include "FsrSensor.h"
#include "AnalogIn.h"
#include <math.h>

FsrSensor::FsrSensor(uint8_t pin, const FsrParams& params, uint8_t oversample)
    : pin_(pin), p_(params), oversample_(oversample) {}

FsrReading FsrSensor::read() {
  const float mv = analog::readMillivolts(pin_, oversample_);
  filtered_ = isnan(filtered_) ? mv : p_.smoothing * filtered_ + (1.0f - p_.smoothing) * mv;

  const float span = p_.fullScaleMv - p_.zeroMv;
  float pct = span > 1.0f ? (filtered_ - p_.zeroMv) / span * 100.0f : 0.0f;
  pct = constrain(pct, 0.0f, 100.0f);
  return {filtered_, pct};
}

void FsrSensor::tare() {
  p_.zeroMv = analog::readMillivolts(pin_, oversample_);
  filtered_ = p_.zeroMv;
}
