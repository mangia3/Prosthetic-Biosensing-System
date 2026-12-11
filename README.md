# ESP32-C6 Prosthetic Microclimate Monitor

This ECE 4781/6781 research prototype measures changes at a prosthetic liner interface relative to a nearby reference. It records two electrode-envelope signals, two local temperatures, and one force-sensitive resistor signal. The dashboard runs locally over Wi-Fi or USB.

[Try the dashboard](#quick-start) · [Hardware reconstruction](docs/hardware.md) · [Bench checklist](docs/physical-verification.md) · [Algorithm evaluation](docs/validation.md) · [Scientific sources](SOURCES.md)

### Prototype Status and Validation

The completed breadboard prototype successfully demonstrated differential moisture-sensitive measurements, dual-site temperature monitoring, mechanical loading detection, wireless and USB data acquisition, and real-time dashboard analytics during bench testing.

The hardware documentation has been reconciled across the original circuit design, subsequent KiCad schematic, and final firmware configuration. Any remaining unverified connections are documented in the hardware validation notes.

The system remains a research prototype. Absolute sensor calibration, forecasting performance across independent experimental sessions, long-term wearable integration, and clinical validation against skin irritation and breakdown outcomes remain areas for future investigation.

## Evidence

| Evidence | What it establishes |
| --- | --- |
| Working breadboard and final demonstration | Team-reported operation and qualitative responses. The physical board was built mainly from the five-block reference with changes during development. ERC findings describe the drawings. |
| Recorded bench measurements | One historical USB session, with 2,473 slow snapshots and a partial fast trace. The 89.69 s observed thermal half-return is the original v2.0 instrument result for the annotated episode. |
| Simulated dashboard | Seeded traces demonstrate acquisition, warnings, conditional forecasts, exposure, loading cycles, and recovery. The stress fixture adds abrupt wetting, clipping, noise, outliers, and dropouts. |
| Forecast evaluation | On the recorded session, the dashboard withheld every electrode projection. Persistence had lower thermal MAE than trend candidates on shared targets at 15, 30, 60, and 120 s. The [full evaluation](docs/validation.md) includes synthetic cases, crossing misses, and false forecasts. |

The original recordings, hardware photographs, five-block drawing, and rendered media are held locally pending publication permission. The code, schematic sources, netlists, ERC reports, and aggregate evaluation can be reviewed from this repository. See [local reproduction](docs/reproduce.md) for producing the private figures.

## Quick start

```sh
python tools/mock_server.py --scenario trial --seed 4781 --speed 4
```

Open [the local simulator](http://localhost:8000). Use `--scenario stress` for the fault-rich scenario. For a private recording use `python tools/replay_server.py --port 8001 --paused --csv path/to/session.csv`. Replay controls operate on the recorded timeline.

For a resistor-load bench setup, flash either PlatformIO build. In USB mode, close the serial monitor and run the bridge with the native USB port. For Wi-Fi mode, use the IP printed by the board. See [firmware and acquisition commands](docs/firmware.md) and the [bench checklist](docs/physical-verification.md).

```sh
python -m pip install -r tools/requirements.txt
python tools/usb_server.py --list
python tools/usb_server.py --port COM5 --archive bench-capture.jsonl
```

## What the dashboard reports

| Output | Units and interpretation |
| --- | --- |
| Two concentric bipolar probes | Envelope mV from ADC AIN0 minus AIN3. Moisture-sensitive and influenced by contact and other interface changes. |
| Two TMP117s | Local sensor temperature in °C, with a covered-minus-reference change after baseline. |
| Local FSR | Percent of configured voltage range and percentage-point change after baseline. Force and pressure need independent calibration and fixture geometry. |
| Exposure and recovery | Index·s of concurrent elevated electrode and loading signals, local loading event counts, and observed return toward the fitted baseline. |
| Conditional forecasts | Gated sensor-threshold trends with unquantified uncertainty. Persistence serves as an offline benchmark. |

## Circuit files

[Proposed KiCad R1](hardware/schematic/reconciled-r1/prosthetic-reconciled-r1.kicad_sch) · [Revision history](hardware/schematic/README.md) · [Wiring table](hardware/wiring.csv) · [Annotated BOM](hardware/bom.csv)

R1 passes the checked KiCad ERC configuration. The original course CAD remains archived, including its original connectivity and ERC evidence. R1 adds the firmware-defined connections and represents the analog regulator and provisional power interfaces from the design sources. The physical board still needs continuity, power, and calibration checks.
