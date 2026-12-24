# Firmware

Developed by CircuitDigest. Arduino-ESP32 with LovyanGFX and FreeRTOS tasks.

> The Wi-Fi dashboard is **disabled**: `pd_psu/pd_psu.ino` contains `#define NO_NET // TEMP: brownout test`. Do not treat Wi-Fi as a working feature yet.

| Path | Contents |
|---|---|
| `pd_psu/` | Arduino sketch (open `pd_psu.ino`) |
| `web/`, `tools/` | Web page source; font and web page generators |
| `mockups/` | UI mockups and simulator |

## Board package and settings

Install **esp32 by Espressif Systems** in the Arduino Boards Manager.

| Setting | Value |
|---|---|
| Board | ESP32S3 Dev Module |
| USB CDC On Boot | Enabled |
| Flash Size | 8MB |
| PSRAM | OPI PSRAM |
| Partition Scheme | 8M with spiffs (3MB APP/1.5MB SPIFFS) |

## Libraries

| Library | Version noted in the sketch |
|---|---|
| LovyanGFX | 1.2.x |
| ESP Async WebServer | 3.x |
| AsyncTCP | not stated |
| ArduinoJson | 7 |

All four are needed to compile, even with Wi-Fi disabled.

## Compile and flash

Flash from a computer USB port (5 V, no PD), using the native USB connector. Use **Upload** in the Arduino IDE, or compile from the repository root:

```bash
arduino-cli compile --fqbn "esp32:esp32:esp32s3:CDCOnBoot=cdc,FlashSize=8M,PSRAM=opi,PartitionScheme=default_8MB" --export-binaries Firmware/pd_psu
```

If the upload does not start, enter download mode by hand: hold SW1 (BOOT), tap SW2 (EN), release SW1, then upload again.

For a board with IO21 wired to the LT4422 SHDN pin, set `HW_OUTPUT_SWITCH` to 1 in `pd_psu/src/config.h`.

## Voltage calibration and correction

**Calibrate each board once.** Set the output to 5 V, connect a multimeter to the output terminals, then open Menu → Settings → V calibration. Press Centre, use Up / Down until the reading matches the meter, and press Centre again. The value is saved on the board.

**Correction (PPS only).** The charger sets the output, so it can sit slightly off the setting. In PPS mode the firmware adjusts its request in 20 mV steps, by at most 200 mV, until the measured output is close to the setting. It pauses while the Settings screen is open and while the current limit is active. Fixed profiles cannot be corrected.

Accuracy depends on the charger and your meter.

## Fonts

The generated fonts come from DejaVu Sans, Roboto (Apache 2.0) and Lato (SIL OFL 1.1). `tools/make_fonts.py` has font paths from the author's Mac; edit them before regenerating.

## Flow chart

![Firmware flow chart](../docs/images/firmware-flowchart.png)
