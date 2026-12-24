// PD Power Supply firmware - board configuration (rev 1)
#pragma once
#include <stdint.h>

#define FW_VERSION "0.3.0"

// ---------- Build options ----------
// Rev 2 wires IO21 to LT4422 SHDN. On rev 1 the output is always live.
#ifndef HW_OUTPUT_SWITCH
#define HW_OUTPUT_SWITCH 0
#endif

// ---------- Pins (from the netlist) ----------
constexpr int PIN_SDA = 8, PIN_SCL = 9;
constexpr int PIN_MON_ALERT = 2;   // LTC2945 ALERT (INTA), open drain, pulled up
constexpr int PIN_PD_INTB = 4;     // MAX77958 INTB, open drain, pulled up
constexpr int PIN_LCD_SCLK = 7, PIN_LCD_MOSI = 11, PIN_LCD_CS = 10, PIN_LCD_DC = 6, PIN_LCD_RST = 12;
constexpr int PIN_LCD_BL = 5;      // PWM -> Q1 AO3400A (high = on)
constexpr int PIN_OUT_SHDN = 21;   // rev 2 only
constexpr int PIN_BTN_UP = 40, PIN_BTN_DOWN = 41, PIN_BTN_LEFT = 39, PIN_BTN_RIGHT = 14, PIN_BTN_CENTER = 38;

// ---------- I2C devices ----------
constexpr uint8_t I2C_PD = 0x25;   // MAX77958 (GPIO6 tied to GND)
constexpr uint8_t I2C_MON = 0x67;  // LTC2945 (ADR1 high, ADR0 low)
constexpr uint32_t I2C_HZ = 400000;

// ---------- Measurement ----------
constexpr float SHUNT_MOHM = 10.0f;       // R1
constexpr float ADIN_DIVIDER = 14.0f;     // (R29 130k + R28 10k) / 10k - trim against a meter
constexpr uint32_t MEAS_PERIOD_MS = 100;  // LTC2945 converts all channels at ~7.5 Hz
constexpr int HISTORY_LEN = 3000;         // 5 min at 10 Hz (kept in PSRAM)

// ---------- USB PD ----------
constexpr uint32_t PPS_KEEPALIVE_MS = 5000;  // PD spec needs a request at least every 10 s
constexpr uint16_t PPS_MIN_LIMIT_MA = 1000;  // below this the limit becomes a software alarm
constexpr uint16_t SAFE_MV = 5000;

// ---------- Display ----------
constexpr int SCR_W = 280, SCR_H = 240;
constexpr uint32_t LCD_SPI_HZ = 80000000;    // drop to 40 MHz if the panel shows noise
constexpr uint32_t UI_FRAME_MS = 33;         // ~30 fps

// ---------- UI timing ----------
constexpr uint32_t BTN_LONG_MS = 1000;
constexpr uint32_t BTN_REPEAT_DELAY_MS = 400;
constexpr uint32_t EDIT_TIMEOUT_MS = 15000;
constexpr uint32_t TOAST_MS = 1800;
