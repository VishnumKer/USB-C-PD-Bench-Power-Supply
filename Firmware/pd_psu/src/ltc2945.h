// LTC2945 wide-range power monitor: VBUS on SENSE+, Vout on ADIN (via /14 divider), current via R1.
#pragma once
#include <stdint.h>

struct Measurement {
  float vout = 0;   // V, output terminals
  float vbus = 0;   // V, charger side
  float amps = 0;   // A, through R1
  bool ok = false;
};

namespace ltc2945 {
extern volatile float gain;   // per-board voltage calibration, set from settings
constexpr float GAIN_MIN = 0.97f, GAIN_MAX = 1.03f;
bool begin();
bool read(Measurement &m);
}
