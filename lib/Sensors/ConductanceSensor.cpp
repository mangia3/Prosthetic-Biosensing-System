#include "ConductanceSensor.h"
#include "AnalogIn.h"
#include <math.h>

ConductanceSensor::ConductanceSensor(uint8_t pin, const ConductanceParams& params,
                                     uint8_t oversample)
    : pin_(pin), p_(params), oversample_(oversample) {}

float ConductanceSensor::readMillivolts() {
  return analog::readMillivolts(pin_, oversample_);
}

ConductanceReading ConductanceSensor::read() {
  const float mv = readMillivolts();
  return {mv, millivoltsToMicrosiemens(mv)};
}

float ConductanceSensor::millivoltsToMicrosiemens(float mv) const {
  if (mv <= 1.0f) return 0.0f;                  // open circuit: no conduction
  if (mv >= p_.supplyMv - 1.0f) return NAN;     // shorted / saturated
  const float rProbe = p_.referenceOhm * (p_.supplyMv - mv) / mv;
  return 1e6f / rProbe * p_.cellConstant;
}
