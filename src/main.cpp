// ESP32-C6 sensor dashboard: wiring and main loop.
//
// The sensor, data, web and Wi-Fi code lives in lib/ (one folder per concern).
// This file only creates the objects and connects them, so this is where you
// add your own logic.
#include <Arduino.h>
#include <esp_timer.h>
#include <esp_random.h>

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

static void excitationJson(char* json, size_t size) {
  snprintf(json, size, "{\"enabled\":%s,\"hz\":%lu,\"autoProbe\":%s}",
           dds.running() ? "true" : "false", (unsigned long)dds.frequency(),
           cli::autoProbeEnabled() ? "true" : "false");
}

#ifndef DASHBOARD_USB_ONLY
static void sendExcitationState() {
  char json[96];
  excitationJson(json, sizeof json);
  dashboard.server().sendHeader("Cache-Control", "no-store");
  dashboard.server().send(200, "application/json", json);
}

#endif

static uint64_t nowMs() { return esp_timer_get_time() / 1000; }
static uint32_t bootId, tareRevision;
static uint64_t probeMs[2];
static bool probeSaturated[2];
static uint64_t usbUntilMs;
static SemaphoreHandle_t forceMutex;

struct ForcePoint {
  uint64_t ms;
  float pct, mv;
  int raw;
};

constexpr size_t FORCE_CAPACITY = 1200;  // 24 s at 50 Hz [R6, R12]
static ForcePoint forceRing[FORCE_CAPACITY];
static uint32_t forceSeq = 0;
static FsrReading fastReading{};
static float slowMv = NAN;
static uint64_t fastMs;

static void acquireForce(void*) {
  for (;;) {
    const TickType_t start = xTaskGetTickCount();
    xSemaphoreTake(forceMutex, portMAX_DELAY);
    fastReading = fsr.read();
    fastMs = nowMs();
    forceRing[forceSeq % FORCE_CAPACITY] = {
      fastMs, fastReading.percent, fastReading.millivolts, fastReading.raw
    };
    ++forceSeq;
    xSemaphoreGive(forceMutex);
    // Skip missed slots rather than manufacturing evenly spaced samples.
    const TickType_t spent = xTaskGetTickCount() - start;
    const TickType_t period = pdMS_TO_TICKS(20);
    vTaskDelay(spent < period ? period - spent : 1);
  }
}

static bool tareForce() {
  xSemaphoreTake(forceMutex, portMAX_DELAY);
  const bool ok = fsr.tare();
  if (ok) {
    ++tareRevision;
    slowMv = fsr.params().zeroMv;
    fastMs = 0;
  }
  const float zero = fsr.params().zeroMv;
  xSemaphoreGive(forceMutex);
  Serial.printf("[fsr] tare %s (zero = %.0f mV)\n", ok ? "set" : "REJECTED, sensor pressed", zero);
  return ok;
}

static bool setExcitation(const String& mode) {
  if (mode == "on" && !adc.present()) return false;
  cli::setExcitation(mode == "on");
  return true;
}

// Array rows are [sequence, seconds, normalized signal, filtered mV, ADC counts].
static void appendForceRow(String& out, const ForcePoint& p, uint32_t seq, const char* separator) {
  char row[100];
  snprintf(row, sizeof row, "%s[%u,%.3f,%.2f,%.1f,%d]", separator, static_cast<unsigned>(seq),
           p.ms / 1000.0, p.pct, p.mv, p.raw);
  out += row;
}

static uint32_t forceEnd() {
  xSemaphoreTake(forceMutex, portMAX_DELAY);
  const uint32_t end = forceSeq;
  xSemaphoreGive(forceMutex);
  return end;
}

static bool copyForce(ForcePoint* points, uint32_t cursor, uint32_t count) {
  xSemaphoreTake(forceMutex, portMAX_DELAY);
  const bool retained = forceSeq - cursor <= FORCE_CAPACITY;
  if (retained) {
    for (uint32_t i = 0; i < count; ++i) points[i] = forceRing[(cursor + i) % FORCE_CAPACITY];
  }
  xSemaphoreGive(forceMutex);
  return retained;
}

#ifndef DASHBOARD_USB_ONLY
static void sendForce(uint32_t cursor) {
  const uint32_t end = forceEnd();
  const uint32_t available = min(end, static_cast<uint32_t>(FORCE_CAPACITY));
  if (cursor > end || end - cursor > available) cursor = end - available;
  const char* separator = "";
  dashboard.server().sendContent("[");
  while (cursor < end) {
    ForcePoint batch[32];
    const uint32_t count = min(end - cursor, uint32_t(32));
    if (!copyForce(batch, cursor, count)) break;
    String chunk;
    chunk.reserve(1536);
    for (uint32_t i = 0; i < count; ++i) {
      appendForceRow(chunk, batch[i], cursor + i + 1, separator);
      separator = ",";
    }
    dashboard.server().sendContent(chunk);
    cursor += count;
  }
  dashboard.server().sendContent("]");
  dashboard.server().sendContent("");
}
#endif

static uint32_t usbCursor;

static void sendUsbSample() {
  const uint32_t end = forceEnd();
  ForcePoint batch[64];
  const uint32_t count = min(end - usbCursor, uint32_t(64));
  const uint32_t start = end - count;
  if (!copyForce(batch, start, count)) return;
  char json[READING_JSON_SIZE];
  if (!toJson(latest, json, sizeof json)) return;
  String packet;
  if (!packet.reserve(3800)) return;
  packet = "\n{\"sample\":";
  packet += json;
  packet += ",\"simulated\":\"";
  packet += simulatedSensorList();
  packet += "\",\"fast\":[";
  uint32_t sent = start;
  for (uint32_t i = 0; i < count && batch[i].ms <= latest.timestampMs; ++i) {
    appendForceRow(packet, batch[i], start + i + 1, i ? "," : "");
    sent = start + i + 1;
  }
  packet += "]}\n";
  // Let acquisition and HTTP continue when the host stops draining CDC.
  if (Serial.availableForWrite() >= static_cast<int>(packet.length()) &&
      Serial.print(packet) == packet.length()) usbCursor = sent;
}

static bool usbCommand(const char* line, Stream& out) {
  if (strcmp(line, "@stream") == 0) {
    usbCursor = forceEnd();
    usbUntilMs = nowMs() + 5000;
    return true;
  }
  if (strcmp(line, "@keepalive") == 0) {
    if (usbUntilMs) usbUntilMs = nowMs() + 5000;
    return true;
  }
  unsigned id;
  char verb[16];
  if (sscanf(line, "@api %u %15s", &id, verb) != 2) return false;
  if (strcmp(verb, "tare") == 0) {
    const bool ok = tareForce();
    out.printf("{\"reply\":%u,\"code\":%d,\"data\":%s}\n", id, ok ? 200 : 409,
               ok ? "{\"ok\":true}" : "{\"error\":\"Release the sensor before taring.\"}");
  } else if (strcmp(verb, "on") == 0 || strcmp(verb, "off") == 0) {
    const bool ok = setExcitation(verb);
    char state[96];
    excitationJson(state, sizeof state);
    out.printf("{\"reply\":%u,\"code\":%d,\"data\":%s}\n", id, ok ? 200 : 409,
               ok ? state : "{\"error\":\"ADS1115 missing. Check I2C and restart.\"}");
  }
  return true;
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
    probeMs[0] = probeMs[1] = 0;
    probeSaturated[0] = probeSaturated[1] = false;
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
  probeMs[channel] = nowMs();
  probeSaturated[channel] = envelope.saturated || vmid.saturated;
  channel = 1 - channel;
  settling = false;
}

SensorReadings sampleSensors() {
  SensorReadings r;
  if (!cfg::USE_TMP117) xSemaphoreTake(forceMutex, portMAX_DELAY);
  for (int i = 0; i < 2; ++i) {
    r.temperatureC[i] = temps[i]->readCelsius();
    r.tempMs[i] = nowMs();
  }
  if (!cfg::USE_TMP117) xSemaphoreGive(forceMutex);
  xSemaphoreTake(forceMutex, portMAX_DELAY);
  if (fastMs) {
    const auto& p = fsr.params();
    // Preserve the original 2 Hz filter response for dashboard snapshots.
    slowMv = isnan(slowMv) ? fastReading.inputMv
                            : p.smoothing * slowMv + (1 - p.smoothing) * fastReading.inputMv;
    r.fsrPercent = constrain(100 * (slowMv - p.zeroMv) / (p.fullScaleMv - p.zeroMv), 0.0f, 100.0f);
    r.fsrMillivolts = slowMv;
    r.fsrRaw = fastReading.raw;
    r.fsrLevel = toString(fastReading.level);
    r.forceMs = fastMs;
    r.forceSaturated = fastReading.raw >= 4095;
  }
  xSemaphoreGive(forceMutex);
  r.timestampMs = nowMs();
  r.boot = bootId;
  r.tareRevision = tareRevision;
  r.excitationRevision = cli::excitationRevision();
  r.enabled = dds.running();
  r.autoProbe = cli::autoProbeEnabled();
  r.hz = dds.frequency();

  for (int i = 0; i < 2; ++i) {
    r.conductanceMillivolts[i] = latest.conductanceMillivolts[i];
    r.probeMs[i] = probeMs[i];
    r.saturated[i] = probeSaturated[i];
  }
  return r;
}

void setup() {
  // Safety first: put the AD9833 in RESET before anything else (including the
  // serial delay below), so no sine reaches the probes until "exc on".
  dds.begin();
  dds.setFrequency(cfg::EXC_DEFAULT_HZ);  // stored only; output stays off

#if ARDUINO_USB_MODE && ARDUINO_USB_CDC_ON_BOOT
  Serial.setTxBufferSize(4096);
#endif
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

  bootId = esp_random();
  forceMutex = xSemaphoreCreateMutex();
  configASSERT(forceMutex);
  const BaseType_t forceStarted = xTaskCreate(acquireForce, "fsr", 4096, nullptr, 2, nullptr);
  if (forceStarted != pdPASS) Serial.println("[fsr] acquisition task failed");

#ifndef DASHBOARD_USB_ONLY
  wifisetup::Config wc;
  wc.ssid = WIFI_SSID;
  wc.password = WIFI_PASSWORD;
  wc.apSsid = cfg::AP_SSID;
  wc.apPassword = AP_PASSWORD;
  wc.hostname = cfg::HOSTNAME;
  wc.timeoutMs = cfg::WIFI_CONNECT_TIMEOUT_MS;
  const wifisetup::Status ws = wifisetup::begin(wc);

  dashboard.setInfo("ESP32-C6 Sensors", simulated, cfg::SAMPLE_PERIOD_MS);
  dashboard.onTare(tareForce);
  dashboard.server().on("/api/fast", HTTP_GET, [] {
    auto& server = dashboard.server();
    uint32_t cursor = strtoul(server.arg("after").c_str(), nullptr, 10);
    server.sendHeader("Cache-Control", "no-store");
    server.setContentLength(CONTENT_LENGTH_UNKNOWN);
    server.send(200, "application/json", "");
    sendForce(cursor);
  });
  dashboard.server().on("/api/excitation", HTTP_GET, sendExcitationState);
  dashboard.server().on("/api/excitation", HTTP_PUT, [] {
    auto& server = dashboard.server();
    const String mode = server.arg("plain");
    if (mode != "on" && mode != "off") {
      server.send(400, "application/json", "{\"error\":\"Expected on or off.\"}");
      return;
    }
    if (!setExcitation(mode)) {
      server.send(409, "application/json", "{\"error\":\"ADS1115 missing. Check I2C and restart.\"}");
      return;
    }
    sendExcitationState();
  });
  dashboard.begin(INDEX_HTML, [] () -> const SensorReadings& { return latest; }, &history);
  Serial.printf("[web] dashboard at http://%s/\n", ws.ip.toString().c_str());
#endif

  latest = sampleSensors();
  history.push(latest);
}

void loop() {
#ifndef DASHBOARD_USB_ONLY
  dashboard.handleClient();
#endif
  cli::poll(Serial, usbCommand);
  sampleEnvelope();

  static uint32_t lastSample = 0;
  if (millis() - lastSample >= cfg::SAMPLE_PERIOD_MS) {
    lastSample = millis();
    latest = sampleSensors();
    history.push(latest);
    if (nowMs() < usbUntilMs && Serial) sendUsbSample();

    if (logFsr) {
      Serial.printf("raw=%4d  voltage=%4.0f mV  -> %s\n", latest.fsrRaw,
                    latest.fsrMillivolts, latest.fsrLevel);
    }

    // ---- Your code here: control logic, logging, alarms, etc. ----
    // e.g. if (latest.temperatureC[0] > 40) digitalWrite(FAN_PIN, HIGH);
  }
}
