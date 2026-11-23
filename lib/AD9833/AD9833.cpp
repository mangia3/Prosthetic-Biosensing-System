#include "AD9833.h"

namespace ad9833 {

AD9833::AD9833(SPIClass& spi, int8_t sclk, int8_t mosi, int8_t fsync,
               uint32_t mclkHz, uint32_t minHz, uint32_t maxHz, uint32_t spiClockHz)
    : spi_(spi), sclk_(sclk), mosi_(mosi), fsync_(fsync),
      mclk_(mclkHz), minHz_(minHz), maxHz_(maxHz),
      // Mode 2 (CPOL=1, CPHA=0): SCLK idles high and data is taken on the falling
      // edge, which is what the AD9833 timing diagram requires.
      settings_(spiClockHz, MSBFIRST, SPI_MODE2) {
  hz_ = minHz;  // safe placeholder until setFrequency() is called
  word_ = frequencyWord(hz_, mclk_);
}

void AD9833::begin() {
  // Drive FSYNC high (deselected) before SPI starts so the chip never sees a
  // spurious falling edge while pins are being configured.
  pinMode(fsync_, OUTPUT);
  digitalWrite(fsync_, HIGH);
  // MISO = -1: the AD9833 is write-only. SS = -1: FSYNC is driven by hand below,
  // because it must stay low for the whole 16-bit word.
  spi_.begin(sclk_, -1, mosi_, -1);
  // The datasheet asks for a RESET at power-up; it's also our safe state.
  stop();
}

void AD9833::write(uint16_t w) {
  spi_.beginTransaction(settings_);
  digitalWrite(fsync_, LOW);
  spi_.transfer16(w);  // MSB first, 16 clocks
  digitalWrite(fsync_, HIGH);
  spi_.endTransaction();
}

// With B28 set, FREQ0 is written as two 14-bit halves, low half first.
void AD9833::writeFreq0(uint32_t word) {
  write(FREQ0_REG | (word & 0x3FFF));
  write(FREQ0_REG | ((word >> 14) & 0x3FFF));
}

bool AD9833::setFrequency(uint32_t hz) {
  if (hz < minHz_ || hz > maxHz_) return false;
  hz_ = hz;
  word_ = frequencyWord(hz, mclk_);
  if (running_) {
    // Re-assert B28 without RESET, then load both halves. The output keeps
    // running and jumps to the new frequency without a phase reset.
    write(CTRL_B28);
    writeFreq0(word_);
  }
  return true;
}

void AD9833::start() {
  write(CTRL_B28 | CTRL_RESET);  // 0x2100: hold output while loading registers
  writeFreq0(word_);             // 0x4000 | low 14, 0x4000 | high 14
  write(PHASE0_REG);             // 0xC000: phase 0
  write(CTRL_B28);               // 0x2000: release reset -> sine
  running_ = true;
}

void AD9833::stop() {
  write(CTRL_B28 | CTRL_RESET);  // 0x2100
  running_ = false;
}

}  // namespace ad9833
