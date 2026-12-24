// Renderer: draws the current App state into the PSRAM frame sprite (port of mockups/ui.js).
#pragma once
#include <stdint.h>

namespace ui {
void begin();               // loads fonts, allocates graph buffers
void render(uint32_t now);  // draws one full frame into display::frame()
}
