#include "AnalogIn.h"

namespace analog {

static Simulator s_sim = nullptr;

void begin(uint8_t resolutionBits) {
  analogReadResolution(resolutionBits);
  // Default attenuation (11/12 dB) gives roughly 0-3.1 V full scale on the C6.
}

void setSimulator(Simulator sim) { s_sim = sim; }
bool isSimulated() { return s_sim != nullptr; }

float readMillivolts(uint8_t pin, uint8_t samples) {
  if (s_sim) return s_sim(pin);
  if (samples == 0) samples = 1;
  uint32_t sum = 0;
  for (uint8_t i = 0; i < samples; ++i) {
    sum += analogReadMilliVolts(pin);  // uses the chip's eFuse calibration
  }
  return static_cast<float>(sum) / samples;
}

}  // namespace analog
