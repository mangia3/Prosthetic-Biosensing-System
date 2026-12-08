# ESP32-C6 Prosthetic Microclimate Monitor

## Project motivation

Heat, moisture, and repeated contact loading can build up inside a prosthetic socket. This prototype makes those changes visible during wear and recovery.

## Dashboard and monitoring capabilities

- **Live views over USB or Wi-Fi** with a white dashboard, autoscaling charts, separate excitation controls, and a warning banner that stays visible while scrolling. Simulated data is clearly labeled.
- **Personalized warnings** compare moisture-sensitive electrode response, temperature, and relative contact loading against a fitted baseline.
- **Live forecasts** fit the latest 20 seconds of paired measurements after a one-minute warm-up. The projection continues above threshold and through marked recovery while readings remain valid.
- **Exposure and loading trends** track time above threshold, concurrent wet-loading exposure, local loading cycles, and which cycles occurred during elevated moisture.
- **Recovery and export** show how far heat and moisture have returned toward baseline, including observed half-return time, and save session measurements and events as CSV.

## Hardware overview

The ESP32-C6 serves a white, offline-capable dashboard for:

- **2 TMP117 temperature sensors**, shown as a live line chart
- **1 FSR**, shown as contact force response (normalized voltage, 0–100%) with a tare button
- **2 probe paths**, shown as measured ADS1115 envelope voltage minus Vmid in mV

It serves all of this as a web dashboard straight from the board. The page has no
external dependencies, so it works even when the board is its own Wi-Fi access point.

For a bench test, leave skin electrodes disconnected and install resistor loads.
Connect CD74HC4052 S0 to GPIO20. Use **Enable excitation** on the dashboard,
or `exc on` over serial. The startup frequency is 2 kHz and excitation starts off.
In automatic
mode the firmware alternates covered and reference paths, waits for the envelope
to settle, and reads A0 minus A3. The probe tiles are blank while excitation is off.
The electrode envelope is moisture-sensitive and remains an uncalibrated voltage. The FSR signal represents normalized voltage. See [SOURCES.md](SOURCES.md) for scientific rationale, experimental thresholds, and measurement limitations.

## Quick start

1. Install [PlatformIO](https://platformio.org/install) (VS Code extension or `pip install platformio`).
2. `cp include/secrets.example.h include/secrets.h` and enter your Wi-Fi network
   and an access-point password. **Only `secrets.h` gets real credentials.** It's
   git-ignored; `secrets.example.h` is committed and must keep its placeholders.
   If the network can't be reached, the board starts its own AP, **ESP32C6-Sensors**.
3. Build and flash:
   ```sh
   pio run -t upload
   pio device monitor
   ```
4. Open the IP address printed on the serial monitor, or http://sensors.local.
   In AP mode the address is http://192.168.4.1.

> Georgia Tech's eduroam/GTother need enterprise or device-registration login,
> which this starter doesn't do. Use a phone hotspot or the board's AP mode.

## Local USB development

Your laptop can stay on its regular internet connection. Connect the ESP32-C6
using the board's **native USB** connector, then close PlatformIO Serial Monitor
or any program holding that port. Flash the current firmware once. The normal
firmware supports USB alongside Wi-Fi. To skip Wi-Fi startup and leave the
board radio off, use the optional USB-only build:

```sh
pio run -e esp32-c6-usb -t upload
```

Install the bridge dependency, identify the port, and launch the server:

```powershell
py -m pip install -r tools/requirements.txt
py tools/usb_server.py --list
py tools/usb_server.py --port COM3
```

On macOS or Linux use `python3` and the port shown by `--list`, such as
`/dev/cu.usbmodem…` or `/dev/ttyACM0`. Open **http://localhost:8000/**.
Use `--http-port 8001` if 8000 is already in use. The bridge reconnects to the
selected port after unplugging. If the OS assigns a different port, restart the
bridge with the new name. To restore wireless service from a USB-only build, flash
`pio run -e esp32-c6-devkitc-1 -t upload`.

The bridge requests newline-delimited JSON. Each telemetry frame contains the
same slow sensor snapshot as Wi-Fi, a sequenced batch of actual fast FSR readings
and the firmware simulation status. The normal text CLI still works when using
a serial terminal. USB **Enable excitation**, **Disable excitation**, and
**Tare FSR** send commands to the board and wait for firmware acknowledgment.
Startup reset, frequency bounds, missing-ADC checks and stop-on-read-failure
behavior remain on the device.

## Dashboard workflow

1. Tare the unloaded FSR if needed. With excitation enabled, place both probes
   and hold a stable, fitted reference for 15 seconds. Select **Set baseline**
   when enough independent pairs have arrived. Use stable test material for
   bench work.
2. Compare electrode, temperature and relative loading trends. Persistent upper
   deviations can trigger caution or a combined warning. Lower response and
   unloading have separate advisories. Inspect absolute readings for rising
   signals at both sites. Thresholds are experimental and contact needs operator
   verification.
3. Forecasts start after one minute of valid readings and at least seven
   independent pairs. Both forecast lines fit the last 20 seconds of paired
   readings. A quick 10-second projection uses that slope
   when the longer fit is unavailable, including during flat or falling
   conditions. A valid fit above threshold projects the next 30 seconds. Inspect
   local loading cycles and the cumulative
   exposure panel. The force strip uses a separate 50 Hz target acquisition task.
   The task takes no I²C or SPI locks. The dashboard reports sample coverage,
   timing error and gaps. Cycles use a recent local floor with hysteresis and
   flag unknown moisture when synchronized evidence is missing. Exposure uses a
   conservative left-endpoint hold over valid ~2 Hz snapshot intervals, with
   moisture held only while fresh. The index has units of index·s.
4. Use **Mark recovery** and **End recovery** to annotate rest. The dashboard
   reports signed recovery and an observed half-return after a sustained
   crossing. The short forecast continues during marked recovery. Exposure
   integration pauses until recovery ends.
5. Export CSV before closing or reloading. Browser analysis requires a live
   open session. A disconnect or sensor/configuration discontinuity ends the
   baseline segment. A new baseline starts separate totals while retaining
   previous records. The export includes baseline/config metadata, raw sensor
   times, flags, forecasts, exposure, recovery, cycle events and the latest
   available short fast diagnostic trace. Browser storage is bounded at 36,000
   records and 1,200 fast points. The UI reports aged-out session records.

The header distinguishes **Live USB**, **Live Wi-Fi** and **Simulation running**.
Any simulated inputs enabled in firmware also produce a persistent simulation
banner. Wi-Fi, USB and mock mode serve the same self-contained page.
The shared API keeps `/api/info`, `/api/latest`, `/api/history`, `/api/excitation`
(GET/PUT), and `/api/fsr/tare` (POST). `/api/history?after=<device seconds>`
returns newer snapshots. `/api/fast?after=<sequence>` returns newer fast points
as `[sequence, device seconds, FSR %, filtered mV, ADC count]`.

### Work on the UI without the board

```sh
python tools/mock_server.py
```

Open **http://localhost:8000/**, enable simulated excitation, and wait for a
stable baseline. The default fixture then ramps moisture and heat, applies
periodic loading and returns toward baseline. Select `--profile wet`, `heat`,
`common`, or `faults` to isolate behaviors. The faults fixture injects clipping
and missing/stale signals. Rebuild the firmware to embed page changes.

## Default wiring

Only GPIO0–GPIO6 have an ADC on the C6. GPIO4/5 are strapping pins and are left free.

| Signal          | GPIO | Circuit (default)                                         |
|-----------------|------|-----------------------------------------------------------|
| Temperature A   | 0    | 3V3 → 10k → **ADC** → 10k NTC → GND *(unused: TMP117s replace it)* |
| Temperature B   | ~~1~~ | *(unused; GPIO1 is now AD9833 FSYNC)*                    |
| FSR             | 2    | 3V3 → FSR → **ADC** → 10k → GND                           |
| Conductance 1   | 3    | 3V3 → probe → **ADC** → 10k R_ref → GND                   |
| Conductance 2   | 6    | same                                                      |

### AD9833 sine generator (SPI)

| AD9833 | ESP32-C6 |
|--------|----------|
| VCC    | 3V3      |
| GND    | GND      |
| SDATA  | GPIO11 (MOSI) |
| SCLK   | GPIO10 (SCK)  |
| FSYNC  | GPIO1 (chip select) |
| AGND   | GND      |
| OUT    | sine output -> reconstruction filter |

GPIO1 was the old "Temperature B" NTC pin. That path is unused now that the
TMP117s are in (`cfg::USE_TMP117`), and the build fails if both are enabled.

At boot the AD9833 is held in reset, so there's **no output until `exc on`**.

### I²C bus: ADS1115 + 2× TMP117

All three Adafruit breakouts share the same bus (they have their own pull-ups).
Power them from **3V3**, not 5 V.

| Signal | ESP32-C6 |
|--------|----------|
| SDA    | GPIO23   |
| SCL    | GPIO22   |

ADS1115 and TMP117 all default to address 0x48, so two need straps **before** power-up:

| Board              | Address | Strap |
|--------------------|---------|-------|
| TMP117, covered    | 0x48    | none (default) |
| TMP117, reference  | 0x49    | ADD0 jumper -> V+ |
| ADS1115            | 0x4B    | ADDR pin -> SCL |

ADS1115 inputs: A0 = current envelope, A1 = V-sense (disabled until built),
A2 = FSR divider, A3 = Vmid. The boot log prints an I²C scan; type `scan` to repeat it.
Missing boards are reported, not fatal.

Change pins and calibration constants in **`include/config.h`**.

## Serial commands

Open the monitor with echo on so you can see what you type:

```sh
pio device monitor --echo --eol LF
```

Only one program can use the port at a time. Close other monitors first
(VS Code's PlatformIO monitor counts as one).

| Command            | What it does |
|--------------------|--------------|
| `help`             | List the commands |
| `freq <Hz>`        | Set the excitation frequency, 1000–10000 Hz. Anything outside that range is refused, not clamped. If the output is running, it switches without stopping. |
| `exc on` / `exc off` | Start / stop the AD9833 sine (off = output held at mid-scale) |
| `status`           | Show excitation on/off, requested and actual frequency, tuning word |
| `probe cov` / `probe ref` | Select a fixed path for serial bench measurements and pause dashboard probe readings |
| `probe auto`       | Resume automatic dashboard switching when excitation is on (the boot default) |
| `read`             | One ADS1115 measurement: A0–A3 in volts, `I_env = A0 − Vmid`, raw signal, `SATURATED` if clipped |
| `temp`             | Read both TMP117s (°C) |
| `scan`             | List I²C devices and which expected ones are missing |
| `fsrlog on` / `fsrlog off` | Print the FSR reading every sample (off by default so it doesn't bury replies) |

Every command is echoed back as `> command` so logs show what was typed.
The USB bridge uses a separate machine protocol on the same port.

## PC unit tests

The measurement math (`lib/Measure`: conductance, calibration fit, baseline,
ΔG, alert flags, CSV record) has no hardware calls, so it's tested on the laptop:

```sh
pio test -e native
node --test test/dashboard.test.cjs
python -m unittest discover -s test -p '*_test.py'
pio run -e esp32-c6-devkitc-1 -e esp32-c6-usb
```

The Python test uses a reconnectable serial fixture and requires
`tools/requirements.txt`. The native test needs a host GCC toolchain.

For bench acceptance, use known test loads and manually count periodic presses.
Confirm normal boot and excitation off, Wi-Fi station/AP and USB data parity,
tare/refusal and CLI behavior, and unplug/replug with fresh baseline capture.
Measure actual force sampling rate and gaps while the ADS1115 mux is running.
Collect stable baseline noise; compare covered-only vs both-site dampening and
mild heat; then compare identical dry/damp loading, a slow ramp and marked
recovery. Capture real held-out traces to measure forecast accuracy and coverage.
The fixture results establish software behavior only.

## Code layout

```
include/config.h          pins, timing, calibration, network (edit me)
include/secrets.h         Wi-Fi credentials (git-ignored; copy from secrets.example.h)
src/main.cpp              sensor acquisition, fast force task, USB telemetry and Wi-Fi controls
src/cli.cpp               serial command line (help, freq, exc, status, fsrlog)
src/simulation.cpp        fake signals for SIMULATE_SENSORS
web/index.html            dashboard page (HTML/CSS/JS, embedded into flash at build time)
tools/mock_server.py      run the dashboard on your laptop with simulated data
tools/usb_server.py       bridge native USB serial to localhost

lib/Sensors/              hardware-facing code, no web or Wi-Fi dependencies
  AnalogIn                averaged + calibrated ADC reads, simulator hook
  TemperatureSensor       TemperatureSensor interface + NtcThermistor implementation
  FsrSensor               mV -> relative % with tare + smoothing
  ConductanceSensor       mV -> estimated µS; override readMillivolts() for excitation
lib/AD9833/               AD9833 DDS register driver (SPI), boot-safe reset, 1-10 kHz limit
lib/ADS1115/              ADS1115 register driver (I2C, single-shot, averaging, clip detection)
lib/Sensors/Tmp117        TMP117 as a TemperatureSensor (feeds the dashboard)
lib/Measure/              pure math: conductance, CalFit (least squares), Baseline, ΔG, CSV
test/test_measure/        unit tests for lib/Measure (pio test -e native)
lib/SensorData/           SensorReadings struct, ReadingHistory ring buffer, toJson()
lib/WebDashboard/         HTTP server + JSON API (knows nothing about pins)
lib/WifiSetup/            join Wi-Fi or fall back to AP, mDNS
```

Each module can be used on its own. For example, you can use just the sensors in
another sketch:

```cpp
#include <FsrSensor.h>
FsrSensor fsr(2, FsrParams{});
void loop() { FsrReading r = fsr.read(); Serial.println(r.percent); }
```

## Common changes

**Different temperature sensor** (DS18B20, TMP36, thermocouple...): write a class
that derives from `TemperatureSensor` and implements `readCelsius()`. Then change
the `tempA`/`tempB` declarations in `main.cpp`. Nothing else changes.

**Conductance excitation**: DC through a liquid causes electrolysis and drift.
Subclass `ConductanceSensor` and override `readMillivolts()` so it powers the probe
from a GPIO, waits, reads, and turns it off again (or alternates polarity).

**Adding a sensor to the dashboard**:
1. add a field to `SensorReadings` (`lib/SensorData/SensorData.h`)
2. serialize it in `toJson()` (`SensorData.cpp`)
3. fill it in `sampleSensors()` (`src/main.cpp`)
4. show it in `render()` in `web/index.html` (and in `tools/mock_server.py` to preview it)

**Custom endpoints**: `dashboard.server().on("/api/mything", HTTP_GET, []{ ... });`

## JSON API

| Method | Path            | Returns                                                     |
|--------|-----------------|-------------------------------------------------------------|
| GET    | `/api/info`     | `{"name","simulated","periodMs","historyLen"}`              |
| GET    | `/api/latest`   | `{"t":12.5,"temp":[24.1,25.3],"fsr":{"pct":40.2,"mv":1300},"cond":[{"mv":900,"us":37.5},{...}]}` |
| GET    | `/api/history`  | array of the above, oldest first (last 3 min by default)    |
| POST   | `/api/fsr/tare` | `{"ok":true}`: current FSR reading becomes 0 %              |
| GET    | `/api/excitation` | Current excitation state, frequency, and mux mode |
| PUT    | `/api/excitation` | Plain-text body `on` or `off`; returns the current state |

Unreadable sensors report `null`. `t` is seconds since boot.

## Sources

- **R1.** Peery, J. T., Ledoux, W. R., & Klute, G. K. (2005). Residual-limb skin temperature in transtibial sockets. *Journal of Rehabilitation Research and Development, 42*(2), 147–154. [PubMed](https://pubmed.ncbi.nlm.nih.gov/15944879/) · [DOI](https://doi.org/10.1682/jrrd.2004.01.0013)
- **R2.** Klute, G. K., Huff, E., & Ledoux, W. R. (2014). Does activity affect residual limb skin temperatures? *Clinical Orthopaedics and Related Research, 472*, 3062–3067. [PubMed](https://pubmed.ncbi.nlm.nih.gov/24964887/) · [PubMed Central](https://pmc.ncbi.nlm.nih.gov/articles/PMC4160497/)
- **R3.** Hester, J., & Shepherd, M. (2026). Temperature and moisture management and mitigation techniques in prosthetic sockets and liners: A rapid review. *Prosthetics and Orthotics International*, advance online publication. [DOI](https://doi.org/10.1097/PXR.0000000000000535)
- **R4.** The role of human thermoregulation in thermal discomfort in lower-limb prosthetics: A scoping review. (2025). [PubMed Central](https://pmc.ncbi.nlm.nih.gov/articles/PMC12404349/)
- **R5.** Kottner, J., Black, J., Call, E., Gefen, A., & Santamaria, N. (2018). Microclimate: A critical review in the context of pressure ulcer prevention. *Clinical Biomechanics, 59*, 62–70. [PubMed](https://pubmed.ncbi.nlm.nih.gov/30199821/) · [DOI](https://doi.org/10.1016/j.clinbiomech.2018.09.010)
- **R6.** Friction blisters of the feet: A critical assessment of current prevention strategies. (2024). *Journal of Athletic Training, 59*(1), 8–21. [DOI](https://doi.org/10.4085/1062-6050-0341.22) · companion causation review: [PubMed](https://pubmed.ncbi.nlm.nih.gov/36701751/)
- **R7.** Influence of epidermal hydration on the friction of human skin against textiles. (2008 online publication). [PubMed](https://pubmed.ncbi.nlm.nih.gov/18331977/) · [PubMed Central](https://pmc.ncbi.nlm.nih.gov/articles/PMC2607440/)
- **R8.** Hamed, S. H., et al. (2012). Construction, in vitro and in vivo evaluation of an in-house conductance meter for measurement of skin hydration. *Medical Engineering & Physics, 34*(10), 1471–1476. [PubMed](https://pubmed.ncbi.nlm.nih.gov/22430060/)
- **R9.** The use of residual lower limb–prosthetic socket interface pressure measurements to inform clinical decisions: A systematic review. (2026). *Journal of Biomechanics*. [DOI](https://doi.org/10.1016/j.jbiomech.2026.113187) · [PubMed](https://pubmed.ncbi.nlm.nih.gov/41740440/)
- **R10.** Using perforated liners to combat the detrimental effects of excessive sweating in lower limb prosthesis users. [PubMed](https://pubmed.ncbi.nlm.nih.gov/37614406/) · [PubMed Central](https://pmc.ncbi.nlm.nih.gov/articles/PMC10443502/)
- **R11.** Using a sweating residuum/socket interface simulator for the evaluation of sweat management liners in lower limb prosthetics. [PubMed](https://pubmed.ncbi.nlm.nih.gov/37614936/)
- **R12.** Interlink Electronics. *FSR integration guide and evaluation parts catalog*. [Source](https://device.report/m/602ddc908f59fe203daf44008cedcc513c01d67cf7d397e030fa33a48e6852ed)
- **R13.** Hyndman, R. J., & Athanasopoulos, G. *Forecasting: Principles and Practice*, 3rd ed. OTexts, chapter 5 (forecast evaluation and uncertainty). [Source](https://otexts.robjhyndman.com/fpp3/toolbox.html)
- **R14.** Objective measurement methods for the evaluation of socket comfort in patients with transfemoral amputation: A systematic review. (2025). [PubMed](https://pubmed.ncbi.nlm.nih.gov/40521094/)
