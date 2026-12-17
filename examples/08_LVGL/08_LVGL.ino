// 08 LVGL 9 widget demo: label, button, slider, switch, bar and chart
// Trigger: runs on boot; short press BOOT -> slider +5, bar follows, switch toggles
// Needs: lvgl 9.x from Library Manager + lv_conf.h with LV_COLOR_DEPTH 16
// This example only shows LVGL usage; the panel setup below is the same as example 01.
#include <lvgl.h>
#include <SunFounder_NanoESP32_Extension.h>

SNE_Ext ext;   // one object owns display / camera / SD

#define LV_BUF_LINES 60   // drawing buffer height in lines: 60 = 1/4 of a 240 px wide panel, less PSRAM
static uint8_t *lvBuf = nullptr;   // drawing buffer, allocated in setup()

static lv_obj_t *label = nullptr;   // widgets we update later
static lv_obj_t *slider = nullptr;   // slider: 0..100
static lv_obj_t *sw = nullptr;   // on/off switch
static lv_obj_t *bar = nullptr;   // progress bar, follows the slider
static lv_obj_t *chart = nullptr;   // line chart at the bottom
static lv_chart_series_t *ser = nullptr;   // the chart's data series
static uint32_t counter = 0;   // how many times BOOT was pressed

// LVGL gives us a finished chunk of pixels; push it to the panel and say "done".
static void flush_cb(lv_display_t *disp, const lv_area_t *area, uint8_t *px_map) {   // LVGL asks us to put this finished picture chunk on the screen
  const int w = area->x2 - area->x1 + 1;   // chunk width in pixels
  const int h = area->y2 - area->y1 + 1;   // chunk height in pixels
  ext.display.drawRgb565(reinterpret_cast<const uint16_t *>(px_map), w, h, area->x1, area->y1);   // copy the pixels to the panel at their position
  lv_display_flush_ready(disp);   // tell LVGL the chunk is on screen
}

// BOOT press: bump the counter, move the slider, mirror it on the bar, toggle the switch.
static void onBoot() {   // called on every BOOT press
  counter++;   // one more press
  lv_label_set_text_fmt(label, "BOOT pressed: %lu", (unsigned long)counter);   // update the label text
  int32_t v = lv_slider_get_value(slider) + 5;   // slider moves in steps of 5
  if (v > 100) v = 0;   // wrap around at 100
  lv_slider_set_value(slider, v, LV_ANIM_ON);   // set the slider (animated)
  lv_bar_set_value(bar, v, LV_ANIM_ON);   // bar mirrors the slider
  if (lv_obj_has_state(sw, LV_STATE_CHECKED)) lv_obj_remove_state(sw, LV_STATE_CHECKED);   // switch is on?
  else lv_obj_add_state(sw, LV_STATE_CHECKED);   // toggle the switch
}

static void chart_timer(lv_timer_t *t) {   // LVGL timer: called every 400 ms
  lv_chart_set_next_value(chart, ser, (int32_t)(random(0, 100)));   // add a random point 0..100
}

static void build_ui() {   // create all widgets once
  lv_obj_set_style_bg_color(lv_screen_active(), lv_color_hex(0x101820), 0);   // dark page background, 24-bit hex colour
  lv_obj_set_style_text_color(lv_screen_active(), lv_color_white(), 0);   // white text

  label = lv_label_create(lv_screen_active());   // top label
  lv_label_set_text(label, "BOOT pressed: 0");   // initial text
  lv_obj_align(label, LV_ALIGN_TOP_MID, 0, 4);   // centred at the top

  lv_obj_t *btn = lv_button_create(lv_screen_active());   // a button
  lv_obj_set_size(btn, 100, 34);   // width 100, height 34
  lv_obj_align(btn, LV_ALIGN_TOP_LEFT, 10, 34);   // top-left corner
  lv_obj_t *btnLabel = lv_label_create(btn);   // label inside the button
  lv_label_set_text(btnLabel, "Button");   // button text
  lv_obj_center(btnLabel);   // centre the label in the button

  slider = lv_slider_create(lv_screen_active());   // slider
  lv_obj_set_width(slider, 150);   // 150 px wide
  lv_slider_set_range(slider, 0, 100);   // range 0..100
  lv_obj_align(slider, LV_ALIGN_TOP_RIGHT, -12, 44);   // top-right

  sw = lv_switch_create(lv_screen_active());   // on/off switch
  lv_obj_align(sw, LV_ALIGN_TOP_LEFT, 12, 78);   // top-left

  bar = lv_bar_create(lv_screen_active());   // progress bar
  lv_obj_set_size(bar, 150, 14);   // 150 wide, 14 high
  lv_obj_align(bar, LV_ALIGN_TOP_RIGHT, -12, 82);   // top-right

  chart = lv_chart_create(lv_screen_active());   // line chart
  lv_obj_set_size(chart, 300, 118);   // 300 x 118
  lv_obj_align(chart, LV_ALIGN_BOTTOM_MID, 0, -6);   // bottom centre
  lv_chart_set_type(chart, LV_CHART_TYPE_LINE);   // line type
  lv_chart_set_range(chart, LV_CHART_AXIS_PRIMARY_Y, 0, 100);   // y axis 0..100
  lv_chart_set_point_count(chart, 24);   // 24 points on screen
  ser = lv_chart_add_series(chart, lv_palette_main(LV_PALETTE_CYAN), LV_CHART_AXIS_PRIMARY_Y);   // cyan data series
  for (int i = 0; i < 24; i++) lv_chart_set_next_value(chart, ser, (int32_t)random(0, 100));   // fill with random data

  lv_timer_create(chart_timer, 400, nullptr);   // call chart_timer every 400 ms
}

void setup() {   // runs once when the board powers up
  Serial.begin(115200);   // serial monitor
  delay(300);  // 300 ms settle time only - nothing waits for USB; lines printed before a monitor is open are lost
  // Initialise the panel first: every example needs this before drawing anything.
  ext.display.begin(1);            // init the panel, landscape 320x240 (the widgets below assume this)

  lv_init();                       // start LVGL itself
  lv_tick_set_cb([]() -> uint32_t { return millis(); });   // LVGL needs a millisecond clock

  // Drawing buffer: one chunk of the screen, allocated in PSRAM.
  // Bigger chunk = fewer flush calls, but more memory. 60 lines is a good compromise.
  const size_t px = ext.display.width() * LV_BUF_LINES;   // buffer = screen width x 60 lines
  lvBuf = (uint8_t *)ps_malloc(px * 2);   // allocate it (2 bytes per pixel)
  if (!lvBuf) { Serial.println("LVGL buffer alloc failed"); return; }   // out of memory: stop

  // Tell LVGL about our panel: size, colour format, buffer, and where to flush.
  lv_display_t *disp = lv_display_create(ext.display.width(), ext.display.height());   // create the display object
  lv_display_set_color_format(disp, LV_COLOR_FORMAT_RGB565);   // pixels are 16-bit 5-6-5 colour, same as the panel
  lv_display_set_buffers(disp, lvBuf, nullptr, px * 2, LV_DISPLAY_RENDER_MODE_PARTIAL);   // hand our buffer to LVGL (partial drawing)
  lv_display_set_flush_cb(disp, flush_cb);   // callback that pushes pixels to the panel

  build_ui();   // create the widgets

  pinMode(SNE_BUTTON_BOOT, INPUT_PULLUP);   // BOOT button = input with pull-up
  Serial.println("LVGL widgets ready");   // ready message
}

void loop() {   // runs forever
  static bool last = true;   // previous button state
  bool pressed = (digitalRead(SNE_BUTTON_BOOT) == LOW);   // read the button (LOW = pressed)
  if (pressed && !last) onBoot();   // just pressed: update the widgets
  last = pressed;   // remember the state

  lv_timer_handler();   // let LVGL run timers, redraws and input handling
  delay(5);             // keep the loop cheap so LVGL gets the CPU when it needs it
}