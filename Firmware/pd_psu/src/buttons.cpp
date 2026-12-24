#include "buttons.h"
#include <Arduino.h>
#include <esp_timer.h>
#include "config.h"
#include "settings.h"

namespace {
const int PINS[5] = {PIN_BTN_UP, PIN_BTN_DOWN, PIN_BTN_LEFT, PIN_BTN_RIGHT, PIN_BTN_CENTER};
constexpr uint32_t DEBOUNCE_MS = 8;

struct Event { Btn b; BtnEv ev; };
QueueHandle_t events;
TaskHandle_t inputTask;
bool (*immediateFn)(Btn) = nullptr;

volatile uint32_t edgeMs[5];         // time of the first interrupt of a bounce burst
volatile uint32_t edgePending = 0;   // bit per pin: edgeMs is armed
volatile uint32_t lastEdgeMs = 0;

void IRAM_ATTR isr(void *arg) {
  uint32_t i = (uint32_t)arg;
  uint32_t now = (uint32_t)(esp_timer_get_time() / 1000);
  if (!(edgePending & (1u << i))) { edgeMs[i] = now; edgePending |= 1u << i; }
  BaseType_t woke = pdFALSE;
  vTaskNotifyGiveFromISR(inputTask, &woke);
  if (woke) portYIELD_FROM_ISR();
}

// Physical pin index -> logical button, following the switch side setting.
Btn remap(int i) {
  // The switch's netlist labels match the left-hand orientation (checked on hardware),
  // so the right-hand default uses the 180-degree flipped mapping.
  static const Btn flip[5] = {Btn::DOWN, Btn::UP, Btn::RIGHT, Btn::LEFT, Btn::CENTER};
  return cfg.leftHand ? (Btn)i : flip[i];
}

void emit(Btn b, BtnEv ev) {
  Event e{b, ev};
  xQueueSend(events, &e, 0);
}

// Same rules as the approved mockup's Buttons class.
struct State { bool down, isLong, imm; uint32_t t0, nextRep; uint16_t reps; Btn b; };
State st[5];

void onEdge(int i, bool down, uint32_t ms) {
  State &s = st[i];
  if (down) {
    Btn b = remap(i);
    s = State{true, false, immediateFn ? immediateFn(b) : false, ms, ms + BTN_REPEAT_DELAY_MS, 0, b};
    if (s.imm) emit(b, BtnEv::PRESS);
    return;
  }
  if (!s.down) return;
  s.down = false;
  if (s.isLong) return;
  if (ms - s.t0 >= BTN_LONG_MS && (!s.imm || s.b == Btn::CENTER)) {
    emit(s.b, BtnEv::LONG);              // released after the hold time before the timer fired
    return;
  }
  if (!s.imm || s.b == Btn::CENTER) emit(s.b, BtnEv::SHORT);
}

// Fires hold and auto-repeat events. Returns ms until the next deadline (or a long wait).
uint32_t serviceTimers(uint32_t now) {
  uint32_t wait = 1000;
  for (State &s : st) {
    if (!s.down) continue;
    if (!s.isLong) {
      if (now - s.t0 >= BTN_LONG_MS) {
        s.isLong = true;
        if (!s.imm || s.b == Btn::CENTER) emit(s.b, BtnEv::LONG);
      } else {
        wait = min(wait, BTN_LONG_MS - (now - s.t0));
      }
    }
    if (s.imm && (s.b == Btn::UP || s.b == Btn::DOWN)) {
      if ((int32_t)(now - s.nextRep) >= 0) {
        emit(s.b, BtnEv::REPEAT);
        s.reps++;
        s.nextRep = now + (s.reps > 10 ? 40 : 110);
      }
      wait = min<uint32_t>(wait, max<int32_t>(1, (int32_t)(s.nextRep - now)));
    }
  }
  return wait;
}

void task(void *) {
  uint32_t stable = 0;
  for (int i = 0; i < 5; i++) if (!digitalRead(PINS[i])) stable |= 1u << i;
  uint32_t wait = 1000;
  for (;;) {
    if (ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(wait))) {
      vTaskDelay(pdMS_TO_TICKS(DEBOUNCE_MS));            // let contact bounce settle
      ulTaskNotifyTake(pdTRUE, 0);                        // drop notifications from the bounce
      uint32_t pend;
      uint32_t times[5];
      noInterrupts();
      pend = edgePending;
      for (int i = 0; i < 5; i++) times[i] = edgeMs[i];
      edgePending = 0;
      interrupts();
      for (int i = 0; i < 5; i++) {
        bool now = !digitalRead(PINS[i]);                // switch common is GND
        bool was = stable & (1u << i);
        if (now == was) continue;                         // bounce only, no change
        stable ^= 1u << i;
        uint32_t t = (pend & (1u << i)) ? times[i] : millis();
        lastEdgeMs = t;
        onEdge(i, now, t);
      }
    }
    wait = serviceTimers(millis());
  }
}
}  // namespace

namespace buttons {
void begin(bool (*isImmediate)(Btn)) {
  immediateFn = isImmediate;
  events = xQueueCreate(32, sizeof(Event));
  for (int i = 0; i < 5; i++) pinMode(PINS[i], INPUT_PULLUP);
  // Higher priority than the UI loop (1), on the UI core, so input is never starved by rendering.
  xTaskCreatePinnedToCore(task, "input", 3072, nullptr, 6, &inputTask, 1);
  for (int i = 0; i < 5; i++) attachInterruptArg(PINS[i], isr, (void *)(uint32_t)i, CHANGE);
}

bool nextEvent(Btn &b, BtnEv &ev, uint32_t timeoutMs) {
  Event e;
  if (xQueueReceive(events, &e, pdMS_TO_TICKS(timeoutMs)) != pdTRUE) return false;
  b = e.b;
  ev = e.ev;
  return true;
}

uint32_t lastActivity() { return lastEdgeMs; }
}  // namespace buttons
