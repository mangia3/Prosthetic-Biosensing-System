# Scientific sources and engineering rationale

ECE 4781/6781 | Dual-sensor prosthetic microclimate monitor | Research analytics v3.0 | Statistical and primary temperature links rechecked 2026-12-10

This document records the scientific motivation and engineering rationale for the dashboard algorithms. The implementation uses the candidate settings below. Bench calibration and clinical validation remain pending. Numbered references are stable IDs for code comments, README and the final proposal.

## 1. Clinical problem and measurement scope

Lower-limb sockets and liners restrict evaporation and heat transfer. Perspiration, elevated skin temperature, repeated mechanical loading and susceptible skin can coexist during wear. The objective is early detection of adverse interface conditions and trends, not diagnosis or prediction of an individual's probability of a blister. Prosthetic studies [R1–R4, R9–R11] motivate monitoring; pressure-injury and foot-blister studies [R5–R7] provide supporting mechanistic evidence, not prosthetic-specific injury cutoffs. In particular, the two temperature experiments [R1,R2] concerned transtibial participants; extrapolation to our transfemoral demonstration requires validation.

The covered and reference concentric electrode probes measure AC electrode-envelope voltage (mV) at the selected excitation frequency. Hamed et al. [R8] demonstrate the validity of the general concentric-electrode hydration approach, but their calibrated device is not our circuit. Skin impedance also depends on electrolytes, contact, electrode geometry, temperature and frequency. Our readings are not calibrated water content, humidity, or conductance in microsiemens. A lower signal is not proof of dry skin: loss of contact and increased reference signal are alternative explanations.

The FSR is a local **force-sensitive** resistor. The ADC voltage is normalized to its configured signal range (3100 mV full-scale before tare). This is not a force in newtons until calibrated, not a linear percentage of maximum force, and not pressure (force per area), friction, shear, or tissue stress. FSR hysteresis and drift, loading geometry and individual sensor calibration matter [R12]. Temperature channels measure local sensor temperature; placement and thermal contact affect interpretation.

## 2. Threshold registry and evidence level

Use one versioned configuration in code. All values below are fixed initial engineering candidates, not established medical safety thresholds. Do not present a range below any threshold as safe. No value is optimized on clinical outcomes. Revise source and version together if bench testing requires a change.

| Constant | Default | Type / evidence | Rationale and limitations |
|---|---:|---|---|
| WET_RISE_MV | +20 mV | Prototype-specific | Initial testable excursion of differential envelope voltage. [R8] supports sensing mechanism, not the numerical cutoff. Validate against actual wet/dry/noise range; nominal prior schematic gives ~78 mV maximum ideal envelope change under stated excitation, while prior bench plots appeared larger. Resolve this discrepancy before reporting calibrated performance. |
| LOWER_RESPONSE_MV | −20 mV | Prototype-specific | Symmetric initial anomaly threshold. [R5] motivates avoiding excessive dryness as well as wetness, but cannot establish this cutoff or distinguish contact loss. Advisory only. |
| HEAT_RISE_C | +2.0 °C | Literature-informed engineering candidate | [R1] observed +1.7 °C total following rest and walking; [R2] observed +3.1 °C following 30 minutes walking. These were within-site changes over time, not covered-minus-reference changes, nor injury thresholds. 2 °C is selected within that order of magnitude. |
| LOAD_RISE_PP | +20 percentage points | Prototype-specific | Change in normalized FSR voltage from fitted baseline. No transferable clinical force limit. Even measured socket pressures have no consistent comfort cutoff across studies [R9]. |
| LOAD_FALL_PP | −20 percentage points | Prototype-specific | Possible unloading/contact change, not a risk threshold. |
| PERSISTENCE_S | 15 s | Research engineering choice | Reject short transients; no published injury duration is implied. |
| RELEASE_RATIO / RELEASE_S | 0.8 / 15 s | Engineering choice | Hysteresis to prevent flickering; validate against bench traces. |
| BASELINE_WINDOW_S / MIN_PAIRED | 120 s / 40 independent pairs | Engineering choice | Stable medians; avoid repeatedly counting cached mux samples. |
| BASELINE_NOISE_RATIO | 1/3 of relevant threshold | Engineering choice | Reject unstable baseline using robust sigma = 1.4826 MAD, calculated on independent differential observations; not a clinical cutoff. |
| FORECAST_WINDOW_S / MIN_SPAN_S / MIN_POINTS | 180 s / 120 s / 40 independent observations | Engineering choice | Enough actual elapsed time and distinct observations for a rolling local trend. [R13] supports evaluating simple forecasts, not these exact values. |
| FORECAST_COVERAGE / HORIZON_S | 80% / 120 s | Engineering choice | Coverage, slope agreement and residual noise gate projections. Intervals require independent calibration. |
| FORCE_TARGET_HZ | 50 Hz | Engineering choice | Nominal acquisition target for cyclic loading; verify measured timing and missed samples. Not a validated gait-analysis standard for this device. |
| CYCLE_MIN_SEPARATION_S | 0.35 s | Engineering choice | Initial event debounce; validate manually against controlled cycles. |
| CYCLE_TRIGGER / RELEASE | +10 / +5 pp relative to local rolling force floor | Engineering choice | Initial peak detector thresholds for bench trials, not anatomical gait cutoffs. |
| RECOVERY_HALF_HOLD_S | 15 s | Engineering choice | Confirm an observed half-return rather than a noisy single sample. |

Do not imply that dryness and dampness have equal clinical importance or that 20 mV corresponds to a known hydration amount. A baseline is a comfortable, stable, fitted reference, not a guarantee of healthy skin. Record absolute covered temperature and both raw electrode signals alongside differential changes. A high common-mode signal may hide elevated exposure at both locations; show that pattern separately, without claiming the system has eliminated sweating effects.

## 3. Personalized baseline and warning logic

At baseline capture, compute medians C0, R0 (covered/reference mV), Tc0, Tr0 (°C) and F0 (normalized FSR response, %). For a valid contemporaneous observation:

- dC = C − C0, dR = R − R0; M = dC − dR (mV).
- H = (Tc − Tc0) − (Tr − Tr0) (°C). Retain Tc and its within-site change.
- L = F − F0 (percentage points; not percent change of physical force).

This common-mode subtraction is a design hypothesis supported by the need to account for differing thermal and sweating conditions [R1,R2,R4]. Different body sites and sensor contact can limit cancellation. Do not claim that subtraction has been clinically validated. Use per-probe timestamps, freshness checks, paired samples and a stable baseline. Invalidate or pause when excitation, sensor configuration, tare, contact quality or measurement continuity changes. A negative electrode anomaly should advise checking the probe rather than diagnosing dehydration.

Warning states: baseline required / data unavailable; no experimental flags; caution (one persistent adverse positive deviation); elevated combined exposure (at least two concurrent persistent positive deviations among wet, heat and high loading). Low electrode response or unloading is a separate advisory. If a forecast is available, add a prospective threshold-crossing message distinct from current warning. This transparent rule is our proposed fusion logic; [R5–R7] motivate concurrent exposures but do not validate the chosen classification or the 15-second duration. Do not produce clinical probabilities or suggest the absence of flags rules out injury.

## 4. Biomechanical loading and cumulative exposure

Blisters involve repeated shear deformation of skin; repeated cycles, deformation magnitude and skin tolerance matter [R6]. Hydration alters skin-textile friction in controlled experiments [R7]. Microclimate and mechanical deformation jointly affect injury susceptibility [R5]. A single normal-force sensor does not measure shear strain, internal stress or actual friction. No tissue fatigue law, stress calculation or friction coefficient is inferred from FSR readings.

Define positive normalized deviations m = max(0,M/WET_RISE_MV) and l = max(0,L/LOAD_RISE_PP). Track time above each threshold and time both are simultaneously above threshold. Proposed Wet-Loading Exposure Index:

`D = integral I(M >= WET_RISE_MV and L >= LOAD_RISE_PP) * m * l dt`

Here I is an indicator, and the product weights concurrent exposure by the magnitude of each normalized deviation. Units are index-seconds, not force, impulse, stress, strain, energy or clinical risk. The gating choice and product weighting are original engineering decisions, not a formula derived from [R5–R7]. No warning cutoff is assigned to D. Retain cumulative exposure when current conditions recover, but do not imply irreversible damage. Also record cumulative wet duration, load duration, concurrent wet+load duration and wet+heat duration. Integrate only valid intervals using actual timestamps; do not count sensor outages or unobserved intervals. For transparent reporting, include valid observation time and coverage.

Cycle analysis: count local cyclic normal loading events from an independent higher-rate FSR stream, with hysteresis and minimum separation. Classify events using the most recent valid paired moisture observation, preserving unknown when stale. Show wet cycles / moisture-classifiable cycles and unknown cycle count. Do not multiply single-limb counts to infer whole-body steps, or claim that one FSR measures gait symmetry, shear cycles or actual tissue fatigue. [R6] motivates the value of repeated loading counts; detector settings are our choices and need manual-count validation. For the final proposal compare normal and damp cyclic trials with identical loading profiles; report detection errors and sample-rate coverage.

## 5. Microclimate accumulation, retention and recovery

Klute et al. [R2] found elevated residual-limb temperature after walking and incomplete return during the subsequent rest period. [R3,R4] discuss the challenges of dissipating heat and perspiration; [R10,R11] examine perforated liners and sweat management. These studies motivate evaluating how fast conditions accumulate and how effectively rest or different liners relieve them. Some liner studies involve manufacturer employees; distinguish observational or simulator evidence from clinical proof.

For a manually marked recovery interval, capture positive excess M_start and H_start. For signal X (M or H), report remaining excess and `100*(X_start - X_now)/X_start` as signed recovery toward baseline (display 0–100% bar only with explicit worsening/overshoot annotation). Report observed half-recovery time at the first sustained crossing of 0.5 X_start. Require initial excess above noise, stable contact and fresh data. Never invent an exponential time constant or extrapolate unobserved recovery. Rest is manually annotated, not inferred gait cessation. These are sensor response recovery metrics, not skin repair or healing. Persistent moisture/heat despite rest can be an experimental retention finding, not a recommendation that a particular rest duration prevents injury. Liner comparisons require repeated controlled conditions, consistent baseline, similar initial excess and placement.

## 6. Real-time trend forecasting

The research dashboard uses a Theil–Sen slope with the joint median intercept [R15]. It estimates electrode and thermal trends on separate newly acquired timestamps and applies coverage, residual, signal amplitude and slope agreement gates. Changes in device state, operator recovery annotations, strong jumps and contact advisories restart relevant windows. The display reports a conditional crossing only for an eligible rising trend from below threshold, within a 120 s horizon. At or above threshold it reports observed exceedance. Forecast uncertainty is unquantified. Each gate, including the 180 s trailing and 120 s minimum span, is an engineering candidate. See [algorithms](docs/algorithms.md) and [chronological validation](docs/validation.md).

For validation, use chronological origins [R13, R16] with persistence and OLS comparators, report matched sample counts, and evaluate thresholds and lead times on held-out cases. A trend estimate under a gradual ramp can fail after loading, intervention or probe changes. Repeat controlled sessions before selecting settings or estimating empirical interval coverage.

## Acquisition notes

- Acquisition age is bounded by the oldest timestamp in the held independent probe pair. Per-probe freshness is 3 s and skew is at most 2 s. Slow temperature and loading snapshots use a 1 s freshness cutoff.
- Exposure uses a causal left endpoint over at most 1.6 s between snapshots, clipped to input expiry. Research integration continues during annotated recovery. Historical v2.0 and v2.5 paused during marked recovery.
- The separate fast detector uses the trailing 5 s local FSR floor and discards partial events across skipped sequences, clipping or an interval over 80 ms. Timing and count estimates require fixture validation.

## 7. Future research only

Force/temperature artifact compensation requires dry controlled load/temperature calibration followed by independent wet trials, with colocated measurements and explicit model coefficients. Never subtract an assumed force correction [R8,R12]. Local mechanical drift may motivate socket-fit research, but one FSR cannot determine residual limb volume or overall fit [R9,R14]. Longitudinal outcome studies, calibrated physical units, evaluation of sensor contact, electrical safety review and ethical approval where applicable are prerequisites before clinical use. No human trials are implied by this dashboard specification.

## References

- **R1.** Peery, J. T., Ledoux, W. R., & Klute, G. K. (2005). Residual-limb skin temperature in transtibial sockets. *Journal of Rehabilitation Research and Development, 42*(2), 147–154. https://pubmed.ncbi.nlm.nih.gov/15944879/ ; https://doi.org/10.1682/jrrd.2004.01.0013
- **R2.** Klute, G. K., Huff, E., & Ledoux, W. R. (2014). Does activity affect residual limb skin temperatures? *Clinical Orthopaedics and Related Research, 472*, 3062–3067. https://pubmed.ncbi.nlm.nih.gov/24964887/ ; https://pmc.ncbi.nlm.nih.gov/articles/PMC4160497/ ; https://doi.org/10.1007/s11999-014-3741-4
- **R3.** Hester, J., & Shepherd, M. (2026). Temperature and moisture management and mitigation techniques in prosthetic sockets and liners: A rapid review. *Prosthetics and Orthotics International*, advance online publication. https://doi.org/10.1097/PXR.0000000000000535
- **R4.** Edwards, R., Murray, L., & Buis, A. (2025). The role of human thermoregulation in thermal discomfort in lower-limb prosthetics: A scoping review. *Canadian Prosthetics & Orthotics Journal, 8*(1). https://doi.org/10.33137/cpoj.v8i1.43073 ; https://pubmed.ncbi.nlm.nih.gov/40904915/
- **R5.** Kottner, J., Black, J., Call, E., Gefen, A., & Santamaria, N. (2018). Microclimate: A critical review in the context of pressure ulcer prevention. *Clinical Biomechanics, 59*, 62–70. https://pubmed.ncbi.nlm.nih.gov/30199821/ ; https://doi.org/10.1016/j.clinbiomech.2018.09.010
- **R6.** Rushton, R., & Richie, D. (2024). Friction blisters of the feet: A critical assessment of current prevention strategies. *Journal of Athletic Training, 59*(1), 8–21. https://doi.org/10.4085/1062-6050-0341.22 ; companion causation review: https://pubmed.ncbi.nlm.nih.gov/36701751/
- **R7.** Influence of epidermal hydration on the friction of human skin against textiles. (2008 online publication). https://pubmed.ncbi.nlm.nih.gov/18331977/ ; https://pmc.ncbi.nlm.nih.gov/articles/PMC2607440/
- **R8.** Hamed, S. H., et al. (2012). Construction, in vitro and in vivo evaluation of an in-house conductance meter for measurement of skin hydration. *Medical Engineering & Physics, 34*(10), 1471–1476. https://pubmed.ncbi.nlm.nih.gov/22430060/ ; https://doi.org/10.1016/j.medengphy.2012.02.008
- **R9.** Armitage, L., Cho, K., Sparling, T. L., Sleeman, T., Alici, G., & Sreenivasa, M. (2026). The use of residual lower limb–prosthetic socket interface pressure measurements to inform clinical decisions: A systematic review. *Journal of Biomechanics, 199*, 113187. https://doi.org/10.1016/j.jbiomech.2026.113187 ; https://pubmed.ncbi.nlm.nih.gov/41740440/
- **R10.** Davies, K. C., et al. (2020). Using perforated liners to combat the detrimental effects of excessive sweating in lower limb prosthesis users. https://pubmed.ncbi.nlm.nih.gov/37614406/ ; https://pmc.ncbi.nlm.nih.gov/articles/PMC10443502/ ; https://doi.org/10.33137/cpoj.v3i2.34610
- **R11.** McGrath, M., et al. (2021). Using a sweating residuum/socket interface simulator for the evaluation of sweat management liners in lower limb prosthetics. https://pubmed.ncbi.nlm.nih.gov/37614936/ ; https://doi.org/10.33137/cpoj.v4i1.35213
- **R12.** Interlink Electronics. *FSR integration guide and evaluation parts catalog*. Manufacturer guidance on calibration, hysteresis and repeatability; consult exact sensor model datasheet before quantitative calibration. https://device.report/m/602ddc908f59fe203daf44008cedcc513c01d67cf7d397e030fa33a48e6852ed
- **R13.** Hyndman, R. J., & Athanasopoulos, G. *Forecasting: Principles and Practice*, 3rd ed. OTexts, chapter 5 (forecast evaluation and uncertainty). https://otexts.robjhyndman.com/fpp3/toolbox.html
- **R14.** Objective measurement methods for the evaluation of socket comfort in patients with transfemoral amputation: A systematic review. (2025). https://pubmed.ncbi.nlm.nih.gov/40521094/

- **R15.** SciPy API reference on Theil–Sen median pairwise slopes and the joint intercept. Statistical software documentation. https://docs.scipy.org/doc/scipy/reference/generated/scipy.stats.theilslopes.html
- **R16.** Hyndman and Athanasopoulos. Point forecast accuracy and time series cross-validation, sections 5.8 and 5.10. Statistical textbook. https://otexts.com/fpp3/toolbox.html

R1, R2, R5–R11 and R14 are journal publications. R3 and R4 are reviews, R12 is manufacturer guidance, and R13, R15 and R16 are statistical methodology references. Gerhardt et al. [R7] studied skin–textile friction. Rushton and Richie [R6] reviewed foot blister mechanisms and prevention. Those scopes differ from the circuit and local FSR data here.

### Forecast comparison and design evidence

The v3.0-research live forecast remains gated. The [follow-up experiment](docs/validation.md) evaluates persistence, ordinary least squares, Theil–Sen and a fixed damped OLS comparator at 15, 30, 60 and 120 s. Its time-ordered shared-target comparisons and censoring follow the experimental principles in R13 and R16. The fixed 60 s damping scale is a candidate engineering choice inspired by damped extrapolation, not a fitted Holt model or a validated socket-specific parameter. [Forecasting: Principles and Practice, damped trend](https://otexts.com/fpp3/holt.html)

The recorded thermal comparison favors persistence on shared targets. The electrode trace provides no live projection that passes the gates. The stress fixture exercises noisy ramps, steps, saturation, plateaus, cooling and acquisition gaps. Synthetic behavior cannot establish experimental predictive performance. Hardware references and the difference between nominal design and verified as-built connections are documented in the [hardware guide](docs/hardware.md).
