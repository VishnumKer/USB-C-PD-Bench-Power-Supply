// User settings, memories and protection limits, stored in NVS ("psu" namespace).
#pragma once
#include <stdint.h>

enum Theme : uint8_t { THEME_INSTRUMENT, THEME_MODERN, THEME_BRAND, THEME_BRAND_NAVY, THEME_COUNT };
enum WifiMode : uint8_t { CFG_WIFI_OFF, CFG_WIFI_AP, CFG_WIFI_STA };

struct Slot { bool used; uint16_t mv, ma; };
struct Limit { bool on; uint16_t val; };   // OVP/OCP in mV/mA, OPP in W

struct Settings {
  uint8_t theme = THEME_INSTRUMENT;
  bool leftHand = false;       // switch on the left: screen rotated 180 degrees
  bool restoreLast = false;    // power-up: false = safe 5 V
  bool liveApply = false;      // edits: false = on confirm
  uint8_t wifi = CFG_WIFI_AP;
  uint8_t bright = 80;         // %
  uint16_t dimSec = 60;        // 0 = never
  Limit ovp{true, 21500}, ocp{true, 3300}, opp{true, 65};
  Slot mem[4] = {{true, 5000, 1000}, {true, 3300, 300}, {false, 0, 0}, {false, 0, 0}};
  uint16_t lastMv = 12000, lastMa = 2000;
};

extern Settings cfg;

namespace settings {
void load();
void markDirty();      // saves 2 s after the last change
void loop();           // call often from the UI task
}
