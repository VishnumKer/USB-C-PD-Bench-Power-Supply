// ST7789 240x280 IPS, used landscape (280x240). Every frame is drawn into a full-screen
// RGB565 sprite in PSRAM and pushed in one go, so the panel never shows a half-drawn frame.
#pragma once
#define LGFX_USE_V1
#include <LovyanGFX.hpp>

class LGFX : public lgfx::LGFX_Device {
  lgfx::Panel_ST7789 panel;
  lgfx::Bus_SPI bus;
  lgfx::Light_PWM light;
 public:
  LGFX();
};

namespace display {
void begin(bool leftHand);
void setRotation(bool leftHand);
void setBrightness(uint8_t percent);   // 0-100, smoothed
void loop();                           // brightness fade
lgfx::LGFX_Sprite &frame();
void push();
void radioQuiet(bool on);   // backlight off immediately while the Wi-Fi radio starts
}
