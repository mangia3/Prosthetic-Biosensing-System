// Project-wide configuration: pins, timing, calibration, network.
// This is the only place that knows about *this* board's wiring. The libraries
// in lib/ take everything as constructor parameters, so they stay reusable.
#pragma once
#include <Arduino.h>
#include <FsrSensor.h>
#include <ConductanceSensor.h>
#include <TemperatureSensor.h>
#include <ADS1115.h>

namespace cfg {

// ---------------------------------------------------------------------------
// Simulation, per sensor group: true = fake signal (nothing wired),
// false = read the real pin. Flip each one as you build that sensor.
// ---------------------------------------------------------------------------
// Temperature now comes from the TMP117s (cfg::USE_TMP117 below); this flag
// only affects the old NTC path, so it's off to keep the dashboard honest.
constexpr bool SIMULATE_TEMPERATURE = false;
constexpr bool SIMULATE_FSR         = false;  // real FSR on GPIO2
constexpr bool SIMULATE_CONDUCTANCE = true;

// Print the FSR to the serial monitor every sample ("raw=... voltage=... -> ...").
// Off by default now that serial is also the command line (it would bury the
// replies). Toggle at runtime with "fsrlog on" / "fsrlog off".
constexpr bool LOG_FSR_TO_SERIAL = false;

// ---------------------------------------------------------------------------
// AD9833 DDS sine generator (SPI).
// Module header order: VCC  GND  SDATA  SCLK  FSYNC  AGND  OUT
//                      3V3  GND  GPIO11 GPIO10 GPIO1  GND   -> filter
// ---------------------------------------------------------------------------
constexpr int8_t   PIN_AD9833_SCLK  = 10;  // SPI SCK
constexpr int8_t   PIN_AD9833_SDATA = 11;  // SPI MOSI (the AD9833 has no MISO)
// GPIO1 is shared with PIN_TEMP_B, which only the old NTC path uses; it's free
// while USE_TMP117 = true (checked by a static_assert at the end of this file).
constexpr int8_t   PIN_AD9833_FSYNC = 1;   // chip select, active low
constexpr uint32_t AD9833_MCLK_HZ   = 25000000;  // crystal on the module
constexpr uint32_t AD9833_SPI_HZ    = 1000000;   // well below the 40 MHz max; easy on breadboard wiring

// Excitation frequency limits from the design brief. The driver rejects
// anything outside this range (it does not clamp).
constexpr uint32_t EXC_MIN_HZ     = 1000;
constexpr uint32_t EXC_MAX_HZ     = 10000;
constexpr uint32_t EXC_DEFAULT_HZ = 5000;  // used until "freq" is given; output stays OFF at boot

// ---------------------------------------------------------------------------
// I²C bus: ADS1115 + 2x TMP117, all on the same two wires (Adafruit breakouts
// have their own pull-ups). These are the C6 core's default I²C pins.
// ---------------------------------------------------------------------------
constexpr int8_t   PIN_I2C_SDA = 23;
constexpr int8_t   PIN_I2C_SCL = 22;
constexpr uint32_t I2C_HZ      = 400000;  // fast mode; drop to 100000 if wires are long

// ADS1115 and TMP117 both default to 0x48, so two of them need address straps:
constexpr uint8_t ADDR_TMP117_COV = 0x48;  // covered site, ADD0 -> GND (default)
constexpr uint8_t ADDR_TMP117_REF = 0x49;  // reference site, ADD0 jumper -> V+
constexpr uint8_t ADDR_ADS1115    = 0x4B;  // ADDR pin -> SCL

// true = dashboard temperatures come from the TMP117s.
// false = the old simulated NTC path (SIMULATE_TEMPERATURE / PIN_TEMP_*).
constexpr bool USE_TMP117 = true;

// ---------------------------------------------------------------------------
// ADS1115 channels and settings
// ---------------------------------------------------------------------------
constexpr uint8_t ADC_CH_CURRENT = 0;  // A0: TIA -> demodulator envelope
constexpr uint8_t ADC_CH_VSENSE  = 1;  // A1: excitation-voltage envelope (hardware not built yet)
constexpr uint8_t ADC_CH_FSR     = 2;  // A2: FSR divider (FSR is on GPIO2 for now)
constexpr uint8_t ADC_CH_VMID    = 3;  // A3: mid-rail reference, ~1.65 V

// Full-scale range per channel. 4.096 V covers a 0-3.3 V swing; Vmid sits at
// ~1.65 V so 2.048 V gives it twice the resolution.
constexpr ads1115::Range ADC_RANGE_CURRENT = ads1115::Range::FS_4V096;
constexpr ads1115::Range ADC_RANGE_VSENSE  = ads1115::Range::FS_4V096;
constexpr ads1115::Range ADC_RANGE_FSR     = ads1115::Range::FS_4V096;
constexpr ads1115::Range ADC_RANGE_VMID    = ads1115::Range::FS_2V048;

constexpr ads1115::Rate ADC_RATE    = ads1115::Rate::SPS_128;  // ~7.8 ms per sample
constexpr uint8_t       ADC_SAMPLES = 8;                       // averaged per reading

// false until the V-sense (A1) path exists: G is then computed from the
// current channel alone, assuming a constant excitation amplitude.
constexpr bool VSENSE_ENABLED = false;

// The analog front end runs from 3.3 V: a signal this close to either rail is
// clipped by the op-amps even if the ADC itself isn't at full scale.
constexpr float ANALOG_SUPPLY_V = 3.3f;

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

// ---------------------------------------------------------------------------
// Pin-collision check. The NTC thermistors read PIN_TEMP_A/B as analog inputs;
// that would fight the AD9833 FSYNC output if they shared a pin. Fail the
// build instead of finding out on the bench.
// ---------------------------------------------------------------------------
static_assert(USE_TMP117 || (PIN_TEMP_A != PIN_AD9833_FSYNC && PIN_TEMP_B != PIN_AD9833_FSYNC),
              "NTC temperature pin collides with AD9833 FSYNC: move one of them");

}  // namespace cfg
