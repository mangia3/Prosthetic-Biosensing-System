// Project-wide configuration: pins, timing, calibration, network.
// This is the only place that knows about *this* board's wiring. The libraries
// in lib/ take everything as constructor parameters, so they stay reusable.
#pragma once
#include <Arduino.h>
#include <FsrSensor.h>
#include <ConductanceSensor.h>
#include <TemperatureSensor.h>

namespace cfg {

// ---------------------------------------------------------------------------
// Simulation, per sensor group: true = fake signal (nothing wired),
// false = read the real pin. Flip each one as you build that sensor.
// ---------------------------------------------------------------------------
constexpr bool SIMULATE_TEMPERATURE = true;
constexpr bool SIMULATE_FSR         = false;  // real FSR on GPIO2
constexpr bool SIMULATE_CONDUCTANCE = true;

// Print the FSR to the serial monitor every sample ("raw=... voltage=... -> ...").
constexpr bool LOG_FSR_TO_SERIAL = true;

// ---------------------------------------------------------------------------
// Pins. On the ESP32-C6 only ADC1 exists: GPIO0-GPIO6 are the analog-capable pins.
// GPIO4 and GPIO5 are strapping pins, so they're avoided here.
// ---------------------------------------------------------------------------
constexpr uint8_t PIN_TEMP_A        = 0;  // ADC1_CH0
constexpr uint8_t PIN_TEMP_B        = 1;  // ADC1_CH1
constexpr uint8_t PIN_FSR           = 2;  // ADC1_CH2
constexpr uint8_t PIN_CONDUCTANCE_1 = 3;  // ADC1_CH3
constexpr uint8_t PIN_CONDUCTANCE_2 = 6;  // ADC1_CH6

// ---------------------------------------------------------------------------
// Timing
// ---------------------------------------------------------------------------
constexpr uint32_t SAMPLE_PERIOD_MS = 500;  // how often all sensors are read
constexpr size_t   HISTORY_SAMPLES  = 360;  // 360 x 0.5 s = 3 min kept on device
constexpr uint8_t  ADC_OVERSAMPLE   = 16;   // readings averaged per sample

// ---------------------------------------------------------------------------
// Sensor calibration (placeholders; replace with your own circuit's values)
// ---------------------------------------------------------------------------
// 10k NTC thermistor, low side of a divider with a 10k fixed resistor to 3V3.
inline NtcParams ntcParams() {
  NtcParams p;
  p.seriesOhm   = 10000.0f;
  p.r0Ohm       = 10000.0f;
  p.t0Celsius   = 25.0f;
  p.beta        = 3950.0f;
  p.supplyMv    = 3300.0f;
  p.ntcOnHighSide = false;
  return p;
}

// FSR to 3V3, fixed pull-down to GND, ADC reads the midpoint (rises with force).
inline FsrParams fsrParams() {
  FsrParams p;
  p.zeroMv      = 0.0f;     // overwritten by the "Tare" button
  p.fullScaleMv = 3100.0f;  // "100 %" pressure; hard presses on our FSR reach ~3.1 V
  p.smoothing   = 0.3f;     // 0 = no smoothing, closer to 1 = heavier smoothing
  // Press levels (raw 12-bit counts), same thresholds as the original FSR test sketch.
  p.lightFromRaw  = 50;
  p.mediumFromRaw = 1000;
  p.hardFromRaw   = 2500;
  return p;
}

// Probe to 3V3, reference resistor to GND, ADC reads the midpoint.
inline ConductanceParams conductanceParams() {
  ConductanceParams p;
  p.referenceOhm = 10000.0f;
  p.supplyMv     = 3300.0f;
  p.cellConstant = 1.0f;    // set when you know your probe geometry (cm^-1)
  return p;
}

// ---------------------------------------------------------------------------
// Network
// ---------------------------------------------------------------------------
constexpr const char* HOSTNAME    = "sensors";        // -> http://sensors.local
constexpr const char* AP_SSID     = "ESP32C6-Sensors"; // fallback access point
// AP password lives in include/secrets.h (git-ignored), not here.
constexpr uint32_t    WIFI_CONNECT_TIMEOUT_MS = 15000;

}  // namespace cfg
