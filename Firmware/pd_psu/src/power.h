// Power task: owns I2C, the MAX77958 and the LTC2945. Runs on core 0 at 10 Hz.
// The UI asks for a Target; the task carries it out and publishes a Snapshot.
#pragma once
#include <stdint.h>
#include "ltc2945.h"
#include "max77958.h"

enum class OutMode : uint8_t { BOOT, USB, FIXED, PPS };

struct Target {
  OutMode mode = OutMode::USB;
  uint8_t pos = 0;     // PDO / APDO position
  uint16_t mv = 5000;
  uint16_t ma = 1000;  // PPS operating current (= current limit)
};

struct Energy {
  double wh = 0, mah = 0;
  float onSeconds = 0;   // time with current flowing
  float peakA = 0;
  float minV = 99;
  double sumW = 0;
  uint32_t samples = 0;
  float avgW() const { return samples ? sumW / samples : 0; }
};

struct PowerSnapshot {
  bool pdOk = false, monOk = false, capsReady = false;
  SourceCaps caps;
  PdStatus status;
  OutMode mode = OutMode::BOOT;  // what is actually negotiated
  uint8_t pos = 0;
  uint16_t mv = 5000, ma = 0;
  Measurement meas;
  bool cl = false;               // PPS source is current limiting
  Energy energy;
  uint32_t errSeq = 0;           // bumps when a request fails; text in err
  char err[48] = "";
};

namespace power {
void begin();
void snapshot(PowerSnapshot &out);
void request(const Target &t);
void resetEnergy();
void pauseCorrection(bool on);   // hold the PPS output correction, e.g. while calibrating
// Copies up to n most recent samples, oldest first. Returns the number copied.
int history(float *v, float *a, int n);
}  // namespace power
