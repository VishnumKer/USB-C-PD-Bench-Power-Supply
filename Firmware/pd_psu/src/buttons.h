// 5-way switch, interrupt driven.
// A GPIO interrupt on either edge wakes the input task, which debounces (~8 ms), stamps the edge
// with the time of the first interrupt and runs the press/short/long/repeat state machine with
// exact timers. Finished events go to a queue that the UI loop waits on.
#pragma once
#include <stdint.h>

enum class Btn : uint8_t { UP, DOWN, LEFT, RIGHT, CENTER, COUNT };
enum class BtnEv : uint8_t { PRESS, SHORT, LONG, REPEAT };

namespace buttons {
// isImmediate(b): true = act on press and auto-repeat (editing, lists); false = act on release
// (short) or after the hold time (long). Called from the input task.
void begin(bool (*isImmediate)(Btn));
// Waits up to timeoutMs for the next event. Returns false on timeout.
bool nextEvent(Btn &b, BtnEv &ev, uint32_t timeoutMs);
uint32_t lastActivity();   // millis() of the last edge, for auto-dim
}
