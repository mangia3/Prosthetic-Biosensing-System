# Firmware brief: dual-probe skin conductance monitor (ESP32-C6)

## What this project is

A student biomedical-instrumentation prototype that monitors moisture build-up under a
prosthetic liner. Two identical skin-conductance probes are used:

- **Covered probe**: under a liner section, where moisture accumulates.
- **Reference probe**: on nearby uncovered skin.

The hypothesis is that tracking each probe's change from its own starting value, and then
subtracting reference from covered, separates *local* moisture under the liner from changes
shared by both sites (general sweating, room temperature). Temperature and contact pressure
are logged alongside for context.

Each probe is a **two-electrode concentric** design (inner disc = drive, outer ring = return),
based on Hamed et al. 2012. Conductance is measured with a small AC sine excitation
(1–10 kHz, ~100 mV peak at the skin, hardware-limited to ≤10 µA).

The firmware runs on an **ESP32-C6**. It controls the signal source and probe switch, reads the
sensors, computes conductance and the covered-vs-reference comparison, and streams data over
**BLE** (plus USB serial for bench work).

## Signal chain (hardware, for context)

```
AD9833 (DDS sine) -> reconstruction LPF -> amplitude divider/buffer -> DC-block cap -> 10k current limit
   -> analog mux (CD74HC4052) -> covered OR reference probe -> TIA (current->voltage)
   -> bandpass -> precision rectifier/envelope -> ADS1115 (16-bit ADC) -> ESP32-C6
```

- All analog circuitry runs on a single 3.3 V supply, centred on a mid-rail reference
  **Vmid ≈ 1.65 V**. The demodulated outputs are DC voltages referenced to Vmid, so the firmware
  should measure Vmid and subtract it.
- The hardware sets excitation amplitude and the current limit. **The firmware is not a safety
  element**, but it must not do anything that defeats the hardware design (see Safety).
- Power is battery-only (3×AA). Body-connected tests never use USB power.

## Hardware the firmware talks to

| Device | Interface | Notes |
|---|---|---|
| AD9833 DDS module (25 MHz MCLK) | SPI, **mode 2** (CPOL=1, CPHA=0), 16-bit words, FSYNC = chip select (active low) | Sine generator. Already wired and verified on a scope. |
| CD74HC4052E dual 4:1 analog mux | 2 GPIO select lines (A, B) + optional INH (active high = all channels off) | Switches drive + return lines together. Channel 0 = covered probe, channel 1 = reference probe, channels 2–3 = calibration resistors (optional, see below). |
| ADS1115 16-bit ADC (Adafruit breakout) | I²C | See channel map below. |
| TMP117 temperature sensor ×2 (Adafruit breakouts) | I²C | One at each probe site. |
| FSR 402 force-sensitive resistor | via ADS1115 channel (resistor divider) | Relative contact pressure only (not accurate in absolute terms). |
| Alert LED | GPIO | Lights when a temperature/pressure threshold is exceeded. |
| TIA gain select (optional, later) | 1–2 GPIO | Switches TIA feedback resistor (e.g. 100 kΩ / 1 MΩ). Design for it, default to a single fixed gain. |

### I²C addresses (must not collide)

ADS1115 and TMP117 both default to 0x48. Planned assignment:

| Device | Address | Strap |
|---|---|---|
| TMP117, covered site | 0x48 | default |
| TMP117, reference site | 0x49 | ADD0 jumper -> V+ |
| ADS1115 | 0x4B | ADDR -> SCL |

Make addresses configurable constants, and run an I²C scan at boot that reports what was found.

### ADS1115 channel map

| Channel | Signal |
|---|---|
| A0 | Current-channel envelope (TIA -> demodulator output) |
| A1 | Excitation-voltage envelope (V-sense path) — **hardware not finalised yet**; firmware should support it but allow running without it |
| A2 | FSR divider |
| A3 | Vmid (offset reference) |

Use single-ended reads, programmable gain chosen per channel (configurable), and a data rate
around 128–250 SPS. Average N readings per measurement (configurable).

### Pin assignments

**Not decided yet.** Put every pin in one `config.h` (or equivalent) with clear placeholder
names. Ask the user for the board model (it is an ESP32-C6 dev board) and the actual pins
before finalising. Avoid ESP32-C6 strapping pins and pins used for USB.

## AD9833 control (reference)

- Frequency word = `round(f_out × 2^28 / 25,000,000)`. Example: 5 kHz -> 53687.
- Write sequence to start a sine:
  1. `0x2100` — control: B28 = 1, RESET = 1 (output held at mid-scale)
  2. `0x4000 | (word & 0x3FFF)` — FREQ0 low 14 bits
  3. `0x4000 | ((word >> 14) & 0x3FFF)` — FREQ0 high 14 bits
  4. `0xC000` — PHASE0 = 0
  5. `0x2000` — exit reset, sine output running
- To stop excitation: write `0x2100` (reset) or use the SLEEP bits.
- Allowed frequency range: **1,000–10,000 Hz**. Reject values outside this range.
- Write the register driver directly (about 20 lines); no library needed. It should be easy to
  explain in a report.

## What the firmware must do

### Measurement cycle (repeats continuously while streaming)

For each probe in turn (covered, then reference):

1. Set the mux to that probe.
2. Wait a settling time (configurable, start with ~100 ms; the demodulator's RC filter sets this).
3. Read A0 (current), A1 (voltage, if enabled) and A3 (Vmid); average N samples each.
4. Compute `I_env = A0 - Vmid` and `V_env = A1 - Vmid`.
5. Compute conductance:
   - With the V-sense channel: `G = k × I_env / V_env`.
   - Without it: `G = k × I_env`, assuming a fixed excitation.
   - `k` (and an optional offset) come from calibration.

Then, once per cycle:

6. Read both TMP117s and the FSR (A2).
7. Compute the per-probe change from baseline: `dG_cov = G_cov - G_cov_baseline`, likewise for
   the reference probe.
8. Compute the comparison metric: `dG_diff = dG_cov - dG_ref`.
9. Check the temperature and pressure thresholds and set the alert LED.
10. Emit one record (see Data format).

Target cycle rate: roughly 1–2 Hz total. Make it configurable.

### Baseline

- On a "baseline" command (or automatically at stream start), average G for each probe over a
  configurable window (default 30 s) and store it as that probe's baseline.
- Also store baseline temperatures.
- Records before the baseline is complete are flagged as such.

### Calibration

- Calibration uses known resistors in place of the skin (bench only).
- Command: `cal <ohms>`. Measure the current mux channel with a known resistor connected, and
  store the point (expected G = 1/R vs. measured raw value).
- Support at least 2 points; fit gain and offset by least squares. Store them in NVS
  (Preferences) so they survive reboot.
- Keep a separate calibration per probe path (covered / reference) and per TIA gain setting,
  since the paths may differ slightly.
- If mux channels 2–3 are wired to on-board calibration resistors, support a `selfcheck`
  command that measures them and reports % error.

### Thresholds and alert

- Configurable thresholds for temperature (°C, either site) and FSR (raw or %).
- These are **experimental** thresholds, not clinical limits. Say so in comments.
- The alert LED turns on while any threshold is exceeded. Include the flag bits in every record.

## Interfaces

### USB serial (bench use)

Line-based commands, 115200 baud, human-readable replies. At minimum:

| Command | Action |
|---|---|
| `help` | List commands |
| `freq <Hz>` | Set excitation frequency (1000–10000) |
| `exc on` / `exc off` | Start/stop the AD9833 output |
| `probe cov` / `probe ref` / `probe <0-3>` | Select a mux channel manually |
| `read` | One measurement on the current probe, raw and computed values |
| `stream on` / `stream off` | Start/stop the continuous measurement cycle |
| `baseline` | Restart baseline capture |
| `cal <ohms>` / `cal fit` / `cal clear` / `cal show` | Calibration workflow |
| `sweep <start> <stop> <step>` | Frequency sweep on the current probe; prints a G vs. f table (used to choose the operating frequency) |
| `scan` | I²C scan |
| `status` | Config, calibration, baseline, sensor health |

### BLE

- Use NimBLE (lighter than Bluedroid; supports ESP32-C6).
- One custom GATT service with:
  - a **notify** characteristic for data records;
  - a **write** characteristic that accepts the same text commands as serial.
- Advertise a recognisable name, for example `SkinMonitor`.
- A phone app (e.g. nRF Connect) or a small Python script using `bleak` on a laptop should be
  able to receive and log the data. Include that Python logger script (save to CSV with a
  timestamp).

### Data format

One record per cycle. Use CSV text (easy to log and debug), the same on serial and BLE:

```
t_ms,G_cov,G_ref,dG_cov,dG_ref,dG_diff,T_cov,T_ref,FSR,f_Hz,flags
```

- G in µS. T in °C. FSR raw counts or % (state which).
- `flags` is a bitfield: baseline not ready, temperature alert, pressure alert, ADC saturated,
  sensor missing.
- Keep each record inside one BLE notification (negotiate a larger MTU; fall back to splitting
  if needed).

## Safety-related firmware rules

- At boot, put the AD9833 in reset (no output) and set the mux INH high (all probes
  disconnected) until excitation is explicitly started.
- Never allow a frequency outside 1–10 kHz.
- On any fatal error (I²C failure, watchdog), stop excitation and disconnect the mux.
- Detect ADC saturation (readings near full scale) and flag it rather than silently clipping.
- The firmware must not add DC to the electrodes or bypass hardware limits. It doesn't control
  the amplitude; leave it that way.

## Code expectations

- Framework: Arduino on the official arduino-esp32 core 3.x (which supports the ESP32-C6), or
  ESP-IDF if there is a clear reason. Confirm with the user before choosing.
- Keep it modular: `ad9833`, `mux`, `adc`, `temp`, `measure` (math), `cal`, `ble`, `cli`,
  `config.h`.
- Keep the conductance and baseline math in pure functions with no hardware calls, so they can
  be unit-tested on a PC.
- No blocking delays inside the BLE callbacks.
- Comment the reasoning (why), not just the mechanics. A student team will read this code and
  describe it in a report.

## Build order (matches the hardware build)

The hardware is built and tested one stage at a time, so write the firmware in the same order
and keep each milestone runnable:

1. **Now:** AD9833 driver + serial `freq`, `exc on/off`. Hardware for this is done and verified.
2. ADS1115 reads (raw and Vmid-referenced) + `read`.
3. Mux control + `probe` + calibration commands.
4. TMP117 ×2 + FSR + `scan`.
5. Measurement cycle + baseline + ΔG + CSV stream over serial.
6. BLE service + Python logger.
7. Thresholds, alert LED, frequency sweep, self-check.

## Open questions to ask the user

- Exact ESP32-C6 board model and pin assignments.
- Whether the V-sense (A1) path exists yet.
- Whether mux channels 2–3 are wired to calibration resistors.
- The TIA gain(s) actually fitted and whether gain switching is wired.
- Preferred framework (Arduino IDE vs. PlatformIO vs. ESP-IDF).
