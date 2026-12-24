# Hardware

| Path | Contents |
|---|---|
| `PD power supply.kicad_*` | KiCad project |
| [`schematic.pdf`](schematic.pdf) | Schematic, exported from KiCad |
| [`bom/`](bom) | Bill of materials |
| [`production/`](production) | Gerber ZIP and assembly files |

## Ordering the PCB

Upload [PD_power_supply.zip](production/PD_power_supply.zip) to your PCB house. It holds the Gerbers and drill files.

| Setting | Value |
|---|---|
| Layers | 4 |
| Thickness | 1.6 mm |
| Board size | about 84 × 45 mm |

| File | Contents |
|---|---|
| `PD_power_supply.zip` | Copper, solder mask, silkscreen, paste, board outline and drill files |
| `positions.csv`, `designators.csv` | Assembly data |
| `netlist.ipc` | IPC-D-356 netlist |

## Bill of materials

| File | Contents |
|---|---|
| [bom.csv](bom/bom.csv) | Designator, footprint, quantity, value, LCSC part number |
| [ibom.html](bom/ibom.html) | Interactive BOM for placement; download and open in a browser |

SW1 and SW2 (BOOT and EN buttons) are in the schematic but not in this export, because they are not on the PCB.
