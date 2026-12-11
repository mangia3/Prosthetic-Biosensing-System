# Schematic revision history

| Revision | Evidence and role |
| --- | --- |
| Five-block Rev A (2026-11-23) | Primary construction reference, supplied as `five-block-rev-a.png` in the local archive. Shows the analog 3.3 V MCP1700 rail, buffer, Sallen–Key filter, AC coupling, R6, mux, TIA and rectifier. Its WROOM-32 DAC, I²C map, ADC loading channel and numerical current assumptions belong to that design. |
| Later course KiCad | [Unchanged editable original](ece6781-final-project.kicad_sch), SHA-256 `ec165fc73eecae3aa9a449bad0ae8779ce61a96bea1156ac14e70ac5595c2458`. Supplies the AD9833, clamps, additional series resistors and TIA feedback capacitor. The original PNG and rendered vector are local. |
| Reconciled R1 | [Proposed documentation](reconciled-r1/prosthetic-reconciled-r1.kicad_sch). Connects firmware-defined GPIOs and ADC paths, integrates the Rev A analog regulator and supporting capacitors as provisional topology, retains the later analog protection, and labels optional pull-ups and separate board power. Physical verification is pending. |

The unchanged Rev A PNG SHA-256 is `187deddf0f89a1f5c57ba71b1b6189309499074f3cb0d3e0191a6465e645c9e1`. The untampered drawings and original recordings are available in the local archive. Photos supplement layout and placement. They do not establish the unmarked component values, rail wiring, module pinout, or jumper settings.

## ERC and connectivity

| Version | Electrical-rule results |
| --- | --- |
| Original | 47 errors and 10 warnings with relevant standard libraries present. See [full ERC report](exports/erc.json), [all findings categorized individually](exports/erc-categorized.csv), [original netlist](exports/course-design.xml), and [original BOM](exports/course-design-bom.csv). |
| R1 | 0 errors and 0 warnings in KiCad 10.0.6. Same stock rule settings, no new suppressions or exclusions. See [ERC report](reconciled-r1/exports/erc.json), [categorized export](reconciled-r1/exports/erc-categorized.csv), [netlist](reconciled-r1/exports/reconciled-r1.xml), and [BOM](reconciled-r1/exports/reconciled-r1-bom.csv). |

The original errors mix absent functional links with deliberate unused ports, undriven-power declarations, and duplicate logical probe pin labels. Library and footprint-link warnings are schematic metadata. The original CAD routes SDA/SCL to GPIO18/GPIO9, omits the DDS and FSR links to board GPIO, grounds ADS1115 ADDR and leaves AIN3 and covered ADD0 open. These differences do not demonstrate that the working breadboard was miswired.

R1 uses software-defined GPIO23/22, ADDR → SCL, AIN0 → envelope, AIN3 → buffered V_MID, and GPIO2 for the FSR. It declares the unused ADC and mux terminals and unused external DevKit header contacts. The native USB circuit lives on the DevKit. Distinct logical probe connector pins and local symbols close the duplicate-pin and unresolved-library findings. R1 uses the LDO output as the analog supply driver and places flags on the battery input, external board input and common ground. Each flag describes an external source or return declaration. Onboard regulator topology, real supply selection, decoupling, and whether the extra series parts were installed remain physical checks. The BOM omits unverified PCB footprints for the breadboard.

Run `python tools/export_schematic.py --revision original` and `python tools/export_schematic.py --revision r1` from the repository root with KiCad 10.0.6 and standard libraries configured. The R1 vector preview is generated under `reconciled-r1/exports/`. The exported netlist source path is normalized for portability. See the [hardware verification checklist](../../docs/physical-verification.md).
