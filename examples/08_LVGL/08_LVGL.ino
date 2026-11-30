// 08 LVGL 9 demo: label + button driven by the BOOT key
// Requires the LVGL library (Library Manager: lvgl 9.x) and an lv_conf.h with
// LV_COLOR_DEPTH 16. See README section "LVGL".
#include <lvgl.h>
#include <SunFounder_NanoESP32_Extension.h>

SNE_Ext ext;

// Draw buffer in PSRAM: 240 x 60 lines is a good balance for 27 MHz SPI
#define LV_BUF_LINES 60
static uint8_t *lvBuf = nullptr;

static uint32_t counter = 0;
static lv_obj_t *label = nullptr;

static void flush_cb(lv_display_t *disp, const lv_area_t *area, uint8_t *px_map) {
  const int w = area->x2 - area->x1 + 1;
  const int h = area->y2 - area->y1 + 1;
  ext.display.drawRgb565(reinterpret_cast<const uint16_t *>(px_map), w, h, area->x1, area->y1);
  lv_display_flush_ready(disp);
}

static void update_label() {
  lv_label_set_text_fmt(label, "BOOT: %lu", (unsigned long)counter);
}

void setup() {
  Serial.begin(115200);
  delay(300);
  ext.display.begin();

  lv_init();
  lv_tick_set_cb([]() -> uint32_t { return millis(); });

  const size_t px = 240 * LV_BUF_LINES;
  lvBuf = (uint8_t *)ps_malloc(px * 2);
  if (!lvBuf) { Serial.println("LVGL buffer alloc failed"); return; }

  lv_display_t *disp = lv_display_create(ext.display.width(), ext.display.height());
  lv_display_set_color_format(disp, LV_COLOR_FORMAT_RGB565);
  lv_display_set_buffers(disp, lvBuf, nullptr, px * 2, LV_DISPLAY_RENDER_MODE_PARTIAL);
  lv_display_set_flush_cb(disp, flush_cb);

  lv_obj_set_style_bg_color(lv_screen_active(), lv_color_hex(0x101820), 0);
  label = lv_label_create(lv_screen_active());
  lv_obj_set_style_text_color(label, lv_color_white(), 0);
  lv_obj_align(label, LV_ALIGN_CENTER, 0, 0);
  update_label();

  pinMode(SNE_BUTTON_BOOT, INPUT_PULLUP);
  Serial.println("LVGL ready");
}

void loop() {
  static bool last = true;
  bool pressed = (digitalRead(SNE_BUTTON_BOOT) == LOW);
  if (pressed && !last) {
    counter++;
    update_label();
  }
  last = pressed;

  lv_timer_handler();
  delay(5);
}