# Hardware reconstruction

The team built the working breadboard primarily from the five-block Rev A reference and made iterative changes. The later course KiCad file documents additional details. Treat inconsistencies between these drawings and the tested firmware as documentation findings. Photos and the demonstration establish the assembly context and qualitative operation. Individual component values, straps and lead routes require physical inspection.

Use the [R1 design and revision history](../hardware/schematic/README.md), [wiring table](../hardware/wiring.csv), [annotated BOM](../hardware/bom.csv), and [physical checklist](physical-verification.md) together. The [active firmware configuration](../include/config.h) defines the board-side interface.

| Subsystem | Documented R1 intent |
| --- | --- |
| ESP32-C6 and AD9833 module | GPIO11 SDATA, GPIO10 SCLK, GPIO1 FSYNC. Nominal 25 MHz module reference, 2 kHz startup setting with excitation off. The carrier header numbering must be checked on the actual module. |
| CD74HC4052E | GPIO20 S0, S1/enable/VEE referenced to ground in the single-supply design. Covered/reference correspond to the selected channel pair. Verify which lead reaches the outer ring and inner disc. |
| ADS1115 | Address 0x4B with ADDR on SCL. AIN0 is the rectified envelope and AIN3 is the buffered midpoint. Firmware samples both single-ended and subtracts their voltages. AIN1 sensing is disabled and AIN2 is inactive. |
| TMP117 pair | GPIO23 SDA, GPIO22 SCL. Covered ADD0 to GND (0x48) and reference ADD0 to V+ (0x49). |
| I²C pull-ups | The optional Rev A 4.7 kΩ pair is marked DNP in R1. Some compatible breakouts include pull-ups and regulation or level shifting. Measure the actual equivalent pull-ups and logic rail before fitting external resistors. |
| FSR | Divider node to GPIO2 and nominal 10 kΩ pull-down. Record raw counts, mV, and normalization after unloaded tare. |
| Supply and midpoint | Rev A's nominal 3×AA/MCP1700 3.3 V analog subsystem uses 1 µF input/output capacitors and a buffered 10 kΩ/10 kΩ midpoint. R1 shows a separate DevKit 5 V bench input and common circuit return. Confirm how the actual board was powered and how the carrier boards distribute power. |
| Analog current path | Retain C3 coupling, R6 100 kΩ, R14–R17 100 kΩ, D6–D13 rail clamps, and C6 100 pF across R7. These are course CAD values pending inspection. The two systems use different C6 designators. R1 uses C8 for the regulator output capacitor. |

## Remaining physical questions

- Map all GPIO and I²C lines, the three address straps, both ADC inputs, breakout pull-ups, carrier regulators and any level shifters. Rev A has a different MCU, DAC, and address map. The later CAD has different I²C GPIO routing, grounded ADS1115 ADDR, and a floating AIN3.
- Identify the battery and regulator paths, actual board revision, common return, power-source selection, bypassing and dropout over battery discharge. R1 leaves the source of the board's separate bench input outside the circuit boundary. Check the design against the board manufacturer's allowed inputs.
- Check R6, R14–R17, R7/C6 and clamp orientation with the unit unpowered. Verify that both current paths and the two-terminal electrodes match the schematic. Confirm the documented 10 mm disc, 22 mm outer diameter and 3 mm radial gap with calipers. Record materials, lead length, mounting, and connector polarity.
- Resolve the amplitude difference. For an assumed 400 mVpp DDS source and the nominal 10 kΩ/10 nF Sallen–Key values, the filtered 2 kHz peak before loading is about 78 mV. The simple nominal short-load model gives about 0.78 µA with 100 kΩ in its path, or 0.26 µA with 300 kΩ. The archive reaches 122 mV absolute envelope. Actual excitation, load, fitted components, and saturation need independent measurements. The earlier DAC-based calculation uses a different source.

The schematic, nominal circuit estimates and ERC are design documentation. Calibrate only with inert loads and fixtures. Absolute electrode conductance, humidity, force, tissue stress, and injury risk cannot be inferred from the reported voltages alone.

## Component references

- ESP32-C6 DevKitC-1 headers, onboard USB and power input options. [Espressif board guide](https://docs.espressif.com/projects/esp-dev-kits/en/latest/esp32c6/esp32-c6-devkitc-1/user_guide_v1.1.html)
- ADDR to SCL selects ADS1115 0x4B. AIN0, AIN3 and address pin numbers are package pins in the schematic. [ADS1115 data sheet](https://www.ti.com/lit/ds/symlink/ads1115.pdf)
- TMP117 address selection and ADD0/V+ numbering, and CD74HC4052E input and supply pin assignments. [TMP117 data sheet](https://www.ti.com/lit/ds/symlink/tmp117.pdf) · [CD74HC4052 data sheet](https://www.ti.com/lit/ds/symlink/cd74hc4052.pdf)
- AD9833 serial signals and MCP1700 voltage regulator. [AD9833 data sheet](https://www.analog.com/media/en/technical-documentation/data-sheets/ad9833.pdf) · [Microchip MCP1700](https://www.microchip.com/en-us/product/MCP1700)
- Examples of breakout implementations. Verify exact manufacturer, board revision, jumpers and onboard passives before applying these references to the physical unit. [Adafruit TMP117 breakout](https://learn.adafruit.com/adafruit-tmp117-high-accuracy-i2c-temperature-monitor/pinouts) · [Adafruit ADS1115 breakout](https://learn.adafruit.com/adafruit-4-channel-adc-breakouts/pinouts)
