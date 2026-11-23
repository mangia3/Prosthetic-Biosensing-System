// ADS1115 16-bit ADC: minimal register-level driver (I²C, single-shot mode).
//
// Each read: write the config register (channel, gain, data rate, "start"),
// wait for the conversion-done bit, read the 16-bit result. Single-shot keeps
// it simple: every value we get was converted *after* we chose the channel,
// so there's no stale sample from the previous channel (important when the
// mux has just switched probes).
//
// Registers (datasheet section 8.6): 0x00 = conversion result, 0x01 = config.
#pragma once
#include <Arduino.h>
#include <Wire.h>

namespace ads1115 {

// Programmable gain: the full-scale input range. Values are the config bits.
// Note: with a 3.3 V supply an input can never exceed ~3.6 V, so FS_6V144
// only wastes resolution; FS_4V096 covers 0-3.3 V signals.
enum class Range : uint8_t {
  FS_6V144 = 0, FS_4V096 = 1, FS_2V048 = 2, FS_1V024 = 3, FS_0V512 = 4, FS_0V256 = 5,
};
float fullScaleVolts(Range r);
const char* toString(Range r);  // "4.096V" etc.

// Data rate (samples/s). Values are the config bits.
enum class Rate : uint8_t {
  SPS_8 = 0, SPS_16 = 1, SPS_32 = 2, SPS_64 = 3, SPS_128 = 4, SPS_250 = 5, SPS_475 = 6, SPS_860 = 7,
};
uint16_t samplesPerSecond(Rate r);

struct Reading {
  bool ok = false;         // false = I²C error or timeout
  int16_t counts = 0;      // averaged raw result
  float volts = NAN;       // counts * full scale / 32768
  bool saturated = false;  // any sample at the ADC's full-scale code
};

class ADS1115 {
 public:
  ADS1115(TwoWire& wire, uint8_t address, Rate rate = Rate::SPS_128)
      : wire_(wire), addr_(address), rate_(rate) {}

  // Checks the chip answers on the bus. Returns false if not found.
  bool begin();
  bool present() const { return present_; }
  uint8_t address() const { return addr_; }
  Rate rate() const { return rate_; }

  // Single-ended read of channel 0-3 (AINx vs GND), averaged over `samples`.
  // Blocks for about samples / rate (e.g. 8 samples at 128 SPS ≈ 65 ms).
  Reading read(uint8_t channel, Range range, uint8_t samples = 1);

 private:
  bool writeReg(uint8_t reg, uint16_t value);
  bool readReg(uint8_t reg, uint16_t& value);
  bool convertOnce(uint8_t channel, Range range, int16_t& counts);

  TwoWire& wire_;
  uint8_t addr_;
  Rate rate_;
  bool present_ = false;
};

}  // namespace ads1115
