// TMP117 digital temperature sensor (I²C), ±0.1 °C typical accuracy.
//
// Used in its power-up default mode: continuous conversion, 8-sample averaging,
// a new result about every second. We just read the latest result, so a read
// never waits for a conversion.
//
// Registers used: 0x00 = temperature (signed, 1 LSB = 7.8125 m°C),
//                 0x0F = device ID (low 12 bits = 0x117).
#pragma once
#include <Arduino.h>
#include <Wire.h>
#include "TemperatureSensor.h"

class Tmp117 : public TemperatureSensor {
 public:
  Tmp117(TwoWire& wire, uint8_t address) : wire_(wire), addr_(address) {}

  // Reads the device ID; true only if a TMP117 answered at this address
  // (so an ADS1115 strapped to the same address isn't mistaken for one).
  bool begin() override;
  bool present() const { return present_; }
  uint8_t address() const { return addr_; }

  // NAN if not present, on an I²C error, or before the first conversion.
  float readCelsius() override;

 private:
  bool readReg(uint8_t reg, uint16_t& value);

  TwoWire& wire_;
  uint8_t addr_;
  bool present_ = false;
};
