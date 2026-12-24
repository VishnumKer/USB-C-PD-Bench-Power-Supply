# USB-C PD Bench Power Supply

A pocket-sized variable bench supply that runs from a USB-C PD charger.

![License](https://img.shields.io/badge/license-MIT-green) ![KiCad](https://img.shields.io/badge/KiCad-10-314CB0) ![MCU](https://img.shields.io/badge/MCU-ESP32--S3-E7352C)

![USB-C PD Bench Power Supply](docs/images/title-image.jpg)

A bench supply is bulky and mains-powered. A phone or laptop charger can do the same job through USB-C Power Delivery (PD) and Programmable Power Supply (PPS). This board negotiates voltage and current limit with the charger and passes that voltage to the output terminals. There is no transformer, heatsink or mains wiring.


> **Before you connect a load:** the rev 1 output is always live, and protections only raise an on-screen alarm. At plug-in the MAX77958 selects the charger's highest-power profile by itself, until the firmware drops it to 5 V (about 1–2 s). Connect your load only after the supply has booted.

## Front view

![Front view of the assembled supply](docs/images/front.jpg)

## Features

- Live voltage, current and power
- Energy counter (Wh, mAh, on-load time, average power, peak current, minimum voltage)
- Live V/I graph with optional power trace (10 s, 60 s, 5 min)
- Presets (3.3, 5, 9, 12, 15 and 20 V) and four memories (M1–M4)
- Fixed PDO picker and PPS setpoints
- PPS output correction and per-board voltage calibration
- Over-voltage, over-current and over-power **alarms**
- 1.69" colour display, four themes, left or right hand layout
- 5-way switch interface

Which voltages are available depends on your charger.

## How it works

![Block diagram](docs/images/block-diagram.png)

1. The **MAX77958** (Analog Devices) is the USB-C PD 3.0 / PPS controller. It negotiates with the charger.
2. The charger's output (VBUS) passes through a 10 mΩ shunt and an **LT4422** ideal diode to the output terminals.
3. The **LTC2945** (Analog Devices) measures voltage, current and power across the shunt.
4. The **ESP32-S3** reads both chips over I2C, drives the display and requests the voltage you set.

The block diagram is simplified. The [schematic](Hardware/schematic.pdf) is the reference.

## Assembled PCB

![Back side of the PCB with the 5-way switch and output terminals (3D render)](docs/images/pcb-back.png)

All the electronics sit on a single compact four-layer board, with the display and 5-way switch on one side and the control and power circuitry on the other. Once soldered and programmed, it drops into the 3D-printed enclosure. The image is a 3D render of the display side.

## Hardware

| Block | Part | Notes |
|---|---|---|
| PD input | MAX77958 | I2C address 0x25, INTB to ESP32 IO4 |
| Shunt and monitor | 10 mΩ + LTC2945 | I2C address 0x67, ALERT to IO2 |
| Output path | LT4422 ideal diode | Reverse-current protection |
| Internal rails | LT3120 (5 V), ADP124 (3.3 V) | Powered from VBUS |
| MCU | ESP32-S3-WROOM-1 (N8R8) | I2C on IO8 (SDA) and IO9 (SCL) |
| Display | 1.69" IPS ST7789V, 280×240 | Backlight PWM through an AO3400A (IO5) |
| Input | 5-way navigation switch | Up IO40, Down IO41, Left IO39, Right IO14, Centre IO38 |

## Specifications

| Item | Value |
|---|---|
| Input | USB-C PD charger (PPS optional) |
| Output voltage | Set by the charger; presets 3.3 to 20 V |
| PPS resolution (request) | 20 mV, 50 mA |
| Current shunt | 10 mΩ |
| Current reading resolution | 2.5 mA (LTC2945, 25 µV step) |
| PCB | 4 layers, 1.6 mm, about 84 × 45 mm |

## Repository structure

```
.
├── Firmware/          Arduino sketch, web page, tools, UI mockups
├── Hardware/          KiCad project and schematic PDF
│   ├── bom/           Bill of materials
│   └── production/    Gerbers, drill and assembly files
├── STL/               3D-printable case, bottom cover and thumbstick cap
├── docs/images/       Images used in this README
└── LICENSE
```

## Getting started

1. **Order the PCB and parts.** See [Hardware](Hardware/README.md).
2. **Print the enclosure:** [case](STL/Case.stl), [bottom cover](STL/Bottom.stl), [thumbstick cap](STL/Thumbstick.stl).
3. **Solder the board.**
4. **Flash the firmware** from a computer USB port. See [Firmware](Firmware/README.md).
5. **First power-up**, with nothing connected to the output:
   - The boot screen lists the charger's profiles, then the main screen shows 5.00 V.
   - Check the voltage reading against a multimeter.
   - With a PPS charger, load the 12 V preset. The status should show PPS and the output should read about 12 V.

## Using the supply

| Screen | Control | Action |
|---|---|---|
| Main | Up / Down | Nudge the voltage (0.1 V in PPS, next profile on fixed) |
| Main | Centre | Edit voltage, then current limit, then apply |
| Main (editing) | Left / Right, Up / Down | Choose digit, change value |
| Main (editing) | Hold Centre | Cancel the edit |
| Main, Graph, Energy | Left / Right | Change page |
| Main | Hold Up / Right / Down / Left | Recall M1 / M2 / M3 / M4 |
| Main | Hold Centre | Open the menu |
| Graph | Up / Down | Change time span |
| Graph | Centre | Show or hide the power trace |
| Energy | Centre, twice | Reset the counters |
| Profiles | Centre / Hold Centre | Load a profile / save to a memory |
| Alarm | Centre | Acknowledge |

Menu entries: Profiles, Source PDOs, Protection, Settings, Wi-Fi, About.

| Main | Graph | Energy |
|---|---|---|
| ![Main screen](docs/images/screens/main.png) | ![Graph screen](docs/images/screens/graph.png) | ![Energy screen](docs/images/screens/energy.png) |

*Screen renders from the UI design mockup, not device photos.*

## Known limitations (rev 1)

- The output is **always live** when VBUS is present. There is no hardware output on/off.
- Over-voltage, over-current and over-power are **alarm only**. In PPS mode the current limit is enforced by the charger.
- A current limit below 1 A is handled as a software alarm only.
- Without PPS, a setting below the charger's lowest profile (normally 5 V) gives that profile. **The 3.3 V preset then outputs 5 V.** Check the display before connecting a load.
- PPS output correction cannot request less than the charger's PPS minimum. With a 5–20 V PPS charger, a 5.00 V setting that reads high stays uncorrected; a charger with PPS from 3.3 V avoids this.
- Do not use this supply to charge Li-ion or LiPo batteries. It has no charge termination and cannot switch its output off.
- The Wi-Fi dashboard is disabled in the current firmware.
- The PCB has no BOOT or EN buttons, although the schematic shows them (SW1, SW2).

## Troubleshooting

| Problem | Try |
|---|---|
| No PPS, or voltage snaps to a fixed step | The charger does not offer PPS for that voltage. Check Menu → Source PDOs. |
| Voltage reading differs from the meter | Calibrate: Menu → Settings → V calibration (see [Firmware](Firmware/README.md#voltage-calibration-and-correction)). |
| Display shows noise | Lower `LCD_SPI_HZ` to 40 MHz in `config.h`. |

## License

Released under the [MIT License](LICENSE).

## Credits

Developed by [CircuitDigest](https://circuitdigest.com).
