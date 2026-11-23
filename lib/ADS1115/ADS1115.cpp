#include "ADS1115.h"

namespace ads1115 {

static constexpr uint8_t REG_CONVERSION = 0x00;
static constexpr uint8_t REG_CONFIG     = 0x01;

// Config register fields (datasheet table 8-3).
static constexpr uint16_t CFG_OS_START  = 0x8000;  // write: start a conversion; read: 1 = idle/done
static constexpr uint16_t CFG_MUX_SE0   = 0x4000;  // MUX = 100: AIN0 vs GND (+1 per channel)
static constexpr uint16_t CFG_MODE_SINGLE = 0x0100;
static constexpr uint16_t CFG_COMP_OFF  = 0x0003;  // comparator disabled, ALERT pin high-Z

float fullScaleVolts(Range r) {
  static const float fs[] = {6.144f, 4.096f, 2.048f, 1.024f, 0.512f, 0.256f};
  return fs[static_cast<uint8_t>(r)];
}

const char* toString(Range r) {
  static const char* s[] = {"6.144V", "4.096V", "2.048V", "1.024V", "0.512V", "0.256V"};
  return s[static_cast<uint8_t>(r)];
}

uint16_t samplesPerSecond(Rate r) {
  static const uint16_t sps[] = {8, 16, 32, 64, 128, 250, 475, 860};
  return sps[static_cast<uint8_t>(r)];
}

bool ADS1115::begin() {
  // A zero-length write is the standard "is anyone at this address?" probe.
  wire_.beginTransmission(addr_);
  present_ = (wire_.endTransmission() == 0);
  return present_;
}

bool ADS1115::writeReg(uint8_t reg, uint16_t value) {
  wire_.beginTransmission(addr_);
  wire_.write(reg);
  wire_.write(static_cast<uint8_t>(value >> 8));  // MSB first
  wire_.write(static_cast<uint8_t>(value & 0xFF));
  return wire_.endTransmission() == 0;
}

bool ADS1115::readReg(uint8_t reg, uint16_t& value) {
  wire_.beginTransmission(addr_);
  wire_.write(reg);
  if (wire_.endTransmission() != 0) return false;
  if (wire_.requestFrom(addr_, static_cast<uint8_t>(2)) != 2) return false;
  value = static_cast<uint16_t>(wire_.read()) << 8;
  value |= static_cast<uint8_t>(wire_.read());
  return true;
}

bool ADS1115::convertOnce(uint8_t channel, Range range, int16_t& counts) {
  const uint16_t cfg = CFG_OS_START
                     | (CFG_MUX_SE0 + (static_cast<uint16_t>(channel & 0x03) << 12))
                     | (static_cast<uint16_t>(range) << 9)
                     | CFG_MODE_SINGLE
                     | (static_cast<uint16_t>(rate_) << 5)
                     | CFG_COMP_OFF;
  if (!writeReg(REG_CONFIG, cfg)) return false;

  // Wait for the conversion: nominally 1/rate, but the internal oscillator can
  // be ~10 % slow, so poll the "done" bit with a generous timeout.
  const uint32_t nominalUs = 1000000UL / samplesPerSecond(rate_);
  delayMicroseconds(nominalUs);
  const uint32_t start = micros();
  uint16_t status = 0;
  do {
    if (!readReg(REG_CONFIG, status)) return false;
    if (status & CFG_OS_START) break;  // bit 15 = 1 -> conversion finished
  } while (micros() - start < nominalUs);  // up to 2x nominal in total
  if (!(status & CFG_OS_START)) return false;

  uint16_t raw;
  if (!readReg(REG_CONVERSION, raw)) return false;
  counts = static_cast<int16_t>(raw);  // two's complement
  return true;
}

Reading ADS1115::read(uint8_t channel, Range range, uint8_t samples) {
  Reading r;
  if (!present_ || channel > 3) return r;
  if (samples == 0) samples = 1;

  int32_t sum = 0;
  for (uint8_t i = 0; i < samples; ++i) {
    int16_t c;
    if (!convertOnce(channel, range, c)) return r;  // ok = false
    // 0x7FFF is the clipping code: the input is at/above full scale, so the
    // true value is unknown. Flag it rather than average it in silently.
    if (c >= 0x7FFF || c <= -0x8000) r.saturated = true;
    sum += c;
  }
  r.ok = true;
  r.counts = static_cast<int16_t>(sum / samples);
  r.volts = static_cast<float>(sum) / samples * fullScaleVolts(range) / 32768.0f;
  return r;
}

}  // namespace ads1115
