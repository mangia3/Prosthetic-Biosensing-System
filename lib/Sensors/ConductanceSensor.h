// Conductance probe read as an analog voltage divider.
//
//   3V3 ── probe ──┬── ADC     (more conductive liquid -> higher voltage)
//                  R_ref
//                  │
//                 GND
//
// Raw millivolts are always reported. The microsiemens value is an *estimate*
// from the divider equation; check it against a known solution before trusting it.
//
// Heads-up for the build: DC across electrodes in liquid causes electrolysis and
// polarization drift. If you see readings creep, drive the probe from a GPIO only
// while sampling, or switch to AC excitation. Override readMillivolts() for that.
#pragma once
#include <Arduino.h>

struct ConductanceParams {
  float referenceOhm = 10000.0f;
  float supplyMv = 3300.0f;
  float cellConstant = 1.0f;  // K (cm^-1); conductivity = conductance * K
};

struct ConductanceReading {
  float millivolts;
  float microsiemens;  // estimated conductance (NAN if out of range)
};

class ConductanceSensor {
 public:
  ConductanceSensor(uint8_t pin, const ConductanceParams& params, uint8_t oversample = 16);
  virtual ~ConductanceSensor() = default;

  ConductanceReading read();
  float millivoltsToMicrosiemens(float mv) const;

 protected:
  // Override this to add excitation control (power the probe, wait, read, unpower).
  virtual float readMillivolts();

  uint8_t pin_;
  ConductanceParams p_;
  uint8_t oversample_;
};
