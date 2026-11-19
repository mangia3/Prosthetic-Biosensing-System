#include "simulation.h"
#include "config.h"
#include <math.h>

static float noise(float amplitude) {
  return amplitude * ((float)random(-1000, 1001) / 1000.0f);
}

const char* simulatedSensorList() {
  static char list[64];
  list[0] = '\0';
  auto add = [](const char* name) {
    if (list[0]) strlcat(list, ", ", sizeof list);
    strlcat(list, name, sizeof list);
  };
  if (cfg::SIMULATE_TEMPERATURE) add("temperature");
  if (cfg::SIMULATE_FSR) add("pressure");
  if (cfg::SIMULATE_CONDUCTANCE) add("conductance");
  return list;
}

// Returns NAN for any pin that isn't simulated, so it's read from the real ADC.
float simulateMillivolts(uint8_t pin) {
  const float t = millis() / 1000.0f;

  switch (pin) {
    // ~1650 mV is 25 °C for the default 10k/10k NTC divider; lower V = warmer.
    case cfg::PIN_TEMP_A:
      if (!cfg::SIMULATE_TEMPERATURE) return NAN;
      return 1650.0f - 120.0f * sinf(t / 20.0f) + noise(4);
    case cfg::PIN_TEMP_B:
      if (!cfg::SIMULATE_TEMPERATURE) return NAN;
      return 1500.0f - 80.0f * sinf(t / 13.0f + 1.0f) + noise(4);

    // Someone presses the FSR for ~3 s out of every 8 s.
    case cfg::PIN_FSR: {
      if (!cfg::SIMULATE_FSR) return NAN;
      const float phase = fmodf(t, 8.0f);
      const float press = phase < 3.0f ? sinf(phase / 3.0f * PI) : 0.0f;
      return 60.0f + 2400.0f * press + noise(15);
    }

    // Slowly drifting conductance, like a probe settling in solution.
    case cfg::PIN_CONDUCTANCE_1:
      if (!cfg::SIMULATE_CONDUCTANCE) return NAN;
      return 900.0f + 250.0f * sinf(t / 30.0f) + noise(12);
    case cfg::PIN_CONDUCTANCE_2:
      if (!cfg::SIMULATE_CONDUCTANCE) return NAN;
      return 1800.0f + 150.0f * sinf(t / 17.0f + 2.0f) + noise(12);

    default:
      return NAN;
  }
}
