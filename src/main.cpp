// ESP32-C6 sensor dashboard: wiring and main loop.
//
// The sensor, data, web and Wi-Fi code lives in lib/ (one folder per concern).
// This file only creates the objects and connects them, so this is where you
// add your own logic.
#include <Arduino.h>

#include <AD9833.h>
#include <ADS1115.h>
#include <AnalogIn.h>
#include <SPI.h>
#include <Tmp117.h>
#include <Wire.h>
#include <FsrSensor.h>
#include <SensorData.h>
#include <TemperatureSensor.h>
#include <WebDashboard.h>
#include <WifiSetup.h>

#include "cli.h"
#include "config.h"
#include "simulation.h"

// Credentials come from include/secrets.h, which is git-ignored.
// Without it the firmware still builds: no station Wi-Fi, AP with a default password.
#if __has_include("secrets.h")
#include "secrets.h"
#else
#warning "include/secrets.h not found: copy secrets.example.h and fill it in"
#endif
#ifndef WIFI_SSID
#define WIFI_SSID ""
#define WIFI_PASSWORD ""
#endif
#ifndef AP_PASSWORD
#define AP_PASSWORD "sensors123"  // public default; set your own in secrets.h
#endif

// web/index.html, embedded into flash by board_build.embed_txtfiles.
extern const char INDEX_HTML[] asm("_binary_web_index_html_start");

// ---- Excitation (AD9833 sine source) ---------------------------------------
ad9833::AD9833 dds(SPI, cfg::PIN_AD9833_SCLK, cfg::PIN_AD9833_SDATA, cfg::PIN_AD9833_FSYNC,
                   cfg::AD9833_MCLK_HZ, cfg::EXC_MIN_HZ, cfg::EXC_MAX_HZ, cfg::AD9833_SPI_HZ);
bool logFsr = cfg::LOG_FSR_TO_SERIAL;  // runtime copy, toggled by "fsrlog"

// ---- I²C sensors -------------------------------------------------------------
ads1115::ADS1115 adc(Wire, cfg::ADDR_ADS1115, cfg::ADC_RATE);
Tmp117 tmpCov(Wire, cfg::ADDR_TMP117_COV);
Tmp117 tmpRef(Wire, cfg::ADDR_TMP117_REF);

// ---- Sensors ---------------------------------------------------------------
// Both temperature implementations exist; cfg::USE_TMP117 picks which one the
// dashboard reads. Index 0 = covered site, 1 = reference site.
NtcThermistor tempA(cfg::PIN_TEMP_A, cfg::ntcParams(), cfg::ADC_OVERSAMPLE);
NtcThermistor tempB(cfg::PIN_TEMP_B, cfg::ntcParams(), cfg::ADC_OVERSAMPLE);
TemperatureSensor* temps[2] = {
    cfg::USE_TMP117 ? static_cast<TemperatureSensor*>(&tmpCov) : &tempA,
    cfg::USE_TMP117 ? static_cast<TemperatureSensor*>(&tmpRef) : &tempB};

FsrSensor fsr(cfg::PIN_FSR, cfg::fsrParams(), cfg::ADC_OVERSAMPLE);

// ---- Data + web ------------------------------------------------------------
SensorReadings latest;
ReadingHistory history(cfg::HISTORY_SAMPLES);
WebDashboard dashboard(80);

static void sendExcitationState() {
  char json[96];
  snprintf(json, sizeof json, "{\"enabled\":%s,\"hz\":%lu,\"autoProbe\":%s}",
           dds.running() ? "true" : "false", (unsigned long)dds.frequency(),
           cli::autoProbeEnabled() ? "true" : "false");
  dashboard.server().sendHeader("Cache-Control", "no-store");
  dashboard.server().send(200, "application/json", json);
}

static void sampleEnvelope() {
  static bool settling = false;
  static uint8_t channel = 0;
  static uint32_t selectedAt = 0;
  static uint32_t revision = 0;
  const uint32_t currentRevision = cli::excitationRevision();
  const bool enabled = dds.running() && adc.present() && cli::autoProbeEnabled();

  if (!enabled || revision != currentRevision) {
    latest.conductanceMillivolts[0] = NAN;
    latest.conductanceMillivolts[1] = NAN;
    settling = false;
    channel = 0;
    revision = currentRevision;
  }
  if (!enabled) return;

  if (!settling) {
    digitalWrite(cfg::PIN_MUX_S0, channel == 0 ? LOW : HIGH);
    selectedAt = millis();
    settling = true;
    return;
  }
  if (millis() - selectedAt < cfg::MUX_SETTLE_MS) return;

  const auto envelope = adc.read(cfg::ADC_CH_CURRENT, cfg::ADC_RANGE_CURRENT, cfg::ADC_SAMPLES);
  const auto vmid = adc.read(cfg::ADC_CH_VMID, cfg::ADC_RANGE_VMID, cfg::ADC_SAMPLES);
  if (!envelope.ok || !vmid.ok) {
    dds.stop();
    latest.conductanceMillivolts[0] = NAN;
    latest.conductanceMillivolts[1] = NAN;
    Serial.println("[web] ADS1115 read failed on I2C -> excitation stopped");
    return;
  }

  latest.conductanceMillivolts[channel] = envelope.saturated || vmid.saturated
      ? NAN : 1000.0f * (envelope.volts - vmid.volts);
  channel = 1 - channel;
  settling = false;
}

SensorReadings sampleSensors() {
  SensorReadings r;
  r.timestampMs = millis();
  for (int i = 0; i < 2; ++i) r.temperatureC[i] = temps[i]->readCelsius();

  const FsrReading f = fsr.read();
  r.fsrPercent = f.percent;
  r.fsrMillivolts = f.millivolts;
  r.fsrRaw = f.raw;
  r.fsrLevel = toString(f.level);

  for (int i = 0; i < 2; ++i) {
    r.conductanceMillivolts[i] = latest.conductanceMillivolts[i];
  }
  return r;
}

void setup() {
  // Safety first: put the AD9833 in RESET before anything else (including the
  // serial delay below), so no sine reaches the probes until "exc on".
  dds.begin();
  dds.setFrequency(cfg::EXC_DEFAULT_HZ);  // stored only; output stays off

  Serial.begin(115200);
  delay(200);
  Serial.println("\n[boot] ESP32-C6 sensor dashboard");
  Serial.printf("[boot] AD9833 in reset (excitation OFF), f = %lu Hz. Type 'help'.\n",
                (unsigned long)dds.frequency());

  // I²C bus + sensors. A missing device is reported, not fatal: the parts are
  // added one stage at a time, and the rest of the firmware keeps working.
  Wire.begin(cfg::PIN_I2C_SDA, cfg::PIN_I2C_SCL, cfg::I2C_HZ);
  Serial.println("[boot] I2C scan:");
  cli::scanI2c(Wire, Serial);
  adc.begin();
  tmpCov.begin();
  tmpRef.begin();
  Serial.printf("[boot] ADS1115 %s, TMP117 covered %s, TMP117 reference %s\n",
                adc.present() ? "ok" : "MISSING", tmpCov.present() ? "ok" : "MISSING",
                tmpRef.present() ? "ok" : "MISSING");

  cli::Context cc;
  cc.dds = &dds;
  cc.adc = &adc;
  cc.tmpCov = &tmpCov;
  cc.tmpRef = &tmpRef;
  cc.wire = &Wire;
  cc.logFsr = &logFsr;
  cli::begin(cc);

  analog::begin();
  const char* simulated = simulatedSensorList();
  if (simulated[0]) {
    analog::setSimulator(simulateMillivolts);  // non-simulated pins still read the ADC
    Serial.printf("[boot] SIMULATED: %s (cfg::SIMULATE_* in config.h)\n", simulated);
  }
  if (!cfg::USE_TMP117) for (auto* t : temps) t->begin();  // TMP117s were started above

  wifisetup::Config wc;
  wc.ssid = WIFI_SSID;
  wc.password = WIFI_PASSWORD;
  wc.apSsid = cfg::AP_SSID;
  wc.apPassword = AP_PASSWORD;
  wc.hostname = cfg::HOSTNAME;
  wc.timeoutMs = cfg::WIFI_CONNECT_TIMEOUT_MS;
  const wifisetup::Status ws = wifisetup::begin(wc);

  dashboard.setInfo("ESP32-C6 Sensors", simulated, cfg::SAMPLE_PERIOD_MS);
  dashboard.onTare([] {
    const bool ok = fsr.tare();
    Serial.printf("[fsr] tare %s (zero = %.0f mV)\n", ok ? "set" : "REJECTED, sensor pressed",
                  fsr.params().zeroMv);
    return ok;
  });
  dashboard.server().on("/api/excitation", HTTP_GET, sendExcitationState);
  dashboard.server().on("/api/excitation", HTTP_PUT, [] {
    auto& server = dashboard.server();
    const String mode = server.arg("plain");
    if (mode != "on" && mode != "off") {
      server.send(400, "application/json", "{\"error\":\"Expected on or off.\"}");
      return;
    }
    if (mode == "on" && !adc.present()) {
      server.send(409, "application/json", "{\"error\":\"ADS1115 missing. Check I2C and restart.\"}");
      return;
    }
    cli::setExcitation(mode == "on");
    sendExcitationState();
  });
  dashboard.begin(INDEX_HTML, [] () -> const SensorReadings& { return latest; }, &history);
  Serial.printf("[web] dashboard at http://%s/\n", ws.ip.toString().c_str());

  latest = sampleSensors();
  history.push(latest);
}

void loop() {
  dashboard.handleClient();
  cli::poll(Serial);
  sampleEnvelope();

  static uint32_t lastSample = 0;
  if (millis() - lastSample >= cfg::SAMPLE_PERIOD_MS) {
    lastSample = millis();
    latest = sampleSensors();
    history.push(latest);

    if (logFsr) {
      Serial.printf("raw=%4d  voltage=%4.0f mV  -> %s\n", latest.fsrRaw,
                    latest.fsrMillivolts, latest.fsrLevel);
    }

    // ---- Your code here: control logic, logging, alarms, etc. ----
    // e.g. if (latest.temperatureC[0] > 40) digitalWrite(FAN_PIN, HIGH);
  }
}
