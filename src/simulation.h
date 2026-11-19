// Fake sensor voltages so the dashboard can be developed with nothing wired.
// Enabled by cfg::SIMULATE_SENSORS in include/config.h.
#pragma once
#include <Arduino.h>

float simulateMillivolts(uint8_t pin);
