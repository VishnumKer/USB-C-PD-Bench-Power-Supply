# Hardware

| Path | Contents |
|---|---|
| `PD power supply.kicad_*` | KiCad project |
| [`schematic.pdf`](schematic.pdf) | Schematic, exported from KiCad |
| [`bom/`](bom) | Bill of materials |
| [`production/`](production) | Gerbers, drill and assembly files |

## Ordering the PCB

Upload [PD_power_supply.zip](production/PD_power_supply.zip) to your PCB house. The same files are also unpacked in `production/`.

| Setting | Value |
|---|---|
| Layers | 4 |
| Thickness | 1.6 mm |
| Board size | about 84 × 45 mm |

| File | Contents |
|---|---|
| `*-F_Cu.gtl`, `*-In1_Cu.g1`, `*-In2_Cu.g2`, `*-B_Cu.gbl` | Copper layers |
| `*-F_Mask.gts`, `*-B_Mask.gbs` | Solder mask |
| `*-F_Silkscreen.gto`, `*-B_Silkscreen.gbo` | Silkscreen |
| `*-F_Paste.gtp`, `*-B_Paste.gbp` | Paste stencil |
| `*-Edge_Cuts.gm1` | Board outline |
| `*-PTH.drl`, `*-NPTH.drl`, `*-drl_map.gbr` | Drill files and maps |
| `positions.csv`, `designators.csv` | Assembly data |
| `netlist.ipc` | IPC-D-356 netlist |

## Bill of materials

| File | Contents |
|---|---|
| [bom.csv](bom/bom.csv) | Designator, footprint, quantity, value, LCSC part number |
| [ibom.html](bom/ibom.html) | Interactive BOM for placement; download and open in a browser |

SW1 and SW2 (BOOT and EN buttons) are in the schematic but not in this export, because they are not on the PCB.
