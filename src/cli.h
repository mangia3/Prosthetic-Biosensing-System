// Text command interface (bench use over USB serial; BLE will reuse it later).
//
// Commands are one line each, e.g. "freq 5000". execute() parses a line and
// writes a human-readable reply to any Print (Serial now, a BLE buffer later),
// so the command logic lives in exactly one place.
#pragma once
#include <Arduino.h>
#include <AD9833.h>
#include <ADS1115.h>
#include <Tmp117.h>
#include <Wire.h>

namespace cli {

// Everything the commands are allowed to touch. Filled in by main.cpp.
struct Context {
  ad9833::AD9833* dds = nullptr;
  ads1115::ADS1115* adc = nullptr;
  Tmp117* tmpCov = nullptr;
  Tmp117* tmpRef = nullptr;
  TwoWire* wire = nullptr;
  bool* logFsr = nullptr;  // periodic FSR print from the old dashboard loop
};

// I²C scan: prints every address that answers, with the expected device name.
// Also used at boot.
void scanI2c(TwoWire& wire, Print& out);

void begin(const Context& ctx);
bool autoProbeEnabled();
uint32_t excitationRevision();
void setExcitation(bool enabled);

// Run one command line. Never blocks.
void execute(const char* line, Print& out);

// Read whatever characters are waiting on `in` (non-blocking) and run each
// complete line. Echoes replies to the same stream. Call every loop().
using CommandHandler = bool (*)(const char*, Stream&);
void poll(Stream& in, CommandHandler handler = nullptr);

}  // namespace cli
