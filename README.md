# ESP32-C6 Sensor Dashboard

Starter firmware for an ESP32-C6 that reads:

- **2 TMP117 temperature sensors**, shown as a live line chart
- **1 FSR**, shown as relative pressure (0–100 %) with a tare button
- **2 probe paths**, shown as measured ADS1115 envelope voltage minus Vmid in mV

It serves all of this as a web dashboard straight from the board. The page has no
external dependencies, so it works even when the board is its own Wi-Fi access point.

For a bench test, leave skin electrodes disconnected and install resistor loads.
Connect CD74HC4052 S0 to GPIO20. Use **Excitation → On** on the dashboard,
or `exc on` over serial. The startup frequency is 2 kHz and excitation starts off.
In automatic
mode the firmware alternates covered and reference paths, waits for the envelope
to settle, and reads A0 minus A3. The probe tiles are blank while excitation is off.
Conductance in µS requires calibration.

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

### Work on the UI without the board

```sh
python3 tools/mock_server.py   # http://localhost:8000
```
This serves `web/index.html` with a fake API that has the same shape as the firmware's.
Edit, refresh, repeat. Rebuild the firmware when you're done (the page is compiled in).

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
More commands (`read`, `probe`, `cal`, `stream`, ...) arrive with later
milestones; see `CLAUDE.md` for the full plan. It's the only
file that knows about this board's wiring.

## PC unit tests

The measurement math (`lib/Measure`: conductance, calibration fit, baseline,
ΔG, alert flags, CSV record) has no hardware calls, so it's tested on the laptop:

```sh
pio test -e native
```

`pio run` still builds only the board firmware.

## Code layout

```
include/config.h          pins, timing, calibration, network (edit me)
include/secrets.h         Wi-Fi credentials (git-ignored; copy from secrets.example.h)
src/main.cpp              creates the objects, wires them together, main loop  <- your code goes here
src/cli.cpp               serial command line (help, freq, exc, status, fsrlog)
src/simulation.cpp        fake signals for SIMULATE_SENSORS
web/index.html            dashboard page (HTML/CSS/JS, embedded into flash at build time)
tools/mock_server.py      run the dashboard on your laptop with fake data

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
