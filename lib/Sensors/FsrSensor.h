// Force-sensitive resistor reported as *relative* pressure (0-100 %) plus a
// press level (none / light / medium / hard) from raw ADC thresholds.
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

enum class FsrLevel : uint8_t { None, Light, Medium, Hard };
const char* toString(FsrLevel level);  // "none", "light", "medium", "hard"

struct FsrParams {
  float zeroMv = 0.0f;
  float fullScaleMv = 3000.0f;
  float smoothing = 0.3f;  // exponential smoothing of mV/%: 0 = off, 0.9 = very smooth

  // Press-level thresholds in raw ADC counts (12-bit). Below the first = none.
  int lightFromRaw = 50;
  int mediumFromRaw = 1000;
  int hardFromRaw = 2500;
};

struct FsrReading {
  float inputMv;     // averaged pin voltage before filtering
  float millivolts;  // smoothed pin voltage
  float percent;     // normalized FSR signal, 0-100
  int raw;           // averaged ADC counts (unsmoothed)
  FsrLevel level;    // from raw thresholds
};

class FsrSensor {
 public:
  FsrSensor(uint8_t pin, const FsrParams& params, uint8_t oversample = 16);

  FsrReading read();
  // Current voltage becomes 0 %. Refused (returns false) if the sensor is being
  // pressed, i.e. the new zero would leave less than minSpanMv to full scale.
  bool tare(float minSpanMv = 500.0f);
  void setFullScale(float mv) { p_.fullScaleMv = mv; }
  const FsrParams& params() const { return p_; }
  FsrLevel classify(int raw) const;

 private:
  uint8_t pin_;
  FsrParams p_;
  uint8_t oversample_;
  float filtered_ = NAN;
};
