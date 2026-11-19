#include "TemperatureSensor.h"
#include "AnalogIn.h"
#include <math.h>

NtcThermistor::NtcThermistor(uint8_t pin, const NtcParams& params, uint8_t oversample)
    : pin_(pin), p_(params), oversample_(oversample) {}

float NtcThermistor::readCelsius() {
  return millivoltsToCelsius(analog::readMillivolts(pin_, oversample_));
}

float NtcThermistor::millivoltsToCelsius(float mv) const {
  // Rail-to-rail readings mean an open or shorted thermistor.
  if (mv <= 1.0f || mv >= p_.supplyMv - 1.0f) return NAN;

  const float rNtc = p_.ntcOnHighSide
                         ? p_.seriesOhm * (p_.supplyMv - mv) / mv
                         : p_.seriesOhm * mv / (p_.supplyMv - mv);

  const float t0K = p_.t0Celsius + 273.15f;
  const float invT = 1.0f / t0K + logf(rNtc / p_.r0Ohm) / p_.beta;
  return 1.0f / invT - 273.15f;
}
