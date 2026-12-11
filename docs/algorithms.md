# Research algorithms

The immutable v3.0-research configuration is embedded in [web/index.html](../web/index.html) and exported with each CSV record. v2.5 course behaviour is preserved in [the archived HTML](legacy/v2.5.html). All settings below are engineering candidates.

## Baseline and fusion

Capture after 120 s of valid samples on a stable test interface. Confirm placement, automatic probe switching with excitation on, and a separate unloaded FSR tare. Capture needs at least 40 independent mux pairs spanning at least 110 s, at least 108 s of distinct temperature and FSR observations, and 80% coverage for both groups. Expected cadence is a median timestamp interval bounded by 2 s for mux pairs and 0.5 s for jointly advanced slow channels. A new mux pair requires both probe timestamps to advance. Each probe must be within 3 s of the snapshot and the two timestamps within 2 s of each other. Temperature and FSR freshness limit is 1 s.

Capture stores channel medians, median absolute deviation (MAD) × 1.4826 with signal resolution floors, central 10th–90th percentile span and Theil–Sen drift over the window. The drift diagnostic selects evenly spaced chronological indices before computing the robust slope. Both raw and differential signals must pass the noise gate (one third of the relevant excursion), spread gate (the excursion), and drift gate (the larger of 3 resolution units and 20% of the excursion). Diagnostic values are in the baseline status tooltip and CSV. Retaking baseline starts a new segment. Rest retains the existing baseline. A boot, connection, settings change, input failure or snapshot gap over 1.6 s ends the stable acquisition or segment.

- M = (covered electrode − its baseline) − (reference electrode − its baseline), in mV.
- H = (covered temperature − its baseline) − (reference temperature − its baseline), in °C.
- L = FSR normalized voltage − its baseline, in percentage points.

Positive flags activate after 15 s at or above +20 mV, +2 °C or +20 pp. A flag clears after 15 s below 80% of its threshold. Combined exposure requires at least two active positive flags still at or above their release levels. Negative M and L excursions at −20 mV and −20 pp are check-contact advisories. Elevation in both electrodes can trigger a common-mode advisory. The warning remains unavailable when quality or baseline is missing. Current warnings and conditional forecasts are independent.

## Forecast

Use a trailing 180 s time window, at least 120 s of span and 40 distinct observations, and 80% expected coverage. Evaluate M on independent mux pairs at the newer probe timestamp. H uses both independently updated thermal channels. Deterministically select every fourth thermal observation for fitting and retain the original observations for timing and coverage. Use the median of pairwise slopes in units per minute, with intercept median(y − slope·elapsed), elapsed centered on the latest sample. Three quality checks follow.

1. Total estimated change must exceed three times both baseline robust noise and resolution.
2. Residual MAD sigma must be no larger than the maximum of baseline noise, resolution and 25% of fitted change. The fit must agree with the current observation within the maximum of three baseline sigmas, three resolution units and 10% of the threshold.
3. Each half-window slope must agree in direction and be within 50% of the full slope.

An observation jump larger than max(4 mV or 0.4 °C, four baseline sigmas) resets the affected window. Advisory, data, and intervention boundaries reset trend qualification. The UI marks observed exceedance at or above threshold. For a qualified rise below threshold it computes the crossing from the current intercept and slope and rounds its display to 5 s. It shows an ETA only when positive and within the next 120 s. Qualified falling trends can project without an upper crossing ETA. Uncertainty remains unquantified. See [backtest](validation.md) for error and sample coverage.

## Exposure, cycles and recovery

At the previous valid endpoint, wet-loading dose increment is dt × (M/20) × (L/20) provided M and L both exceed or equal their limits. Use adjacent snapshots within the 1.6 s gap bound, clip dt to the oldest probe or slow-channel freshness expiry, and track active/rest totals separately. Also integrate time above each signal limit and the wet–heat and wet–load overlaps. The index unit is index·s. A 2 Hz snapshot can miss a sharp force peak. This version defines one dose using the slow stream. Fast FSR data are used for local cycle detection and archived separately via USB.

The detector uses the 10th percentile of the trailing five-second force floor, a +10 pp trigger, +5 pp release, and a 0.35 s minimum separation. It needs at least 50 local samples to initialize. A sustained shift can establish a new floor. A skipped sequence, saturation or >80 ms gap discards a partial event. Peak moisture class uses only available prior moisture context that has yet to expire. Unknown context stays out of the classifiable-cycle denominator.

At an operator recovery marker, retain initial excess for each signal that exceeds three baseline sigmas and one resolution unit. Report remaining excess and signed percentage of return. Crossing of half excess must hold for 15 s on advancing observations to confirm the observed half-return. Unconfirmed half-return is censored when the episode ends. Interpreting sensor return as biological recovery requires independent evidence.
