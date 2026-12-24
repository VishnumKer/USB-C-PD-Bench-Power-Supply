/*
  PD Power Supply - main firmware (display, USB-PD incl. PPS, measurement, settings, Wi-Fi web control)
  Developer: CircuitDigest

  Board: ESP32-S3-WROOM-1-N8R8. arduino-cli FQBN:
    esp32:esp32:esp32s3:CDCOnBoot=cdc,FlashSize=8M,PSRAM=opi,PartitionScheme=default_8MB
  Libraries: LovyanGFX 1.2.x, ESP Async WebServer 3.x + AsyncTCP, ArduinoJson 7.
  Generated: src/fonts (tools/make_fonts.py), src/web_page.h (tools/build_web.py from web/index.html).

  Core 0: power task (I2C, MAX77958, LTC2945, energy, history) - src/power.cpp
          lcdpush task (SPI DMA of the finished frame to the panel) - src/display.cpp
  Core 1: input task (GPIO interrupts, debounce, hold/repeat timing) - src/buttons.cpp
          this loop - app logic and full-frame rendering into one of two PSRAM frame buffers
          at ~30 fps, redrawn immediately when a button event arrives.
  Over USB serial it prints frame timing every 2 s (never blocks without a host).

  Rev 1 note: the output is always live (IO21 is not wired to the LT4422 SHDN pin).
  Build with -DHW_OUTPUT_SWITCH=1 for a board that has that wire.
*/
#include "src/app.h"
#include "src/buttons.h"
#include "src/config.h"
#include "src/display.h"
#include "src/net.h"
#include "src/power.h"
#include "src/settings.h"
#include "src/ui.h"
#define NO_NET   // TEMP: brownout test

void setup() {
  Serial.begin(115200);
  Serial.setTxTimeoutMs(0);          // never block when no USB host is listening
  settings::load();
  display::begin(cfg.leftHand);
  ui::begin();
  appl::begin();
  buttons::begin(appl::isImmediate);
  power::begin();
#ifndef NO_NET
  net::begin();
#endif
  display::setBrightness(cfg.bright);
}

void loop() {
  static uint32_t nextFrame = 0, statAt = 0, frames = 0, renderUs = 0, pushUs = 0, worstUs = 0;
  uint32_t now = millis();
  int32_t wait = (int32_t)(nextFrame - now);

  // Sleep until the next frame is due or a button event arrives, whichever is first.
  Btn b;
  BtnEv ev;
  bool input = false;
  if (buttons::nextEvent(b, ev, wait > 0 ? wait : 0)) {
    do { appl::input(b, ev); input = true; } while (buttons::nextEvent(b, ev, 0));
  }

  now = millis();
  appl::update(now);
  settings::loop();
#ifndef NO_NET
  net::loop(now);
#endif
  if (input || (int32_t)(now - nextFrame) >= 0) {
    nextFrame = now + UI_FRAME_MS;
    uint32_t t0 = micros();
    ui::render(now);
    uint32_t t1 = micros();
    display::push();
    uint32_t t2 = micros();
    display::loop();
    renderUs += t1 - t0;
    pushUs += t2 - t1;
    worstUs = max(worstUs, t2 - t0);
    frames++;
  }

  if (now - statAt >= 2000 && frames) {
    Serial.printf("frame: render %.1f ms, push %.1f ms, worst %.1f ms, %.1f fps\n",
                  renderUs / 1000.0f / frames, pushUs / 1000.0f / frames, worstUs / 1000.0f,
                  frames * 1000.0f / (now - statAt));
    statAt = now;
    frames = renderUs = pushUs = worstUs = 0;
  }
}
