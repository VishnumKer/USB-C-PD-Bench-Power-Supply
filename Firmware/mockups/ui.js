/*
  PD Power Supply - GUI mockup: model + 280x240 renderer.
  Shared by simulator.html and overview.html. All electrical numbers here are
  SIMULATED for the mockup; the real firmware reads MAX77958 + LTC2945.
*/
(function () {
'use strict';
const W = 280, H = 240;

// ---------------- Themes ----------------
const THEMES = {
  instrument: {
    name: 'Instrument', bg: '#000000', fg: '#e8e8e8', muted: '#8a8a8a', dim: '#161616',
    V: '#3ddc84', I: '#ff3b3b', P: '#ffb020', SV: '#3ddc84', SI: '#ff3b3b', Wh: '#3fd7ff', mah: '#3fd7ff', vb: '#ffb020', ok: '#3ddc84', warn: '#ffb020', err: '#ff3b3b',
    accent: '#3fd7ff', card: null, line: '#262626', sel: '#2a2a2a', selFg: '#ffffff',
    font: 'ui-monospace, Menlo, Consolas, monospace', seg: true, header: null,
  },
  modern: {
    name: 'Modern', bg: '#14161b', fg: '#f2f4f8', muted: '#8a93a3', dim: '#2a2f39',
    V: '#4ade80', I: '#f87171', P: '#fbbf24', SV: '#4ade80', SI: '#f87171', Wh: '#4cc9f0', mah: '#4cc9f0', vb: '#fbbf24', ok: '#4ade80', warn: '#fbbf24', err: '#f87171',
    accent: '#4cc9f0', card: '#1f232b', line: '#2d333e', sel: '#2f3746', selFg: '#ffffff',
    font: 'system-ui, -apple-system, "Segoe UI", Roboto, sans-serif', seg: false, header: null,
  },
  brand: { // CircuitDigest logo colours: black #000000 + cyan #00ADEA; font Lato (circuitdigest.com)
    // Main / Graph / Energy pages: black-led. Menus: cyan-led (see `menu`).
    name: 'CircuitDigest', bg: '#f2f4f6', fg: '#000000', muted: '#4d4d4d', dim: '#e1e5e9',
    V: '#00adea', I: '#cc0000', ok: '#0a7d3b', warn: '#b45309', err: '#d32f2f',
    accent: '#00adea', card: '#ffffff', line: '#dde2e7', sel: '#000000', selFg: '#ffffff',
    font: 'Lato, "Helvetica Neue", Arial, sans-serif', seg: false,
    header: '#000000', headerFg: '#ffffff', headerLine: '#00adea',
    chip: { V: '#00adea', I: '#cc0000' }, // SET V / LIMIT A as filled chips, white digits
    P: '#0077a3', vb: '#0077a3', Wh: '#0a7d3b', Tm: '#6b7280', mah: '#0a7d3b', gP: '#0a7d3b', // graph W trace green; W + load in deep cyan, Wh + mAh dark green, timer mid grey
    menu: { bg: '#eef8fd', dim: '#d5eef9', line: '#cde9f6', sel: '#00adea', selFg: '#000000',
      header: '#00adea', headerFg: '#000000', headerLine: '#000000',
      hdr: { ok: '#000000', warn: '#000000', err: '#7a0000', mut: '#000000' } },
  },
  brandNavy: { // CircuitDigest variant: dark blue #0E3D79 in place of cyan
    // Main / Graph / Energy pages: black-led. Menus: navy-led (see `menu`).
    name: 'CircuitDigest Navy', bg: '#f2f4f6', fg: '#000000', muted: '#4d4d4d', dim: '#e1e5e9',
    V: '#0e3d79', I: '#cc0000', ok: '#0a7d3b', warn: '#b45309', err: '#d32f2f',
    accent: '#0e3d79', card: '#ffffff', line: '#dde2e7', sel: '#000000', selFg: '#ffffff',
    font: 'Lato, "Helvetica Neue", Arial, sans-serif', seg: false,
    header: '#000000', headerFg: '#ffffff', headerLine: '#0e3d79',
    chip: { V: '#0e3d79', I: '#cc0000' }, // SET V / LIMIT A as filled chips, white digits
    P: '#1f5296', vb: '#1f5296', Wh: '#0a7d3b', Tm: '#6b7280', mah: '#0a7d3b', gP: '#0a7d3b', // graph W trace green; W + load in deep navy, Wh + mAh dark green, timer mid grey
    menu: { bg: '#eef2f8', dim: '#d6deea', line: '#d6deea', sel: '#0e3d79', selFg: '#ffffff',
      header: '#0e3d79', headerFg: '#ffffff', headerLine: '#000000' },
  },
};

// ---------------- Source / presets ----------------
const CHARGERS = {
  pps65: { name: '65 W PPS charger', w: 65, pdos: [
    { t: 'fix', v: 5, i: 3 }, { t: 'fix', v: 9, i: 3 }, { t: 'fix', v: 12, i: 3 },
    { t: 'fix', v: 15, i: 3 }, { t: 'fix', v: 20, i: 3.25 },
    { t: 'pps', vmin: 3.3, vmax: 11, i: 5 }, { t: 'pps', vmin: 3.3, vmax: 21, i: 3.25 } ] },
  fix45: { name: '45 W fixed-only charger', w: 45, pdos: [
    { t: 'fix', v: 5, i: 3 }, { t: 'fix', v: 9, i: 3 }, { t: 'fix', v: 15, i: 3 }, { t: 'fix', v: 20, i: 2.25 } ] },
  usb5: { name: 'USB port (no PD)', w: 7.5, pdos: [] },
};
const PRESETS = [
  { name: '3.3 V Logic', v: 3.3, i: 0.5 }, { name: '5 V Logic', v: 5, i: 1 },
  { name: '9 V Rail', v: 9, i: 2 }, { name: '12 V Rail', v: 12, i: 2 },
  { name: '15 V Rail', v: 15, i: 2 }, { name: '20 V Rail', v: 20, i: 2 },
];
const MENU = ['Profiles', 'Source PDOs', 'Protection', 'Settings', 'Wi-Fi', 'About'];
const SETTINGS = [
  { k: 'theme', label: 'Theme', opts: ['instrument', 'modern', 'brand', 'brandNavy'], show: v => THEMES[v].name },
  { k: 'rot', label: 'Switch side', opts: ['right', 'left'], show: v => v === 'right' ? 'Right-hand' : 'Left-hand' },
  { k: 'boot', label: 'At power-up', opts: ['safe5', 'restore'], show: v => v === 'safe5' ? 'Safe 5 V' : 'Restore last' },
  { k: 'apply', label: 'Apply edits', opts: ['confirm', 'live'], show: v => v === 'confirm' ? 'On confirm' : 'Live' },
  { k: 'bright', label: 'Brightness', num: [10, 100, 10], show: v => v + ' %' },
  { k: 'dim', label: 'Auto-dim', opts: [0, 30, 60, 300], show: v => v ? (v < 60 ? v + ' s' : v / 60 + ' min') : 'Never' },
  { k: 'outsw', label: 'Output switch', fixed: true },
];
const LONG = 1000;

const clamp = (x, a, b) => Math.max(a, Math.min(b, x));
const fmt = (x, d) => x.toFixed(d);
const r2 = (x, s) => Math.round(x / s) * s;

// ---------------- Model ----------------
class Model {
  constructor() {
    this.settings = { theme: 'instrument', rot: 'right', boot: 'safe5', apply: 'confirm', wifi: 'ap', bright: 80, dim: 60, info: 'load' };
    this.hwOut = false;       // rev-1 board: no output switch (IO21 not wired to LT4422 SHDN)
    // Wi-Fi (simulated): station network, scan results, keyboard and connect state
    this.net = { ssid: 'Lab-WiFi', pass: 'circuit2026', ok: true, ip: '192.168.1.57', rssi: -58 };
    this.scan = [];
    this.kbd = null;          // {ssid, text, r, c, mode}
    this.conn = null;         // {ssid, t}
    this.out = true;
    this.prot = { ovp: { on: true, val: 21.5 }, ocp: { on: true, val: 3.3 }, opp: { on: true, val: 65 } };
    this.mem = [{ v: 5, i: 1 }, { v: 3.3, i: 0.3 }, null, null];
    this.last = { v: 12, i: 2 };
    this.charger = 'pps65';
    this.loadR = 10;          // ohms; Infinity = open
    this.screen = 'boot'; this.bootT = 0;
    this.page = 0;            // 0 main, 1 graph, 2 energy
    this.sel = 0; this.scroll = 0; this.menuSel = 0; this.valEdit = false;
    this.edit = null;         // {field:'V'|'I', cur, v, i, t}
    this.mode = 'usb'; this.vset = 5; this.iset = 1; this.fixIdx = 0;
    this.pv = 5; this.pi = 1; // pending
    this.meas = { v: 0, i: 0, p: 0, vbus: 0, cl: false };
    this.energy = { wh: 0, mah: 0, t: 0, peakI: 0, minV: 99, sumP: 0, n: 0 };
    this.hist = []; this.tb = 1; this.showP = false;
    this.toast = null; this.alarm = null; this.ackd = {};
    this.resetArm = 0; this.now = 0;
  }
  get th() { // themes with a `menu` block use it on every screen except Main/Graph/Energy and boot
    const t = THEMES[this.settings.theme];
    if (!t.menu || this.screen === 'main' || this.screen === 'boot') return t;
    return t._m || (t._m = { ...t, ...t.menu });
  }
  get src() { return CHARGERS[this.charger]; }
  ppsFor(v) { // APDO covering v with the most current
    let best = null;
    for (const p of this.src.pdos) if (p.t === 'pps' && v >= p.vmin - 1e-6 && v <= p.vmax + 1e-6 && (!best || p.i > best.i)) best = p;
    return best;
  }
  hasPps() { return this.src.pdos.some(p => p.t === 'pps'); }
  ppsRange() {
    const a = this.src.pdos.filter(p => p.t === 'pps');
    return a.length ? [Math.min(...a.map(p => p.vmin)), Math.max(...a.map(p => p.vmax))] : null;
  }
  fixed() { return this.src.pdos.filter(p => p.t === 'fix'); }
  srcName() { return this.src.name; }

  say(msg, kind) { this.toast = { msg, kind: kind || 'info', t: this.now }; }

  // Request a setpoint from the source. Falls back to the nearest fixed PDO <= v.
  apply(v, i, quiet) {
    this.last = { v, i };
    if (!this.src.pdos.length) {
      this.mode = 'usb'; this.vset = 5; this.iset = i;
      if (!quiet && Math.abs(v - 5) > 0.01) this.say('No PD source: 5.00 V only', 'warn');
      return;
    }
    const pps = this.ppsFor(v);
    if (pps) {
      this.mode = 'pps'; this.vset = r2(v, 0.02); this.iset = clamp(r2(i, 0.05), 1.0, pps.i);
      if (i < 1.0 && !quiet) this.say('PPS limit min 1.00 A; alarm set at ' + fmt(i, 2) + ' A', 'warn');
      this.ialarm = i < 1.0 ? i : null;
      return;
    }
    const f = this.fixed();
    let k = 0;
    f.forEach((p, n) => { if (p.v <= v + 1e-6) k = n; });
    this.mode = 'fix'; this.fixIdx = k; this.vset = f[k].v; this.iset = Math.min(i, f[k].i); this.ialarm = null;
    if (!quiet && Math.abs(f[k].v - v) > 0.01) this.say((this.hasPps() ? 'Outside PPS range' : 'No PPS') + ': ' + fmt(v, 2) + ' V → ' + fmt(f[k].v, 2) + ' V', 'warn');
  }
  requestFixed(k) {
    const f = this.fixed()[k]; if (!f) return;
    this.mode = 'fix'; this.fixIdx = k; this.vset = f.v; this.iset = Math.min(this.iset, f.i);
    this.last = { v: f.v, i: this.iset };
  }

  boot() {
    this.screen = 'boot'; this.bootT = this.now; this.mode = 'usb'; this.vset = 5;
    this.energy = { wh: 0, mah: 0, t: 0, peakI: 0, minV: 99, sumP: 0, n: 0 }; this.hist = [];
    this.alarm = null; this.ackd = {}; this.edit = null; this.out = !this.hwOut;
  }
  finishBoot() {
    this.screen = 'main'; this.page = 0;
    if (this.settings.boot === 'restore') this.apply(this.last.v, this.last.i, true);
    else this.apply(5, this.last.i, true);
  }

  // ------------ simulation tick ------------
  tick(dt) {
    this.now += dt;
    if (this.screen === 'boot') { if (this.now - this.bootT > 1800) this.finishBoot(); }
    if (this.toast && this.now - this.toast.t > 1800) this.toast = null;
    if (this.conn && this.now - this.conn.t > 2500) {
      const c = this.conn; this.conn = null; this.screen = 'wifi'; this.sel = 1;
      const known = c.ssid === this.net.ssid && c.pass === this.net.pass;
      const ok = known || (c.pass.length >= 8) || !(this.scan.find(n => n.ssid === c.ssid) || {}).lock;
      if (ok) { this.net = { ssid: c.ssid, pass: c.pass, ok: true, ip: '192.168.1.57', rssi: -58 }; this.settings.wifi = 'sta'; this.say('Connected \u00B7 192.168.1.57', 'ok'); }
      else { this.net.ok = false; this.say('Wrong password or no answer', 'warn'); }
    }
    if (this.edit && this.now - this.edit.t > 15000) this.cancelEdit();
    const s = dt / 1000;
    let v = this.screen === 'boot' ? 5 : this.vset, i = 0, cl = false;
    const on = this.out || !this.hwOut;
    const R = this.loadR;
    if (on && isFinite(R)) {
      i = v / R;
      if (this.mode === 'pps' && i > this.iset) { i = this.iset; v = i * R; cl = true; }
    }
    const n = () => (Math.random() - 0.5);
    const vbus = v + n() * 0.01;
    const vout = on ? Math.max(0, v - i * 0.035 + n() * 0.008) : 0;
    i = Math.max(0, i + n() * 0.002);
    this.meas = { v: vout, i, p: vout * i, vbus, cl };
    const E = this.energy;
    if (i > 0.005) { E.wh += vout * i * s / 3600; E.mah += i * s / 3.6; E.t += s; }
    E.peakI = Math.max(E.peakI, i); if (vout > 0.5) E.minV = Math.min(E.minV, vout); E.sumP += vout * i; E.n++;
    this.hist.push([vout, i, vout * i]); if (this.hist.length > 3000) this.hist.shift();
    this.checkProt();
  }
  checkProt() {
    if (this.screen === 'boot') return;
    const m = this.meas, P = this.prot;
    const ocpLim = this.mode === 'pps' ? (this.ialarm != null ? this.ialarm : P.ocp.val) : Math.min(P.ocp.val, this.iset);
    const trips = [
      ['OVP', P.ovp.on, m.v, P.ovp.val, 'V'],
      ['OCP', P.ocp.on || this.mode !== 'pps', m.i, ocpLim, 'A'],
      ['OPP', P.opp.on, m.p, P.opp.val, 'W'],
    ];
    for (const [k, en, val, lim, u] of trips) {
      if (!en) continue;
      if (val > lim) { if (!this.ackd[k] && !this.alarm) this.alarm = { k, val, lim, u, t: this.now }; if (this.alarm && this.alarm.k === k) this.alarm.val = val; }
      else if (val < lim * 0.97) this.ackd[k] = false;
    }
  }

  // ------------ editing ------------
  startEdit(field) {
    if (this.mode === 'usb' && field === 'V') field = 'I';
    this.edit = { field, cur: field === 'V' ? 1 : 0, v: this.vset, i: this.mode === 'pps' && this.ialarm != null ? this.ialarm : this.iset, t: this.now, fixIdx: this.fixIdx };
  }
  cancelEdit() { this.edit = null; }
  editDigits(f) { return f === 'V' ? [10, 1, 0.1, 0.02] : [1, 0.1, 0.05]; }
  editStep(dir) {
    const e = this.edit; e.t = this.now;
    if (e.field === 'V') {
      if (this.mode === 'fix') {
        const f = this.fixed(); e.fixIdx = clamp(e.fixIdx + dir, 0, f.length - 1); e.v = f[e.fixIdx].v;
      } else {
        const rg = this.ppsRange() || [3.3, 21];
        e.v = clamp(r2(e.v + dir * this.editDigits('V')[e.cur], 0.02), rg[0], rg[1]);
      }
    } else {
      e.i = clamp(r2(e.i + dir * this.editDigits('I')[e.cur], 0.05), 0.05, 5);
    }
    if (this.settings.apply === 'live') this.commitEdit(true);
  }
  editCursor(dir) {
    const e = this.edit; e.t = this.now;
    if (e.field === 'V' && this.mode === 'fix') return;
    e.cur = clamp(e.cur + dir, 0, this.editDigits(e.field).length - 1);
  }
  commitEdit(keep) {
    const e = this.edit;
    if (this.mode === 'pps') this.apply(e.v, e.i, keep);
    else { if (this.mode === 'fix') this.requestFixed(e.fixIdx); this.iset = e.i; }
    if (!keep) this.edit = null;
  }
  pending() {
    const e = this.edit; if (!e || this.settings.apply === 'live') return false;
    const ci = this.mode === 'pps' && this.ialarm != null ? this.ialarm : this.iset;
    return Math.abs(e.v - this.vset) > 0.005 || Math.abs(e.i - ci) > 0.005;
  }
  nudge(dir) {
    if (this.mode === 'pps') {
      const rg = this.ppsRange();
      this.apply(clamp(r2(this.vset + dir * 0.1, 0.02), rg[0], rg[1]), this.ialarm != null ? this.ialarm : this.iset, true);
    } else if (this.mode === 'fix') {
      const k = clamp(this.fixIdx + dir, 0, this.fixed().length - 1);
      if (k !== this.fixIdx) this.requestFixed(k);
    } else this.say('No PD source: 5.00 V only', 'warn');
  }
  recall(n) {
    const m = this.mem[n];
    if (!m) { this.say('M' + (n + 1) + ' is empty', 'warn'); return; }
    this.toast = null;
    this.apply(m.v, m.i);
    if (!this.toast) this.say('M' + (n + 1) + ' recalled: ' + fmt(m.v, 2) + ' V  ' + fmt(m.i, 2) + ' A', 'ok');
  }
  curI() { return this.mode === 'pps' && this.ialarm != null ? this.ialarm : this.iset; }

  // ------------ input ------------
  // ev: 'press' (immediate), 'short' (released < 1 s), 'long' (held 1 s), 'repeat'
  input(btn, ev) {
    if (this.screen === 'boot') return;
    if (this.alarm) { if (btn === 'C' && ev === 'short') { this.ackd[this.alarm.k] = true; this.alarm = null; } return; }
    const scr = this.screen;
    if (scr === 'main') return this.inMain(btn, ev);
    if (scr === 'kbd') return this.inKbd(btn, ev);
    if (scr === 'connecting') { if (btn === 'C' && ev === 'long') { this.conn = null; this.screen = 'wifi'; this.say('Cancelled', 'warn'); } return; }
    if (btn === 'C' && ev === 'long' && !(scr === 'profiles' && this.sel < 4)) { this.screen = 'main'; this.valEdit = false; return; }
    if (scr === 'menu') return this.inMenu(btn, ev);
    return this.inList(btn, ev);
  }
  inMain(b, ev) {
    if (this.edit) {
      if ((b === 'U' || b === 'D') && (ev === 'press' || ev === 'repeat')) this.editStep(b === 'U' ? 1 : -1);
      else if ((b === 'L' || b === 'R') && ev === 'press') this.editCursor(b === 'L' ? -1 : 1);
      else if (b === 'C' && ev === 'short') {
        if (this.edit.field === 'V') { if (this.settings.apply === 'confirm' && this.mode === 'fix') this.requestFixed(this.edit.fixIdx); const e = this.edit; this.edit = { ...e, field: 'I', cur: 0, t: this.now }; }
        else { this.commitEdit(); this.say(this.settings.apply === 'confirm' ? 'Applied' : 'Done', 'ok'); }
      } else if (b === 'C' && ev === 'long') { this.cancelEdit(); this.say('Edit cancelled', 'warn'); }
      return;
    }
    const arrows = { U: 0, R: 1, D: 2, L: 3 };
    if (b in arrows && ev === 'long') return this.recall(arrows[b]);
    if (b === 'C' && ev === 'long') { this.screen = 'menu'; this.sel = this.menuSel; return; }
    if (ev !== 'short') return;
    if (b === 'L' || b === 'R') { this.page = (this.page + (b === 'R' ? 1 : 2)) % 3; this.resetArm = 0; return; }
    if (this.page === 0) {
      if (b === 'U' || b === 'D') this.nudge(b === 'U' ? 1 : -1);
      if (b === 'C') this.startEdit('V');
    } else if (this.page === 1) {
      if (b === 'U' || b === 'D') this.tb = clamp(this.tb + (b === 'U' ? 1 : -1), 0, 2);
      if (b === 'C') this.showP = !this.showP;
    } else {
      if (b === 'C') {
        if (this.resetArm && this.now - this.resetArm < 3000) { this.energy = { wh: 0, mah: 0, t: 0, peakI: 0, minV: 99, sumP: 0, n: 0 }; this.resetArm = 0; this.say('Counters reset', 'ok'); }
        else { this.resetArm = this.now; this.say('Press ● again to reset', 'warn'); }
      }
    }
  }
  inMenu(b, ev) {
    if ((b === 'U' || b === 'D') && (ev === 'press' || ev === 'repeat')) this.sel = clamp(this.sel + (b === 'D' ? 1 : -1), 0, MENU.length - 1);
    else if (b === 'L' && ev === 'press') this.screen = 'main';
    else if ((b === 'R' && ev === 'press') || (b === 'C' && ev === 'short')) {
      this.menuSel = this.sel;
      this.screen = ['profiles', 'source', 'protect', 'settings', 'wifi', 'about'][this.sel];
      this.sel = 0; this.scroll = 0; this.valEdit = false;
    }
  }
  rows() { return listRows(this, this.screen); }
  startScan() {
    this.scan = [
      { ssid: 'Lab-WiFi', rssi: -52, lock: true }, { ssid: 'CircuitDigest-Office', rssi: -61, lock: true },
      { ssid: 'Workshop 2.4G', rssi: -70, lock: true }, { ssid: 'Guest', rssi: -74, lock: false },
      { ssid: 'TP-Link_8C21', rssi: -83, lock: true }, { ssid: 'ESP32-Test', rssi: -88, lock: false },
    ];
    this.screen = 'scan'; this.sel = 1; this.scroll = 0;
  }
  openKbd(ssid) { this.kbd = { ssid, text: '', r: 0, c: 0, mode: 'abc' }; this.screen = 'kbd'; }
  connect(ssid, pass) {
    this.conn = { ssid, pass, t: this.now };
    this.screen = 'connecting';
  }
  inKbd(b, ev) {
    const k = this.kbd, rows = KBD[k.mode];
    if ((b === 'U' || b === 'D' || b === 'L' || b === 'R') && (ev === 'press' || ev === 'repeat')) {
      if (b === 'U' || b === 'D') { k.r = (k.r + (b === 'D' ? 1 : rows.length - 1)) % rows.length; }
      else { const n = rows[k.r].length; k.c = (k.c + (b === 'R' ? 1 : n - 1)) % n; }
      k.c = Math.min(k.c, rows[k.r].length - 1);
      return;
    }
    if (b === 'C' && ev === 'long') { this.connect(k.ssid, k.text); return; }
    if (b !== 'C' || ev !== 'short') return;
    const key = rows[k.r][k.c];
    if (key === 'shift') k.mode = k.mode === 'abc' ? 'ABC' : 'abc';
    else if (key === '123') k.mode = k.mode === '123' ? 'abc' : '123';
    else if (key === 'del') k.text = k.text.slice(0, -1);
    else if (key === 'ok') this.connect(k.ssid, k.text);
    else if (key === 'esc') { this.kbd = null; this.screen = 'scan'; }
    else if (k.text.length < 63) { k.text += key === 'space' ? ' ' : key; if (k.mode === 'ABC') k.mode = 'abc'; }
  }
  inList(b, ev) {
    const rows = this.rows(), scr = this.screen;
    if (scr === 'scan' && b === 'L' && ev === 'press') { this.screen = 'wifi'; this.sel = 1; return; }
    if (this.valEdit) { // numeric value editing (protection / brightness)
      if ((b === 'U' || b === 'D') && (ev === 'press' || ev === 'repeat')) this.adjust(rows[this.sel], b === 'U' ? 1 : -1);
      if ((b === 'C' && ev === 'short') || (b === 'L' && ev === 'press')) this.valEdit = false;
      return;
    }
    if ((b === 'U' || b === 'D') && (ev === 'press' || ev === 'repeat')) {
      let s = this.sel, d = b === 'D' ? 1 : -1;
      do { s += d; } while (rows[s] && rows[s].header);
      if (rows[s]) this.sel = s;
      return;
    }
    if (b === 'L' && ev === 'press') { this.screen = 'menu'; this.sel = this.menuSel; return; }
    const r = rows[this.sel]; if (!r) return;
    if (b === 'C' && ev === 'long' && scr === 'profiles' && r.mem != null) {
      this.mem[r.mem] = { v: this.mode === 'pps' ? this.vset : this.vset, i: this.curI() };
      this.say('Saved to M' + (r.mem + 1), 'ok'); return;
    }
    if (!((b === 'C' && ev === 'short') || (b === 'R' && ev === 'press'))) return;
    if (r.disabled) { this.say(r.why || 'Not available', 'warn'); return; }
    if (r.act) r.act();
  }
  // Every setting: select with ●, change with ▲▼, ● or ◀ to finish.
  adjust(r, d) {
    if (r.prot) { const p = this.prot[r.prot]; p.val = clamp(r2(p.val + d * r.step, r.step), r.min, r.max); }
    if (r.toggle) this.prot[r.toggle].on = !this.prot[r.toggle].on;
    if (r.wifiMode) { const o = ['off', 'ap', 'sta']; this.settings.wifi = o[clamp(o.indexOf(this.settings.wifi) + d, 0, 2)]; }
    if (r.setting) {
      const sd = SETTINGS.find(x => x.k === r.setting);
      if (sd.num) this.settings[r.setting] = clamp(this.settings[r.setting] + d * sd.num[2], sd.num[0], sd.num[1]);
      else { const o = sd.opts, i = o.indexOf(this.settings[r.setting]); this.settings[r.setting] = o[clamp(i + d, 0, o.length - 1)]; }
    }
  }
}

function listRows(m, scr) {
  const th = m.th;
  if (scr === 'profiles') {
    const rows = [{ header: 'MEMORY  (hold ▲▶▼◀ on main to recall)' }];
    const arrow = ['▲', '▶', '▼', '◀'];
    m.mem.forEach((s, k) => rows.push({
      mem: k, label: 'M' + (k + 1) + ' ' + arrow[k], value: s ? fmt(s.v, 2) + ' V  ' + fmt(s.i, 2) + ' A' : 'empty', dimVal: !s,
      act: () => { if (s) { m.recall(k); m.screen = 'main'; m.page = 0; } else m.say('Empty: hold ● to save here', 'warn'); },
    }));
    rows.push({ header: 'PRESETS' });
    PRESETS.forEach(p => {
      const pps = !!m.ppsFor(p.v);
      let tag = pps ? 'PPS' : null, tagC = th.ok;
      if (!pps) {
        const f = m.fixed(); let k = -1; f.forEach((x, n) => { if (x.v <= p.v + 1e-6) k = n; });
        const sv = m.src.pdos.length && k >= 0 ? f[k].v : 5;
        if (Math.abs(sv - p.v) < 0.01) { tag = 'FIX'; tagC = th.muted; } else { tag = '→' + fmt(sv, 1); tagC = th.warn; }
      }
      rows.push({ label: p.name, value: fmt(p.v, 2) + ' V ' + fmt(p.i, 2) + ' A', tag, tagC,
        act: () => { m.toast = null; m.apply(p.v, p.i); if (!m.toast) m.say(p.name + ' loaded', 'ok'); m.screen = 'main'; m.page = 0; } });
    });
    return rows;
  }
  if (scr === 'source') {
    const rows = [{ header: m.srcName().toUpperCase() }];
    if (!m.src.pdos.length) rows.push({ label: 'Type-C 5 V', value: '1.50 A', tag: 'ACTIVE', tagC: th.ok, disabled: true, why: 'No USB-PD contract' });
    let fk = 0;
    m.src.pdos.forEach((p, n) => {
      if (p.t === 'fix') {
        const k = fk++;
        const act = m.mode === 'fix' && m.fixIdx === k;
        rows.push({ label: (n + 1) + '  Fixed', value: fmt(p.v, 2) + ' V  ' + fmt(p.i, 2) + ' A', tag: act ? 'ACTIVE' : null, tagC: th.ok,
          act: () => { m.requestFixed(k); m.say('Requested ' + fmt(p.v, 2) + ' V fixed', 'ok'); m.screen = 'main'; m.page = 0; } });
      } else {
        const act = m.mode === 'pps' && m.ppsFor(m.vset) === p;
        rows.push({ label: (n + 1) + '  PPS', value: fmt(p.vmin, 1) + '–' + fmt(p.vmax, 1) + ' V ' + fmt(p.i, 2) + ' A', tag: act ? 'ACTIVE' : null, tagC: th.ok,
          act: () => { m.apply(clamp(m.last.v, p.vmin, p.vmax), Math.min(m.last.i, p.i)); m.screen = 'main'; m.page = 0; m.startEdit('V'); } });
      }
    });
    return rows;
  }
  if (scr === 'protect') {
    const P = m.prot, mk = (k, label, unit, d, step, min, max) => ({
      label: label, value: fmt(P[k].val, d) + ' ' + unit, tag: P[k].on ? 'ON' : 'OFF', tagC: P[k].on ? th.ok : th.muted,
      prot: k, step, min, max, act: () => { m.valEdit = true; },
    });
    return [
      { header: 'LIMITS' },
      mk('ovp', 'Over-voltage', 'V', 2, 0.1, 3.3, 22),
      mk('ocp', 'Over-current', 'A', 2, 0.05, 0.1, 5),
      mk('opp', 'Over-power', 'W', 0, 1, 1, 100),
      { header: 'ON / OFF' },
      ...['ovp', 'ocp', 'opp'].map(k => ({ label: k.toUpperCase() + ' enabled', value: P[k].on ? 'Yes' : 'No', toggle: k, act: () => { m.valEdit = true; } })),
      { label: 'On trip', value: 'Alarm only', disabled: true, why: 'Rev-1 board cannot switch output off' },
    ];
  }
  if (scr === 'settings') {
    return SETTINGS.map(s => {
      if (s.fixed) return { label: s.label, value: m.hwOut ? 'Enabled' : 'N/A (rev 2)', disabled: !m.hwOut, why: 'Needs IO21 → LT4422 SHDN (next PCB)' };
      const v = m.settings[s.k];
      return { label: s.label, value: s.show(v), setting: s.k,
        act: () => { m.valEdit = true; } };
    });
  }
  if (scr === 'wifi') {
    const mode = m.settings.wifi, modeName = ({ off: 'Off', ap: 'Access point', sta: 'Join network' })[mode];
    const rows = [{ label: 'Mode', value: modeName, wifiMode: true, act: () => { m.valEdit = true; } }];
    if (mode === 'ap') rows.push(
      { header: 'ACCESS POINT' },
      { label: 'Network', value: 'PD-PSU-3F2A' },
      { label: 'Password', value: 'pdpsu-3f2a' },
      { label: 'Address', value: '192.168.4.1' },
      { label: 'Clients', value: '1 connected' });
    if (mode === 'sta') {
      const n = m.net, on = n.ok;
      rows.push(
        { label: 'Network', value: n.ssid || 'Choose\u2026', tag: '\u25B6', tagC: th.accent, act: () => m.startScan() },
        { label: 'Status', value: on ? 'Connected' : 'Not connected', tag: on ? 'OK' : 'OFF', tagC: on ? th.ok : th.warn },
        { label: 'Address', value: on ? n.ip : '\u2014' },
        { label: 'Signal', value: on ? n.rssi + ' dBm' : '\u2014' });
    }
    if (mode !== 'off') rows.push({ label: 'Web control', value: mode === 'ap' ? 'http://192.168.4.1' : 'http://pdpsu.local' });
    return rows;
  }
  if (scr === 'scan') {
    const rows = [{ header: 'NETWORKS  (\u25CF select)' }];
    const bars = r => r > -60 ? '\u2582\u2584\u2586\u2588' : r > -70 ? '\u2582\u2584\u2586' : r > -80 ? '\u2582\u2584' : '\u2582';
    m.scan.forEach(n => rows.push({ label: n.ssid, value: bars(n.rssi), tag: n.lock ? 'WPA2' : 'OPEN', tagC: n.lock ? th.muted : th.warn,
      act: () => { if (n.ssid === m.net.ssid && m.net.pass) m.connect(n.ssid, m.net.pass); else if (n.lock) m.openKbd(n.ssid); else m.connect(n.ssid, ''); } }));
    rows.push({ label: 'Scan again', value: '', act: () => { m.startScan(); m.say('Scanning\u2026', 'info'); } });
    return rows;
  }
  if (scr === 'about') {
    return [
      { label: 'Firmware', value: 'v0.1 (mockup)' },
      { label: 'Developer', value: 'CircuitDigest' },
      { label: 'Board', value: 'PD PSU rev 1' },
      { label: 'MCU', value: 'ESP32-S3 N8R8' },
      { label: 'PD controller', value: 'MAX77958' },
      { label: 'Monitor', value: 'LTC2945, 10 mΩ' },
      { label: 'Source', value: m.srcName() },
    ];
  }
  return [];
}

// On-screen keyboard (5-way switch): 4 rows; special keys are words.
const KBD = {
  abc: ['qwertyuiop'.split(''), 'asdfghjkl-'.split(''), 'zxcvbnm._@'.split(''), ['shift', '123', 'space', 'del', 'esc', 'ok']],
  ABC: ['QWERTYUIOP'.split(''), 'ASDFGHJKL-'.split(''), 'ZXCVBNM._@'.split(''), ['shift', '123', 'space', 'del', 'esc', 'ok']],
  '123': ['1234567890'.split(''), '!#$%&*()+='.split(''), "/:;?'\"[]{}".split(''), ['shift', 'abc', 'space', 'del', 'esc', 'ok']],
};
KBD['123'][3][1] = '123';   // same key toggles back

// ---------------- Drawing helpers ----------------
function font(th, px, w) { return (w || 'bold') + ' ' + px + 'px ' + th.font; }
function txt(c, s, x, y, px, col, align, th, w) {
  c.font = font(th, px, w); c.fillStyle = col; c.textAlign = align || 'left'; c.textBaseline = 'alphabetic'; c.fillText(s, x, y);
}
function rr(c, x, y, w, h, r) { c.beginPath(); c.roundRect(x, y, w, h, r); }
function pill(c, th, s, x, y, col, filled, onFill) {
  c.font = font(th, 10); const w = c.measureText(s).width + 10;
  rr(c, x, y, w, 15, 4);
  if (filled) { c.fillStyle = col; c.fill(); } else { c.strokeStyle = col; c.lineWidth = 1.2; c.stroke(); }
  txt(c, s, x + w / 2, y + 11, 10, filled ? (onFill || '#000') : col, 'center', th);
  return w;
}

// Seven-segment digits (instrument theme). Returns width.
const SEG = { '0': 'abcdef', '1': 'bc', '2': 'abged', '3': 'abgcd', '4': 'fgbc', '5': 'afgcd', '6': 'afgedc', '7': 'abc', '8': 'abcdefg', '9': 'abcdfg', '-': 'g', ' ': '' };
function seg7(c, str, x, y, h, col, ghost) {
  const w = h * 0.54, t = Math.max(2, h * 0.13), g = Math.max(0.8, t * 0.18), gap = h * 0.12;
  c.save(); c.translate(x, y + h); c.transform(1, 0, -0.07, 1, 0, 0); c.translate(0, -h);
  let cx = 0;
  const hs = (x0, x1, yc) => { c.beginPath(); c.moveTo(x0, yc); c.lineTo(x0 + t / 2, yc - t / 2); c.lineTo(x1 - t / 2, yc - t / 2); c.lineTo(x1, yc); c.lineTo(x1 - t / 2, yc + t / 2); c.lineTo(x0 + t / 2, yc + t / 2); c.closePath(); c.fill(); };
  const vs = (xc, y0, y1) => { c.beginPath(); c.moveTo(xc, y0); c.lineTo(xc + t / 2, y0 + t / 2); c.lineTo(xc + t / 2, y1 - t / 2); c.lineTo(xc, y1); c.lineTo(xc - t / 2, y1 - t / 2); c.lineTo(xc - t / 2, y0 + t / 2); c.closePath(); c.fill(); };
  for (const ch of str) {
    if (ch === '.') {
      c.fillStyle = col; c.fillRect(cx - gap / 2 + 1, h - t, t, t); cx += t + 2; continue;
    }
    const segs = SEG[ch] || '';
    const T = t / 2, M = h / 2, B = h - t / 2, Lx = t / 2, Rx = w - t / 2;
    const all = { a: () => hs(Lx + g, Rx - g, T), b: () => vs(Rx, T + g, M - g), c: () => vs(Rx, M + g, B - g), d: () => hs(Lx + g, Rx - g, B), e: () => vs(Lx, M + g, B - g), f: () => vs(Lx, T + g, M - g), g: () => hs(Lx + g, Rx - g, M) };
    c.save(); c.translate(cx, 0);
    for (const s in all) { if (segs.includes(s)) c.fillStyle = col; else if (ghost) c.fillStyle = ghost; else continue; all[s](); }
    c.restore();
    cx += w + gap;
  }
  c.restore();
  return cx - gap;
}
function segWidth(str, h) { const w = h * 0.54, t = Math.max(2, h * 0.13), gap = h * 0.12; let cx = 0; for (const ch of str) cx += ch === '.' ? t + 2 : w + gap; return cx - gap; }

// Big reading in the theme's number style, right-aligned to xr. Returns left x.
function bigNum(c, th, str, xr, y, h, col) {
  if (th.seg) { const w = segWidth(str, h); seg7(c, str, xr - w, y, h, col, th.dim); return xr - w; }
  let px = Math.round(h * 1.36);
  c.font = font(th, px, '700'); c.fillStyle = col; c.textAlign = 'right'; c.textBaseline = 'alphabetic';
  c.fillText(str, xr, y + h); return xr - c.measureText(str).width;
}

function card(c, th, x, y, w, h) {
  if (!th.card) return;
  rr(c, x, y, w, h, 8); c.fillStyle = th.card; c.fill();
  if (th === THEMES.brand) { c.strokeStyle = th.line; c.lineWidth = 1; c.stroke(); }
}

function wifiIcon(c, x, y, col) {
  c.strokeStyle = col; c.lineWidth = 1.6; c.lineCap = 'round';
  for (const r of [3.5, 7, 10.5]) { c.beginPath(); c.arc(x, y, r, Math.PI * 1.25, Math.PI * 1.75); c.stroke(); }
  c.fillStyle = col; c.beginPath(); c.arc(x, y, 1.5, 0, 7); c.fill();
}

function statusBar(c, m, title) {
  const th = m.th;
  const fg = th.header ? th.headerFg : th.fg;
  if (th.header) { c.fillStyle = th.header; c.fillRect(0, 0, W, 26); c.fillStyle = th.headerLine; c.fillRect(0, 26, W, 2); }
  else if (!th.seg) { c.fillStyle = th.line; c.fillRect(0, 26, W, 1); }
  let x = 22;
  const onHdr = !!th.header;
  const H = th.hdr || { ok: '#9be7b0', warn: '#ffd08a', err: '#ff9a9a', mut: '#c7d4e6' };
  const okC = onHdr ? H.ok : th.ok, warnC = onHdr ? H.warn : th.warn, errC = onHdr ? H.err : th.err, mutC = onHdr ? H.mut : th.muted;
  const fillTxt = onHdr ? th.header : '#000';
  if (title) { txt(c, title, 22, 18, 13, fg, 'left', th); }
  else {
    const mode = m.screen === 'boot' ? ['PD…', mutC] : m.mode === 'pps' ? ['PPS', okC] : m.mode === 'fix' ? ['FIX', warnC] : ['5V', mutC];
    x += pill(c, th, mode[0], x, 6, mode[1]) + 4;
    if (m.mode === 'pps' && m.screen !== 'boot') x += pill(c, th, m.meas.cl ? 'CC' : 'CV', x, 6, m.meas.cl ? errC : okC, m.meas.cl, fillTxt) + 4;
    if (m.hwOut) x += pill(c, th, m.out ? 'ON' : 'OFF', x, 6, m.out ? okC : mutC, m.out, fillTxt) + 4;
    else { c.fillStyle = errC; c.beginPath(); c.arc(x + 4, 13.5, 3, 0, 7); c.fill(); txt(c, 'LIVE', x + 10, 18, 10, errC, 'left', th); }
  }
  let xr = 260;
  txt(c, m.src.w + 'W', xr, 18, 11, mutC, 'right', th); c.font = font(th, 11); xr -= c.measureText(m.src.w + 'W').width + 14;
  if (m.settings.wifi === 'ap' || (m.settings.wifi === 'sta' && m.net.ok)) wifiIcon(c, xr, 20, fg);
}

function hints(c, th, s, y) { txt(c, s, W / 2, y || 229, 10, th.hint || th.muted, 'center', th, '600'); }
function dots(c, th, n, k, y) {
  for (let i = 0; i < n; i++) { c.fillStyle = i === k ? th.accent : th.dim; c.beginPath(); c.arc(W / 2 - (n - 1) * 6 + i * 12, y, i === k ? 3 : 2.5, 0, 7); c.fill(); }
}

// Small info reading under the timer on Main (selectable; mockup compares options)
function infoText(m) {
  const M = m.meas, k = m.settings.info || 'load';
  if (k === 'vbus') return 'Vbus ' + fmt(M.vbus, 2);
  if (k === 'in') return 'IN ' + fmt(M.vbus, 2) + ' V';
  if (k === 'load') return M.i > 0.005 ? 'Load ' + (M.v / M.i < 100 ? fmt(M.v / M.i, 1) : fmt(M.v / M.i, 0)) + ' \u03A9' : 'Load open';
  if (k === 'peak') return 'Peak ' + fmt(m.energy.peakI, 2) + ' A';
  if (k === 'max') {
    if (m.mode === 'pps') { const p = m.ppsFor(m.vset); return 'Max ' + fmt(p ? p.i : 0, 2) + ' A'; }
    if (m.mode === 'fix') return 'Max ' + fmt(m.fixed()[m.fixIdx].i, 2) + ' A';
    return 'Max 1.50 A';
  }
  if (k === 'pdo') {
    if (m.mode === 'usb') return 'No PD';
    const list = m.src.pdos; let n = 0;
    if (m.mode === 'pps') n = list.indexOf(m.ppsFor(m.vset)) + 1;
    else { let f = -1; list.forEach((p, i) => { if (p.t === 'fix' && ++f === m.fixIdx) n = i + 1; }); }
    return 'PDO ' + n + (m.mode === 'pps' ? ' PPS' : ' FIX');
  }
  if (k === 'used') return fmt(100 * M.p / m.src.w, 0) + '% of ' + m.src.w + 'W';
  return '';
}

// ---------------- Screens ----------------
function drawMain(c, m, now) {
  const th = m.th, M = m.meas, e = m.edit;
  const blink = Math.floor(now / 400) % 2 === 0;
  const rowsY = { V: 30, I: 98, P: 160 };
  card(c, th, 8, 31, 264, 64); card(c, th, 8, 99, 264, 58); card(c, th, 8, 161, 264, 38);
  if (th.seg) { c.fillStyle = th.line; c.fillRect(14, 96, 252, 1); c.fillRect(14, 158, 252, 1); c.fillRect(14, 200, 252, 1); }

  // readings
  const vs = fmt(M.v, 2).padStart(5, ' '), is = fmt(M.i, 3);
  const vH = th.seg ? 48 : 42, iH = th.seg ? 42 : 36;
  const xR = th.seg ? 158 : 160;
  bigNum(c, th, vs, xR, 38, vH, th.V); txt(c, 'V', xR + 6, 38 + vH, 18, th.V, 'left', th);
  bigNum(c, th, is, xR, 106, iH, th.I); txt(c, 'A', xR + 6, 106 + iH, 18, th.I, 'left', th);
  const pstr = M.p < 10 ? fmt(M.p, 2) : fmt(M.p, 1);
  bigNum(c, th, pstr, 92, 168, th.seg ? 24 : 21, th.P); txt(c, 'W', 96, 192, 13, th.P, 'left', th);
  // energy mini
  const E = m.energy, tt = Math.floor(E.t), hh = String(Math.floor(tt / 3600)).padStart(2, '0'), mm = String(Math.floor(tt / 60) % 60).padStart(2, '0'), ss = String(tt % 60).padStart(2, '0');
  txt(c, fmt(E.wh, 3) + ' Wh', 178, 179, 11, th.Wh || th.fg, 'right', th, '600');
  txt(c, fmt(E.mah, 0) + ' mAh', 178, 194, 11, th.mah || th.muted, 'right', th, '600');
  txt(c, hh + ':' + mm + ':' + ss, 262, 179, 11, th.Tm || th.fg, 'right', th, '600');
  txt(c, infoText(m), 262, 194, 11, th.vb || th.muted, 'right', th, '600');

  // setpoint boxes
  const pend = m.pending();
  const setBox = (field, y, h) => {
    const x = 188, w = 78, active = e && e.field === field;
    const isV = field === 'V';
    let label, val, digits;
    if (isV) {
      label = m.mode === 'pps' ? 'SET V' : m.mode === 'fix' ? 'FIXED V' : 'USB 5V';
      const v = e ? e.v : m.vset; val = fmt(v, 2).padStart(5, '0');
    } else {
      label = m.mode === 'pps' && m.ialarm == null ? 'LIMIT A' : 'ALARM A';
      const i = e ? e.i : m.curI(); val = fmt(i, 2);
    }
    const chip = !active && th.chip ? th.chip[field] : null;
    rr(c, x, y, w, h, 6);
    if (active) { c.strokeStyle = th.accent; c.lineWidth = 2; c.stroke(); }
    else if (chip) { c.fillStyle = chip; c.fill(); }
    else if (th.seg) { c.strokeStyle = th.line; c.lineWidth = 1; c.stroke(); }
    else { c.fillStyle = th.header ? th.bg : th.dim; c.fill(); }
    txt(c, label, x + 8, y + 14, 9, active ? th.accent : chip ? (th.chipFg === '#000000' ? 'rgba(0,0,0,0.7)' : 'rgba(255,255,255,0.85)') : (th.lbl || th.muted), 'left', th);
    const changed = pend && active;
    const base = chip ? (th.chipFg || '#ffffff') : ((isV ? th.SV : th.SI) || th.fg);
    const col = changed ? (blink ? th.warn : base) : base;
    // fixed-advance digits
    const px = 20; c.font = font(th, px, '700'); const cw = c.measureText('0').width + 1, dw = cw * 0.45;
    let cx = x + 8, di = 0;
    const lock = isV && m.mode !== 'pps';
    for (const ch of val) {
      const adv = ch === '.' ? dw : cw;
      if (ch !== '.') {
        const isCur = active && !lock && di === e.cur;
        if (isCur) { c.fillStyle = th.accent; c.fillRect(cx - 1, y + h - 26, cw, 22); }
        txt(c, ch, cx + (ch === '.' ? 0 : cw / 2 - 0.5), y + h - 9, px, isCur ? th.bg : col, ch === '.' ? 'left' : 'center', th, '700');
        di++;
      } else txt(c, '.', cx - 1, y + h - 9, px, col, 'left', th, '700');
      cx += adv;
    }
    if (active && lock && isV) { txt(c, '▲▼', x + w - 6, y + 14, 9, th.accent, 'right', th); }
  };
  setBox('V', 36, 54); setBox('I', 102, 50);
  if (pend && blink) txt(c, 'PENDING', 262, (e.field === 'V' ? 36 : 102) + 14, 8, th.warn, 'right', th);

  if (e) hints(c, th, e.field === 'V' && m.mode !== 'pps' ? '▲▼ PDO   ● next   hold● undo' : '◀▶ digit  ▲▼ value  ● ' + (e.field === 'V' ? 'next' : (m.settings.apply === 'confirm' ? 'apply' : 'done')) + '  hold● undo');
  else { dots(c, th, 3, 0, 212); hints(c, th, '▲▼ ' + (m.mode === 'fix' ? 'PDO' : '±0.1 V') + '   ● edit   hold● menu', 230); }
}

function drawGraph(c, m) {
  const th = m.th, X0 = 36, X1 = 244, Y0 = 36, Y1 = 186;
  card(c, th, 8, 31, 264, 166);
  const n = [100, 600, 3000][m.tb], lab = ['10 s', '60 s', '5 min'][m.tb];
  const h = m.hist.slice(-n);
  let vmax = 5, imax = 0.5, pmax = 5;
  for (const [v, i, p] of h) { vmax = Math.max(vmax, v); imax = Math.max(imax, i); pmax = Math.max(pmax, p); }
  const nice = (x, s) => Math.ceil(x * 1.1 / s) * s;
  vmax = nice(vmax, 5); imax = nice(imax, 0.5); pmax = nice(pmax, 10);
  c.strokeStyle = th.line; c.lineWidth = 1;
  for (let k = 0; k <= 4; k++) { const y = Y0 + (Y1 - Y0) * k / 4; c.beginPath(); c.moveTo(X0, y + 0.5); c.lineTo(X1, y + 0.5); c.stroke();
    txt(c, fmt(vmax * (4 - k) / 4, vmax >= 10 ? 0 : 1), X0 - 4, y + 4, 9, th.V, 'right', th, '600');
    txt(c, fmt(imax * (4 - k) / 4, 1), X1 + 4, y + 4, 9, th.I, 'left', th, '600'); }
  for (let k = 0; k <= 6; k++) { const x = X0 + (X1 - X0) * k / 6; c.beginPath(); c.moveTo(x + 0.5, Y0); c.lineTo(x + 0.5, Y1); c.stroke(); }
  const trace = (idx, max, col) => {
    c.strokeStyle = col; c.lineWidth = 1.6; c.beginPath();
    h.forEach((s, k) => { const x = X1 - (h.length - 1 - k) * (X1 - X0) / (n - 1), y = Y1 - clamp(s[idx] / max, 0, 1) * (Y1 - Y0); k ? c.lineTo(x, y) : c.moveTo(x, y); });
    c.stroke();
  };
  trace(0, vmax, th.V); trace(1, imax, th.I); if (m.showP) trace(2, pmax, th.gP || th.P);
  const M = m.meas;
  txt(c, fmt(M.v, 2) + 'V', 40, 50, 11, th.V, 'left', th); txt(c, fmt(M.i, 3) + 'A', 96, 50, 11, th.I, 'left', th);
  if (m.showP) txt(c, fmt(M.p, 1) + 'W  (0–' + pmax + ')', 152, 50, 11, th.gP || th.P, 'left', th);
  dots(c, th, 3, 1, 212);
  hints(c, th, '▲▼ ' + lab + '   ● P ' + (m.showP ? 'off' : 'on') + '   ◀▶ page', 230);
}

function drawEnergy(c, m) {
  const th = m.th, E = m.energy, M = m.meas;
  card(c, th, 8, 31, 264, 78); card(c, th, 8, 113, 264, 86);
  txt(c, 'ENERGY', 20, 46, 9, th.muted, 'left', th);
  bigNum(c, th, fmt(E.wh, 3), 196, 52, th.seg ? 34 : 30, th.Wh || th.P); txt(c, 'Wh', 202, 86, 15, th.Wh || th.P, 'left', th);
  txt(c, fmt(E.mah, 1) + ' mAh', 196, 104, 13, th.mah || th.I, 'right', th);
  const tt = Math.floor(E.t), tstr = String(Math.floor(tt / 3600)).padStart(2, '0') + ':' + String(Math.floor(tt / 60) % 60).padStart(2, '0') + ':' + String(tt % 60).padStart(2, '0');
  const rows = [['On-load time', tstr, th.fg], ['Average power', fmt(E.n ? E.sumP / E.n : 0, 2) + ' W', th.P], ['Peak current', fmt(E.peakI, 3) + ' A', th.I], ['Min voltage', E.minV < 99 ? fmt(E.minV, 2) + ' V' : '—', th.V]];
  rows.forEach((r, k) => { const y = 132 + k * 19; txt(c, r[0], 20, y, 11, th.muted, 'left', th, '600'); txt(c, r[1], 260, y, 12, r[2], 'right', th); });
  dots(c, th, 3, 2, 212);
  hints(c, th, '●● reset   hold● menu   ◀▶ page', 230);
}

function drawMenu(c, m) {
  const th = m.th;
  const icons = ['☰', '⚡', '⚠', '⚙', '◎', 'ℹ'];
  const sub = [m.mem.filter(Boolean).length + ' mem · ' + PRESETS.length + ' presets', m.src.pdos.length + ' offered', 'OVP OCP OPP', THEMES[m.settings.theme].name, m.settings.wifi === 'off' ? 'Off' : m.settings.wifi === 'ap' ? 'AP on' : 'Joined', 'v0.1'];
  MENU.forEach((label, k) => {
    const y = 32 + k * 30, s = k === m.sel;
    if (s) { rr(c, 10, y, 260, 28, 6); c.fillStyle = th.sel; c.fill(); if (th.seg) { c.strokeStyle = th.accent; c.lineWidth = 1; c.stroke(); } }
    const fg = s ? th.selFg : th.fg;
    txt(c, icons[k], 26, y + 19, 13, s ? th.selFg : th.accent, 'center', th, '400');
    txt(c, label, 42, y + 19, 13, fg, 'left', th);
    txt(c, sub[k], 258, y + 19, 10, s ? th.selFg : th.muted, 'right', th, '600');
  });
  hints(c, th, '▲▼ select   ●/▶ open   ◀ back', 230);
}

const TITLES = { profiles: 'Profiles', source: 'Source PDOs', protect: 'Protection', settings: 'Settings', wifi: 'Wi-Fi', about: 'About', scan: 'Choose network', kbd: 'Password', connecting: 'Wi-Fi' };

function drawKbd(c, m, now) {
  const th = m.th, k = m.kbd, rows = KBD[k.mode];
  // entry field
  rr(c, 10, 32, 260, 34, 6); c.fillStyle = th.card || th.dim; c.fill(); c.strokeStyle = th.accent; c.lineWidth = 1.5; c.stroke();
  txt(c, k.ssid, 18, 45, 9, th.muted, 'left', th, '600');
  c.font = font(th, 13); let shown = k.text; while (c.measureText(shown).width > 236 && shown.length) shown = shown.slice(1);
  txt(c, shown, 18, 61, 13, th.fg, 'left', th);
  if (Math.floor(now / 500) % 2 === 0) { const w = c.measureText(shown).width; c.fillStyle = th.accent; c.fillRect(19 + w, 50, 2, 13); }
  txt(c, k.text.length + '/63', 262, 45, 9, th.muted, 'right', th, '600');
  // keys
  const Y0 = 72, KH = 30, GAP = 3;
  const label = { shift: k.mode === 'ABC' ? '\u21E7\u2022' : '\u21E7', '123': k.mode === '123' ? 'abc' : '123', space: 'space', del: '\u232B', esc: 'esc', ok: 'OK' };
  rows.forEach((row, r) => {
    const special = r === 3;
    const widths = special ? [36, 40, 74, 36, 34, 40] : row.map(() => 24);
    const total = widths.reduce((a, b) => a + b, 0) + GAP * (row.length - 1);
    let x = (W - total) / 2; const y = Y0 + r * (KH + GAP);
    row.forEach((key, i) => {
      const w = widths[i], sel = r === k.r && i === k.c;
      rr(c, x, y, w, KH, 5);
      c.fillStyle = sel ? th.accent : key === 'ok' ? th.ok : (th.card || th.dim); c.fill();
      if (!sel && !th.card) { c.strokeStyle = th.line; c.lineWidth = 1; c.stroke(); }
      const t = label[key] || key, fg = sel ? (th.header ? '#ffffff' : th.bg) : key === 'ok' ? (th.header ? '#ffffff' : '#000000') : th.fg;
      txt(c, t, x + w / 2, y + 20, t.length > 1 ? 11 : 14, fg, 'center', th);
      x += w + GAP;
    });
  });
  hints(c, th, '\u25B2\u25BC\u25C0\u25B6 move   \u25CF type   hold\u25CF connect', 230);
}

function drawConnecting(c, m, now) {
  const th = m.th, t = (now - m.conn.t) / 2500;
  txt(c, 'Connecting to', W / 2, 90, 13, th.muted, 'center', th, '600');
  txt(c, m.conn.ssid, W / 2, 116, 18, th.fg, 'center', th);
  for (let i = 0; i < 8; i++) {
    const a = (i / 8) * Math.PI * 2 + now / 250, on = i / 8;
    c.fillStyle = th.accent; c.globalAlpha = 0.25 + 0.75 * on;
    c.beginPath(); c.arc(W / 2 + Math.cos(a) * 16, 158 + Math.sin(a) * 16, 3, 0, 7); c.fill();
  }
  c.globalAlpha = 1;
  hints(c, th, 'hold\u25CF cancel', 230);
}
function drawList(c, m, now) {
  const th = m.th, rows = m.rows(), RH = 26, Y = 32, VIS = 7;
  if (m.sel < m.scroll) m.scroll = m.sel;
  if (m.sel >= m.scroll + VIS) m.scroll = m.sel - VIS + 1;
  if (m.scroll > 0 && rows[m.scroll - 1] && rows[m.scroll - 1].header && m.sel === m.scroll) m.scroll--;
  for (let k = 0; k < VIS; k++) {
    const r = rows[m.scroll + k]; if (!r) break;
    const y = Y + k * RH, s = m.scroll + k === m.sel;
    if (r.header) { txt(c, r.header, 18, y + 18, 9, th.accent, 'left', th); continue; }
    if (s) { rr(c, 10, y, 256, RH - 2, 6); c.fillStyle = th.sel; c.fill(); if (th.seg) { c.strokeStyle = m.valEdit ? th.warn : th.accent; c.lineWidth = 1; c.stroke(); } }
    const fg = s ? th.selFg : (r.disabled ? th.muted : th.fg);
    txt(c, r.label, 20, y + 17, 12, fg, 'left', th);
    let xr = 256;
    if (r.tag) { c.font = font(th, 10); const tw = c.measureText(r.tag).width + 10; pill(c, th, r.tag, xr - tw, y + 5, s && th.header ? th.selFg : r.tagC); xr -= tw + 6; }
    const ve = s && m.valEdit;
    if (ve && Math.floor(now / 350) % 2) {} else txt(c, (ve ? '▲▼ ' : '') + r.value, xr, y + 17, 11, ve ? th.warn : (s ? th.selFg : (r.dimVal || r.disabled ? th.muted : th.fg)), 'right', th, '600');
  }
  const nonH = rows.length;
  if (nonH > VIS) { const bh = 180 * VIS / nonH, by = Y + 180 * m.scroll / nonH; rr(c, 270, by, 3, bh, 1.5); c.fillStyle = th.muted; c.fill(); }
  const hs = { profiles: '● load   hold● save to M   ◀ back', source: '● request   ◀ back', protect: m.valEdit ? '▲▼ change   ● done' : '● select   ◀ back', settings: m.valEdit ? '▲▼ change   ● done' : '● select   ◀ back   hold● home', wifi: m.valEdit ? '▲▼ change   ● done' : m.sel === 0 ? '● select   ◀ back' : (m.rows()[m.sel] || {}).act ? '● choose network   ◀ back' : '◀ back   hold● home', scan: '● select   ◀ back', about: '◀ back' };
  hints(c, th, hs[m.screen] || '', 230);
}

function drawBoot(c, m, now) {
  const th = m.th, t = (now - m.bootT) / 1800;
  txt(c, 'USB-PD', W / 2, 92, 30, th.V, 'center', th, '800');
  txt(c, 'Programmable Supply', W / 2, 114, 14, th.fg, 'center', th, '600');
  rr(c, 60, 140, 160, 6, 3); c.fillStyle = th.dim; c.fill();
  rr(c, 60, 140, 160 * clamp(t, 0, 1), 6, 3); c.fillStyle = th.accent; c.fill();
  const steps = ['Reading source caps…', m.src.pdos.length ? m.src.pdos.length + ' PDOs' + (m.hasPps() ? ', PPS ' + m.ppsRange().map(x => fmt(x, 1)).join('–') + ' V' : ', no PPS') : 'No PD: 5 V USB', m.settings.boot === 'restore' ? 'Restoring ' + fmt(m.last.v, 2) + ' V' : 'Safe start: 5.00 V'];
  txt(c, steps[Math.min(2, Math.floor(t * 3))], W / 2, 170, 11, th.muted, 'center', th, '600');
  txt(c, m.srcName(), W / 2, 190, 11, th.fg, 'center', th, '600');
}

function drawToast(c, m) {
  const th = m.th, T = m.toast; if (!T) return;
  c.font = font(th, 11); const w = Math.min(250, c.measureText(T.msg).width + 22), x = (W - w) / 2, y = 2;
  rr(c, x, y, w, 24, 12);
  c.fillStyle = th.seg || th.card === '#1f232b' ? '#2b2b2b' : '#000000'; c.fill();
  const col = T.kind === 'warn' ? th.warn : T.kind === 'ok' ? th.ok : th.accent;
  c.strokeStyle = col; c.lineWidth = 1.2; c.stroke();
  const tc = th.header ? '#ffffff' : th.fg;
  txt(c, T.msg, W / 2, y + 16, 11, tc, 'center', th);
}

function drawAlarm(c, m, now) {
  const th = m.th, A = m.alarm; if (!A) return;
  const on = Math.floor(now / 300) % 2 === 0;
  c.lineWidth = 6; c.strokeStyle = on ? th.err : 'transparent'; rr(c, 3, 3, W - 6, H - 6, 22); c.stroke();
  rr(c, 30, 60, 220, 120, 12); c.fillStyle = th.err; c.fill();
  txt(c, '⚠ ' + A.k, W / 2, 94, 24, '#ffffff', 'center', th, '800');
  const d = A.u === 'W' ? 1 : 2;
  txt(c, fmt(A.val, d) + ' ' + A.u + '  >  ' + fmt(A.lim, d) + ' ' + A.u, W / 2, 120, 14, '#ffffff', 'center', th);
  txt(c, m.hwOut ? 'Output switched OFF' : 'Output still live (rev 1)', W / 2, 142, 11, '#ffe0e0', 'center', th, '600');
  txt(c, '● acknowledge', W / 2, 166, 11, '#ffffff', 'center', th);
}

function render(c, m, now) {
  const th = m.th;
  c.save();
  c.fillStyle = th.bg; c.fillRect(0, 0, W, H);
  if (m.screen === 'boot') drawBoot(c, m, now);
  else {
    const title = m.screen === 'main' ? null : m.screen === 'menu' ? 'Menu' : TITLES[m.screen];
    statusBar(c, m, title);
    if (m.screen === 'main') [drawMain, drawGraph, drawEnergy][m.page](c, m, now);
    else if (m.screen === 'menu') drawMenu(c, m);
    else if (m.screen === 'kbd') drawKbd(c, m, now);
    else if (m.screen === 'connecting') drawConnecting(c, m, now);
    else drawList(c, m, now);
  }
  drawToast(c, m);
  drawAlarm(c, m, now);
  c.restore();
}

// Button driver: maps physical down/up to press / short / long / repeat events.
class Buttons {
  constructor(model) { this.m = model; this.st = {}; }
  // Repeat applies to UP/DOWN in editing/value contexts; arrows elsewhere fire on release so hold = memory.
  wantsImmediate(b) {
    const m = this.m;
    if (m.screen === 'main' && !m.edit) return false;
    return b !== 'C';
  }
  down(b) {
    if (this.st[b]) return;
    const s = this.st[b] = { t: performance.now(), long: false, imm: this.wantsImmediate(b), rep: null };
    if (s.imm) { this.m.input(b, 'press'); if (b === 'U' || b === 'D') this.startRepeat(b, s); }
    s.lt = setTimeout(() => { s.long = true; if (!s.imm || b === 'C') this.m.input(b, 'long'); }, LONG);
  }
  startRepeat(b, s) {
    let n = 0;
    const step = () => { if (this.st[b] !== s) return; this.m.input(b, 'repeat'); n++; s.rep = setTimeout(step, n > 10 ? 40 : 110); };
    s.rep = setTimeout(step, 400);
  }
  up(b) {
    const s = this.st[b]; if (!s) return;
    clearTimeout(s.lt); clearTimeout(s.rep); delete this.st[b];
    if (!s.long && !s.imm) this.m.input(b, 'short');
    else if (!s.long && b === 'C') this.m.input(b, 'short');
  }
}

window.PSUI = { W, H, THEMES, CHARGERS, PRESETS, Model, Buttons, render, infoText };
})();
