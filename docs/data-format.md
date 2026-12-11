# Data format and retention

## Dashboard CSV schema 3

Each row carries kind, device time in seconds, transport, simulated source string, device name, analytics version and the complete candidate configuration. Device time is monotonic within a boot. USB connection generation increments when the port is reopened. Boot, connection, excitation revision and tare revision identify boundaries. Use each channel timestamp for freshness, never CSV row count as elapsed time.

| Group | Fields and units |
| --- | --- |
| Electrodes | covered_mv, reference_mv and their device seconds. probe_saturation is a two-element JSON boolean array. |
| Temperatures | covered_c and reference_c in °C with their individual timestamp fields. |
| Loading | fsr_pct, fsr_mv, fsr_raw (12-bit ADC counts), fsr_s and saturation. |
| Baselines | baseline_id and JSON baseline metadata containing medians, noise/spread/drift checks and measured coverage. |
| Analysis | covered/reference voltage change and moisture_delta_mv in mV, heat_delta_c and covered_delta_c in °C, loading_delta_pp in percentage points. Flags and forecast are JSON. |
| Exposure | observed_s, valid_s, missing_s, per-threshold elapsed seconds, exposure_index_s, active/rest valid seconds and index·s. Section coverage and expiry can differ. |
| Events | baseline, segment end, flag transition, recovery start/end, cycle and session totals. Cycle events include peak device time, peak %, duration, fast sequence and moisture class. |
| Fast diagnostics | fast_seq, fast_gap_s and estimated fast_missing_slots. The browser includes the final bounded preview only. |
| Replay | original_v2_record preserves selected original fields and annotations separately. Recorded replay is a transport type. The historical blank simulation flag stays unknown. |

Blank CSV cells mean missing or inapplicable. JSON null means unavailable. Numeric zero is an observation or explicit running total. On v3 exports the historical field exposure_paused remains false for baseline-relative samples because recording continues during marked rest. Calibration and probe construction are bench metadata outside the telemetry schema. Record them with each trial.

The browser keeps 1,300 plot rows, 36,000 recent export records and 1,200 fast diagnostic rows. Export before reloading and after each run. Drops are reported on screen and in a session totals row. Analysis segments survive a connection interruption in the open browser as completed records and session totals. A reload starts a new browser session. The USB bridge can independently write all received packets and fast rows to a new JSONL file with --archive. The transport, device counters and source flag accompany each packet. This protects raw USB acquisition across page reloads and port reconnects. Save the dashboard CSV separately for operator annotations and derived records. Sequence and timestamp gaps can identify loss upstream of the host. Wi-Fi depends on bounded device and browser buffers. Journal write failures are reported locally and the file is never overwritten by the bridge.

## Historical format

The original [v2.0 USB data](../data/bench/README.md) includes historical flags and event records. Replay keeps the original device seconds and gap markers, with the final 1,200 fast diagnostic points displayed separately from cycle analysis. It supports one strictly increasing exported timeline per invocation. The old schema omits mux mode. Replay allows paired analysis only where the recorded gap flag and fresh advancing probe timestamps permit it. Scope and redistributability are documented in the [manifest](../data/bench/manifest.json).
