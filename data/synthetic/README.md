# Synthetic acquisition fixtures

Run `python tools/mock_server.py --scenario trial --seed 4781`. The Python generator uses a seeded noise source and monotonic virtual clock. The playback speed does not change sample timestamps. The mux reads alternating channels every 0.88 s, independent pairs arrive every 1.76 s, snapshots are every 0.5 s and fast force rows every 0.02 s.

| Device time (s) | Programmed event |
| --- | --- |
| 0–150 | Stable front end after startup; baseline annotation at 150 s. |
| 151–159 | Common-mode pulse with a peak at 155 s. |
| 158–478 | Gradual electrode and heat ramp, each capped independently. |
| 165–185 | 20 dry loading pulses, nominal peaks at 165.25 + integer seconds. |
| 400–455 | 55 loading pulses during elevated electrode response, nominal peaks at 400.25 + integer seconds. |
| 435–515 | Sustained loading level shift spanning the start of rest. |
| 500–640 | Recovery annotations at the boundaries. Illustrative decay starts at 500 s. |
| 660–800 | Fault scenario only. Negative response 660–700, offset 720–741, transient 750–751, saturation 760–765, dropout 770–774 and boot/tare revision change at 800. |

The wet and heat profiles omit the other ramp; common shifts both electrode values while preserving the differential. The data exercises engineering features and does not model human physiology. Ground truth describes programmed signal patterns. See the [software backtest](../../docs/results/validation.json).

The stress profile (validation seed 4784) steps the electrode at 325 s, raises noise between 250 and 450 s, adds a spike near 383 s, clips 450?458 s and drops observations 565?572 s. Its temperature plateaus before cooling at 500 s.
