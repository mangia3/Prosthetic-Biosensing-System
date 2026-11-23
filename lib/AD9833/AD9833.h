// AD9833 DDS sine generator: minimal register-level driver.
//
// The AD9833 is programmed with 16-bit words over SPI (mode 2, MSB first,
// FSYNC = active-low chip select). Only what this project needs is used:
// FREQ0 + PHASE0, sine output. See the AD9833 datasheet "Control Register" table.
//
// Safety: begin() leaves the chip in RESET (output held at mid-scale, no sine),
// so nothing is applied to the probes until start() is called explicitly.
// The firmware does not control amplitude; that is set in hardware.
#pragma once
#include <Arduino.h>
#include <SPI.h>

namespace ad9833 {

// Control-register words (bits D15..D14 = 00 select the control register).
constexpr uint16_t CTRL_B28   = 0x2000;  // next two FREQ writes = LSB 14 bits, then MSB 14 bits
constexpr uint16_t CTRL_RESET = 0x0100;  // hold phase accumulator at 0 -> output at mid-scale
constexpr uint16_t FREQ0_REG  = 0x4000;  // D15..D14 = 01 -> FREQ0 register
constexpr uint16_t PHASE0_REG = 0xC000;  // D15..D13 = 110 -> PHASE0 register

// Frequency tuning word: f_out = word * f_MCLK / 2^28.
// Pure function (no hardware) so it can be checked on a PC.
// Example: 5000 Hz at 25 MHz -> 53687.
inline uint32_t frequencyWord(uint32_t hz, uint32_t mclkHz) {
  // 64-bit so hz * 2^28 can't overflow; +mclk/2 rounds to nearest.
  return static_cast<uint32_t>(((static_cast<uint64_t>(hz) << 28) + mclkHz / 2) / mclkHz);
}

// The frequency the chip actually produces for a given word (resolution is
// 25 MHz / 2^28 ≈ 0.093 Hz, so this is within ±0.05 Hz of the request).
inline float actualFrequency(uint32_t word, uint32_t mclkHz) {
  return static_cast<float>(static_cast<double>(word) * mclkHz / (1UL << 28));
}

class AD9833 {
 public:
  // minHz/maxHz: allowed excitation range. Requests outside it are rejected,
  // not clamped, so a typo can't silently produce a different frequency.
  AD9833(SPIClass& spi, int8_t sclk, int8_t mosi, int8_t fsync,
         uint32_t mclkHz, uint32_t minHz, uint32_t maxHz,
         uint32_t spiClockHz = 1000000);

  // Configure SPI and put the chip in RESET (no output). Call first thing in setup().
  void begin();

  // Store a new frequency. If the output is running it changes immediately
  // (phase-continuous, no reset). Returns false (and changes nothing) if out of range.
  bool setFrequency(uint32_t hz);

  void start();  // load FREQ0/PHASE0 and release RESET -> sine output
  void stop();   // RESET -> output held at mid-scale

  bool running() const { return running_; }
  uint32_t frequency() const { return hz_; }        // requested Hz
  float actualFrequency() const { return ad9833::actualFrequency(word_, mclk_); }
  uint32_t word() const { return word_; }
  uint32_t minHz() const { return minHz_; }
  uint32_t maxHz() const { return maxHz_; }

 private:
  void write(uint16_t w);
  void writeFreq0(uint32_t word);

  SPIClass& spi_;
  int8_t sclk_, mosi_, fsync_;
  uint32_t mclk_, minHz_, maxHz_;
  SPISettings settings_;
  uint32_t hz_ = 0;
  uint32_t word_ = 0;
  bool running_ = false;
};

}  // namespace ad9833
