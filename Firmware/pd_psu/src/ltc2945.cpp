#include "ltc2945.h"
#include "config.h"
#include "i2c_bus.h"

namespace {
constexpr uint8_t REG_CONTROL = 0x00, REG_ALERT = 0x01;
constexpr uint8_t REG_DSENSE = 0x14, REG_VIN = 0x1E, REG_ADIN = 0x28;
constexpr float LSB_DSENSE_MV = 0.025f;   // 25 uV
constexpr float LSB_VIN_V = 0.025f;       // 25 mV
constexpr float LSB_ADIN_V = 0.0005f;     // 0.5 mV

// 12-bit results are left-justified across two registers. Returns -1 on an I2C error.
int read12(uint8_t reg) {
  uint8_t b[2];
  return i2c::read(I2C_MON, reg, b, 2) ? (b[0] << 4) | (b[1] >> 4) : -1;
}
}  // namespace

namespace ltc2945 {
volatile float gain = 1.0f;

bool begin() {
  uint8_t c;
  if (!i2c::read(I2C_MON, REG_CONTROL, &c, 1)) return false;
  i2c::write(I2C_MON, REG_ALERT, 0x00);     // alerts off; protections run in firmware
  return i2c::write(I2C_MON, REG_CONTROL, 0x05);  // continuous scan, VIN = SENSE+ (VBUS)
}

bool read(Measurement &m) {
  int ds = read12(REG_DSENSE), vin = read12(REG_VIN), ad = read12(REG_ADIN);
  m.ok = ds >= 0 && vin >= 0 && ad >= 0;
  if (!m.ok) return false;
  m.amps = ds * LSB_DSENSE_MV / SHUNT_MOHM;
  m.vbus = vin * LSB_VIN_V;
  m.vout = ad * LSB_ADIN_V * ADIN_DIVIDER * gain;
  return true;
}
}  // namespace ltc2945
