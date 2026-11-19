# ESP32-C6 Sensor Dashboard

Starter firmware for an ESP32-C6 that reads:

- **2 temperature sensors** (NTC thermistors by default), shown as a live line chart
- **1 FSR**, shown as relative pressure (0–100 %) with a tare button
- **2 conductance sensors** (raw analog mV + estimated µS), shown as values, bars and sparklines

It serves all of this as a web dashboard straight from the board. The page has no
external dependencies, so it works even when the board is its own Wi-Fi access point.

**It runs with nothing wired up.** `cfg::SIMULATE_SENSORS = true` feeds fake
signals through the real conversion code. Set it to `false` in `include/config.h`
once your sensors are connected.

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
| Temperature A   | 0    | 3V3 → 10k → **ADC** → 10k NTC → GND                       |
| Temperature B   | 1    | same                                                      |
| FSR             | 2    | 3V3 → FSR → **ADC** → 10k → GND                           |
| Conductance 1   | 3    | 3V3 → probe → **ADC** → 10k R_ref → GND                   |
| Conductance 2   | 6    | same                                                      |

Change pins and calibration constants in **`include/config.h`**. It's the only
file that knows about this board's wiring.

## Code layout

```
include/config.h          pins, timing, calibration, network (edit me)
include/secrets.h         Wi-Fi credentials (git-ignored; copy from secrets.example.h)
src/main.cpp              creates the objects, wires them together, main loop  <- your code goes here
src/simulation.cpp        fake signals for SIMULATE_SENSORS
web/index.html            dashboard page (HTML/CSS/JS, embedded into flash at build time)
tools/mock_server.py      run the dashboard on your laptop with fake data

lib/Sensors/              hardware-facing code, no web or Wi-Fi dependencies
  AnalogIn                averaged + calibrated ADC reads, simulator hook
  TemperatureSensor       TemperatureSensor interface + NtcThermistor implementation
  FsrSensor               mV -> relative % with tare + smoothing
  ConductanceSensor       mV -> estimated µS; override readMillivolts() for excitation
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

Unreadable sensors report `null`. `t` is seconds since boot.
