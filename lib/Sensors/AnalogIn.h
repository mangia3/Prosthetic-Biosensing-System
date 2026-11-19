// Thin wrapper around the ESP32 ADC. Every sensor class reads through this,
// so there's one place to change sampling and one place to inject fake data.
#pragma once
#include <Arduino.h>

namespace analog {

// A simulator returns a fake voltage (mV) for a pin, or NAN to read the real
// ADC for that pin. This lets real and simulated sensors run side by side.
using Simulator = float (*)(uint8_t pin);

// Call once in setup(). 12-bit (0-4095), 11 dB attenuation (~0-3.3 V).
void begin(uint8_t resolutionBits = 12);

// Install a simulator. nullptr = every pin reads real hardware.
void setSimulator(Simulator sim);

// Calibrated pin voltage in millivolts, averaged over `samples` reads.
float readMillivolts(uint8_t pin, uint8_t samples = 16);

// Raw ADC counts (0-4095 at 12 bits), averaged over `samples` reads.
int readRaw(uint8_t pin, uint8_t samples = 16);

}  // namespace analog
