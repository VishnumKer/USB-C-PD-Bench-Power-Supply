#include "max77958.h"
#include <Arduino.h>
#include "config.h"
#include "i2c_bus.h"

namespace {
constexpr uint8_t REG_ID = 0x00;
constexpr uint8_t REG_UIC_INT = 0x04;      // 0x04..0x06 interrupt registers, clear on read
constexpr uint8_t REG_STATUS = 0x08;       // 0x08..0x0F status registers
constexpr uint8_t REG_UIC_INT_M = 0x10;    // 0x10..0x12 interrupt masks
constexpr uint8_t REG_OP_OUT = 0x21;       // AP_DATAOUT0 = opcode, 0x22.. payload
constexpr uint8_t REG_OP_END = 0x41;       // writing here starts the command
constexpr uint8_t REG_OP_IN = 0x51;        // AP_DATAIN0 = opcode echo, 0x52.. reply
constexpr uint8_t INT_APCMDRES = 0x80;     // UIC_INT bit 7

uint32_t le32(const uint8_t *b) { return b[0] | b[1] << 8 | b[2] << 16 | (uint32_t)b[3] << 24; }

// Sends an opcode with an optional payload and waits for APCmdResI, then reads n reply bytes.
bool cmd(uint8_t op, const uint8_t *arg, uint8_t argLen, uint8_t *reply, uint8_t n, uint32_t timeoutMs = 1500) {
  uint8_t ints[3], echo = 0;
  if (!i2c::read(I2C_PD, REG_UIC_INT, ints, 3)) return false;      // clear stale interrupts
  if (!i2c::write(I2C_PD, REG_OP_OUT, op)) return false;
  if (argLen && !i2c::writeBlock(I2C_PD, REG_OP_OUT + 1, arg, argLen)) return false;
  if (!i2c::write(I2C_PD, REG_OP_END, 0)) return false;
  for (uint32_t t = millis(); millis() - t < timeoutMs;) {
    for (int i = 0; i < 20 && digitalRead(PIN_PD_INTB); i++) delay(1);
    if (!i2c::read(I2C_PD, REG_UIC_INT, ints, 1)) return false;
    if (ints[0] & INT_APCMDRES) {
      if (!i2c::read(I2C_PD, REG_OP_IN, &echo, 1) || echo != op) return false;
      return !n || i2c::read(I2C_PD, REG_OP_IN + 1, reply, n);
    }
  }
  return false;
}

Pdo decode(uint32_t p, uint8_t pos) {
  Pdo d{};
  d.pos = pos;
  if ((p >> 30) == 0) {                       // fixed supply
    d.type = Pdo::FIXED;
    d.mv = ((p >> 10) & 0x3FF) * 50;
    d.ma = (p & 0x3FF) * 10;
  } else if ((p >> 28) == 0xC) {              // programmable power supply APDO
    d.type = Pdo::PPS;
    d.mvMax = ((p >> 17) & 0xFF) * 100;
    d.mvMin = ((p >> 8) & 0xFF) * 100;
    d.ma = (p & 0x7F) * 50;
  } else {
    d.type = Pdo::OTHER;
  }
  return d;
}
}  // namespace

uint16_t SourceCaps::maxW() const {
  uint32_t best = 0;
  for (int i = 0; i < count; i++) {
    const Pdo &p = pdo[i];
    uint32_t mw = p.type == Pdo::FIXED ? (uint32_t)p.mv * p.ma / 1000
                : p.type == Pdo::PPS   ? (uint32_t)p.mvMax * p.ma / 1000 : 0;
    best = max(best, mw);
  }
  return (best + 500) / 1000;
}

namespace max77958 {

bool begin() {
  uint8_t id[4], tmp[3];
  if (!i2c::read(I2C_PD, REG_ID, id, 4) || id[0] != 0x58) return false;
  i2c::write(I2C_PD, REG_UIC_INT_M, 0x7F);      // only APCmdResI drives INTB
  i2c::write(I2C_PD, REG_UIC_INT_M + 1, 0xFF);
  i2c::write(I2C_PD, REG_UIC_INT_M + 2, 0xFF);
  i2c::read(I2C_PD, REG_UIC_INT, tmp, 3);
  return true;
}

bool readSourceCaps(SourceCaps &caps) {
  uint8_t b[29];
  if (!cmd(0x30, nullptr, 0, b, sizeof b)) return false;
  caps.count = min<uint8_t>(b[0] & 7, 7);
  caps.selected = (b[0] >> 3) & 7;
  for (int i = 0; i < caps.count; i++) caps.pdo[i] = decode(le32(b + 1 + 4 * i), i + 1);
  return true;
}

bool requestFixed(uint8_t pos) {
  uint8_t a = pos & 7;
  return cmd(0x32, &a, 1, nullptr, 0);
}

bool setPps(bool on, uint16_t mv, uint16_t ma) {
  uint16_t v = mv / 20;
  uint8_t a[4] = {uint8_t(on ? 1 : 0), uint8_t(v & 0xFF), uint8_t(v >> 8), uint8_t((ma / 50) & 0x7F)};
  uint8_t r = 0xFF;
  if (!cmd(0x3C, a, sizeof a, &r, 1)) return false;
  return (r == 1) == on;                        // reply: 0 = PPS off, 1 = PPS on
}

PpsResult requestPps(uint8_t pos, uint16_t mv, uint16_t ma) {
  uint16_t v = mv / 20;
  uint8_t a[4] = {pos, uint8_t(v & 0xFF), uint8_t(v >> 8), uint8_t((ma / 50) & 0x7F)};
  uint8_t r = 0xFF;
  if (!cmd(0x3A, a, sizeof a, &r, 1)) return PpsResult::NO_REPLY;
  return r <= 7 ? (PpsResult)r : PpsResult::NO_REPLY;
}

bool readStatus(PdStatus &st) {
  uint8_t s[8];
  if (!i2c::read(I2C_PD, REG_STATUS, s, 8)) return false;
  st.vbus = s[2] & 0x80;                        // BC status: VBUS detected
  st.attachedSink = (s[4] & 7) == 1;            // CC status 0: CCStat = SINK
  st.ccCurrent = (s[4] >> 4) & 3;
  st.psRdy = s[7] & 0x10;                       // PD status 1: PS_RDY received
  return true;
}

const char *ppsResultText(PpsResult r) {
  switch (r) {
    case PpsResult::SENT: return "OK";
    case PpsResult::BAD_POSITION: return "invalid APDO";
    case PpsResult::BAD_VOLTAGE: return "voltage out of range";
    case PpsResult::BAD_CURRENT: return "current out of range";
    case PpsResult::PPS_OFF: return "PPS not enabled";
    case PpsResult::NOT_READY: return "PD not ready";
    case PpsResult::PD20: return "PD 2.0 charger";
    case PpsResult::SINK_TX_NG: return "charger busy";
    default: return "no reply";
  }
}

}  // namespace max77958
