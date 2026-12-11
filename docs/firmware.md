# Firmware and interfaces

The board embeds the self-contained dashboard from web/index.html. See [hardware reconstruction](hardware.md) for current pins and bench bring-up.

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

## JSON API

| Method | Path | Response |
| --- | --- | --- |
| GET | /api/info | Device name, transport, simulation provenance and nominal sample/buffer settings. |
| GET | /api/latest | Latest snapshot with boot, revisions, excitation state, timestamped electrodes, temperature and FSR. |
| GET | /api/history?after=SECONDS | Slow snapshots after the exclusive device-time cursor, oldest first, within the buffer. |
| GET | /api/fast?after=SEQ | Fast FSR rows after the exclusive sequence cursor, in order. Each row is [sequence, device seconds, normalized percent, mV, ADC counts]. |
| POST | /api/fsr/tare | Tare the unloaded FSR when the device permits the operation. |
| GET | /api/excitation | Excitation state, frequency and automatic mux mode. |
| PUT | /api/excitation | Send on or off as plain text. The device returns its requested state. |

Unreadable sensors report JSON null and the snapshot fields retain saturation and freshness metadata. Device seconds advance from the current boot. See [data format](data-format.md) and [fixture-specific routes](reproduce.md).
