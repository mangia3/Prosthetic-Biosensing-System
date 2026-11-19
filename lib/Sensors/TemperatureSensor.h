// Temperature sensors.
//
// TemperatureSensor is an interface: the rest of the program only calls
// readCelsius(). To use a different part (DS18B20, TMP36, MAX31855, ...),
// write a class that derives from it and swap it in main.cpp.
#pragma once
#include <Arduino.h>

class TemperatureSensor {
 public:
  virtual ~TemperatureSensor() = default;
  virtual bool begin() { return true; }
  // Returns NAN when the reading is invalid (open/short circuit, bus error...).
  virtual float readCelsius() = 0;
};

// NTC thermistor in a voltage divider, converted with the Beta equation.
//
//   ntcOnHighSide = false (default):      ntcOnHighSide = true:
//     3V3 ── R_series ──┬── ADC             3V3 ── NTC ──┬── ADC
//                       NTC                              R_series
//                       │                                │
//                      GND                              GND
struct NtcParams {
  float seriesOhm = 10000.0f;   // fixed resistor in the divider
  float r0Ohm = 10000.0f;       // thermistor resistance at t0Celsius
  float t0Celsius = 25.0f;
  float beta = 3950.0f;         // from the datasheet
  float supplyMv = 3300.0f;     // divider supply voltage
  bool ntcOnHighSide = false;
};

class NtcThermistor : public TemperatureSensor {
 public:
  NtcThermistor(uint8_t pin, const NtcParams& params, uint8_t oversample = 16);
  float readCelsius() override;
  // Pure conversion, handy for unit tests or offline data.
  float millivoltsToCelsius(float mv) const;

 private:
  uint8_t pin_;
  NtcParams p_;
  uint8_t oversample_;
};
