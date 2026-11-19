// Thin wrapper around the ESP32 ADC. Every sensor class reads through this,
// so there's one place to change sampling and one place to inject fake data.
#pragma once
#include <Arduino.h>

namespace analog {

// A simulator returns a fake voltage (mV) for a given pin.
using Simulator = float (*)(uint8_t pin);

// Call once in setup().
void begin(uint8_t resolutionBits = 12);

// Route every read to `sim` instead of the real ADC. nullptr = real hardware.
void setSimulator(Simulator sim);
bool isSimulated();

// Calibrated pin voltage in millivolts, averaged over `samples` reads.
float readMillivolts(uint8_t pin, uint8_t samples = 16);

}  // namespace analog
