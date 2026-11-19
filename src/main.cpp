// ESP32-C6 sensor dashboard: wiring and main loop.
//
// The sensor, data, web and Wi-Fi code lives in lib/ (one folder per concern).
// This file only creates the objects and connects them, so this is where you
// add your own logic.
#include <Arduino.h>

#include <AnalogIn.h>
#include <ConductanceSensor.h>
#include <FsrSensor.h>
#include <SensorData.h>
#include <TemperatureSensor.h>
#include <WebDashboard.h>
#include <WifiSetup.h>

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

// ---- Sensors ---------------------------------------------------------------
// To use a different temperature part, implement TemperatureSensor and swap here.
NtcThermistor tempA(cfg::PIN_TEMP_A, cfg::ntcParams(), cfg::ADC_OVERSAMPLE);
NtcThermistor tempB(cfg::PIN_TEMP_B, cfg::ntcParams(), cfg::ADC_OVERSAMPLE);
TemperatureSensor* temps[2] = {&tempA, &tempB};

FsrSensor fsr(cfg::PIN_FSR, cfg::fsrParams(), cfg::ADC_OVERSAMPLE);

ConductanceSensor cond1(cfg::PIN_CONDUCTANCE_1, cfg::conductanceParams(), cfg::ADC_OVERSAMPLE);
ConductanceSensor cond2(cfg::PIN_CONDUCTANCE_2, cfg::conductanceParams(), cfg::ADC_OVERSAMPLE);
ConductanceSensor* conds[2] = {&cond1, &cond2};

// ---- Data + web ------------------------------------------------------------
SensorReadings latest;
ReadingHistory history(cfg::HISTORY_SAMPLES);
WebDashboard dashboard(80);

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
    const ConductanceReading c = conds[i]->read();
    r.conductanceMillivolts[i] = c.millivolts;
    r.conductanceMicrosiemens[i] = c.microsiemens;
  }
  return r;
}

void setup() {
  Serial.begin(115200);
  delay(200);
  Serial.println("\n[boot] ESP32-C6 sensor dashboard");

  analog::begin();
  const char* simulated = simulatedSensorList();
  if (simulated[0]) {
    analog::setSimulator(simulateMillivolts);  // non-simulated pins still read the ADC
    Serial.printf("[boot] SIMULATED: %s (cfg::SIMULATE_* in config.h)\n", simulated);
  }
  for (auto* t : temps) t->begin();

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
  dashboard.begin(INDEX_HTML, [] () -> const SensorReadings& { return latest; }, &history);
  Serial.printf("[web] dashboard at http://%s/\n", ws.ip.toString().c_str());

  latest = sampleSensors();
  history.push(latest);
}

void loop() {
  dashboard.handleClient();

  static uint32_t lastSample = 0;
  if (millis() - lastSample >= cfg::SAMPLE_PERIOD_MS) {
    lastSample = millis();
    latest = sampleSensors();
    history.push(latest);

    if (cfg::LOG_FSR_TO_SERIAL) {
      Serial.printf("raw=%4d  voltage=%4.0f mV  -> %s\n", latest.fsrRaw,
                    latest.fsrMillivolts, latest.fsrLevel);
    }

    // ---- Your code here: control logic, logging, alarms, etc. ----
    // e.g. if (latest.temperatureC[0] > 40) digitalWrite(FAN_PIN, HIGH);
  }
}
