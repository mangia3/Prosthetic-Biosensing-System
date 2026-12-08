#include "cli.h"
#include <Measure.h>
#include "config.h"
#include <stdlib.h>
#include <string.h>
#include <strings.h>

namespace cli {

static Context s_ctx;
static bool autoProbe = true;
static uint32_t excitationChanges = 0;

bool autoProbeEnabled() { return autoProbe; }
uint32_t excitationRevision() { return excitationChanges; }

void setExcitation(bool enabled) {
  if (enabled) s_ctx.dds->start();
  else s_ctx.dds->stop();
  ++excitationChanges;
}

void begin(const Context& ctx) {
  s_ctx = ctx;
  pinMode(cfg::PIN_MUX_S0, OUTPUT);
  digitalWrite(cfg::PIN_MUX_S0, LOW);
}

// ---- Helpers ---------------------------------------------------------------

// Parse a whole-number argument. Rejects empty strings, trailing junk ("5k")
// and negatives, so a typo never turns into some other frequency.
static bool parseUint(const char* s, uint32_t& out) {
  if (!s || !*s || *s == '-') return false;
  char* end = nullptr;
  const unsigned long v = strtoul(s, &end, 10);
  if (*end != '\0') return false;
  out = static_cast<uint32_t>(v);
  return true;
}

static void printExcitation(Print& out) {
  const ad9833::AD9833& d = *s_ctx.dds;
  out.printf("excitation %s, f = %lu Hz (actual %.2f Hz, word %lu)\n",
             d.running() ? "ON" : "OFF", (unsigned long)d.frequency(),
             d.actualFrequency(), (unsigned long)d.word());
}

// ---- Commands --------------------------------------------------------------

static void cmdHelp(Print& out) {
  out.println(
      "commands:\n"
      "  help               this list\n"
      "  freq <Hz>          set excitation frequency (1000-10000)\n"
      "  exc on | exc off   start / stop the AD9833 sine output\n"
      "  status             show excitation state\n"
      "  probe cov | ref | auto  select a mux path or resume dashboard switching\n"
      "  read               one ADC measurement: A0-A3 volts, I_env, raw signal\n"
      "  temp               read both TMP117s\n"
      "  scan               list devices on the I2C bus\n"
      "  fsrlog on | off    periodic FSR print (dashboard loop)");
}

// ---- I²C / sensors ---------------------------------------------------------

static const char* deviceName(uint8_t addr) {
  if (addr == cfg::ADDR_ADS1115) return "ADS1115";
  if (addr == cfg::ADDR_TMP117_COV) return "TMP117 covered";
  if (addr == cfg::ADDR_TMP117_REF) return "TMP117 reference";
  return "unexpected";
}

void scanI2c(TwoWire& wire, Print& out) {
  int found = 0;
  // 0x08-0x77: addresses outside this range are reserved by the I²C spec.
  for (uint8_t a = 0x08; a <= 0x77; ++a) {
    wire.beginTransmission(a);
    if (wire.endTransmission() == 0) {
      out.printf("  0x%02X  %s\n", a, deviceName(a));
      ++found;
    }
  }
  if (!found) out.println("  no I2C devices found (check SDA/SCL wiring and 3V3/GND)");
  // Point out anything expected that didn't answer.
  const uint8_t expected[] = {cfg::ADDR_ADS1115, cfg::ADDR_TMP117_COV, cfg::ADDR_TMP117_REF};
  for (uint8_t a : expected) {
    wire.beginTransmission(a);
    if (wire.endTransmission() != 0) out.printf("  missing: %s at 0x%02X\n", deviceName(a), a);
  }
}

// Safety rule from the design brief: a sensor that was working and then fails
// on the bus is treated as fatal, so excitation is switched off.
static void sensorFailure(const char* what, Print& out) {
  if (s_ctx.dds->running()) s_ctx.dds->stop();
  out.printf("error: %s read failed on I2C -> excitation stopped\n", what);
}

// A signal channel is "saturated" if the ADC clipped, or if the signal sits at
// a supply rail (the op-amps clip there before the ADC would notice).
static bool clipped(const ads1115::Reading& r, ads1115::Range range) {
  const float fs = ads1115::fullScaleVolts(range);
  const float limit = fs < cfg::ANALOG_SUPPLY_V ? fs : cfg::ANALOG_SUPPLY_V;
  return r.saturated || measure::nearFullScale(r.volts, limit);
}

static void printChannel(Print& out, const char* label, const ads1115::Reading& r,
                         ads1115::Range range, bool checkClip) {
  out.printf("  %-11s %7.4f V  (%6d counts, range %s)%s\n", label, r.volts, r.counts,
             ads1115::toString(range), checkClip && clipped(r, range) ? "  SATURATED" : "");
}

static void cmdRead(Print& out) {
  ads1115::ADS1115& adc = *s_ctx.adc;
  if (!adc.present()) {
    out.printf("ADS1115 not found at 0x%02X (try 'scan')\n", adc.address());
    return;
  }
  const uint8_t n = cfg::ADC_SAMPLES;
  const auto a0 = adc.read(cfg::ADC_CH_CURRENT, cfg::ADC_RANGE_CURRENT, n);
  const auto a2 = adc.read(cfg::ADC_CH_FSR, cfg::ADC_RANGE_FSR, n);
  const auto a3 = adc.read(cfg::ADC_CH_VMID, cfg::ADC_RANGE_VMID, n);
  ads1115::Reading a1;
  if (cfg::VSENSE_ENABLED) a1 = adc.read(cfg::ADC_CH_VSENSE, cfg::ADC_RANGE_VSENSE, n);
  if (!a0.ok || !a2.ok || !a3.ok || (cfg::VSENSE_ENABLED && !a1.ok)) {
    sensorFailure("ADS1115", out);
    return;
  }

  out.printf("ADS1115, %u samples each at %u SPS, excitation %s %lu Hz\n", n,
             ads1115::samplesPerSecond(adc.rate()), s_ctx.dds->running() ? "ON" : "OFF",
             (unsigned long)s_ctx.dds->frequency());
  printChannel(out, "A0 current", a0, cfg::ADC_RANGE_CURRENT, true);
  if (cfg::VSENSE_ENABLED) printChannel(out, "A1 v-sense", a1, cfg::ADC_RANGE_VSENSE, true);
  else out.println("  A1 v-sense  disabled (cfg::VSENSE_ENABLED = false)");
  printChannel(out, "A2 FSR", a2, cfg::ADC_RANGE_FSR, false);
  printChannel(out, "A3 Vmid", a3, cfg::ADC_RANGE_VMID, false);

  // Demodulated outputs are DC levels centred on Vmid, so subtract the measured
  // Vmid instead of assuming exactly 1.65 V.
  const float iEnv = a0.volts - a3.volts;
  const float vEnv = cfg::VSENSE_ENABLED ? a1.volts - a3.volts : NAN;
  const float raw = measure::rawSignal(iEnv, vEnv, cfg::VSENSE_ENABLED);
  out.printf("  I_env = %+.4f V", iEnv);
  if (cfg::VSENSE_ENABLED) out.printf("   V_env = %+.4f V", vEnv);
  out.printf("\n  raw   = %.5f %s\n", raw,
             cfg::VSENSE_ENABLED ? "(I_env / V_env)" : "(I_env; no V-sense, assumes fixed excitation)");
  out.println("  G     = not calibrated yet (calibration comes with the mux milestone)");
}

static void printTemp(Print& out, const char* label, Tmp117& t) {
  if (!t.present()) { out.printf("  %-10s not found at 0x%02X\n", label, t.address()); return; }
  const float c = t.readCelsius();
  if (isnan(c)) out.printf("  %-10s no reading yet (first conversion takes ~1 s)\n", label);
  else out.printf("  %-10s %.3f C\n", label, c);
}

static void cmdTemp(Print& out) {
  printTemp(out, "covered", *s_ctx.tmpCov);
  printTemp(out, "reference", *s_ctx.tmpRef);
}

static void cmdFreq(const char* arg, Print& out) {
  ad9833::AD9833& d = *s_ctx.dds;
  uint32_t hz;
  if (!parseUint(arg, hz)) {
    out.printf("usage: freq <Hz>  (whole number, %lu-%lu)\n",
               (unsigned long)d.minHz(), (unsigned long)d.maxHz());
    return;
  }
  // The driver enforces the range too; checking here gives a clearer message.
  if (!d.setFrequency(hz)) {
    out.printf("error: %lu Hz is outside the allowed %lu-%lu Hz, not changed\n",
               (unsigned long)hz, (unsigned long)d.minHz(), (unsigned long)d.maxHz());
    return;
  }
  ++excitationChanges;
  printExcitation(out);
}

static void cmdExc(const char* arg, Print& out) {
  if (arg && strcasecmp(arg, "on") == 0) {
    setExcitation(true);
  } else if (arg && strcasecmp(arg, "off") == 0) {
    setExcitation(false);
  } else {
    out.println("usage: exc on | exc off");
    return;
  }
  printExcitation(out);
}

static void cmdFsrLog(const char* arg, Print& out) {
  if (arg && strcasecmp(arg, "on") == 0) *s_ctx.logFsr = true;
  else if (arg && strcasecmp(arg, "off") == 0) *s_ctx.logFsr = false;
  else { out.println("usage: fsrlog on | fsrlog off"); return; }
  out.printf("fsr log %s\n", *s_ctx.logFsr ? "on" : "off");
}

// ---- Dispatch --------------------------------------------------------------

static void cmdProbe(const char* arg, Print& out) {
  if (arg && strcasecmp(arg, "cov") == 0) {
    autoProbe = false;
    digitalWrite(cfg::PIN_MUX_S0, LOW);
    out.println("probe covered (S0 LOW)");
  } else if (arg && strcasecmp(arg, "ref") == 0) {
    autoProbe = false;
    digitalWrite(cfg::PIN_MUX_S0, HIGH);
    out.println("probe reference (S0 HIGH)");
  } else if (arg && strcasecmp(arg, "auto") == 0) {
    autoProbe = true;
    out.println("probe auto (dashboard switching when excitation is on)");
  } else {
    out.println("usage: probe cov | probe ref | probe auto");
    return;
  }
  ++excitationChanges;
}

void execute(const char* line, Print& out) {
  // Work on a copy: strtok_r writes '\0's into the buffer.
  char buf[96];
  strncpy(buf, line, sizeof(buf) - 1);
  buf[sizeof(buf) - 1] = '\0';

  char* save = nullptr;
  const char* cmd = strtok_r(buf, " \t", &save);
  if (!cmd) return;  // blank line
  const char* arg = strtok_r(nullptr, " \t", &save);

  if (strcasecmp(cmd, "help") == 0 || strcmp(cmd, "?") == 0) cmdHelp(out);
  else if (strcasecmp(cmd, "freq") == 0)   cmdFreq(arg, out);
  else if (strcasecmp(cmd, "exc") == 0)    cmdExc(arg, out);
  else if (strcasecmp(cmd, "status") == 0) printExcitation(out);
  else if (strcasecmp(cmd, "probe") == 0) cmdProbe(arg, out);
  else if (strcasecmp(cmd, "read") == 0)   cmdRead(out);
  else if (strcasecmp(cmd, "temp") == 0)   cmdTemp(out);
  else if (strcasecmp(cmd, "scan") == 0)   scanI2c(*s_ctx.wire, out);
  else if (strcasecmp(cmd, "fsrlog") == 0) cmdFsrLog(arg, out);
  else out.printf("unknown command '%s' (type 'help')\n", cmd);
}

void poll(Stream& in, CommandHandler handler) {
  // Characters arrive a few at a time; collect them until end of line.
  // Static so a partial line survives between loop() calls.
  static char line[96];
  static size_t len = 0;
  static bool overflow = false;

  while (in.available() > 0) {
    const char c = static_cast<char>(in.read());
    if (c == '\r' || c == '\n') {
      // Terminals send \r, \n or \r\n; an empty "line" from \r\n is ignored.
      if (overflow) {
        in.println("error: line too long, ignored");
      } else if (len > 0) {
        line[len] = '\0';
        if (!handler || !handler(line, in)) {
          in.printf("> %s\n", line);
          execute(line, in);
        }
      }
      len = 0;
      overflow = false;
    } else if (len < sizeof(line) - 1) {
      line[len++] = c;
    } else {
      overflow = true;  // drop the rest; never run a truncated command
    }
  }
}

}  // namespace cli
