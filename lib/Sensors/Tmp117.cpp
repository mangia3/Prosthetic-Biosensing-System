#include "Tmp117.h"

static constexpr uint8_t REG_TEMP      = 0x00;
static constexpr uint8_t REG_DEVICE_ID = 0x0F;
static constexpr uint16_t DEVICE_ID    = 0x0117;  // bits 11:0; bits 15:12 = revision
static constexpr int16_t  NOT_READY    = INT16_MIN;  // 0x8000 = -256 °C, the reset value

bool Tmp117::readReg(uint8_t reg, uint16_t& value) {
  wire_.beginTransmission(addr_);
  wire_.write(reg);
  if (wire_.endTransmission() != 0) return false;
  if (wire_.requestFrom(addr_, static_cast<uint8_t>(2)) != 2) return false;
  value = static_cast<uint16_t>(wire_.read()) << 8;  // MSB first
  value |= static_cast<uint8_t>(wire_.read());
  return true;
}

bool Tmp117::begin() {
  uint16_t id = 0;
  present_ = readReg(REG_DEVICE_ID, id) && (id & 0x0FFF) == DEVICE_ID;
  return present_;
}

float Tmp117::readCelsius() {
  if (!present_) return NAN;
  uint16_t raw;
  if (!readReg(REG_TEMP, raw)) return NAN;
  const int16_t t = static_cast<int16_t>(raw);
  if (t == NOT_READY) return NAN;  // first conversion not finished yet
  return t * 0.0078125f;           // 1/128 °C per LSB
}
