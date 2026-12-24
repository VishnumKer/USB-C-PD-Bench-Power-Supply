#include "net.h"
#include <Arduino.h>
#include <ArduinoJson.h>
#include <AsyncTCP.h>
#include <ESPAsyncWebServer.h>
#include <ESPmDNS.h>
#include <Preferences.h>
#include <WiFi.h>
#include <esp_system.h>
#include "app.h"
#include "display.h"
#include "config.h"
#include "power.h"
#include "settings.h"
#include "web_page.h"

namespace {
constexpr uint32_t CONNECT_TIMEOUT_MS = 15000;
constexpr uint32_t STATE_PERIOD_MS = 100;    // live readings to the page at 10 Hz
constexpr wifi_power_t TX_POWER = WIFI_POWER_8_5dBm;   // keeps current peaks low on the 3.3 V LDO
constexpr int MAX_SCAN = 16;

AsyncWebServer server(80);
AsyncWebSocket ws("/ws");
bool serverUp = false, mdnsUp = false;

Preferences prefs;
char apSsidBuf[20], apPassBuf[20], staSsidBuf[33], staPassBuf[65], ipBuf[16] = "—";
int8_t curMode = -1;                 // what is running now (cfg.wifi is what is wanted)
constexpr uint32_t START_DELAY_MS = 3000;   // let the display and PD settle before the radio starts
bool heldAfterBrownout = false;      // last boot died while the radio started: don't start it by itself
// Survives the brownout reset (not power-off). Set while the radio starts, cleared once it has run 5 s.
RTC_NOINIT_ATTR uint32_t radioGuard;
constexpr uint32_t RADIO_STARTING = 0x52414449;   // "RADI"
uint32_t radioUpSince = 0;
uint8_t bootWifi = 0;

net::Conn conn = net::Conn::IDLE;
uint32_t connT0 = 0;

net::ScanEntry scan[MAX_SCAN];
int scanN = 0;
bool scanning = false;

// WebSocket traffic: the async task only queues; the UI loop does the work.
struct Inbox { uint32_t client; char text[200]; };
QueueHandle_t inbox;
QueueHandle_t joined;                // client ids that need the full state

// ---------- credentials ----------
void loadCreds() {
  prefs.begin("wifi", false);
  String pw = prefs.getString("appass", "");
  if (pw.length() != 8) {           // first boot: make a random access-point password
    const char *set = "abcdefghjkmnpqrstuvwxyz23456789";
    pw = "";
    for (int i = 0; i < 8; i++) pw += set[esp_random() % 31];
    prefs.putString("appass", pw);
  }
  snprintf(apPassBuf, sizeof apPassBuf, "%s", pw.c_str());
  snprintf(staSsidBuf, sizeof staSsidBuf, "%s", prefs.getString("ssid", "").c_str());
  snprintf(staPassBuf, sizeof staPassBuf, "%s", prefs.getString("pass", "").c_str());
  uint64_t mac = ESP.getEfuseMac();     // valid before Wi-Fi starts
  snprintf(apSsidBuf, sizeof apSsidBuf, "PD-PSU-%02X%02X", (unsigned)((mac >> 32) & 0xFF), (unsigned)((mac >> 40) & 0xFF));
}

// ---------- JSON out ----------
const char *modeName(OutMode m) { return m == OutMode::PPS ? "pps" : m == OutMode::FIXED ? "fix" : "usb"; }

String stateJson() {
  const PowerSnapshot &ps = app.ps;
  char b[420];
  int n = snprintf(b, sizeof b,
    "{\"type\":\"state\",\"v\":%.3f,\"a\":%.4f,\"vbus\":%.3f,\"mode\":\"%s\",\"cl\":%s,"
    "\"set\":{\"mv\":%u,\"ma\":%u,\"alarm\":%u},\"e\":{\"wh\":%.4f,\"mah\":%.2f,\"t\":%.1f},\"alarm\":",
    ps.meas.vout, ps.meas.amps, ps.meas.vbus, modeName(app.mode), ps.cl ? "true" : "false",
    app.vsetMv, app.isetMa, app.ialarmMa, ps.energy.wh, ps.energy.mah, ps.energy.onSeconds);
  if (app.alarm.on) {
    static const char *K[] = {"OVP", "OCP", "OPP"};
    snprintf(b + n, sizeof b - n, "{\"k\":\"%s\",\"val\":%.3f,\"lim\":%.3f}}", K[app.alarm.kind], app.alarm.val, app.alarm.lim);
  } else {
    snprintf(b + n, sizeof b - n, "null}");
  }
  return b;
}

String capsJson() {
  const SourceCaps &c = app.ps.caps;
  String s = "{\"type\":\"caps\",\"w\":" + String(c.maxW()) + ",\"pdos\":[";
  bool first = true;
  for (int i = 0; i < c.count; i++) {
    const Pdo &p = c.pdo[i];
    char b[96];
    if (p.type == Pdo::FIXED) snprintf(b, sizeof b, "{\"t\":\"fix\",\"pos\":%u,\"mv\":%u,\"ma\":%u}", p.pos, p.mv, p.ma);
    else if (p.type == Pdo::PPS) snprintf(b, sizeof b, "{\"t\":\"pps\",\"pos\":%u,\"min\":%u,\"max\":%u,\"ma\":%u}", p.pos, p.mvMin, p.mvMax, p.ma);
    else continue;
    if (!first) s += ',';
    s += b;
    first = false;
  }
  return s + "]}";
}

// Network names can contain anything; keep the JSON valid.
const char *jsonSafe(const char *in) {
  static char out[66];
  int k = 0;
  for (const char *p = in; *p && k < 64; p++) out[k++] = (*p == '"' || *p == '\\' || (uint8_t)*p < 32) ? '_' : *p;
  out[k] = 0;
  return out;
}

String cfgJson() {
  char b[700];
  int n = snprintf(b, sizeof b,
    "{\"type\":\"cfg\",\"theme\":%u,\"bright\":%u,\"dim\":%u,\"leftHand\":%s,\"restoreLast\":%s,\"liveApply\":%s,"
    "\"ovp\":{\"on\":%s,\"val\":%u},\"ocp\":{\"on\":%s,\"val\":%u},\"opp\":{\"on\":%s,\"val\":%u},\"mem\":[",
    cfg.theme, cfg.bright, cfg.dimSec, cfg.leftHand ? "true" : "false", cfg.restoreLast ? "true" : "false",
    cfg.liveApply ? "true" : "false", cfg.ovp.on ? "true" : "false", cfg.ovp.val, cfg.ocp.on ? "true" : "false",
    cfg.ocp.val, cfg.opp.on ? "true" : "false", cfg.opp.val);
  for (int i = 0; i < 4; i++) {
    const Slot &m = cfg.mem[i];
    n += m.used ? snprintf(b + n, sizeof b - n, "%s{\"mv\":%u,\"ma\":%u}", i ? "," : "", m.mv, m.ma)
                : snprintf(b + n, sizeof b - n, "%snull", i ? "," : "");
  }
  const char *mode = cfg.wifi == CFG_WIFI_AP ? "ap" : cfg.wifi == CFG_WIFI_STA ? "sta" : "off";
  const char *ssid = cfg.wifi == CFG_WIFI_AP ? apSsidBuf : staSsidBuf;
  snprintf(b + n, sizeof b - n, "],\"wifi\":{\"mode\":\"%s\",\"ssid\":\"%s\",\"ip\":\"%s\"}}", mode, jsonSafe(ssid), ipBuf);
  return b;
}

String histJson(int n) {
  static float v[600], a[600];
  n = power::history(v, a, min(n, 600));
  String s;
  s.reserve(n * 14 + 40);
  s = "{\"type\":\"hist\",\"v\":[";
  char b[16];
  for (int i = 0; i < n; i++) { snprintf(b, sizeof b, i ? ",%.3f" : "%.3f", v[i]); s += b; }
  s += "],\"a\":[";
  for (int i = 0; i < n; i++) { snprintf(b, sizeof b, i ? ",%.4f" : "%.4f", a[i]); s += b; }
  return s + "]}";
}

// ---------- web commands (run on the UI loop) ----------
void handle(const char *text) {
  JsonDocument d;
  if (deserializeJson(d, text)) return;
  const char *cmd = d["cmd"] | "";
  if (!strcmp(cmd, "set")) appl::cmdSet(d["mv"] | 0, d["ma"] | 0);
  else if (!strcmp(cmd, "nudge")) appl::cmdNudge(d["d"] | 0);
  else if (!strcmp(cmd, "pdo")) appl::cmdPdo(d["pos"] | 0);
  else if (!strcmp(cmd, "preset")) appl::cmdPreset(d["i"] | -1);
  else if (!strcmp(cmd, "mem")) appl::cmdMem(d["i"] | -1, !strcmp(d["op"] | "", "save"));
  else if (!strcmp(cmd, "ack")) appl::cmdAck();
  else if (!strcmp(cmd, "cfg")) {
    const char *k = d["key"] | "";
    int val = d["val"].is<bool>() ? (d["val"].as<bool>() ? 1 : 0) : (d["val"] | 0);
    appl::cmdCfg(k, val);
  } else if (!strcmp(cmd, "prot")) {
    const char *k = d["k"] | "";
    appl::cmdProt(k, d["on"].is<bool>(), d["on"] | false, d["val"].is<int>(), d["val"] | 0);
  }
}

void onWs(AsyncWebSocket *, AsyncWebSocketClient *client, AwsEventType type, void *arg, uint8_t *data, size_t len) {
  if (type == WS_EVT_CONNECT) {
    uint32_t id = client->id();
    xQueueSend(joined, &id, 0);
  } else if (type == WS_EVT_DATA) {
    auto *info = (AwsFrameInfo *)arg;
    if (!info->final || info->index != 0 || info->len != len || info->opcode != WS_TEXT || len >= sizeof(Inbox::text)) return;
    Inbox m;
    m.client = client->id();
    memcpy(m.text, data, len);
    m.text[len] = 0;
    xQueueSend(inbox, &m, 0);
  }
}

void startServer() {
  if (serverUp) return;
  ws.onEvent(onWs);
  server.addHandler(&ws);
  server.on("/", HTTP_GET, [](AsyncWebServerRequest *r) {
    AsyncWebServerResponse *res = r->beginResponse(200, "text/html", WEB_PAGE_GZ, WEB_PAGE_GZ_LEN);
    res->addHeader("Content-Encoding", "gzip");
    res->addHeader("Cache-Control", "no-cache");
    r->send(res);
  });
  server.onNotFound([](AsyncWebServerRequest *r) { r->redirect("/"); });
  server.begin();
  serverUp = true;
}

void applyMode(uint8_t m) {
  curMode = m;
  conn = net::Conn::IDLE;
  strcpy(ipBuf, "—");
  if (mdnsUp) { MDNS.end(); mdnsUp = false; }
  WiFi.disconnect(true);
  if (m == CFG_WIFI_OFF) { WiFi.mode(WIFI_MODE_NULL); radioGuard = 0; return; }
  // Radio start is the largest current peak on the 3.3 V rail: backlight off, no drawing, guard set.
  radioGuard = RADIO_STARTING;
  radioUpSince = millis();
  display::radioQuiet(true);
  delay(20);
  if (m == CFG_WIFI_AP) {
    WiFi.mode(WIFI_AP);
    WiFi.setTxPower(TX_POWER);          // before the radio transmits: limits the current peak
    WiFi.softAP(apSsidBuf, apPassBuf);
    WiFi.setTxPower(TX_POWER);
    snprintf(ipBuf, sizeof ipBuf, "%s", WiFi.softAPIP().toString().c_str());
    Serial.printf("wifi: access point %s at %s\n", apSsidBuf, ipBuf);
  } else {
    WiFi.mode(WIFI_STA);
    WiFi.setTxPower(TX_POWER);
    WiFi.setAutoReconnect(true);
    if (staSsidBuf[0]) { WiFi.begin(staSsidBuf, staPassBuf); conn = net::Conn::CONNECTING; connT0 = millis(); }
  }
  delay(700);
  display::radioQuiet(false);
  startServer();
}
}  // namespace

namespace net {
void begin() {
  inbox = xQueueCreate(8, sizeof(Inbox));
  joined = xQueueCreate(4, sizeof(uint32_t));
  WiFi.persistent(false);
  loadCreds();
  bootWifi = cfg.wifi;
  heldAfterBrownout = (radioGuard == RADIO_STARTING || esp_reset_reason() == ESP_RST_BROWNOUT) && cfg.wifi != CFG_WIFI_OFF;
  radioGuard = 0;
  if (heldAfterBrownout) Serial.println("wifi: held off, the last boot reset while the radio started");
}

bool heldOff() { return heldAfterBrownout; }

void loop(uint32_t now) {
  // Mode changes from the device menu take effect once the value is no longer being edited.
  if (heldAfterBrownout && cfg.wifi != bootWifi) heldAfterBrownout = false;   // user picked a mode: try again
  if (radioGuard == RADIO_STARTING && now - radioUpSince > 5000) radioGuard = 0;  // radio survived its start
  bool settling = now < START_DELAY_MS || app.screen == SCR_BOOT;
  if (cfg.wifi != curMode && !settling && !heldAfterBrownout && !(app.valEdit && app.screen == SCR_WIFI)) applyMode(cfg.wifi);

  if (curMode == CFG_WIFI_STA) {
    bool up = WiFi.status() == WL_CONNECTED;
    if (up && conn != Conn::OK) {
      conn = Conn::OK;
      snprintf(ipBuf, sizeof ipBuf, "%s", WiFi.localIP().toString().c_str());
      if (!mdnsUp && MDNS.begin("pdpsu")) { MDNS.addService("http", "tcp", 80); mdnsUp = true; }
      Serial.printf("wifi: joined %s at %s\n", staSsidBuf, ipBuf);
    } else if (!up && conn == Conn::OK) {
      conn = Conn::CONNECTING; connT0 = now; strcpy(ipBuf, "—");
    } else if (conn == Conn::CONNECTING && now - connT0 > CONNECT_TIMEOUT_MS) {
      conn = Conn::FAILED;
    }
  }

  if (scanning) {
    int r = WiFi.scanComplete();
    if (r >= 0) {
      scanN = 0;
      for (int i = 0; i < r && scanN < MAX_SCAN; i++) {
        String s = WiFi.SSID(i);
        if (!s.length()) continue;
        bool dup = false;
        for (int k = 0; k < scanN; k++) if (s == scan[k].ssid) dup = true;
        if (dup) continue;
        ScanEntry &e = scan[scanN++];
        snprintf(e.ssid, sizeof e.ssid, "%s", s.c_str());
        e.rssi = WiFi.RSSI(i);
        e.lock = WiFi.encryptionType(i) != WIFI_AUTH_OPEN;
      }
      WiFi.scanDelete();
      scanning = false;
    } else if (r == WIFI_SCAN_FAILED) {
      scanning = false;
    }
  }

  if (!serverUp) return;
  ws.cleanupClients();

  Inbox m;
  while (xQueueReceive(inbox, &m, 0) == pdTRUE) handle(m.text);

  uint32_t id;
  while (xQueueReceive(joined, &id, 0) == pdTRUE) {
    ws.text(id, capsJson());
    ws.text(id, cfgJson());
    ws.text(id, histJson(600));
  }
  if (!ws.count()) return;

  static uint32_t lastState = 0, lastToast = 0, capsSig = 0;
  static String lastCfg;
  if (now - lastState >= STATE_PERIOD_MS && ws.availableForWriteAll()) {
    lastState = now;
    ws.textAll(stateJson());
  }
  uint32_t sig = app.ps.caps.count * 131 + app.ps.caps.selected;
  for (int i = 0; i < app.ps.caps.count; i++) sig = sig * 31 + app.ps.caps.pdo[i].mv + app.ps.caps.pdo[i].mvMax;
  if (sig != capsSig) { capsSig = sig; ws.textAll(capsJson()); }
  String c = cfgJson();
  if (c != lastCfg) { lastCfg = c; ws.textAll(c); }
  if (app.toast.on && app.toast.t != lastToast) {
    lastToast = app.toast.t;
    JsonDocument d;
    d["type"] = "toast";
    d["msg"] = app.toast.msg;
    d["kind"] = app.toast.kind == TOAST_WARN ? "warn" : app.toast.kind == TOAST_OK ? "ok" : "";
    String s;
    serializeJson(d, s);
    ws.textAll(s);
  }
}

void scanStart() {
  if (scanning) return;
  if (curMode != CFG_WIFI_STA) WiFi.mode(curMode == CFG_WIFI_AP ? WIFI_AP_STA : WIFI_STA);
  scanN = 0;
  scanning = WiFi.scanNetworks(true) == WIFI_SCAN_RUNNING;
}
bool scanBusy() { return scanning; }
int scanCount() { return scanN; }
const ScanEntry &scanAt(int i) { return scan[i]; }

// pass == nullptr: reconnect to the saved network with its saved password.
void connect(const char *ssid, const char *pass) {
  snprintf(staSsidBuf, sizeof staSsidBuf, "%s", ssid);
  if (pass) snprintf(staPassBuf, sizeof staPassBuf, "%s", pass);
  prefs.putString("ssid", staSsidBuf);
  prefs.putString("pass", staPassBuf);
  if (cfg.wifi != CFG_WIFI_STA) { cfg.wifi = CFG_WIFI_STA; settings::markDirty(); }
  applyMode(CFG_WIFI_STA);
}

void cancelConnect() {
  WiFi.disconnect();
  conn = Conn::FAILED;
}

Conn connState() { return conn; }
bool knownNetwork(const char *ssid) { return staSsidBuf[0] && !strcmp(ssid, staSsidBuf); }
bool apActive() { return curMode == CFG_WIFI_AP; }
bool staConnected() { return curMode == CFG_WIFI_STA && conn == Conn::OK; }
const char *apSsid() { return apSsidBuf; }
const char *apPass() { return apPassBuf; }
const char *staSsid() { return staSsidBuf; }
const char *ipText() { return ipBuf; }
int rssi() { return staConnected() ? WiFi.RSSI() : 0; }
int apClients() { return apActive() ? WiFi.softAPgetStationNum() : 0; }
}  // namespace net
