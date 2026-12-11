# Physical verification checklist

Use dummy resistor or RC loads and an inert mounting fixture. Keep probes disconnected from people, including when using USB, a scope or a bench supply. Identify the prototype revision, fitted parts, power source and test instruments in the bench log.

| Check | What to measure and record |
| --- | --- |
| ☐ Powered-off continuity | Trace GPIO23/22 to every SDA/SCL terminal, GPIO11/10/1 to SDATA/SCLK/FSYNC, GPIO20 to mux S0, and GPIO2 to the FSR divider. Trace address straps, ADC AIN0/AIN3, mux drive/return, probe disc/ring, D6–D13 polarity, R6 and R14–R17, and R7/C6. Record measured resistor values and any disconnects. |
| ☐ Power and bus | Identify the real analog rail source and the DevKit source, regulator part numbers, capacitors and common ground. Verify source isolation and loaded rails over the intended battery range. Measure the effective I²C pull-ups and bus high level, then check rise time and repeated transfers with all breakouts attached. |
| ☐ I²C scan | With excitation off, scan for 0x48 (covered TMP117), 0x49 (reference TMP117), and 0x4B (ADS1115). If a device is missing or duplicated, disconnect and test modules independently and inspect their address straps. Confirm channel identity by warming one temperature sensor at a time. |
| ☐ Midpoint and ADC inputs | Measure the divider and buffered midpoint, nominally half the analog rail. Check loading and switch transients at V_MID and AIN3. Compare AIN0 and AIN3 independently using firmware readings and external measurements. Note clipping, ADC range, offset, settling and supply dependence. |
| ☐ Excitation and current limitation | With known dummy loads, measure DDS frequency, DC level and amplitude before and after the filter and limiter, including enable/disable and mux transitions. Confirm the fitted limiter, lead resistors, and clamp paths. Estimate normal and transient current from voltage across a known series element or a suitable calibrated current instrument, documenting bandwidth and fixture loading. |
| ☐ Resistance calibration | Apply open, short and known resistor/RC loads separately to both probe inputs. Log envelope minus midpoint, independent reference voltages, switching crosstalk and noise across the range. Repeat mounts and runs. Resolve the observed 122 mV peak before assigning physical conductance units. |
| ☐ Force calibration | With defined contact area and fixture geometry, tare unloaded and apply several independently known loads, including repeated loading and unloading. Save ADC count/mV, force, creep and hysteresis. Keep voltage-based reporting until the repeatability and calibration warrant new units. |
| ☐ Temperature response | Compare both sensors with a calibrated reference at multiple stable points and during a controlled step. Record mounting, thermal lag, offset and divergence under common conditions. |

Update the wiring table and the KiCad revision only after documenting the measured result. Mark each item verified, discrepant, or pending and retain scope captures and calibration logs privately. Electrical safety assessment and clinical studies require separate work.
