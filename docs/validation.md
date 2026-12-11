# Validation and limitations

The team reports successful qualitative breadboard operation during bench testing and the demonstration. The recorded USB session, synthetic fixtures, forecasting comparison, and schematic ERC provide different kinds of evidence. The [physical verification checklist](physical-verification.md) remains open.

| Status | Activity | Evidence |
| --- | --- | --- |
| Performed | Software and firmware verification | 21 Node tests, 7 local Python tests and 23 native cases. Both ESP32-C6 firmware environments build with the pinned toolchain. Chromium exercises simulated states and private read-only replay. |
| Performed | Design reconciliation | KiCad 10.0.6 reports 47 errors and 10 warnings in the preserved course CAD, and zero findings in proposed R1 under the same rule settings. See [schematic history](../hardware/schematic/README.md). |
| Performed | Recorded data audit | 2,473 slow snapshots, 71 originally gap-marked rows, 37 original loading events and 1,200 trailing fast diagnostics. One session of unknown calibration and fixture conditions. |
| Performed | Candidate scoring | Four fixed candidates plus the gated production model, with origin, target, coverage, error and crossing counts in [aggregate results](results/validation.json). |
| Pending | Physical calibration and repeated validation | Trace the actual hardware, verify signal and power paths, measure known loads, and repeat independent sessions. Human studies require appropriate ethics and electrical safety reviews. |

## Chronological forecast protocol

Compare persistence (the latest observed value), ordinary least squares, Theil–Sen, and fixed damped OLS. Damping uses a 60 s e-folding constant. For level a, slope b per second and horizon h, its point forecast is a + b · 60 · (1 − exp(−h/60)). The damping constant is a fixed engineering comparator. There is no fitted Holt smoothing or adaptive model switching.

Each channel uses independently acquired observations and the device snapshot time at which each observation first became available. Origins are the first available observations at least 15 s apart. Inputs end at the origin. A candidate trend uses the production 180 s trailing history and requires at least 120 s span, 40 observations and the coverage gate. Thermal fits use the same chronological decimation for each trend estimator. The production model also uses noise and consistency gates. Persistence can issue from any valid observation. Report candidate and production performance separately, plus shared candidate targets and the subset shared with production.

At 15, 30, 60 and 120 s, use the first future observation at or after the target within 2 s. Exclude targets across baseline, acquisition-gap and operator-intervention boundaries. Point coverage uses all origin or available target opportunities as denominator. Compare crossing outcomes from origins below the candidate limit. Use the first sampled threshold exceedance as the crossing time. A missing target or an above-limit sample immediately after the horizon can censor an unresolved crossing label. A missed crossing includes model withholding when an event is observed. Censoring and withholding are separate counts. Repeated rolling origins can refer to the same event and their errors are correlated.

## Recorded bench evidence

The USB session spans device time 111.421–1378.065 s. The original v2.0 baseline was at 243.324 s; this v3 backtest independently accepts the first valid causal baseline at 459.652 s. It starts a new forecast epoch at each historical recovery marker. Original v2.0 exposure and recovery outputs remain unchanged in the private archive. The annotated recovery ran from 751.300 to 921.889 s and reported a thermal half-return at 89.69 s. Calibration IDs, circuit revision and repeat trials remain unavailable.

**MAE on identical candidate targets** (electrode in mV, thermal in °C). RMSE, model coverage, shared-projection subsets and crossing counts are in the [full metrics](results/validation.json).

| Channel | Horizon (s) | Shared targets | Persistence | OLS | Theil–Sen | Damped OLS |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Electrode | 15 | 10 | 1.100 | 0.891 | 0.800 | 0.889 |
| Electrode | 30 | 8 | 1.375 | 0.851 | 1.000 | 0.853 |
| Electrode | 60 | 6 | 0.667 | 0.907 | 1.000 | 0.921 |
| Electrode | 120 | 2 | 1.500 | 1.570 | 1.000 | 1.303 |
| Thermal | 15 | 28 | 0.068 | 0.522 | 0.476 | 0.504 |
| Thermal | 30 | 27 | 0.101 | 0.691 | 0.628 | 0.622 |
| Thermal | 60 | 25 | 0.176 | 1.043 | 0.946 | 0.790 |
| Thermal | 120 | 18 | 0.264 | 1.817 | 1.755 | 0.925 |

Production issued no electrode projections and missed 4, 5, 7 and 9 observed crossing opportunities by horizon. These are rolling-origin opportunities, so they can count one episode more than once. The small candidate-shared electrode sets consisted largely of periods away from abrupt excursions. On the narrower 20 shared 30 s thermal targets with a production projection, persistence had MAE 0.068 °C and production had MAE 0.098 °C. No recorded thermal crossing ETA was issued. The evaluation supports retaining persistence as a reference and continuing to withhold ineligible projections. No parameters were tuned to the recording or promoted to an adaptive live policy.

### Why electrode projections were withheld

| Primary status across independent electrode observations | Count |
| --- | ---: |
| Uninterrupted fit span below 120 s | 335 |
| Abrupt change reset | 71 |
| Projected fit change below the noise floor | 105 |
| Contact advisory | 1 |
| **Total** | **512** |

The minimum observation count also failed at 237 of the 335 collecting observations. This overlaps with insufficient span. The available longer windows follow the larger recorded excursions and are mostly flat. Raw covered and reference envelopes show discrete jumps and plateaus followed by lower-amplitude readings. The data alone cannot distinguish sudden wetting from contact changes, switching or saturation effects. The private audit plot shows the two absolute channels, differential pair and gate outcome, and uninterrupted fit span over time. Generate it from the archived input using the [reproduction commands](reproduce.md).

## Synthetic verification

The trial fixtures have a gradual ramp and recovery. The stress fixture adds abrupt wetting, higher seeded electrode noise, an isolated spike, explicit saturation and missing snapshots, and a thermal plateau followed by cooling. They exercise failure modes and show competing models can win on different signal shapes. At 30 s, the stress fixture's production thermal model generated two false crossing predictions, compared with five for OLS, four for Theil–Sen, four for damped OLS, and zero for persistence, on their respective issuance sets. The aggregate JSON also provides shared-set crossing counts. The synthetic cycle check matched 70/75 known peaks at a ±0.15 s matching tolerance on each trial fixture. These results test the software and cannot establish experimental or clinical predictive accuracy.

For subsequent physical validation, follow the [bench checklist](physical-verification.md). Collect repeat trials under known impedances, thermal and loading controls, and independently varied contact and wetting. Hold out complete independent sessions before any model or hyperparameter selection.
