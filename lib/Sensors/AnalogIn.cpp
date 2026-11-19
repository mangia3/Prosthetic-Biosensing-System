#include "AnalogIn.h"
#include <math.h>

namespace analog {

static Simulator s_sim = nullptr;
static uint8_t s_bits = 12;

void begin(uint8_t resolutionBits) {
  s_bits = resolutionBits;
  analogReadResolution(resolutionBits);
  analogSetAttenuation(ADC_11db);  // full ~0-3.3 V range
}

void setSimulator(Simulator sim) { s_sim = sim; }

// NAN when the pin isn't simulated.
static float simulated(uint8_t pin) { return s_sim ? s_sim(pin) : NAN; }

float readMillivolts(uint8_t pin, uint8_t samples) {
  const float sim = simulated(pin);
  if (!isnan(sim)) return sim;
  if (samples == 0) samples = 1;
  uint32_t sum = 0;
  for (uint8_t i = 0; i < samples; ++i) sum += analogReadMilliVolts(pin);  // eFuse-calibrated
  return static_cast<float>(sum) / samples;
}

int readRaw(uint8_t pin, uint8_t samples) {
  const int maxCount = (1 << s_bits) - 1;
  const float sim = simulated(pin);
  if (!isnan(sim)) return constrain(static_cast<int>(sim / 3300.0f * maxCount), 0, maxCount);
  if (samples == 0) samples = 1;
  uint32_t sum = 0;
  for (uint8_t i = 0; i < samples; ++i) sum += analogRead(pin);
  return static_cast<int>(sum / samples);
}

}  // namespace analog
