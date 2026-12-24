// Small I2C helpers. Only the power task touches the bus, so no locking is needed.
#pragma once
#include <Arduino.h>
#include <Wire.h>

namespace i2c {
inline void begin(int sda, int scl, uint32_t hz) {
  Wire.begin(sda, scl, hz);
  Wire.setTimeOut(50);
}
inline bool write(uint8_t dev, uint8_t reg, uint8_t val) {
  Wire.beginTransmission(dev);
  Wire.write(reg);
  Wire.write(val);
  return Wire.endTransmission() == 0;
}
inline bool writeBlock(uint8_t dev, uint8_t reg, const uint8_t *buf, uint8_t n) {
  Wire.beginTransmission(dev);
  Wire.write(reg);
  Wire.write(buf, n);
  return Wire.endTransmission() == 0;
}
inline bool read(uint8_t dev, uint8_t reg, uint8_t *buf, uint8_t n) {
  Wire.beginTransmission(dev);
  Wire.write(reg);
  if (Wire.endTransmission(false) != 0) return false;
  if (Wire.requestFrom(dev, n) != n) return false;
  while (n--) *buf++ = Wire.read();
  return true;
}
}  // namespace i2c
