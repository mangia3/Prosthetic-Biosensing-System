// Force-sensitive resistor reported as *relative* pressure (0-100 %).
//
//   3V3 ── FSR ──┬── ADC        (voltage rises as force increases)
//                R_fixed (e.g. 10k)
//                │
//               GND
//
// percent = (mV - zeroMv) / (fullScaleMv - zeroMv), clamped to 0-100.
// tare() captures the current reading as the new zero.
#pragma once
#include <Arduino.h>

struct FsrParams {
  float zeroMv = 0.0f;
  float fullScaleMv = 3000.0f;
  float smoothing = 0.3f;  // exponential smoothing: 0 = off, 0.9 = very smooth
};

struct FsrReading {
  float millivolts;  // smoothed pin voltage
  float percent;     // relative pressure, 0-100
};

class FsrSensor {
 public:
  FsrSensor(uint8_t pin, const FsrParams& params, uint8_t oversample = 16);

  FsrReading read();
  void tare();  // current voltage becomes 0 %
  void setFullScale(float mv) { p_.fullScaleMv = mv; }
  const FsrParams& params() const { return p_; }

 private:
  uint8_t pin_;
  FsrParams p_;
  uint8_t oversample_;
  float filtered_ = NAN;
};
