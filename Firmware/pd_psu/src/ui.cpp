#include "ui.h"
#include <Arduino.h>
#include <esp_heap_caps.h>
#include "app.h"
#include "config.h"
#include "display.h"
#include "fonts/fonts_all.h"
#include "kbd_layout.h"
#include "net.h"
#include "settings.h"
#include "logo.h"

namespace {
using Spr = lgfx::LGFX_Sprite;
using lgfx::textdatum_t;

// ---------------- Themes (colours approved in the mockups) ----------------
struct Theme {
  uint32_t bg, fg, muted, dim, V, I, P, ok, warn, err, accent, card, line, sel, selFg;
  bool hasCard, cardStroke, hasHeader, hasChip, seg;
  uint32_t header, headerFg, headerLine, hOk, hWarn, hErr, hMut;
  uint32_t chipV, chipI, chipFg;
  uint32_t SV, SI, Wh, mah, Tm, vb, gP, hint;
  uint8_t family;   // 0 mono (DejaVu), 1 sans (Roboto), 2 Lato
};

Theme T[THEME_COUNT][2];   // [theme][0 = main pages, 1 = menus]

void defaultHeaderPills(Theme &t) { t.hOk = 0x9be7b0; t.hWarn = 0xffd08a; t.hErr = 0xff9a9a; t.hMut = 0xc7d4e6; }

void buildThemes() {
  Theme t{};
  // Instrument: black, 7-segment digits
  t.bg = 0x000000; t.fg = 0xe8e8e8; t.muted = 0x8a8a8a; t.dim = 0x161616;
  t.V = 0x3ddc84; t.I = 0xff3b3b; t.P = 0xffb020; t.ok = 0x3ddc84; t.warn = 0xffb020; t.err = 0xff3b3b;
  t.accent = 0x3fd7ff; t.line = 0x262626; t.sel = 0x2a2a2a; t.selFg = 0xffffff;
  t.seg = true; t.family = 0;
  t.SV = t.V; t.SI = t.I; t.Wh = t.mah = 0x3fd7ff; t.Tm = t.fg; t.vb = 0xffb020; t.gP = t.P; t.hint = t.muted;
  T[THEME_INSTRUMENT][0] = T[THEME_INSTRUMENT][1] = t;

  // Modern: flat dark cards
  t = Theme{};
  t.bg = 0x14161b; t.fg = 0xf2f4f8; t.muted = 0x8a93a3; t.dim = 0x2a2f39;
  t.V = 0x4ade80; t.I = 0xf87171; t.P = 0xfbbf24; t.ok = 0x4ade80; t.warn = 0xfbbf24; t.err = 0xf87171;
  t.accent = 0x4cc9f0; t.card = 0x1f232b; t.hasCard = true; t.line = 0x2d333e; t.sel = 0x2f3746; t.selFg = 0xffffff;
  t.family = 1;
  t.SV = t.V; t.SI = t.I; t.Wh = t.mah = 0x4cc9f0; t.Tm = t.fg; t.vb = 0xfbbf24; t.gP = t.P; t.hint = t.muted;
  T[THEME_MODERN][0] = T[THEME_MODERN][1] = t;

  // CircuitDigest (logo black + cyan #00ADEA) and Navy variant (#0E3D79)
  for (int navy = 0; navy < 2; navy++) {
    uint32_t mainC = navy ? 0x0e3d79 : 0x00adea, deep = navy ? 0x1f5296 : 0x0077a3;
    t = Theme{};
    t.bg = 0xf2f4f6; t.fg = 0x000000; t.muted = 0x4d4d4d; t.dim = 0xe1e5e9;
    t.V = mainC; t.I = 0xcc0000; t.P = deep; t.ok = 0x0a7d3b; t.warn = 0xb45309; t.err = 0xd32f2f;
    t.accent = mainC; t.card = 0xffffff; t.hasCard = true; t.cardStroke = true; t.line = 0xdde2e7;
    t.sel = 0x000000; t.selFg = 0xffffff;
    t.hasHeader = true; t.header = 0x000000; t.headerFg = 0xffffff; t.headerLine = mainC; defaultHeaderPills(t);
    t.hasChip = true; t.chipV = mainC; t.chipI = 0xcc0000; t.chipFg = 0xffffff;
    t.SV = t.SI = t.fg; t.Wh = t.mah = 0x0a7d3b; t.Tm = 0x6b7280; t.vb = deep; t.gP = 0x0a7d3b; t.hint = 0x4d4d4d;
    t.family = 2;
    int id = navy ? THEME_BRAND_NAVY : THEME_BRAND;
    T[id][0] = t;
    // Menus: the blue leads
    t.bg = navy ? 0xeef2f8 : 0xeef8fd; t.dim = navy ? 0xd6deea : 0xd5eef9; t.line = navy ? 0xd6deea : 0xcde9f6;
    t.sel = mainC; t.selFg = navy ? 0xffffff : 0x000000;
    t.header = mainC; t.headerFg = navy ? 0xffffff : 0x000000; t.headerLine = 0x000000;
    if (navy) defaultHeaderPills(t);
    else { t.hOk = t.hWarn = t.hMut = 0x000000; t.hErr = 0x7a0000; }
    T[id][1] = t;
  }
}

const Theme *th;
Spr *C;

// ---------------- Fonts ----------------
const int TXT_SIZES[8] = {9, 10, 11, 13, 18, 20, 24, 30};
const int NUM_SIZES[4] = {29, 41, 49, 57};
struct Family {
  lgfx::PointerWrapper pt[8], pn[4];
  lgfx::VLWfont txt[8], num[4];
};
Family fam[3];

void loadFamily(Family &f, const uint8_t *const txt[8], const uint8_t *const num[4]) {
  for (int i = 0; i < 8; i++) { f.pt[i].set(txt[i]); f.txt[i].loadFont(&f.pt[i]); }
  if (num) for (int i = 0; i < 4; i++) { f.pn[i].set(num[i]); f.num[i].loadFont(&f.pn[i]); }
}

int nearest(const int *sizes, int n, int px) {
  int best = 0;
  for (int i = 1; i < n; i++) if (abs(sizes[i] - px) <= abs(sizes[best] - px)) best = i;
  return best;
}

void font(int px) { C->setFont(&fam[th->family].txt[nearest(TXT_SIZES, 8, px)]); }

int textW(const char *s, int px) { font(px); return C->textWidth(s); }

void txt(const char *s, int x, int y, int px, uint32_t col, char align = 'l') {
  font(px);
  C->setTextColor(col);
  C->setTextDatum(align == 'c' ? textdatum_t::baseline_center : align == 'r' ? textdatum_t::baseline_right : textdatum_t::baseline_left);
  C->drawString(s, x, y);
}

uint32_t blend(uint32_t a, uint32_t b, float t) {   // a*(1-t) + b*t
  auto ch = [&](int s) { return (uint32_t)(((a >> s) & 0xFF) * (1 - t) + ((b >> s) & 0xFF) * t) << s; };
  return ch(16) | ch(8) | ch(0);
}

// ---------------- Drawing helpers ----------------
void fillRR(int x, int y, int w, int h, int r, uint32_t c) { C->fillSmoothRoundRect(x, y, w, h, r, c); }
void strokeRR(int x, int y, int w, int h, int r, uint32_t c, int lw = 1) {
  for (int i = 0; i < lw; i++) C->drawRoundRect(x + i, y + i, w - 2 * i, h - 2 * i, max(0, r - i), c);
}

int pill(const char *s, int x, int y, uint32_t col, bool filled = false, uint32_t onFill = 0x000000) {
  int w = textW(s, 10) + 10;
  if (filled) fillRR(x, y, w, 15, 4, col);
  else strokeRR(x, y, w, 15, 4, col);
  txt(s, x + w / 2, y + 11, 10, filled ? onFill : col, 'c');
  return w;
}

void card(int x, int y, int w, int h) {
  if (!th->hasCard) return;
  fillRR(x, y, w, h, 8, th->card);
  if (th->cardStroke) strokeRR(x, y, w, h, 8, th->line);
}

// Seven-segment digits for the Instrument theme, slightly italic, with dim "ghost" segments.
void quad(float x0, float y0, float x1, float y1, float x2, float y2, uint32_t c) {
  C->fillTriangle(lroundf(x0), lroundf(y0), lroundf(x1), lroundf(y1), lroundf(x2), lroundf(y2), c);
}
float segWidth(const char *s, float h) {
  float w = h * 0.54f, t = max(2.0f, h * 0.13f), gap = h * 0.12f, cx = 0;
  for (; *s; s++) cx += *s == '.' ? t + 2 : w + gap;
  return cx - gap;
}
void seg7(const char *s, float x, float y, float h, uint32_t col, uint32_t ghost) {
  static const char *MAP[] = {"abcdef", "bc", "abged", "abgcd", "fgbc", "afgcd", "afgedc", "abc", "abcdefg", "abcdfg"};
  float w = h * 0.54f, t = max(2.0f, h * 0.13f), g = max(0.8f, t * 0.18f), gap = h * 0.12f, cx = 0;
  auto P = [&](float px, float py, float &X, float &Y) { X = x + cx + px - 0.07f * (py - h); Y = y + py; };
  auto poly6 = [&](const float (&pts)[12], uint32_t c) {
    float X[6], Y[6];
    for (int i = 0; i < 6; i++) P(pts[2 * i], pts[2 * i + 1], X[i], Y[i]);
    for (int i = 1; i < 5; i++) quad(X[0], Y[0], X[i], Y[i], X[i + 1], Y[i + 1], c);
  };
  auto hs = [&](float x0, float x1, float yc, uint32_t c) {
    float p[12] = {x0, yc, x0 + t / 2, yc - t / 2, x1 - t / 2, yc - t / 2, x1, yc, x1 - t / 2, yc + t / 2, x0 + t / 2, yc + t / 2};
    poly6(p, c);
  };
  auto vs = [&](float xc, float y0, float y1, uint32_t c) {
    float p[12] = {xc, y0, xc + t / 2, y0 + t / 2, xc + t / 2, y1 - t / 2, xc, y1, xc - t / 2, y1 - t / 2, xc - t / 2, y0 + t / 2};
    poly6(p, c);
  };
  for (; *s; s++) {
    if (*s == '.') {
      float X, Y;
      P(-gap / 2 + 1, h - t, X, Y);
      C->fillRect(lroundf(X), lroundf(Y), lroundf(t), lroundf(t), col);
      cx += t + 2;
      continue;
    }
    const char *on = *s >= '0' && *s <= '9' ? MAP[*s - '0'] : *s == '-' ? "g" : "";
    float Tt = t / 2, M = h / 2, B = h - t / 2, Lx = t / 2, Rx = w - t / 2;
    for (char seg = 'a'; seg <= 'g'; seg++) {
      bool lit = strchr(on, seg);
      if (!lit && !ghost) continue;
      uint32_t c = lit ? col : ghost;
      switch (seg) {
        case 'a': hs(Lx + g, Rx - g, Tt, c); break;
        case 'b': vs(Rx, Tt + g, M - g, c); break;
        case 'c': vs(Rx, M + g, B - g, c); break;
        case 'd': hs(Lx + g, Rx - g, B, c); break;
        case 'e': vs(Lx, M + g, B - g, c); break;
        case 'f': vs(Lx, Tt + g, M - g, c); break;
        case 'g': hs(Lx + g, Rx - g, M, c); break;
      }
    }
    cx += w + gap;
  }
}

// Big reading right-aligned at xr; h is the digit height.
void bigNum(const char *s, int xr, int y, int h, uint32_t col) {
  if (th->seg) { seg7(s, xr - segWidth(s, h), y, h, col, th->dim); return; }
  C->setFont(&fam[th->family].num[nearest(NUM_SIZES, 4, lroundf(h * 1.36f))]);
  C->setTextColor(col);
  C->setTextDatum(textdatum_t::baseline_right);
  C->drawString(s, xr, y + h);
}

void dots(int n, int k, int y) {
  for (int i = 0; i < n; i++) C->fillSmoothCircle(SCR_W / 2 - (n - 1) * 6 + i * 12, y, i == k ? 3 : 2, i == k ? th->accent : th->dim);
}
void hints(const char *s, int y = 229) { txt(s, SCR_W / 2, y, 10, th->hint, 'c'); }

void fmtTime(char *b, size_t n, float secs) {
  uint32_t t = (uint32_t)secs;
  snprintf(b, n, "%02u:%02u:%02u", (unsigned)(t / 3600), (unsigned)(t / 60 % 60), (unsigned)(t % 60));
}

// ---------------- Status bar ----------------
void statusBar(const char *title) {
  const PowerSnapshot &ps = app.ps;
  uint32_t fg = th->hasHeader ? th->headerFg : th->fg;
  if (th->hasHeader) { C->fillRect(0, 0, SCR_W, 26, th->header); C->fillRect(0, 26, SCR_W, 2, th->headerLine); }
  else if (!th->seg) C->fillRect(0, 26, SCR_W, 1, th->line);
  bool hdr = th->hasHeader;
  uint32_t okC = hdr ? th->hOk : th->ok, errC = hdr ? th->hErr : th->err, mutC = hdr ? th->hMut : th->muted, warnC = hdr ? th->hWarn : th->warn;
  uint32_t fillTxt = hdr ? th->header : 0x000000;
  if (title) txt(title, 22, 18, 13, fg);
  else {
    int x = 22;
    const char *m = app.screen == SCR_BOOT ? "PD…" : app.mode == OutMode::PPS ? "PPS" : app.mode == OutMode::FIXED ? "FIX" : "5V";
    uint32_t mc = app.mode == OutMode::PPS ? okC : app.mode == OutMode::FIXED ? warnC : mutC;
    x += pill(m, x, 6, mc) + 4;
    if (app.mode == OutMode::PPS) x += pill(ps.cl ? "CC" : "CV", x, 6, ps.cl ? errC : okC, ps.cl, fillTxt) + 4;
#if HW_OUTPUT_SWITCH
    x += pill(app.outOn ? "ON" : "OFF", x, 6, app.outOn ? okC : mutC, app.outOn, fillTxt) + 4;
#else
    C->fillSmoothCircle(x + 4, 13, 3, errC);
    txt("LIVE", x + 10, 18, 10, errC);
#endif
  }
  char w[12];
  if (ps.caps.count) snprintf(w, sizeof w, "%uW", ps.caps.maxW());
  else { static const char *u[] = {"2.5W", "2.5W", "7.5W", "15W"}; snprintf(w, sizeof w, "%s", u[ps.status.ccCurrent & 3]); }
  txt(w, 260, 18, 11, mutC, 'r');
  if (net::apActive() || net::staConnected()) {        // Wi-Fi icon left of the charger rating
    int xr = 260 - textW(w, 11) - 14, y = 20;
    for (int r = 4; r <= 10; r += 3) C->fillArc(xr, y, r, r - 1.6f, 225, 315, fg);
    C->fillSmoothCircle(xr, y, 1, fg);
  }
}

// ---------------- Main page ----------------
void setBox(bool isV, int y, int h, bool blink) {
  const EditState &e = app.edit;
  int x = 188, w = 78;
  bool active = e.active && e.fieldV == isV;
  bool pend = appl::pending();
  char val[8];
  const char *label;
  if (isV) {
    label = app.mode == OutMode::PPS ? "SET V" : app.mode == OutMode::FIXED ? "FIXED V" : "USB 5V";
    snprintf(val, sizeof val, "%05.2f", (active ? e.mv : app.vsetMv) / 1000.0f);
  } else {
    label = app.mode == OutMode::PPS && !app.ialarmMa ? "LIMIT A" : "ALARM A";
    snprintf(val, sizeof val, "%.2f", (active ? e.ma : appl::curLimitMa()) / 1000.0f);
  }
  uint32_t chip = !active && th->hasChip ? (isV ? th->chipV : th->chipI) : 0;
  bool hasChip = !active && th->hasChip;
  if (active) strokeRR(x, y, w, h, 6, th->accent, 2);
  else if (hasChip) fillRR(x, y, w, h, 6, chip);
  else if (th->seg) strokeRR(x, y, w, h, 6, th->line);
  else fillRR(x, y, w, h, 6, th->hasHeader ? th->bg : th->dim);
  uint32_t lblC = active ? th->accent : hasChip ? blend(chip, th->chipFg, 0.85f) : th->muted;
  txt(label, x + 8, y + 14, 9, lblC);
  uint32_t base = hasChip ? th->chipFg : (isV ? th->SV : th->SI);
  uint32_t col = pend && active ? (blink ? th->warn : base) : base;
  int cw = textW("0", 20) + 1, dw = cw * 45 / 100, cx = x + 8, di = 0;
  bool lock = isV && app.mode != OutMode::PPS;
  char ch[2] = {0, 0};
  for (const char *p = val; *p; p++) {
    ch[0] = *p;
    if (*p == '.') { txt(".", cx - 1, y + h - 9, 20, col); cx += dw; continue; }
    bool isCur = active && !lock && di == e.cur;
    if (isCur) C->fillRect(cx - 1, y + h - 26, cw, 22, th->accent);
    txt(ch, cx + cw / 2, y + h - 9, 20, isCur ? th->bg : col, 'c');
    di++;
    cx += cw;
  }
  if (active && lock) txt("▲▼", x + w - 6, y + 14, 9, th->accent, 'r');
}

void drawMain(uint32_t now) {
  const PowerSnapshot &ps = app.ps;
  const Measurement &M = ps.meas;
  bool blink = (now / 400) % 2 == 0;
  card(8, 31, 264, 64); card(8, 99, 264, 58); card(8, 161, 264, 38);
  if (th->seg) { C->fillRect(14, 96, 252, 1, th->line); C->fillRect(14, 158, 252, 1, th->line); C->fillRect(14, 200, 252, 1, th->line); }

  char b[24];
  int vH = th->seg ? 48 : 42, iH = th->seg ? 42 : 36, xR = th->seg ? 158 : 160;
  snprintf(b, sizeof b, "%5.2f", M.vout);
  bigNum(b, xR, 38, vH, th->V); txt("V", xR + 6, 38 + vH, 18, th->V);
  snprintf(b, sizeof b, "%.3f", M.amps);
  bigNum(b, xR, 106, iH, th->I); txt("A", xR + 6, 106 + iH, 18, th->I);
  float p = M.vout * M.amps;
  snprintf(b, sizeof b, p < 10 ? "%.2f" : "%.1f", p);
  bigNum(b, 92, 168, th->seg ? 24 : 21, th->P); txt("W", 96, 192, 13, th->P);

  const Energy &E = ps.energy;
  snprintf(b, sizeof b, "%.3f Wh", E.wh);           txt(b, 178, 179, 11, th->Wh, 'r');
  snprintf(b, sizeof b, "%.0f mAh", E.mah);         txt(b, 178, 194, 11, th->mah, 'r');
  fmtTime(b, sizeof b, E.onSeconds);                 txt(b, 262, 179, 11, th->Tm, 'r');
  if (M.amps > 0.005f) {
    float r = M.vout / M.amps;
    snprintf(b, sizeof b, r < 100 ? "Load %.1f Ω" : "Load %.0f Ω", r);
  } else snprintf(b, sizeof b, "Load open");
  txt(b, 262, 194, 11, th->vb, 'r');

  setBox(true, 36, 54, blink);
  setBox(false, 102, 50, blink);
  const EditState &e = app.edit;
  if (appl::pending() && blink) txt("PENDING", 262, (e.fieldV ? 36 : 102) + 14, 9, th->warn, 'r');

  if (e.active) {
    if (e.fieldV && app.mode != OutMode::PPS) hints("▲▼ PDO   ● next   hold● undo");
    else {
      snprintf(b, sizeof b, "%s", e.fieldV ? "next" : cfg.liveApply ? "done" : "apply");
      char h[96];
      snprintf(h, sizeof h, "◀▶ digit  ▲▼ value  ● %s  hold● undo", b);
      hints(h);
    }
  } else {
    dots(3, 0, 212);
    hints(app.mode == OutMode::FIXED ? "▲▼ PDO   ● edit   hold● menu" : "▲▼ ±0.1 V   ● edit   hold● menu", 230);
  }
}

// ---------------- Graph page ----------------
float *gv, *ga;

float niceCeil(float x, float step) { return ceilf(x * 1.1f / step) * step; }

void trace(const float *a, const float *b, bool product, int len, int n, float maxv, uint32_t col, int X0, int X1, int Y0, int Y1) {
  if (len < 2) return;
  int step = max(1, len / (X1 - X0));
  float px = 0, py = 0;
  bool first = true;
  for (int k = (len - 1) % step; k < len; k += step) {
    float val = product ? a[k] * b[k] : a[k];
    float x = X1 - (float)(len - 1 - k) * (X1 - X0) / (n - 1);
    float y = Y1 - min(1.0f, max(0.0f, val / maxv)) * (Y1 - Y0);
    if (!first) C->drawWideLine(lroundf(px), lroundf(py), lroundf(x), lroundf(y), 0.8f, col);
    px = x; py = y; first = false;
  }
}

void drawGraph() {
  const int X0 = 36, X1 = 244, Y0 = 36, Y1 = 186;
  card(8, 31, 264, 166);
  const int N[] = {100, 600, 3000};
  const char *LAB[] = {"10 s", "60 s", "5 min"};
  int n = N[app.tb];
  int len = power::history(gv, ga, n);
  float vmax = 5, imax = 0.5f, pmax = 5;
  for (int k = 0; k < len; k++) { vmax = max(vmax, gv[k]); imax = max(imax, ga[k]); pmax = max(pmax, gv[k] * ga[k]); }
  vmax = niceCeil(vmax, 5); imax = niceCeil(imax, 0.5f); pmax = niceCeil(pmax, 10);
  char b[24];
  for (int k = 0; k <= 4; k++) {
    int y = Y0 + (Y1 - Y0) * k / 4;
    C->drawFastHLine(X0, y, X1 - X0, th->line);
    snprintf(b, sizeof b, vmax >= 10 ? "%.0f" : "%.1f", vmax * (4 - k) / 4); txt(b, X0 - 4, y + 4, 9, th->V, 'r');
    snprintf(b, sizeof b, "%.1f", imax * (4 - k) / 4);                        txt(b, X1 + 4, y + 4, 9, th->I);
  }
  for (int k = 0; k <= 6; k++) C->drawFastVLine(X0 + (X1 - X0) * k / 6, Y0, Y1 - Y0, th->line);
  trace(gv, ga, false, len, n, vmax, th->V, X0, X1, Y0, Y1);
  trace(ga, gv, false, len, n, imax, th->I, X0, X1, Y0, Y1);
  if (app.showP) trace(gv, ga, true, len, n, pmax, th->gP, X0, X1, Y0, Y1);
  const Measurement &M = app.ps.meas;
  snprintf(b, sizeof b, "%.2fV", M.vout); txt(b, 40, 50, 11, th->V);
  snprintf(b, sizeof b, "%.3fA", M.amps); txt(b, 96, 50, 11, th->I);
  if (app.showP) { snprintf(b, sizeof b, "%.1fW  (0–%.0f)", M.vout * M.amps, pmax); txt(b, 152, 50, 11, th->gP); }
  dots(3, 1, 212);
  char h[96];
  snprintf(h, sizeof h, "▲▼ %s   ● P %s   ◀▶ page", LAB[app.tb], app.showP ? "off" : "on");
  hints(h, 230);
}

// ---------------- Energy page ----------------
void drawEnergy() {
  const Energy &E = app.ps.energy;
  card(8, 31, 264, 78); card(8, 113, 264, 86);
  txt("ENERGY", 20, 46, 9, th->muted);
  char b[24];
  snprintf(b, sizeof b, "%.3f", E.wh);
  bigNum(b, 196, 52, th->seg ? 34 : 30, th->Wh); txt("Wh", 202, 86, 15, th->Wh);
  snprintf(b, sizeof b, "%.1f mAh", E.mah); txt(b, 196, 104, 13, th->mah, 'r');
  char t[16]; fmtTime(t, sizeof t, E.onSeconds);
  char ap[16], pk[16], mv[16];
  snprintf(ap, sizeof ap, "%.2f W", E.avgW());
  snprintf(pk, sizeof pk, "%.3f A", E.peakA);
  if (E.minV < 99) snprintf(mv, sizeof mv, "%.2f V", E.minV); else strcpy(mv, "—");
  const char *lab[] = {"On-load time", "Average power", "Peak current", "Min voltage"};
  const char *val[] = {t, ap, pk, mv};
  uint32_t col[] = {th->fg, th->P, th->I, th->V};
  for (int k = 0; k < 4; k++) {
    int y = 132 + k * 19;
    txt(lab[k], 20, y, 11, th->muted);
    txt(val[k], 260, y, 13, col[k], 'r');
  }
  dots(3, 2, 212);
  hints("●● reset   hold● menu   ◀▶ page", 230);
}

// ---------------- Menu ----------------
void drawMenu() {
  static const char *LABEL[] = {"Profiles", "Source PDOs", "Protection", "Settings", "Wi-Fi", "About"};
  static const char *ICON[] = {"☰", "⚡", "⚠", "⚙", "◎", "ℹ"};
  static const char *THEMES[] = {"Instrument", "Modern", "CircuitDigest", "CD Navy"};
  static const char *WIFI[] = {"Off", "AP", "Join"};
  char sub[6][24];
  int used = 0;
  for (auto &s : cfg.mem) used += s.used;
  snprintf(sub[0], 24, "%d mem · 6 presets", used);
  if (app.ps.caps.count) snprintf(sub[1], 24, "%d offered", app.ps.caps.count); else strcpy(sub[1], "no PD");
  strcpy(sub[2], "OVP OCP OPP");
  strcpy(sub[3], THEMES[cfg.theme]);
  if (cfg.wifi == CFG_WIFI_STA) strcpy(sub[4], net::staConnected() ? "Joined" : "Not joined");
  else strcpy(sub[4], WIFI[cfg.wifi]);
  strcpy(sub[5], "v" FW_VERSION);
  for (int k = 0; k < 6; k++) {
    int y = 32 + k * 30;
    bool s = k == app.sel;
    if (s) { fillRR(10, y, 260, 28, 6, th->sel); if (th->seg) strokeRR(10, y, 260, 28, 6, th->accent); }
    txt(ICON[k], 26, y + 19, 13, s ? th->selFg : th->accent, 'c');
    txt(LABEL[k], 42, y + 19, 13, s ? th->selFg : th->fg);
    txt(sub[k], 258, y + 19, 10, s ? th->selFg : th->muted, 'r');
  }
  hints("▲▼ select   ●/▶ open   ◀ back", 230);
}

// ---------------- Lists ----------------
void drawList(uint32_t now) {
  appl::buildRows();
  const int RH = 26, Y = 32, VIS = 7;
  Row *rows = app.rows;
  int n = app.nrows;
  if (app.sel < app.scroll) app.scroll = app.sel;
  if (app.sel >= app.scroll + VIS) app.scroll = app.sel - VIS + 1;
  if (app.scroll > 0 && rows[app.scroll - 1].header && app.sel == app.scroll) app.scroll--;
  for (int k = 0; k < VIS && app.scroll + k < n; k++) {
    const Row &r = rows[app.scroll + k];
    int y = Y + k * RH;
    bool s = app.scroll + k == app.sel;
    if (r.header) { txt(r.label, 18, y + 18, 9, th->accent); continue; }
    if (s) {
      fillRR(10, y, 256, RH - 2, 6, th->sel);
      if (th->seg) strokeRR(10, y, 256, RH - 2, 6, app.valEdit ? th->warn : th->accent);
    }
    uint32_t fg = s ? th->selFg : r.disabled ? th->muted : th->fg;
    txt(r.label, 20, y + 17, 13, fg);
    int xr = 256;
    if (r.tag[0]) {
      int tw = textW(r.tag, 10) + 10;
      uint32_t tc = r.tagKind == 2 ? th->warn : r.tagKind == 1 ? th->muted : th->ok;
      pill(r.tag, xr - tw, y + 5, s && th->hasHeader ? th->selFg : tc);
      xr -= tw + 6;
    }
    if (r.bars) {
      for (int k = 0; k < 4; k++) {
        int bh = 3 + k * 3, bx = xr - 22 + k * 5;
        C->fillRect(bx, y + 19 - bh, 3, bh, k < r.bars ? (s ? th->selFg : th->fg) : th->dim);
      }
      xr -= 28;
    }
    bool ve = s && app.valEdit;
    if (ve && (now / 350) % 2) continue;
    char v[36];
    snprintf(v, sizeof v, "%s%s", ve ? "▲▼ " : "", r.value);
    uint32_t vc = ve ? th->warn : s ? th->selFg : (r.dimVal || r.disabled) ? th->muted : th->fg;
    txt(v, xr, y + 17, 11, vc, 'r');
  }
  if (n > VIS) {
    int bh = 180 * VIS / n, by = Y + 180 * app.scroll / n;
    fillRR(270, by, 3, bh, 1, th->muted);
  }
  const char *h = "";
  switch (app.screen) {
    case SCR_PROFILES: h = "● load   hold● save to M   ◀ back"; break;
    case SCR_SOURCE:   h = "● request   ◀ back"; break;
    case SCR_PROTECT:  h = app.valEdit ? "▲▼ change   ● done" : "● select   ◀ back"; break;
    case SCR_SETTINGS: h = app.valEdit ? "▲▼ change   ● done" : "● select   ◀ back   hold● home"; break;
    case SCR_WIFI:     h = app.valEdit ? "▲▼ change   ● done" : app.sel == 0 ? "● select   ◀ back"
                         : app.rows[app.sel].act == ACT_WIFI_NET ? "● choose network   ◀ back" : "◀ back   hold● home"; break;
    case SCR_SCAN:     h = "● select   ◀ back"; break;
    case SCR_ABOUT:    h = "◀ back"; break;
    default: break;
  }
  hints(h, 230);
}

// ---------------- Wi-Fi password keyboard ----------------
void drawKbd(uint32_t now) {
  const Kbd &k = app.kbd;
  uint32_t field = th->hasCard ? th->card : th->dim;
  fillRR(10, 32, 260, 34, 6, field);
  strokeRR(10, 32, 260, 34, 6, th->accent);
  txt(k.ssid, 18, 45, 9, th->muted);
  char cnt[8];
  snprintf(cnt, sizeof cnt, "%u/63", (unsigned)strlen(k.text));
  txt(cnt, 262, 45, 9, th->muted, 'r');
  const char *shown = k.text;                         // keep the end of a long password visible
  while (*shown && textW(shown, 13) > 236) shown++;
  txt(shown, 18, 61, 13, th->fg);
  if ((now / 500) % 2 == 0) C->fillRect(19 + textW(shown, 13), 50, 2, 13, th->accent);

  static const int SPW[6] = {36, 40, 74, 36, 34, 40};
  const int Y0 = 72, KH = 30, GAP = 3;
  for (int r = 0; r < 4; r++) {
    int n = kbd::rowLen(r), total = GAP * (n - 1);
    for (int c = 0; c < n; c++) total += r == 3 ? SPW[c] : 24;
    int x = (SCR_W - total) / 2, y = Y0 + r * (KH + GAP);
    for (int c = 0; c < n; c++) {
      int w = r == 3 ? SPW[c] : 24;
      const char *key = kbd::key(k.mode, r, c);
      bool sel = r == k.r && c == k.c, ok = !strcmp(key, "ok");
      uint32_t bg = sel ? th->accent : ok ? th->ok : field;
      fillRR(x, y, w, KH, 5, bg);
      if (!sel && !th->hasCard) strokeRR(x, y, w, KH, 5, th->line);
      const char *label = key;
      if (!strcmp(key, "shift")) label = k.mode == KBD_UPPER ? "\u25B2\u2022" : "\u25B2";
      else if (!strcmp(key, "123")) label = k.mode == KBD_NUM ? "abc" : "123";
      else if (!strcmp(key, "del")) label = "\u25C0";
      else if (!strcmp(key, "ok")) label = "OK";
      uint32_t fg = sel ? (th->hasHeader ? 0xffffff : th->bg) : ok ? (th->hasHeader ? 0xffffff : 0x000000) : th->fg;
      txt(label, x + w / 2, y + 20, strlen(label) > 1 ? 11 : 13, fg, 'c');
      x += w + GAP;
    }
  }
  hints("\u25B2\u25BC\u25C0\u25B6 move   \u25CF type   hold\u25CF connect", 230);
}

void drawConnecting(uint32_t now) {
  txt("Connecting to", SCR_W / 2, 90, 13, th->muted, 'c');
  txt(app.kbd.ssid, SCR_W / 2, 116, 18, th->fg, 'c');
  for (int i = 0; i < 8; i++) {
    float a = i / 8.0f * 6.2832f + now / 250.0f;
    uint32_t c = blend(th->bg, th->accent, 0.25f + 0.75f * i / 8.0f);
    C->fillSmoothCircle(SCR_W / 2 + cosf(a) * 16, 158 + sinf(a) * 16, 3, c);
  }
  hints("hold\u25CF cancel", 230);
}

// ---------------- Boot ----------------
void drawBoot(uint32_t now) {
  float t = min(1.0f, (now - app.bootT) / 1800.0f);
  // The logo has black lettering, so it sits on a white panel on every theme.
  fillRR((SCR_W - LOGO_W) / 2 - 10, 24, LOGO_W + 20, LOGO_H + 16, 8, 0xffffff);
  C->pushImage((SCR_W - LOGO_W) / 2, 32, LOGO_W, LOGO_H, reinterpret_cast<const lgfx::rgb565_t *>(LOGO));
  txt("USB-PD", SCR_W / 2, 126, 24, th->V, 'c');
  txt("Programmable Supply", SCR_W / 2, 146, 13, th->fg, 'c');
  fillRR(60, 160, 160, 6, 3, th->dim);
  if (t > 0.02f) fillRR(60, 160, max(6, (int)(160 * t)), 6, 3, th->accent);
  const SourceCaps &c = app.ps.caps;
  char s[48];
  int step = min(2, (int)(t * 3));
  if (step == 0 || !app.ps.capsReady) strcpy(s, "Reading source caps…");
  else if (step == 1) {
    uint16_t lo = 65535, hi = 0;
    for (int i = 0; i < c.count; i++) if (c.pdo[i].type == Pdo::PPS) { lo = min(lo, c.pdo[i].mvMin); hi = max(hi, c.pdo[i].mvMax); }
    if (!c.count) strcpy(s, "No PD: 5 V USB");
    else if (hi) snprintf(s, sizeof s, "%d PDOs, PPS %.1f–%.1f V", c.count, lo / 1000.0f, hi / 1000.0f);
    else snprintf(s, sizeof s, "%d PDOs, no PPS", c.count);
  } else if (cfg.restoreLast) snprintf(s, sizeof s, "Restoring %.2f V", cfg.lastMv / 1000.0f);
  else strcpy(s, "Safe start: 5.00 V");
  txt(s, SCR_W / 2, 188, 11, th->muted, 'c');
  if (!app.ps.pdOk || !app.ps.monOk) txt(!app.ps.pdOk ? "MAX77958 not found" : "LTC2945 not found", SCR_W / 2, 208, 11, th->err, 'c');
  else if (app.ps.capsReady) {
    if (c.count) snprintf(s, sizeof s, "%u W USB-PD charger", c.maxW()); else strcpy(s, "USB port, no PD");
    txt(s, SCR_W / 2, 208, 11, th->fg, 'c');
  }
}

// ---------------- Overlays ----------------
void drawToast() {
  if (!app.toast.on) return;
  const Toast &T0 = app.toast;
  int w = min(250, textW(T0.msg, 11) + 22), x = (SCR_W - w) / 2, y = 2;
  uint32_t bg = th->seg || th->card == 0x1f232b ? 0x2b2b2b : 0x000000;
  fillRR(x, y, w, 24, 12, bg);
  uint32_t col = T0.kind == TOAST_WARN ? th->warn : T0.kind == TOAST_OK ? th->ok : th->accent;
  strokeRR(x, y, w, 24, 12, col);
  txt(T0.msg, SCR_W / 2, y + 16, 11, th->hasHeader ? 0xffffff : th->fg, 'c');
}

void drawAlarm(uint32_t now) {
  const Alarm &A = app.alarm;
  if (!A.on) return;
  if ((now / 300) % 2 == 0) strokeRR(3, 3, SCR_W - 6, SCR_H - 6, 22, th->err, 6);
  fillRR(30, 60, 220, 120, 12, th->err);
  static const char *K[] = {"OVP", "OCP", "OPP"};
  static const char *U[] = {"V", "A", "W"};
  char b[48];
  snprintf(b, sizeof b, "⚠ %s", K[A.kind]);
  txt(b, SCR_W / 2, 94, 24, 0xffffff, 'c');
  int d = A.kind == 2 ? 1 : 2;
  snprintf(b, sizeof b, "%.*f %s  >  %.*f %s", d, A.val, U[A.kind], d, A.lim, U[A.kind]);
  txt(b, SCR_W / 2, 120, 13, 0xffffff, 'c');
  txt(HW_OUTPUT_SWITCH ? "Output switched OFF" : "Output still live (rev 1)", SCR_W / 2, 142, 11, 0xffe0e0, 'c');
  txt("● acknowledge", SCR_W / 2, 166, 11, 0xffffff, 'c');
}
}  // namespace

namespace ui {
void begin() {
  buildThemes();
  static const uint8_t *const MONO[8] = {vlw_mono_9, vlw_mono_10, vlw_mono_11, vlw_mono_13, vlw_mono_18, vlw_mono_20, vlw_mono_24, vlw_mono_30};
  static const uint8_t *const SANS[8] = {vlw_sans_9, vlw_sans_10, vlw_sans_11, vlw_sans_13, vlw_sans_18, vlw_sans_20, vlw_sans_24, vlw_sans_30};
  static const uint8_t *const LATO[8] = {vlw_lato_9, vlw_lato_10, vlw_lato_11, vlw_lato_13, vlw_lato_18, vlw_lato_20, vlw_lato_24, vlw_lato_30};
  static const uint8_t *const SANS_N[4] = {vlw_sans_num29, vlw_sans_num41, vlw_sans_num49, vlw_sans_num57};
  static const uint8_t *const LATO_N[4] = {vlw_lato_num29, vlw_lato_num41, vlw_lato_num49, vlw_lato_num57};
  loadFamily(fam[0], MONO, nullptr);
  loadFamily(fam[1], SANS, SANS_N);
  loadFamily(fam[2], LATO, LATO_N);
  gv = (float *)heap_caps_malloc(HISTORY_LEN * sizeof(float), MALLOC_CAP_SPIRAM);
  ga = (float *)heap_caps_malloc(HISTORY_LEN * sizeof(float), MALLOC_CAP_SPIRAM);
  if (!gv) gv = (float *)malloc(HISTORY_LEN * sizeof(float));
  if (!ga) ga = (float *)malloc(HISTORY_LEN * sizeof(float));
}

void render(uint32_t now) {
  bool menus = app.screen != SCR_MAIN && app.screen != SCR_BOOT;
  th = &T[cfg.theme < THEME_COUNT ? cfg.theme : 0][menus ? 1 : 0];
  C = &display::frame();
  C->fillScreen(th->bg);
  if (app.screen == SCR_BOOT) drawBoot(now);
  else {
    static const char *TITLE[] = {nullptr, nullptr, "Menu", "Profiles", "Source PDOs", "Protection", "Settings", "Wi-Fi", "About",
                                  "Choose network", "Password", "Wi-Fi"};
    statusBar(TITLE[app.screen]);
    if (app.screen == SCR_MAIN) {
      if (app.page == 0) drawMain(now);
      else if (app.page == 1) drawGraph();
      else drawEnergy();
    } else if (app.screen == SCR_MENU) drawMenu();
    else if (app.screen == SCR_KBD) drawKbd(now);
    else if (app.screen == SCR_CONNECTING) drawConnecting(now);
    else drawList(now);
  }
  drawToast();
  drawAlarm(now);
}
}  // namespace ui
