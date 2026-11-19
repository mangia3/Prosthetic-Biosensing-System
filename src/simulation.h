// Fake sensor voltages so the dashboard can be developed with nothing wired.
// Per-sensor switches are the cfg::SIMULATE_* flags in include/config.h.
#pragma once
#include <Arduino.h>

// Fake mV for simulated pins, NAN for pins that should read real hardware.
float simulateMillivolts(uint8_t pin);

// Human-readable list of simulated sensor groups, e.g. "temperature, conductance".
// Empty string when everything is real.
const char* simulatedSensorList();
