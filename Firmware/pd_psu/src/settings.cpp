#include "settings.h"
#include <Arduino.h>
#include <Preferences.h>
#include "ltc2945.h"

Settings cfg;

namespace {
constexpr uint32_t MAGIC = 0x50535531;   // "PSU1": bump when Settings layout changes
Preferences prefs;
uint32_t dirtyAt = 0;
bool dirty = false;
}

namespace settings {
void load() {
  prefs.begin("psu", false);
  // Own key, so adding it does not reset the other settings.
  float g = prefs.getFloat("vgain", 1.0f);
  if (g >= ltc2945::GAIN_MIN && g <= ltc2945::GAIN_MAX) ltc2945::gain = g;
  Settings tmp;
  if (prefs.getUInt("magic", 0) == MAGIC && prefs.getBytesLength("cfg") == sizeof(Settings)) {
    prefs.getBytes("cfg", &tmp, sizeof tmp);
    if (tmp.theme < THEME_COUNT && tmp.bright >= 10 && tmp.bright <= 100) cfg = tmp;
  }
}

void markDirty() {
  dirty = true;
  dirtyAt = millis();
}

void loop() {
  if (dirty && millis() - dirtyAt > 2000) {
    prefs.putBytes("cfg", &cfg, sizeof cfg);
    prefs.putUInt("magic", MAGIC);
    prefs.putFloat("vgain", ltc2945::gain);
    dirty = false;
  }
}
}  // namespace settings
