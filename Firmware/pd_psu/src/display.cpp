#include "display.h"
#include <esp_cache.h>
#include "config.h"

LGFX::LGFX() {
  {
    auto c = bus.config();
    c.spi_host = SPI2_HOST;
    c.spi_mode = 0;
    c.freq_write = LCD_SPI_HZ;
    c.freq_read = 16000000;
    c.pin_sclk = PIN_LCD_SCLK;
    c.pin_mosi = PIN_LCD_MOSI;
    c.pin_miso = -1;
    c.pin_dc = PIN_LCD_DC;
    c.dma_channel = SPI_DMA_CH_AUTO;
    c.use_lock = true;
    bus.config(c);
    panel.setBus(&bus);
  }
  {
    auto c = panel.config();
    c.pin_cs = PIN_LCD_CS;
    c.pin_rst = PIN_LCD_RST;
    c.pin_busy = -1;
    c.memory_width = 240;
    c.memory_height = 320;
    c.panel_width = 240;
    c.panel_height = 280;
    c.offset_x = 0;
    c.offset_y = 20;          // 240x280 glass sits in the middle of the 240x320 controller RAM
    c.offset_rotation = 0;
    c.readable = false;
    c.invert = true;          // IPS panel
    c.rgb_order = false;
    c.dlen_16bit = false;
    c.bus_shared = false;
    panel.config(c);
  }
  {
    auto c = light.config();
    c.pin_bl = PIN_LCD_BL;
    c.invert = false;
    c.freq = 20000;
    c.pwm_channel = 7;
    light.config(c);
    panel.setLight(&light);
  }
  setPanel(&panel);
}

namespace {
LGFX lcd;
// Double buffer: the UI draws into one frame while the push task sends the other to the panel.
lgfx::LGFX_Sprite canvas[2] = {lgfx::LGFX_Sprite(&lcd), lgfx::LGFX_Sprite(&lcd)};
int back = 0;
bool twoBuffers = false;
float level = 0, goal = 0;
bool quiet = false;

TaskHandle_t pushTask;
SemaphoreHandle_t idle;          // given when the push task has finished sending a frame
volatile int toSend = -1;        // buffer index to send
volatile int8_t rotationReq = -1;

bool make(lgfx::LGFX_Sprite &s) {
  s.setColorDepth(16);
  s.setPsram(true);
  if (s.createSprite(SCR_W, SCR_H)) return true;
  s.setPsram(false);
  return s.createSprite(SCR_W, SCR_H);
}

// All SPI traffic to the panel happens in this task (core 0), so it overlaps with rendering on core 1.
void pusher(void *) {
  lcd.startWrite();                                // bus is not shared: keep the transaction open
  for (;;) {
    ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
    if (rotationReq >= 0) {
      lcd.endWrite();
      lcd.setRotation(rotationReq);
      lcd.startWrite();
      rotationReq = -1;
    }
    lgfx::LGFX_Sprite &s = canvas[toSend];
    void *buf = s.getBuffer();
    // The CPU drew through the cache; write it back to PSRAM before the DMA reads it.
    esp_cache_msync(buf, (size_t)SCR_W * SCR_H * 2, ESP_CACHE_MSYNC_FLAG_DIR_C2M | ESP_CACHE_MSYNC_FLAG_UNALIGNED);
    lcd.pushImageDMA(0, 0, SCR_W, SCR_H, (const lgfx::swap565_t *)buf);
    lcd.waitDMA();
    xSemaphoreGive(idle);
  }
}
}  // namespace

namespace display {
void begin(bool leftHand) {
  lcd.init();
  lcd.setBrightness(0);
  lcd.setRotation(leftHand ? 1 : 3);
  lcd.fillScreen(TFT_BLACK);
  make(canvas[0]);
  twoBuffers = make(canvas[1]);
  idle = xSemaphoreCreateBinary();
  xSemaphoreGive(idle);
  xTaskCreatePinnedToCore(pusher, "lcdpush", 4096, nullptr, 3, &pushTask, 0);
}

// On this PCB, rotation 3 puts the 5-way switch on the right of the image (checked on hardware).
void setRotation(bool leftHand) { rotationReq = leftHand ? 1 : 3; }

void setBrightness(uint8_t percent) { goal = percent; }

void radioQuiet(bool on) {
  quiet = on;
  if (on) { level = 0; lcd.setBrightness(0); }
}

void loop() {
  if (quiet) return;
  if (fabsf(level - goal) < 0.5f) level = goal;
  else level += (goal - level) * 0.25f;
  lcd.setBrightness((uint8_t)(level * 255 / 100));   // PWM only, no SPI
}

lgfx::LGFX_Sprite &frame() { return canvas[back]; }

void push() {
  xSemaphoreTake(idle, portMAX_DELAY);             // previous frame has left the other buffer
  toSend = back;
  xTaskNotifyGive(pushTask);
  if (twoBuffers) back ^= 1;                       // draw the next frame into the other buffer
  else xSemaphoreTake(idle, portMAX_DELAY), xSemaphoreGive(idle);   // one buffer: wait for it
}
}  // namespace display
