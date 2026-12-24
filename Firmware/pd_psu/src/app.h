// Application state and behaviour: a C++ port of the approved mockup (mockups/ui.js, class Model).
#pragma once
#include <stdint.h>
#include "buttons.h"
#include "power.h"

enum Screen : uint8_t { SCR_BOOT, SCR_MAIN, SCR_MENU, SCR_PROFILES, SCR_SOURCE, SCR_PROTECT, SCR_SETTINGS, SCR_WIFI, SCR_ABOUT,
                        SCR_SCAN, SCR_KBD, SCR_CONNECTING };
enum ToastKind : uint8_t { TOAST_INFO, TOAST_OK, TOAST_WARN };
enum RowAct : uint8_t {
  ACT_NONE, ACT_MEM, ACT_PRESET, ACT_FIXED, ACT_PPS, ACT_PROT_VAL, ACT_PROT_TOGGLE, ACT_SETTING, ACT_WIFI_MODE,
  ACT_WIFI_NET, ACT_SCAN_PICK, ACT_RESCAN,
};

struct Row {
  char label[28];
  char value[28];
  char tag[10];
  uint8_t tagKind;      // 0 ok, 1 muted, 2 warn
  bool header, disabled, dimVal;
  uint8_t bars;         // Wi-Fi signal 1-4, drawn as bars (0 = none)
  RowAct act;
  int8_t arg;
  const char *why;
};

struct EditState {
  bool active = false;
  bool fieldV = true;
  int8_t cur = 1;
  uint16_t mv = 0, ma = 0;
  int8_t fixIdx = 0;
  uint32_t t = 0;
};

// On-screen keyboard for the Wi-Fi password
enum KbdMode : uint8_t { KBD_LOWER, KBD_UPPER, KBD_NUM };
struct Kbd { char ssid[33]; char text[64]; int8_t r, c; KbdMode mode; };

struct Toast { char msg[64]; ToastKind kind; uint32_t t; bool on; };
struct Alarm { bool on; uint8_t kind; float val, lim; uint32_t t; };   // kind 0 OVP, 1 OCP, 2 OPP

struct App {
  PowerSnapshot ps;
  Screen screen = SCR_BOOT;
  uint8_t page = 0;               // 0 main, 1 graph, 2 energy
  int8_t sel = 0, scroll = 0, menuSel = 0;
  bool valEdit = false;
  EditState edit;
  // What the UI has asked the power task for (shown immediately; ps holds what was negotiated).
  OutMode mode = OutMode::USB;
  uint16_t vsetMv = 5000, isetMa = 1000, ialarmMa = 0;   // ialarm: PPS limit < 1 A becomes an alarm
  int8_t fixIdx = 0;
  Toast toast{};
  Alarm alarm{};
  bool ackd[3] = {};
  uint8_t tb = 1;                 // graph timebase 0:10 s 1:60 s 2:5 min
  bool showP = false;
  uint32_t resetArm = 0, bootT = 0, lastInput = 0;
  bool outOn = true;              // rev 2 output switch state
  Kbd kbd{};
  uint32_t connT0 = 0;
  Row rows[24];
  int nrows = 0;
};

extern App app;

namespace appl {
void begin();
void update(uint32_t now);      // pulls power snapshot, boot sequence, protections, timeouts
void input(Btn b, BtnEv ev);    // one button event from the input task
bool isImmediate(Btn b);        // see buttons::begin
void buildRows();               // fills app.rows for the current list screen
int fixedCount();
const Pdo *fixedAt(int k);
const Pdo *ppsFor(uint16_t mv);
bool pending();
uint16_t curLimitMa();
bool dimmed();
// Commands from the web page (called on the UI loop by net::loop)
void cmdSet(int mv, int ma);
void cmdNudge(int d);
void cmdPdo(int pos);
void cmdPreset(int i);
void cmdMem(int i, bool save);
void cmdAck();
void cmdCfg(const char *key, int val);
void cmdProt(const char *k, bool hasOn, bool on, bool hasVal, int val);
}
