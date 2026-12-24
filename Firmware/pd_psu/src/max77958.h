// MAX77958 USB-PD controller, sink role, driven by OPCode commands.
// Reference: docs/max77958-opcode-guide.pdf (Rev 5, 7/2024).
#pragma once
#include <stdint.h>

struct Pdo {
  enum Type : uint8_t { FIXED, PPS, OTHER } type;
  uint8_t pos;      // 1-based position in the Source_Capabilities message
  uint16_t mv;      // fixed voltage
  uint16_t mvMin;   // PPS range
  uint16_t mvMax;
  uint16_t ma;      // max current
};

struct SourceCaps {
  uint8_t count = 0;     // number of PDOs
  uint8_t selected = 0;  // position the chip has a contract on (0 = none)
  Pdo pdo[7];
  uint16_t maxW() const;  // rated power, for the status bar
};

enum class PpsResult : uint8_t {
  SENT = 0, BAD_POSITION = 1, BAD_VOLTAGE = 2, BAD_CURRENT = 3, PPS_OFF = 4,
  NOT_READY = 5, PD20 = 6, SINK_TX_NG = 7, NO_REPLY = 0xFF,
};

struct PdStatus {
  bool attachedSink = false;  // CC state machine reports SINK
  bool vbus = false;
  bool psRdy = false;         // last PD message was PS_RDY
  uint8_t ccCurrent = 0;      // Type-C advertised current: 0 none, 1 default, 2 1.5 A, 3 3 A
};

namespace max77958 {
bool begin();                                        // checks ID, sets interrupt masks
bool readSourceCaps(SourceCaps &caps);               // opcode 0x30
bool requestFixed(uint8_t pos);                      // opcode 0x32
bool setPps(bool on, uint16_t mv, uint16_t ma);      // opcode 0x3C (must be on before 0x3A)
PpsResult requestPps(uint8_t pos, uint16_t mv, uint16_t ma);  // opcode 0x3A
bool readStatus(PdStatus &st);
const char *ppsResultText(PpsResult r);
}  // namespace max77958
