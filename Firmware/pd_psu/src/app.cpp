#include "app.h"
#include <Arduino.h>
#include <stdarg.h>
#include "config.h"
#include "display.h"
#include "kbd_layout.h"
#include "net.h"
#include "settings.h"

App app;

namespace {
struct Preset { const char *name; uint16_t mv, ma; };
const Preset PRESETS[] = {
  {"3.3 V Logic", 3300, 500}, {"5 V Logic", 5000, 1000}, {"9 V Rail", 9000, 2000},
  {"12 V Rail", 12000, 2000}, {"15 V Rail", 15000, 2000}, {"20 V Rail", 20000, 2000},
};
constexpr int NPRESET = sizeof PRESETS / sizeof PRESETS[0];
constexpr int MENU_N = 6;
const Screen MENU_TARGET[MENU_N] = {SCR_PROFILES, SCR_SOURCE, SCR_PROTECT, SCR_SETTINGS, SCR_WIFI, SCR_ABOUT};
const uint16_t DIM_OPTS[] = {0, 30, 60, 300};

const uint16_t DIG_V[] = {10000, 1000, 100, 20};   // last digit steps at PPS resolution
const uint16_t DIG_I[] = {1000, 100, 50};

int r20(int mv) { return (mv + 10) / 20 * 20; }
int r50(int ma) { return (ma + 25) / 50 * 50; }
template <class T> T clampv(T x, T a, T b) { return x < a ? a : x > b ? b : x; }

uint32_t cPendingAt = 0;       // rev 2: waiting to see if CENTER is double-pressed

void say(ToastKind k, const char *fmt, ...) {
  va_list a;
  va_start(a, fmt);
  vsnprintf(app.toast.msg, sizeof app.toast.msg, fmt, a);
  va_end(a);
  app.toast.kind = k;
  app.toast.t = millis();
  app.toast.on = true;
}

bool hasPps() {
  for (int i = 0; i < app.ps.caps.count; i++) if (app.ps.caps.pdo[i].type == Pdo::PPS) return true;
  return false;
}
bool ppsRange(uint16_t &lo, uint16_t &hi) {
  lo = 65535; hi = 0;
  for (int i = 0; i < app.ps.caps.count; i++) {
    const Pdo &p = app.ps.caps.pdo[i];
    if (p.type != Pdo::PPS) continue;
    lo = min(lo, p.mvMin); hi = max(hi, p.mvMax);
  }
  return hi > 0;
}

[[maybe_unused]] void setOutput(bool on) {
  app.outOn = on;
#if HW_OUTPUT_SWITCH
  digitalWrite(PIN_OUT_SHDN, on ? HIGH : LOW);   // LT4422 SHDN is active low
#endif
}

void rememberLast(uint16_t mv, uint16_t ma) {
  if (cfg.lastMv != mv || cfg.lastMa != ma) { cfg.lastMv = mv; cfg.lastMa = ma; settings::markDirty(); }
}

// Same rules as the mockup: PPS if an APDO covers the voltage, otherwise the nearest fixed PDO
// at or below it (with a warning), otherwise plain 5 V USB.
void apply(uint16_t mv, uint16_t ma, bool quiet) {
  rememberLast(mv, ma);
  if (!app.ps.caps.count) {
    app.mode = OutMode::USB; app.vsetMv = 5000; app.isetMa = ma; app.ialarmMa = 0;
    if (!quiet && abs((int)mv - 5000) > 10) say(TOAST_WARN, "No PD source: 5.00 V only");
    return;
  }
  if (const Pdo *p = appl::ppsFor(mv)) {
    app.mode = OutMode::PPS;
    app.vsetMv = r20(mv);
    app.isetMa = clampv<int>(r50(ma), PPS_MIN_LIMIT_MA, p->ma);
    app.ialarmMa = ma < PPS_MIN_LIMIT_MA ? ma : 0;
    if (app.ialarmMa && !quiet) say(TOAST_WARN, "PPS limit min 1.00 A; alarm at %.2f A", ma / 1000.0f);
    Target t; t.mode = OutMode::PPS; t.pos = p->pos; t.mv = app.vsetMv; t.ma = app.isetMa;
    power::request(t);
    return;
  }
  int k = 0;
  for (int i = 0; i < appl::fixedCount(); i++) if (appl::fixedAt(i)->mv <= mv + 5) k = i;
  const Pdo *f = appl::fixedAt(k);
  app.mode = OutMode::FIXED; app.fixIdx = k; app.vsetMv = f->mv; app.isetMa = min<uint16_t>(ma, f->ma); app.ialarmMa = 0;
  Target t; t.mode = OutMode::FIXED; t.pos = f->pos; t.mv = f->mv; t.ma = f->ma;
  power::request(t);
  if (!quiet && abs((int)f->mv - (int)mv) > 10)
    say(TOAST_WARN, "%s: %.2f V → %.2f V", hasPps() ? "Outside PPS range" : "No PPS", mv / 1000.0f, f->mv / 1000.0f);
}

void requestFixed(int k) {
  const Pdo *f = appl::fixedAt(k);
  if (!f) return;
  app.mode = OutMode::FIXED; app.fixIdx = k; app.vsetMv = f->mv; app.isetMa = min(app.isetMa, f->ma); app.ialarmMa = 0;
  rememberLast(f->mv, app.isetMa);
  Target t; t.mode = OutMode::FIXED; t.pos = f->pos; t.mv = f->mv; t.ma = f->ma;
  power::request(t);
}

void finishBoot() {
  app.screen = SCR_MAIN;
  app.page = 0;
  if (cfg.restoreLast) apply(cfg.lastMv, cfg.lastMa, true);
  else apply(SAFE_MV, cfg.lastMa, true);
}

// ---------- editing ----------
void startEdit(bool fieldV) {
  if (app.mode == OutMode::USB) fieldV = false;
  EditState &e = app.edit;
  e.active = true; e.fieldV = fieldV; e.cur = fieldV ? 1 : 0;
  e.mv = app.vsetMv; e.ma = appl::curLimitMa(); e.fixIdx = app.fixIdx; e.t = millis();
}

void commitEdit(bool keep) {
  EditState &e = app.edit;
  if (app.mode == OutMode::PPS) apply(e.mv, e.ma, keep);
  else {
    if (app.mode == OutMode::FIXED) requestFixed(e.fixIdx);
    app.isetMa = e.ma;
    rememberLast(app.vsetMv, e.ma);
  }
  if (!keep) e.active = false;
}

void editStep(int dir) {
  EditState &e = app.edit;
  e.t = millis();
  if (e.fieldV) {
    if (app.mode == OutMode::FIXED) {
      e.fixIdx = clampv<int>(e.fixIdx + dir, 0, appl::fixedCount() - 1);
      e.mv = appl::fixedAt(e.fixIdx)->mv;
    } else {
      uint16_t lo = 3300, hi = 21000;
      ppsRange(lo, hi);
      e.mv = clampv<int>(r20(e.mv + dir * DIG_V[e.cur]), lo, hi);
    }
  } else {
    e.ma = clampv<int>(r50(e.ma + dir * DIG_I[e.cur]), 50, 5000);
  }
  if (cfg.liveApply) commitEdit(true);
}

void editCursor(int dir) {
  EditState &e = app.edit;
  e.t = millis();
  if (e.fieldV && app.mode != OutMode::PPS) return;
  e.cur = clampv<int>(e.cur + dir, 0, e.fieldV ? 3 : 2);
}

void nudge(int dir) {
  if (app.mode == OutMode::PPS) {
    uint16_t lo, hi;
    ppsRange(lo, hi);
    apply(clampv<int>(r20(app.vsetMv + dir * 100), lo, hi), appl::curLimitMa(), true);
  } else if (app.mode == OutMode::FIXED) {
    int k = clampv<int>(app.fixIdx + dir, 0, appl::fixedCount() - 1);
    if (k != app.fixIdx) requestFixed(k);
  } else {
    say(TOAST_WARN, "No PD source: 5.00 V only");
  }
}

void recall(int n) {
  const Slot &m = cfg.mem[n];
  if (!m.used) { say(TOAST_WARN, "M%d is empty", n + 1); return; }
  app.toast.on = false;
  apply(m.mv, m.ma, false);
  if (!app.toast.on) say(TOAST_OK, "M%d recalled: %.2f V  %.2f A", n + 1, m.mv / 1000.0f, m.ma / 1000.0f);
}

void resetEnergy() {
  power::resetEnergy();
  say(TOAST_OK, "Counters reset");
}

// ---------- input ----------
void inMain(Btn b, BtnEv ev) {
  uint32_t now = millis();
  EditState &e = app.edit;
  bool ud = b == Btn::UP || b == Btn::DOWN, lr = b == Btn::LEFT || b == Btn::RIGHT;
  if (e.active) {
    if (ud && (ev == BtnEv::PRESS || ev == BtnEv::REPEAT)) editStep(b == Btn::UP ? 1 : -1);
    else if (lr && ev == BtnEv::PRESS) editCursor(b == Btn::LEFT ? -1 : 1);
    else if (b == Btn::CENTER && ev == BtnEv::SHORT) {
      if (e.fieldV) {
        if (!cfg.liveApply && app.mode == OutMode::FIXED) requestFixed(e.fixIdx);
        e.fieldV = false; e.cur = 0; e.t = now;
      } else {
        commitEdit(false);
        say(TOAST_OK, cfg.liveApply ? "Done" : "Applied");
      }
    } else if (b == Btn::CENTER && ev == BtnEv::LONG) {
      e.active = false;
      say(TOAST_WARN, "Edit cancelled");
    }
    return;
  }
  if (b != Btn::CENTER && ev == BtnEv::LONG) {         // hold arrow: memory recall
    const int slot[] = {0, 2, 3, 1};                    // UP M1, DOWN M3, LEFT M4, RIGHT M2
    recall(slot[(int)b]);
    return;
  }
  if (b == Btn::CENTER && ev == BtnEv::LONG) { app.screen = SCR_MENU; app.sel = app.menuSel; return; }
  if (ev != BtnEv::SHORT) return;
  if (lr) { app.page = (app.page + (b == Btn::RIGHT ? 1 : 2)) % 3; app.resetArm = 0; return; }
  if (app.page == 0) {
    if (ud) nudge(b == Btn::UP ? 1 : -1);
    if (b == Btn::CENTER) {
#if HW_OUTPUT_SWITCH
      if (cPendingAt && now - cPendingAt < 350) { cPendingAt = 0; setOutput(!app.outOn); say(TOAST_OK, app.outOn ? "Output ON" : "Output OFF"); }
      else cPendingAt = now;
#else
      startEdit(true);
#endif
    }
  } else if (app.page == 1) {
    if (ud) app.tb = clampv<int>(app.tb + (b == Btn::UP ? 1 : -1), 0, 2);
    if (b == Btn::CENTER) app.showP = !app.showP;
  } else if (b == Btn::CENTER) {
    if (app.resetArm && now - app.resetArm < 3000) { resetEnergy(); app.resetArm = 0; }
    else { app.resetArm = now; say(TOAST_WARN, "Press ● again to reset"); }
  }
}

void inMenu(Btn b, BtnEv ev) {
  if ((b == Btn::UP || b == Btn::DOWN) && (ev == BtnEv::PRESS || ev == BtnEv::REPEAT))
    app.sel = clampv<int>(app.sel + (b == Btn::DOWN ? 1 : -1), 0, MENU_N - 1);
  else if (b == Btn::LEFT && ev == BtnEv::PRESS) app.screen = SCR_MAIN;
  else if ((b == Btn::RIGHT && ev == BtnEv::PRESS) || (b == Btn::CENTER && ev == BtnEv::SHORT)) {
    app.menuSel = app.sel;
    app.screen = MENU_TARGET[app.sel];
    app.sel = 0; app.scroll = 0; app.valEdit = false;
    appl::buildRows();
    while (app.sel < app.nrows - 1 && app.rows[app.sel].header) app.sel++;
  }
}

// Every setting is edited the same way: select it with CENTER, change it with UP/DOWN.
void adjust(const Row &r, int d) {
  if (r.act == ACT_PROT_VAL) {
    if (r.arg == 0) cfg.ovp.val = clampv<int>(cfg.ovp.val + d * 100, 3300, 22000);
    if (r.arg == 1) cfg.ocp.val = clampv<int>(cfg.ocp.val + d * 50, 100, 5000);
    if (r.arg == 2) cfg.opp.val = clampv<int>(cfg.opp.val + d, 1, 100);
  } else if (r.act == ACT_PROT_TOGGLE) {
    Limit *l[] = {&cfg.ovp, &cfg.ocp, &cfg.opp};
    l[r.arg]->on = !l[r.arg]->on;
  } else if (r.act == ACT_WIFI_MODE) {
    cfg.wifi = clampv(cfg.wifi + d, 0, 2);
  } else if (r.act == ACT_SETTING) {
    switch (r.arg) {
      case 0: cfg.theme = clampv(cfg.theme + d, 0, THEME_COUNT - 1); break;
      case 1: cfg.leftHand = !cfg.leftHand; display::setRotation(cfg.leftHand); break;
      case 2: cfg.restoreLast = !cfg.restoreLast; break;
      case 3: cfg.liveApply = !cfg.liveApply; break;
      case 4: cfg.bright = clampv<int>(cfg.bright + d * 10, 10, 100); break;
      case 5: {
        int k = 0;
        for (int i = 0; i < 4; i++) if (DIM_OPTS[i] == cfg.dimSec) k = i;
        cfg.dimSec = DIM_OPTS[clampv(k + d, 0, 3)];
        break;
      }
      case 6: ltc2945::gain = clampv(ltc2945::gain + d * 0.0005f, ltc2945::GAIN_MIN, ltc2945::GAIN_MAX); break;
    }
  }
  settings::markDirty();
}

void openScan();
void startConnect(const char *ssid, const char *pass);

void doAct(const Row &r) {
  switch (r.act) {
    case ACT_MEM:
      if (cfg.mem[r.arg].used) { recall(r.arg); app.screen = SCR_MAIN; app.page = 0; }
      else say(TOAST_WARN, "Empty: hold ● to save here");
      break;
    case ACT_PRESET: {
      const Preset &p = PRESETS[r.arg];
      app.toast.on = false;
      apply(p.mv, p.ma, false);
      if (!app.toast.on) say(TOAST_OK, "%s loaded", p.name);
      app.screen = SCR_MAIN; app.page = 0;
      break;
    }
    case ACT_FIXED: {
      requestFixed(r.arg);
      say(TOAST_OK, "Requested %.2f V fixed", appl::fixedAt(r.arg)->mv / 1000.0f);
      app.screen = SCR_MAIN; app.page = 0;
      break;
    }
    case ACT_PPS: {
      const Pdo &p = app.ps.caps.pdo[r.arg];
      apply(clampv(cfg.lastMv, p.mvMin, p.mvMax), min(cfg.lastMa, p.ma), false);
      app.screen = SCR_MAIN; app.page = 0;
      startEdit(true);
      break;
    }
    case ACT_PROT_VAL:
    case ACT_PROT_TOGGLE:
    case ACT_SETTING:
    case ACT_WIFI_MODE:
      app.valEdit = true;     // UP/DOWN now change the value; CENTER or LEFT finishes
      break;
    case ACT_WIFI_NET: openScan(); break;
    case ACT_RESCAN: net::scanStart(); say(TOAST_INFO, "Scanning\u2026"); break;
    case ACT_SCAN_PICK: {
      const net::ScanEntry &e = net::scanAt(r.arg);
      if (net::knownNetwork(e.ssid) || !e.lock) startConnect(e.ssid, "");
      else {
        Kbd &k = app.kbd;
        snprintf(k.ssid, sizeof k.ssid, "%s", e.ssid);
        k.text[0] = 0; k.r = 0; k.c = 0; k.mode = KBD_LOWER;
        app.screen = SCR_KBD;
      }
      break;
    }
    default: break;
  }
}

void inList(Btn b, BtnEv ev) {
  appl::buildRows();
  Row &r = app.rows[app.sel];
  bool step = ev == BtnEv::PRESS || ev == BtnEv::REPEAT;
  if (app.valEdit) {
    if ((b == Btn::UP || b == Btn::DOWN) && step) adjust(r, b == Btn::UP ? 1 : -1);
    if ((b == Btn::CENTER && ev == BtnEv::SHORT) || (b == Btn::LEFT && ev == BtnEv::PRESS)) app.valEdit = false;
    return;
  }
  if ((b == Btn::UP || b == Btn::DOWN) && step) {
    int s = app.sel, d = b == Btn::DOWN ? 1 : -1;
    do { s += d; } while (s >= 0 && s < app.nrows && app.rows[s].header);
    if (s >= 0 && s < app.nrows) app.sel = s;
    return;
  }
  if (b == Btn::LEFT && ev == BtnEv::PRESS) { app.screen = SCR_MENU; app.sel = app.menuSel; return; }
  if (b == Btn::CENTER && ev == BtnEv::LONG && app.screen == SCR_PROFILES && r.act == ACT_MEM) {
    cfg.mem[r.arg] = {true, app.vsetMv, appl::curLimitMa()};
    settings::markDirty();
    say(TOAST_OK, "Saved to M%d", r.arg + 1);
    return;
  }
  if (!((b == Btn::CENTER && ev == BtnEv::SHORT) || (b == Btn::RIGHT && ev == BtnEv::PRESS))) return;
  if (r.disabled) { say(TOAST_WARN, "%s", r.why ? r.why : "Not available"); return; }
  doAct(r);
}

// ---------- Wi-Fi: scan list, keyboard, connect ----------
void openScan() {
  app.screen = SCR_SCAN; app.sel = 0; app.scroll = 0; app.valEdit = false;
  net::scanStart();
}

void startConnect(const char *ssid, const char *pass) {
  if (!pass[0] && net::knownNetwork(ssid)) { net::connect(ssid, nullptr); }
  else net::connect(ssid, pass);
  snprintf(app.kbd.ssid, sizeof app.kbd.ssid, "%s", ssid);
  app.connT0 = millis();
  app.screen = SCR_CONNECTING;
}

void typeKey(const char *key) {
  Kbd &k = app.kbd;
  if (!strcmp(key, "shift")) k.mode = k.mode == KBD_UPPER ? KBD_LOWER : KBD_UPPER;
  else if (!strcmp(key, "123")) k.mode = k.mode == KBD_NUM ? KBD_LOWER : KBD_NUM;
  else if (!strcmp(key, "del")) { size_t n = strlen(k.text); if (n) k.text[n - 1] = 0; }
  else if (!strcmp(key, "esc")) { app.screen = SCR_SCAN; }
  else if (!strcmp(key, "ok")) startConnect(k.ssid, k.text);
  else {
    size_t n = strlen(k.text);
    if (n < sizeof k.text - 1) { k.text[n] = !strcmp(key, "space") ? ' ' : key[0]; k.text[n + 1] = 0; }
    if (k.mode == KBD_UPPER) k.mode = KBD_LOWER;     // shift applies to one letter
  }
}

void inKbd(Btn b, BtnEv ev) {
  Kbd &k = app.kbd;
  if (b == Btn::CENTER) {
    if (ev == BtnEv::LONG) startConnect(k.ssid, k.text);
    else if (ev == BtnEv::SHORT) typeKey(kbd::key(k.mode, k.r, k.c));
    return;
  }
  if (ev != BtnEv::PRESS && ev != BtnEv::REPEAT) return;
  if (b == Btn::UP || b == Btn::DOWN) k.r = (k.r + (b == Btn::DOWN ? 1 : 3)) % 4;
  else { int n = kbd::rowLen(k.r); k.c = (k.c + (b == Btn::RIGHT ? 1 : n - 1)) % n; }
  k.c = min<int>(k.c, kbd::rowLen(k.r) - 1);
}

void handleInput(Btn b, BtnEv ev) {
  if (app.screen == SCR_BOOT) return;
  if (app.alarm.on) {
    if (b == Btn::CENTER && ev == BtnEv::SHORT) { app.ackd[app.alarm.kind] = true; app.alarm.on = false; }
    return;
  }
  if (app.screen == SCR_MAIN) { inMain(b, ev); return; }
  if (app.screen == SCR_KBD) { inKbd(b, ev); return; }
  if (app.screen == SCR_CONNECTING) {
    if (b == Btn::CENTER && ev == BtnEv::LONG) { net::cancelConnect(); app.screen = SCR_WIFI; say(TOAST_WARN, "Cancelled"); }
    return;
  }
  if (app.screen == SCR_SCAN && b == Btn::LEFT && ev == BtnEv::PRESS) { app.screen = SCR_WIFI; app.sel = 1; return; }
  bool saveHold = app.screen == SCR_PROFILES && app.rows[app.sel].act == ACT_MEM;
  if (b == Btn::CENTER && ev == BtnEv::LONG && !saveHold) { app.screen = SCR_MAIN; app.valEdit = false; return; }
  if (app.screen == SCR_MENU) inMenu(b, ev);
  else inList(b, ev);
}

// ---------- protections ----------
void checkProtections(uint32_t now) {
  if (app.screen == SCR_BOOT || !app.ps.monOk) return;
  const Measurement &m = app.ps.meas;
  float ocpLim = app.mode == OutMode::PPS ? (app.ialarmMa ? app.ialarmMa : cfg.ocp.val) / 1000.0f
                                          : min(cfg.ocp.val, app.isetMa) / 1000.0f;
  struct { bool en; float val, lim; } t[3] = {
    {cfg.ovp.on, m.vout, cfg.ovp.val / 1000.0f},
    {cfg.ocp.on || app.mode != OutMode::PPS || app.ialarmMa, m.amps, ocpLim},
    {cfg.opp.on, m.vout * m.amps, (float)cfg.opp.val},
  };
  for (int k = 0; k < 3; k++) {
    if (!t[k].en) continue;
    if (t[k].val > t[k].lim) {
      if (!app.ackd[k] && !app.alarm.on) {
        app.alarm = {true, (uint8_t)k, t[k].val, t[k].lim, now};
#if HW_OUTPUT_SWITCH
        setOutput(false);
#endif
      }
      if (app.alarm.on && app.alarm.kind == k) app.alarm.val = t[k].val;
    } else if (t[k].val < t[k].lim * 0.97f) {
      app.ackd[k] = false;
    }
  }
}

}  // namespace

namespace appl {
int fixedCount() {
  int n = 0;
  for (int i = 0; i < app.ps.caps.count; i++) n += app.ps.caps.pdo[i].type == Pdo::FIXED;
  return n;
}
const Pdo *fixedAt(int k) {
  for (int i = 0; i < app.ps.caps.count; i++)
    if (app.ps.caps.pdo[i].type == Pdo::FIXED && k-- == 0) return &app.ps.caps.pdo[i];
  return nullptr;
}
const Pdo *ppsFor(uint16_t mv) {
  const Pdo *best = nullptr;
  for (int i = 0; i < app.ps.caps.count; i++) {
    const Pdo &p = app.ps.caps.pdo[i];
    if (p.type == Pdo::PPS && mv >= p.mvMin && mv <= p.mvMax && (!best || p.ma > best->ma)) best = &p;
  }
  return best;
}
uint16_t curLimitMa() { return app.mode == OutMode::PPS && app.ialarmMa ? app.ialarmMa : app.isetMa; }
bool pending() {
  const EditState &e = app.edit;
  if (!e.active || cfg.liveApply) return false;
  return abs((int)e.mv - (int)app.vsetMv) > 5 || abs((int)e.ma - (int)curLimitMa()) > 5;
}
bool dimmed() { return cfg.dimSec && millis() - max(app.lastInput, buttons::lastActivity()) > cfg.dimSec * 1000UL; }

void begin() {
  app.bootT = millis();
  app.lastInput = app.bootT;
  app.screen = SCR_BOOT;
#if HW_OUTPUT_SWITCH
  pinMode(PIN_OUT_SHDN, OUTPUT);
  setOutput(false);      // output starts OFF when it can be switched
#endif
}

void update(uint32_t now) {
  static uint32_t lastErr = 0;
  power::snapshot(app.ps);
  power::pauseCorrection(app.screen == SCR_SETTINGS);   // so the output holds still while calibrating
  if (app.ps.errSeq != lastErr) {
    lastErr = app.ps.errSeq;
    say(TOAST_WARN, "%s", app.ps.err);
    // Fall back to what was actually negotiated.
    app.mode = app.ps.mode; app.vsetMv = app.ps.mv;
    for (int k = 0; k < fixedCount(); k++) if (fixedAt(k)->pos == app.ps.pos) app.fixIdx = k;
  }
  if (app.screen == SCR_BOOT && app.ps.capsReady && now - app.bootT > 1800) {
    finishBoot();
    if (net::heldOff()) say(TOAST_WARN, "Wi-Fi held off: supply dipped last time");
  }
  if (app.toast.on && now - app.toast.t > TOAST_MS) app.toast.on = false;
  if (app.edit.active && now - app.edit.t > EDIT_TIMEOUT_MS) app.edit.active = false;
  if (cPendingAt && now - cPendingAt >= 350) { cPendingAt = 0; startEdit(true); }
  if (app.screen == SCR_CONNECTING && now - app.connT0 > 800) {
    net::Conn c = net::connState();
    if (c == net::Conn::OK) { app.screen = SCR_WIFI; app.sel = 1; say(TOAST_OK, "Connected \u00B7 %s", net::ipText()); }
    else if (c == net::Conn::FAILED) { app.screen = SCR_WIFI; app.sel = 1; say(TOAST_WARN, "Wrong password or no answer"); }
  }
  checkProtections(now);
  display::setBrightness(dimmed() ? max(5, cfg.bright * 15 / 100) : cfg.bright);
}

void input(Btn b, BtnEv ev) { handleInput(b, ev); }

// Editing and list screens act on press (with auto-repeat); the main view acts on release so
// that holding an arrow can recall a memory instead.
bool isImmediate(Btn b) {
  if (app.screen == SCR_MAIN && !app.edit.active) return false;
  return b != Btn::CENTER;
}

// ---------- commands from the web page ----------
void cmdSet(int mv, int ma) {
  if (mv <= 0 || ma <= 0) return;
  app.edit.active = false;
  apply(clampv(mv, 0, 21000), clampv(ma, 50, 5000), false);
}
void cmdNudge(int d) { if (d) nudge(d > 0 ? 1 : -1); }
void cmdPdo(int pos) {
  for (int k = 0; k < fixedCount(); k++)
    if (fixedAt(k)->pos == pos) { requestFixed(k); say(TOAST_OK, "Requested %.2f V fixed", fixedAt(k)->mv / 1000.0f); return; }
  for (int i = 0; i < app.ps.caps.count; i++) {
    const Pdo &p = app.ps.caps.pdo[i];
    if (p.pos == pos && p.type == Pdo::PPS) { apply(clampv(cfg.lastMv, p.mvMin, p.mvMax), min(cfg.lastMa, p.ma), false); return; }
  }
}
void cmdPreset(int i) {
  if (i < 0 || i >= NPRESET) return;
  Row r{}; r.act = ACT_PRESET; r.arg = i;
  Screen keep = app.screen;
  doAct(r);
  app.screen = keep;                 // a web action does not move the device screen
}
void cmdMem(int i, bool save) {
  if (i < 0 || i > 3) return;
  if (save) { cfg.mem[i] = {true, app.vsetMv, curLimitMa()}; settings::markDirty(); say(TOAST_OK, "Saved to M%d", i + 1); }
  else recall(i);
}
void cmdAck() { if (app.alarm.on) { app.ackd[app.alarm.kind] = true; app.alarm.on = false; } }
void cmdCfg(const char *key, int val) {
  if (!strcmp(key, "theme")) cfg.theme = clampv(val, 0, THEME_COUNT - 1);
  else if (!strcmp(key, "bright")) cfg.bright = clampv(val / 10 * 10, 10, 100);
  else if (!strcmp(key, "dim")) { for (uint16_t o : DIM_OPTS) if (o == val) cfg.dimSec = o; }
  else if (!strcmp(key, "leftHand")) { cfg.leftHand = val; display::setRotation(cfg.leftHand); }
  else if (!strcmp(key, "restoreLast")) cfg.restoreLast = val;
  else if (!strcmp(key, "liveApply")) cfg.liveApply = val;
  else return;
  settings::markDirty();
}
void cmdProt(const char *k, bool hasOn, bool on, bool hasVal, int val) {
  Limit *l = !strcmp(k, "ovp") ? &cfg.ovp : !strcmp(k, "ocp") ? &cfg.ocp : !strcmp(k, "opp") ? &cfg.opp : nullptr;
  if (!l) return;
  if (hasOn) l->on = on;
  if (hasVal) {
    if (l == &cfg.ovp) l->val = clampv(val / 100 * 100, 3300, 22000);
    if (l == &cfg.ocp) l->val = clampv(val / 50 * 50, 100, 5000);
    if (l == &cfg.opp) l->val = clampv(val, 1, 100);
  }
  settings::markDirty();
}

void buildRows() {
  Row *R = app.rows;
  int n = 0;
  auto add = [&](const char *label, const char *value) -> Row & {
    Row &r = R[n++];
    memset(&r, 0, sizeof r);
    snprintf(r.label, sizeof r.label, "%s", label);
    snprintf(r.value, sizeof r.value, "%s", value ? value : "");
    return r;
  };
  auto header = [&](const char *label) { add(label, nullptr).header = true; };
  char v[28];

  switch (app.screen) {
    case SCR_PROFILES: {
      header("MEMORY  (hold ▲▶▼◀ on main to recall)");
      const char *arrow[] = {"▲", "▶", "▼", "◀"};
      for (int k = 0; k < 4; k++) {
        const Slot &s = cfg.mem[k];
        char l[12];
        snprintf(l, sizeof l, "M%d %s", k + 1, arrow[k]);
        if (s.used) snprintf(v, sizeof v, "%.2f V  %.2f A", s.mv / 1000.0f, s.ma / 1000.0f);
        Row &r = add(l, s.used ? v : "empty");
        r.dimVal = !s.used; r.act = ACT_MEM; r.arg = k;
      }
      header("PRESETS");
      for (int k = 0; k < NPRESET; k++) {
        const Preset &p = PRESETS[k];
        snprintf(v, sizeof v, "%.2f V %.2f A", p.mv / 1000.0f, p.ma / 1000.0f);
        Row &r = add(p.name, v);
        r.act = ACT_PRESET; r.arg = k;
        if (ppsFor(p.mv)) { strcpy(r.tag, "PPS"); r.tagKind = 0; }
        else {
          uint16_t sv = 5000;
          for (int i = 0; i < fixedCount(); i++) if (fixedAt(i)->mv <= p.mv + 5) sv = fixedAt(i)->mv;
          if (abs((int)sv - (int)p.mv) < 10) { strcpy(r.tag, "FIX"); r.tagKind = 1; }
          else { snprintf(r.tag, sizeof r.tag, "→%.1f", sv / 1000.0f); r.tagKind = 2; }
        }
      }
      break;
    }
    case SCR_SOURCE: {
      const SourceCaps &c = app.ps.caps;
      if (!c.count) {
        header("NO USB-PD SOURCE");
        const char *cur[] = {"0.50 A", "0.50 A", "1.50 A", "3.00 A"};
        Row &r = add("Type-C 5 V", cur[app.ps.status.ccCurrent & 3]);
        strcpy(r.tag, "ACTIVE"); r.disabled = true; r.why = "No USB-PD contract";
        break;
      }
      snprintf(v, sizeof v, "%u W CHARGER", c.maxW());
      header(v);
      int fk = 0;
      for (int i = 0; i < c.count; i++) {
        const Pdo &p = c.pdo[i];
        char l[16];
        if (p.type == Pdo::FIXED) {
          snprintf(l, sizeof l, "%d  Fixed", p.pos);
          snprintf(v, sizeof v, "%.2f V  %.2f A", p.mv / 1000.0f, p.ma / 1000.0f);
          Row &r = add(l, v);
          r.act = ACT_FIXED; r.arg = fk;
          if (app.mode == OutMode::FIXED && app.fixIdx == fk) strcpy(r.tag, "ACTIVE");
          fk++;
        } else if (p.type == Pdo::PPS) {
          snprintf(l, sizeof l, "%d  PPS", p.pos);
          snprintf(v, sizeof v, "%.1f–%.1f V %.2f A", p.mvMin / 1000.0f, p.mvMax / 1000.0f, p.ma / 1000.0f);
          Row &r = add(l, v);
          r.act = ACT_PPS; r.arg = i;
          if (app.mode == OutMode::PPS && ppsFor(app.vsetMv) == &p) strcpy(r.tag, "ACTIVE");
        } else {
          snprintf(l, sizeof l, "%d  Other", p.pos);
          Row &r = add(l, "not supported");
          r.disabled = true; r.why = "Only fixed and PPS profiles";
        }
      }
      break;
    }
    case SCR_PROTECT: {
      header("LIMITS");
      const Limit *l[] = {&cfg.ovp, &cfg.ocp, &cfg.opp};
      const char *names[] = {"Over-voltage", "Over-current", "Over-power"};
      for (int k = 0; k < 3; k++) {
        if (k == 0) snprintf(v, sizeof v, "%.2f V", l[k]->val / 1000.0f);
        if (k == 1) snprintf(v, sizeof v, "%.2f A", l[k]->val / 1000.0f);
        if (k == 2) snprintf(v, sizeof v, "%u W", l[k]->val);
        Row &r = add(names[k], v);
        strcpy(r.tag, l[k]->on ? "ON" : "OFF"); r.tagKind = l[k]->on ? 0 : 1;
        r.act = ACT_PROT_VAL; r.arg = k;
      }
      header("ON / OFF");
      const char *en[] = {"OVP enabled", "OCP enabled", "OPP enabled"};
      for (int k = 0; k < 3; k++) {
        Row &r = add(en[k], l[k]->on ? "Yes" : "No");
        r.act = ACT_PROT_TOGGLE; r.arg = k;
      }
      Row &r = add("On trip", HW_OUTPUT_SWITCH ? "Output off" : "Alarm only");
      r.disabled = true; r.why = "Rev 1 board cannot switch the output off";
      break;
    }
    case SCR_SETTINGS: {
      const char *themes[] = {"Instrument", "Modern", "CircuitDigest", "CircuitDigest Navy"};
      Row *r = &add("Theme", themes[cfg.theme]); r->act = ACT_SETTING; r->arg = 0;
      r = &add("Switch side", cfg.leftHand ? "Left-hand" : "Right-hand"); r->act = ACT_SETTING; r->arg = 1;
      r = &add("At power-up", cfg.restoreLast ? "Restore last" : "Safe 5 V"); r->act = ACT_SETTING; r->arg = 2;
      r = &add("Apply edits", cfg.liveApply ? "Live" : "On confirm"); r->act = ACT_SETTING; r->arg = 3;
      snprintf(v, sizeof v, "%u %%", cfg.bright);
      r = &add("Brightness", v); r->act = ACT_SETTING; r->arg = 4;
      if (!cfg.dimSec) strcpy(v, "Never");
      else if (cfg.dimSec < 60) snprintf(v, sizeof v, "%u s", cfg.dimSec);
      else snprintf(v, sizeof v, "%u min", cfg.dimSec / 60);
      r = &add("Auto-dim", v); r->act = ACT_SETTING; r->arg = 5;
      snprintf(v, sizeof v, "%.3f V", app.ps.meas.vout);
      r = &add("V calibration", v); r->act = ACT_SETTING; r->arg = 6;
      r = &add("Output switch", HW_OUTPUT_SWITCH ? "Enabled" : "N/A (rev 2)");
      r->disabled = !HW_OUTPUT_SWITCH; r->why = "Needs IO21 → LT4422 SHDN (next PCB)";
      break;
    }
    case SCR_WIFI: {
      const char *modes[] = {"Off", "Access point", "Join network"};
      Row &m = add("Mode", modes[cfg.wifi]);
      m.act = ACT_WIFI_MODE;
      if (cfg.wifi == CFG_WIFI_AP) {
        header("ACCESS POINT");
        add("Network", net::apSsid());
        add("Password", net::apPass());
        add("Address", net::ipText());
        snprintf(v, sizeof v, "%d connected", net::apClients());
        add("Clients", v);
        add("Web control", "http://192.168.4.1");
      } else if (cfg.wifi == CFG_WIFI_STA) {
        Row &n = add("Network", net::staSsid()[0] ? net::staSsid() : "Choose\u2026");
        n.act = ACT_WIFI_NET; strcpy(n.tag, "\u25B6");
        net::Conn c = net::connState();
        Row &st = add("Status", c == net::Conn::OK ? "Connected" : c == net::Conn::CONNECTING ? "Connecting" : "Not connected");
        strcpy(st.tag, c == net::Conn::OK ? "OK" : c == net::Conn::CONNECTING ? "\u2026" : "OFF");
        st.tagKind = c == net::Conn::OK ? 0 : 2;
        add("Address", net::ipText());
        if (net::staConnected()) snprintf(v, sizeof v, "%d dBm", net::rssi()); else strcpy(v, "\u2014");
        add("Signal", v);
        add("Web control", "http://pdpsu.local");
      }
      break;
    }
    case SCR_SCAN: {
      header(net::scanBusy() ? "SCANNING\u2026" : "NETWORKS  (\u25CF select)");
      for (int i = 0; i < net::scanCount() && n < 22; i++) {
        const net::ScanEntry &e = net::scanAt(i);
        Row &r = add(e.ssid, "");
        r.act = ACT_SCAN_PICK; r.arg = i;
        r.bars = e.rssi > -60 ? 4 : e.rssi > -70 ? 3 : e.rssi > -80 ? 2 : 1;
        strcpy(r.tag, e.lock ? "WPA2" : "OPEN"); r.tagKind = e.lock ? 1 : 2;
      }
      if (!net::scanBusy()) add("Scan again", "").act = ACT_RESCAN;
      break;
    }
    case SCR_ABOUT: {
      add("Firmware", "v" FW_VERSION);
      add("Developer", "CircuitDigest");
      add("Board", HW_OUTPUT_SWITCH ? "PD PSU rev 2" : "PD PSU rev 1");
      add("MCU", "ESP32-S3 N8R8");
      add("PD controller", app.ps.pdOk ? "MAX77958 OK" : "MAX77958 missing").dimVal = !app.ps.pdOk;
      add("Monitor", app.ps.monOk ? "LTC2945, 10 mΩ" : "LTC2945 missing").dimVal = !app.ps.monOk;
      if (app.ps.caps.count) snprintf(v, sizeof v, "%u W USB-PD", app.ps.caps.maxW());
      add("Source", app.ps.caps.count ? v : "USB, no PD");
      break;
    }
    default: break;
  }
  app.nrows = n;
  if (app.sel >= n) app.sel = n ? n - 1 : 0;
}
}  // namespace appl
