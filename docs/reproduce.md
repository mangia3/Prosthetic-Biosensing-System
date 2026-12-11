# Reproduce the research archive

Local verification used Python 3.14.6, Node 24.19.0, Windows MinGW GCC 16.2.0 and PlatformIO 6.2.0. Firmware uses ESP32 platform 61.04.00, Arduino-ESP32 4.0.0 and RISC-V ESP toolchain 15.2.0+20251204. See the [build fingerprints](results/builds.json).

```sh
python -m venv .venv
# Activate the environment for your shell.
python -m pip install -r requirements-dev.txt
python -m playwright install chromium
node --test test/dashboard.test.cjs test/legacy-dashboard.test.cjs test/forecast_backtest.test.cjs
python -m unittest discover -s test -p '*_test.py'
pio test -e native
pio run -e esp32-c6-devkitc-1 -e esp32-c6-usb
python tools/capture_dashboard.py --check --synthetic-only
python tools/validate_session.py --out synthetic-validation.json
```

The public workflow uses synthetic data and skips tests that require the private recording. The capture driver validates browser states through real loopback HTTP requests. For local rendered synthetic screenshots omit `--check`. The simulator exposes the same read routes as live acquisition with a virtual playback clock. See [firmware routes](firmware.md) and run the harness from the repository root.

## Private archive and recorded outputs

Keep the original recording at `data/bench/session-v2.0.csv` in the authorized local workspace. Its [manifest](../data/bench/manifest.json) provides the SHA-256. Capture, plots, the detailed forecast audit and recorded input stay outside the public Git branch. Commands requiring that recording are listed below.

```sh
python tools/replay_server.py --paused
python tools/capture_dashboard.py
python tools/plot_archived_session.py
python tools/validate_session.py --recorded --audit data/bench/forecast-audit.json
python tools/plot_forecast_audit.py
python tools/capture_legacy_dashboard.py --html docs/legacy/v2.5.html --out docs/images/legacy-v2.5-reproduced
```

The plotted electrode audit is under `docs/images/results/electrode-forecast-audit.png`. Historic bench plots use v2.0 data and derived values. The v3 forecast audit uses independently paired and quality-checked measurements. The public [aggregate benchmark results](results/validation.json) contain only counts and errors. Save any additional private exports outside the public branch.

## KiCad regeneration

Install KiCad 10.0.6 with relevant standard libraries configured. R1 includes its project symbol library. Both exports work without the historical PNG or the recorded data.

```sh
python tools/export_schematic.py --revision original
python tools/export_schematic.py --revision r1
```

Each command exports ERC JSON, an XML netlist, BOM and an SVG. Retain the SVG previews locally with other media. See [schematic history](../hardware/schematic/README.md) for original and revised design evidence.
