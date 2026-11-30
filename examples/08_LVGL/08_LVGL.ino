// 08 LVGL 9 widget demo: label, button, slider, switch, bar and chart
// Requires the LVGL library (Library Manager: lvgl 9.x) and lv_conf.h with LV_COLOR_DEPTH 16
// Press BOOT to increment the slider and toggle the switch.
#include <lvgl.h>
#include <SunFounder_NanoESP32_Extension.h>

SNE_Ext ext;

#define LV_BUF_LINES 60
static uint8_t *lvBuf = nullptr;

static lv_obj_t *label = nullptr;
static lv_obj_t *slider = nullptr;
static lv_obj_t *sw = nullptr;
static lv_obj_t *bar = nullptr;
static lv_obj_t *chart = nullptr;
static lv_chart_series_t *ser = nullptr;
static uint32_t counter = 0;

static void flush_cb(lv_display_t *disp, const lv_area_t *area, uint8_t *px_map) {
  const int w = area->x2 - area->x1 + 1;
  const int h = area->y2 - area->y1 + 1;
  ext.display.drawRgb565(reinterpret_cast<const uint16_t *>(px_map), w, h, area->x1, area->y1);
  lv_display_flush_ready(disp);
}

static void onBoot() {
  counter++;
  lv_label_set_text_fmt(label, "BOOT pressed: %lu", (unsigned long)counter);
  int32_t v = lv_slider_get_value(slider) + 5;
  if (v > 100) v = 0;
  lv_slider_set_value(slider, v, LV_ANIM_ON);
  lv_bar_set_value(bar, v, LV_ANIM_ON);
  if (lv_obj_has_state(sw, LV_STATE_CHECKED)) lv_obj_remove_state(sw, LV_STATE_CHECKED);
  else lv_obj_add_state(sw, LV_STATE_CHECKED);
}

static void chart_timer(lv_timer_t *t) {
  lv_chart_set_next_value(chart, ser, (int32_t)(random(0, 100)));
}

static void build_ui() {
  lv_obj_set_style_bg_color(lv_screen_active(), lv_color_hex(0x101820), 0);
  lv_obj_set_style_text_color(lv_screen_active(), lv_color_white(), 0);

  label = lv_label_create(lv_screen_active());
  lv_label_set_text(label, "BOOT pressed: 0");
  lv_obj_align(label, LV_ALIGN_TOP_MID, 0, 4);

  lv_obj_t *btn = lv_button_create(lv_screen_active());
  lv_obj_set_size(btn, 100, 34);
  lv_obj_align(btn, LV_ALIGN_TOP_LEFT, 10, 34);
  lv_obj_t *btnLabel = lv_label_create(btn);
  lv_label_set_text(btnLabel, "Button");
  lv_obj_center(btnLabel);

  slider = lv_slider_create(lv_screen_active());
  lv_obj_set_width(slider, 150);
  lv_slider_set_range(slider, 0, 100);
  lv_obj_align(slider, LV_ALIGN_TOP_RIGHT, -12, 44);

  sw = lv_switch_create(lv_screen_active());
  lv_obj_align(sw, LV_ALIGN_TOP_LEFT, 12, 78);

  bar = lv_bar_create(lv_screen_active());
  lv_obj_set_size(bar, 150, 14);
  lv_obj_align(bar, LV_ALIGN_TOP_RIGHT, -12, 82);

  chart = lv_chart_create(lv_screen_active());
  lv_obj_set_size(chart, 300, 118);
  lv_obj_align(chart, LV_ALIGN_BOTTOM_MID, 0, -6);
  lv_chart_set_type(chart, LV_CHART_TYPE_LINE);
  lv_chart_set_range(chart, LV_CHART_AXIS_PRIMARY_Y, 0, 100);
  lv_chart_set_point_count(chart, 24);
  ser = lv_chart_add_series(chart, lv_palette_main(LV_PALETTE_CYAN), LV_CHART_AXIS_PRIMARY_Y);
  for (int i = 0; i < 24; i++) lv_chart_set_next_value(chart, ser, (int32_t)random(0, 100));

  lv_timer_create(chart_timer, 400, nullptr);
}

void setup() {
  Serial.begin(115200);
  delay(300);
  ext.display.begin(1);            // landscape 320x240

  lv_init();
  lv_tick_set_cb([]() -> uint32_t { return millis(); });

  const size_t px = ext.display.width() * LV_BUF_LINES;
  lvBuf = (uint8_t *)ps_malloc(px * 2);
  if (!lvBuf) { Serial.println("LVGL buffer alloc failed"); return; }

  lv_display_t *disp = lv_display_create(ext.display.width(), ext.display.height());
  lv_display_set_color_format(disp, LV_COLOR_FORMAT_RGB565);
  lv_display_set_buffers(disp, lvBuf, nullptr, px * 2, LV_DISPLAY_RENDER_MODE_PARTIAL);
  lv_display_set_flush_cb(disp, flush_cb);

  build_ui();

  pinMode(SNE_BUTTON_BOOT, INPUT_PULLUP);
  Serial.println("LVGL widgets ready");
}

void loop() {
  static bool last = true;
  bool pressed = (digitalRead(SNE_BUTTON_BOOT) == LOW);
  if (pressed && !last) onBoot();
  last = pressed;

  lv_timer_handler();
  delay(5);
}