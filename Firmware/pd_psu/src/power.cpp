#include "power.h"
#include <Arduino.h>
#include <esp_heap_caps.h>
#include "config.h"
#include "i2c_bus.h"
#include "trim.h"

namespace {
SemaphoreHandle_t lock;
PowerSnapshot state;          // guarded by lock
Target pending;               // guarded by lock
bool hasPending = false;
bool energyReset = false;

float *histV, *histA;         // ring buffers in PSRAM, guarded by lock
int histHead = 0, histCount = 0;

bool ppsOn = false;           // task-local
uint32_t lastKeepalive = 0;

// Output correction (PPS only). state.mv stays the user's setting; trimMv is added to the request.
constexpr int TRIM_SKIP = 5, TRIM_AVG = 10;   // samples to let the output settle, then to average
volatile bool trimPaused = false;
int trimMv = 0, trimN = -TRIM_SKIP;
float trimSum = 0;
void trimWindowReset() { trimN = -TRIM_SKIP; trimSum = 0; }

void fail(const char *fmt, const char *detail) {
  xSemaphoreTake(lock, portMAX_DELAY);
  snprintf(state.err, sizeof state.err, fmt, detail);
  state.errSeq++;
  xSemaphoreGive(lock);
}

void publishContract(OutMode m, uint8_t pos, uint16_t mv, uint16_t ma) {
  xSemaphoreTake(lock, portMAX_DELAY);
  state.mode = m; state.pos = pos; state.mv = mv; state.ma = ma;
  xSemaphoreGive(lock);
}

bool loadCaps() {
  SourceCaps c;
  if (!max77958::readSourceCaps(c)) return false;
  xSemaphoreTake(lock, portMAX_DELAY);
  state.caps = c;
  state.capsReady = true;
  xSemaphoreGive(lock);
  return true;
}

// Reflects whatever contract the MAX77958 negotiated on its own at plug-in.
void adoptCurrentContract() {
  const SourceCaps &c = state.caps;   // only this task writes caps
  if (!c.count || !c.selected) { publishContract(OutMode::USB, 0, 5000, 0); return; }
  const Pdo &p = c.pdo[c.selected - 1];
  if (p.type == Pdo::FIXED) publishContract(OutMode::FIXED, p.pos, p.mv, p.ma);
  else publishContract(OutMode::PPS, p.pos, p.mvMin, p.ma);
}

PpsResult sendPps(const Target &t) {
  PpsResult r = PpsResult::NO_REPLY;
  for (int tries = 0; tries < 6; tries++) {       // the contract may still be settling
    r = max77958::requestPps(t.pos, t.mv, t.ma);
    if (r != PpsResult::NOT_READY && r != PpsResult::SINK_TX_NG) break;
    vTaskDelay(pdMS_TO_TICKS(250));
  }
  return r;
}

void apply(const Target &t) {
  trimMv = 0;                                   // new setting: start from the plain request
  trimWindowReset();
  switch (t.mode) {
    case OutMode::FIXED:
      if (ppsOn) { max77958::setPps(false, t.mv, 0); ppsOn = false; }
      if (max77958::requestFixed(t.pos)) publishContract(OutMode::FIXED, t.pos, t.mv, t.ma);
      else fail("Request failed (%s)", "fixed PDO");
      break;
    case OutMode::PPS: {
      if (!ppsOn) {
        if (!max77958::setPps(true, t.mv, t.ma)) { fail("PPS enable failed (%s)", "0x3C"); return; }
        ppsOn = true;
        vTaskDelay(pdMS_TO_TICKS(100));
      }
      PpsResult r = sendPps(t);
      if (r == PpsResult::SENT) {
        publishContract(OutMode::PPS, t.pos, t.mv, t.ma);
        lastKeepalive = millis();
      } else {
        fail("PPS request: %s", max77958::ppsResultText(r));
      }
      break;
    }
    default:
      break;  // USB / no PD: nothing to negotiate
  }
}

void sample(uint32_t dtMs) {
  Measurement m;
  bool ok = ltc2945::read(m);
  xSemaphoreTake(lock, portMAX_DELAY);
  state.monOk = ok;
  if (ok) {
    state.meas = m;
    float w = m.vout * m.amps, h = dtMs / 3600000.0f;
    Energy &e = state.energy;
    if (energyReset) { e = Energy{}; energyReset = false; }
    if (m.amps > 0.005f) { e.wh += w * h; e.mah += m.amps * 1000 * h; e.onSeconds += dtMs / 1000.0f; }
    e.peakA = max(e.peakA, m.amps);
    if (m.vout > 0.5f) e.minV = min(e.minV, m.vout);
    e.sumW += w; e.samples++;
    state.cl = state.mode == OutMode::PPS && m.amps > state.ma / 1000.0f * 0.9f && m.vout < state.mv / 1000.0f * 0.95f;
    histV[histHead] = m.vout; histA[histHead] = m.amps;
    histHead = (histHead + 1) % HISTORY_LEN;
    histCount = min(histCount + 1, HISTORY_LEN);
  }
  xSemaphoreGive(lock);
}

// Request voltage including the correction, kept inside the charger's PPS range.
uint16_t trimmedMv() {
  if (!state.pos || state.pos > state.caps.count) return state.mv;
  const Pdo &p = state.caps.pdo[state.pos - 1];
  return constrain((int)state.mv + trimMv, (int)p.mvMin, (int)p.mvMax);
}

void correct() {
  // Not while paused (calibrating), without a reading, or while the charger is limiting current.
  if (trimPaused || !state.monOk || state.meas.amps > state.ma / 1000.0f * 0.9f) { trimWindowReset(); return; }
  if (++trimN <= 0) return;
  trimSum += state.meas.vout;
  if (trimN < TRIM_AVG) return;
  int err = (int)state.mv - (int)lroundf(trimSum / trimN * 1000);
  trimWindowReset();
  int old = trimMv;
  trimMv = nextTrim(trimMv, err);
  if (trimMv == old) return;
  uint16_t mv = trimmedMv();
  trimMv = (int)mv - (int)state.mv;             // no wind-up at the edge of the PPS range
  if (trimMv == old) return;
  if (max77958::requestPps(state.pos, mv, state.ma) == PpsResult::SENT) lastKeepalive = millis();
  else trimMv = old;
}

void task(void *) {
  i2c::begin(PIN_SDA, PIN_SCL, I2C_HZ);
  pinMode(PIN_PD_INTB, INPUT);
  pinMode(PIN_MON_ALERT, INPUT);
  bool pd = max77958::begin(), mon = ltc2945::begin();
  xSemaphoreTake(lock, portMAX_DELAY);
  state.pdOk = pd; state.monOk = mon;
  xSemaphoreGive(lock);

  // Source caps: a PD charger answers within a second or two of plug-in.
  if (pd) {
    for (uint32_t t0 = millis(); millis() - t0 < 2500; vTaskDelay(pdMS_TO_TICKS(250)))
      if (loadCaps() && state.caps.count) break;
  }
  // The MAX77958 picks the highest-power PDO on its own at plug-in. Drop to vSafe5V (always
  // PDO 1 per the PD spec) straight away; the UI then applies the power-up setting.
  if (pd && state.caps.count && state.caps.selected > 1 && state.caps.pdo[0].type == Pdo::FIXED) {
    bool ok = max77958::requestFixed(1);
    xSemaphoreTake(lock, portMAX_DELAY);
    if (ok) state.caps.selected = 1;
    xSemaphoreGive(lock);
  }
  xSemaphoreTake(lock, portMAX_DELAY);
  state.capsReady = true;
  xSemaphoreGive(lock);
  adoptCurrentContract();

  TickType_t wake = xTaskGetTickCount();
  uint32_t lastStatus = 0, lastSample = millis();
  for (;;) {
    vTaskDelayUntil(&wake, pdMS_TO_TICKS(MEAS_PERIOD_MS));
    uint32_t now = millis();
    sample(now - lastSample);
    lastSample = now;

    Target t;
    bool go = false;
    xSemaphoreTake(lock, portMAX_DELAY);
    if (hasPending) { t = pending; hasPending = false; go = true; }
    xSemaphoreGive(lock);
    if (go && pd) apply(t);

    if (pd && ppsOn && state.mode == OutMode::PPS) correct();

    // PPS keep-alive: re-send the same request well inside the 10 s window.
    if (pd && ppsOn && state.mode == OutMode::PPS && now - lastKeepalive > PPS_KEEPALIVE_MS) {
      Target k; k.mode = OutMode::PPS; k.pos = state.pos; k.mv = trimmedMv(); k.ma = state.ma;
      PpsResult r = max77958::requestPps(k.pos, k.mv, k.ma);
      lastKeepalive = now;
      if (r != PpsResult::SENT && r != PpsResult::SINK_TX_NG) fail("PPS keep-alive: %s", max77958::ppsResultText(r));
    }

    if (pd && now - lastStatus > 1000) {
      lastStatus = now;
      PdStatus st;
      if (max77958::readStatus(st)) {
        xSemaphoreTake(lock, portMAX_DELAY);
        state.status = st;
        xSemaphoreGive(lock);
        // A charger that was slow to start PD: pick up its caps late.
        if (!state.caps.count && st.attachedSink && st.psRdy && loadCaps() && state.caps.count) adoptCurrentContract();
      }
    }
  }
}
}  // namespace

namespace power {
void begin() {
  lock = xSemaphoreCreateMutex();
  histV = (float *)heap_caps_malloc(HISTORY_LEN * sizeof(float), MALLOC_CAP_SPIRAM);
  histA = (float *)heap_caps_malloc(HISTORY_LEN * sizeof(float), MALLOC_CAP_SPIRAM);
  if (!histV) histV = (float *)malloc(HISTORY_LEN * sizeof(float));
  if (!histA) histA = (float *)malloc(HISTORY_LEN * sizeof(float));
  xTaskCreatePinnedToCore(task, "power", 6144, nullptr, 5, nullptr, 0);
}

void snapshot(PowerSnapshot &out) {
  xSemaphoreTake(lock, portMAX_DELAY);
  out = state;
  xSemaphoreGive(lock);
}

void request(const Target &t) {
  xSemaphoreTake(lock, portMAX_DELAY);
  pending = t;
  hasPending = true;
  xSemaphoreGive(lock);
}

void pauseCorrection(bool on) { trimPaused = on; }

void resetEnergy() {
  xSemaphoreTake(lock, portMAX_DELAY);
  energyReset = true;
  state.energy = Energy{};
  xSemaphoreGive(lock);
}

int history(float *v, float *a, int n) {
  xSemaphoreTake(lock, portMAX_DELAY);
  n = min(n, histCount);
  int start = (histHead - n + HISTORY_LEN) % HISTORY_LEN;
  for (int k = 0; k < n; k++) {
    int i = (start + k) % HISTORY_LEN;
    v[k] = histV[i];
    a[k] = histA[i];
  }
  xSemaphoreGive(lock);
  return n;
}
}  // namespace power
