#include "SunFounder_NanoESP32_Extension.h"
#include <esp32-hal-psram.h>
#include "driver/ledc.h"
#include "driver/sdmmc_host.h"
#include "sdmmc_cmd.h"
#include "esp_vfs_fat.h"

/* ---------------- Display ---------------- */

void SNE_Display::setRotation(uint8_t r) {
  // BGR panel: use the standard MADCTL table without the RGB bit
  static const uint8_t madctlTab[4] = {0x00, 0x60, 0xC0, 0xA0};
  Adafruit_ST7789::setRotation(r & 3);
  uint8_t madctl = madctlTab[r & 3];
  sendCommand(ST77XX_MADCTL, &madctl, 1);
}

bool SNE_Display::begin(uint8_t rotation) {
  bus().begin(SNE_TFT_SCK, -1, SNE_TFT_MOSI, SNE_TFT_CS);
  init(SNE_TFT_WIDTH, SNE_TFT_HEIGHT);   // includes its own SWRESET + 120 ms wait
  setSPISpeed(SNE_TFT_SPEED);
  invertDisplay(SNE_TFT_INVERT);
  setRotation(rotation);
  fillScreen(ST77XX_BLACK);      // start from a clean black screen
  logClear();                     // terminal log starts at the top again
  return true;
}

void SNE_Display::drawRgb565(const uint16_t *buf, int16_t w, int16_t h, int16_t x, int16_t y) {
  if (!buf || w <= 0 || h <= 0) return;
  drawRGBBitmap(x, y, const_cast<uint16_t *>(buf), w, h);
}

bool SNE_Display::drawJpeg(const uint8_t *jpeg, size_t len, int16_t x, int16_t y) {
  uint8_t *buf = nullptr;
  int w = 0, h = 0, outLen = 0;
  if (!sfJpegDecodeRgb565(jpeg, len, &buf, &w, &h, &outLen)) return false;
  drawRgb565(reinterpret_cast<const uint16_t *>(buf), w, h, x, y);
  sfJpegFree(buf);
  return true;
}

bool SNE_Display::drawJpegFit(const uint8_t *jpeg, size_t len, int16_t x, int16_t y, uint16_t maxW, uint16_t maxH) {
  if (!maxW) maxW = width();
  if (!maxH) maxH = height();
  uint8_t *buf = nullptr;
  int w = 0, h = 0, outLen = 0;
  if (!sfJpegDecodeRgb565(jpeg, len, &buf, &w, &h, &outLen)) return false;

  const uint16_t *src = reinterpret_cast<const uint16_t *>(buf);
  uint32_t dw = w, dh = h;
  if (w > maxW) { dw = maxW; dh = (uint32_t)h * maxW / w; }
  if (dh > maxH) { uint32_t nh = maxH; dw = dw * maxH / dh; dh = nh; }

  if (dw == (uint32_t)w && dh == (uint32_t)h) {
    drawRgb565(src, w, h, x, y);
    sfJpegFree(buf);
    return true;
  }

  static uint16_t *dst = nullptr;
  static size_t dstCap = 0;
  const uint32_t need = dw * dh;
  if (!dst || need > dstCap) {
    if (dst) free(dst);
    dst = (uint16_t *)ps_malloc(need * 2);
    dstCap = need;
    if (!dst) { sfJpegFree(buf); return false; }
  }
  for (uint32_t yy = 0; yy < dh; yy++) {
    const uint16_t *row = src + (size_t)(yy * h / dh) * w;
    uint16_t *drow = dst + (size_t)yy * dw;
    for (uint32_t xx = 0; xx < dw; xx++) drow[xx] = row[xx * w / dw];
  }
  drawRgb565(dst, dw, dh, x, y);
  sfJpegFree(buf);
  return true;
}

bool SNE_Display::drawFrame(camera_fb_t *fb, int16_t ox, int16_t oy, uint16_t rot, uint8_t flip) {
  if (!fb || !fb->buf || fb->len == 0) return false;
  if (fb->format == PIXFORMAT_JPEG) return drawJpeg(fb->buf, fb->len, ox, oy);
  if (fb->format != PIXFORMAT_YUV422) return false;

  rot = (uint16_t)((rot + SNE_CAM_BASE_ROTATION) % 360u);   // API rotation is relative to the current module
  const int SW = fb->width, SH = fb->height;
  const int W = width(), H = height();
  static uint16_t *rgb = nullptr;
  static size_t rgbCap = 0;
  const size_t need = (size_t)W * H * 2;
  if (!rgb || rgbCap < need) { if (rgb) free(rgb); rgb = (uint16_t *)ps_malloc(need); rgbCap = need; }
  if (!rgb) return false;

  const bool swap = (rot == 90 || rot == 270);
  const int rw = swap ? SH : SW;
  const int rh = swap ? SW : SH;
  const float k = (rw * H <= rh * W) ? (float)H / rh : (float)W / rw;
  const int dw = (int)(rw * k), dh = (int)(rh * k);
  const int x0 = (W - dw) / 2, y0 = (H - dh) / 2;
  memset(rgb, 0, (size_t)W * H * 2);
  const uint8_t *src = fb->buf;

  for (int dy = 0; dy < dh; dy++) {
    uint16_t *drow = rgb + (size_t)(y0 + dy) * W + x0;
    for (int dx = 0; dx < dw; dx++) {
      int ex = (int)(dx / k);
      int ey = (int)(dy / k);
      if (flip & 1) ex = rw - 1 - ex;    // mirror horizontally
      if (flip & 2) ey = rh - 1 - ey;    // mirror vertically
      int sx, sy;
      if (rot == 90)       { sx = SW - 1 - ey; sy = ex; }             // 90 deg CCW
      else if (rot == 270) { sx = ey; sy = SH - 1 - ex; }             // 90 deg CW
      else if (rot == 180) { sx = SW - 1 - ex; sy = SH - 1 - ey; }    // 180 deg
      else                 { sx = ex; sy = ey; }
      if (sx < 0) sx = 0; if (sx >= SW) sx = SW - 1;
      if (sy < 0) sy = 0; if (sy >= SH) sy = SH - 1;
      const uint8_t *p4 = src + (size_t)sy * SW * 2 + (sx / 2) * 4;
      int Y = (sx & 1) ? p4[2] : p4[0];
      int U = p4[1] - 128, V = p4[3] - 128;
      int r = Y + ((1436 * V) >> 10);
      int g = Y - ((352 * U + 731 * V) >> 10);
      int b = Y + ((1814 * U) >> 10);
      if (r < 0) r = 0; if (r > 255) r = 255;
      if (g < 0) g = 0; if (g > 255) g = 255;
      if (b < 0) b = 0; if (b > 255) b = 255;
      drow[dx] = (uint16_t)(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3));
    }
  }
  drawRgb565(rgb, W, H, ox, oy);
  return true;
}

/* ---------------- JPEG decode (esp_new_jpeg) ---------------- */

bool sfJpegDecodeRgb565(const uint8_t *jpeg, size_t len, uint8_t **outBuf, int *outW, int *outH, int *outLen) {
  if (!jpeg || len == 0 || !outBuf) return false;
  jpeg_dec_config_t config = {};
  config.output_type = JPEG_PIXEL_FORMAT_RGB565_LE;
  config.scale.width = 0;
  config.scale.height = 0;
  config.clipper.width = 0;
  config.clipper.height = 0;
  config.rotate = JPEG_ROTATE_0D;
  config.block_enable = false;

  jpeg_dec_handle_t dec = nullptr;
  if (jpeg_dec_open(&config, &dec) != JPEG_ERR_OK || dec == nullptr) return false;

  jpeg_dec_io_t io = {};
  io.inbuf = const_cast<uint8_t *>(jpeg);
  io.inbuf_len = (int)len;

  jpeg_dec_header_info_t info = {};
  if (jpeg_dec_parse_header(dec, &io, &info) != JPEG_ERR_OK) {
    jpeg_dec_close(dec);
    return false;
  }

  int bufLen = 0;
  if (jpeg_dec_get_outbuf_len(dec, &bufLen) != JPEG_ERR_OK || bufLen <= 0) {
    jpeg_dec_close(dec);
    return false;
  }

  uint8_t *buf = reinterpret_cast<uint8_t *>(jpeg_calloc_align(bufLen, 16));
  if (!buf) {
    jpeg_dec_close(dec);
    return false;
  }

  io.outbuf = buf;
  jpeg_error_t err = jpeg_dec_process(dec, &io);
  jpeg_dec_close(dec);
  if (err != JPEG_ERR_OK) {
    jpeg_free_align(buf);
    return false;
  }

  *outBuf = buf;
  if (outW) *outW = info.width;
  if (outH) *outH = info.height;
  if (outLen) *outLen = bufLen;
  return true;
}

void sfJpegFree(uint8_t *buf) {
  if (buf) jpeg_free_align(buf);
}

void SNE_Display::toast(const char *msg, uint16_t color, uint16_t hold_ms, bool clearAfter) {
  if (!msg) return;
  const int w = width(), h = height();
  const uint8_t sz = 2;
  int tw = (int)strlen(msg) * 6 * sz;
  int bw = tw + 16;  if (bw > w) bw = w;
  int bh = 8 * sz + 10;
  int x = (w - bw) / 2, y = h - bh - 10;
  fillRect(x, y, bw, bh, ST77XX_BLACK);
  drawRect(x, y, bw, bh, color);
  drawRect(x + 1, y + 1, bw - 2, bh - 2, color);
  setTextColor(color);
  setTextSize(sz);
  setCursor(x + 8, y + 5);
  print(msg);
  if (hold_ms) delay(hold_ms);
  if (clearAfter) fillRect(x, y, bw, bh, ST77XX_BLACK);
}

void SNE_Display::toastf(const char *fmt, ...) {
  char buf[96];
  va_list ap; va_start(ap, fmt); vsnprintf(buf, sizeof(buf), fmt, ap); va_end(ap);
  toast(buf);
}

// ---- terminal-style log: lines scroll up when the screen is full ----

void SNE_Display::logClear() {
  _logCount = 0;
  fillScreen(ST77XX_BLACK);
}

void SNE_Display::logRedraw() {
  fillScreen(ST77XX_BLACK);
  setTextSize(2);
  for (uint8_t i = 0; i < _logCount; i++) {
    setTextColor(_logColor[i]);
    setCursor(4, i * 20 + 2);
    print(_logText[i]);
  }
}

void SNE_Display::logLine(const char *msg, uint16_t color) {
  if (!msg) return;
  if (_logCount == SNE_LOG_LINES) {        // full: drop the oldest line, shift the rest up
    memmove(_logText[0], _logText[1], sizeof(_logText[0]) * (SNE_LOG_LINES - 1));
    memmove(_logColor, _logColor + 1, sizeof(uint16_t) * (SNE_LOG_LINES - 1));
    _logCount--;
  }
  strncpy(_logText[_logCount], msg, SNE_LOG_COLS - 1);
  _logText[_logCount][SNE_LOG_COLS - 1] = 0;
  _logColor[_logCount] = color;
  _logCount++;
  logRedraw();                             // redraw all kept lines (flicker-free enough at log rates)
}

void SNE_Display::logf(const char *fmt, ...) {
  char buf[96];
  va_list ap; va_start(ap, fmt); vsnprintf(buf, sizeof(buf), fmt, ap); va_end(ap);
  logLine(buf);
}

/* ---------------- Camera ---------------- */


// ---- GC2145 software reset over SCCB (bit-banged) ----
// Register 0xfe bit 7 is the sensor's software reset (Espressif esp_cam_sensor gc2145.c).
// Only works while the sensor answers: it is a long shot after "err 261", but harmless.
static void camSccbByte(uint8_t b) {
  for (int i = 7; i >= 0; i--) {
    digitalWrite(SNE_CAM_SIOD, (b >> i) & 1 ? HIGH : LOW);
    delayMicroseconds(4);
    digitalWrite(SNE_CAM_SIOC, HIGH);
    delayMicroseconds(4);
    digitalWrite(SNE_CAM_SIOC, LOW);
    delayMicroseconds(4);
  }
  digitalWrite(SNE_CAM_SIOD, HIGH);   // 9th clock = ACK slot; SCCB does not care about its level
  delayMicroseconds(4);
  digitalWrite(SNE_CAM_SIOC, HIGH);
  delayMicroseconds(4);
  digitalWrite(SNE_CAM_SIOC, LOW);
  delayMicroseconds(4);
}

static void camSccbWrite(uint8_t addr7, uint8_t reg, uint8_t val) {
  digitalWrite(SNE_CAM_SIOD, HIGH); digitalWrite(SNE_CAM_SIOC, HIGH); delayMicroseconds(4);   // start
  digitalWrite(SNE_CAM_SIOD, LOW); delayMicroseconds(4); digitalWrite(SNE_CAM_SIOC, LOW); delayMicroseconds(4);
  camSccbByte(addr7 << 1);             // device address + write bit (GC2145 = 0x3C -> 0x78)
  camSccbByte(reg);
  camSccbByte(val);
  digitalWrite(SNE_CAM_SIOD, LOW); delayMicroseconds(4);      // stop
  digitalWrite(SNE_CAM_SIOC, HIGH); delayMicroseconds(4);
  digitalWrite(SNE_CAM_SIOD, HIGH); delayMicroseconds(4);
}

static void camXclkOn() {                       // supply XCLK while we talk to the sensor over SCCB
  ledc_timer_config_t t = {};
  t.speed_mode = LEDC_LOW_SPEED_MODE; t.duty_resolution = LEDC_TIMER_1_BIT;
  t.timer_num = LEDC_TIMER_0; t.freq_hz = SNE_CAM_XCLK_HZ; t.clk_cfg = LEDC_AUTO_CLK;
  ledc_timer_config(&t);
  ledc_channel_config_t ch = {};
  ch.gpio_num = SNE_CAM_XCLK; ch.speed_mode = LEDC_LOW_SPEED_MODE; ch.channel = LEDC_CHANNEL_0;
  ch.timer_sel = LEDC_TIMER_0; ch.intr_type = LEDC_INTR_DISABLE; ch.duty = 1; ch.hpoint = 0;
  ledc_channel_config(&ch);
}

static void camSoftReset() {
  camXclkOn();
  delay(5);
  pinMode(SNE_CAM_SIOD, OUTPUT_OPEN_DRAIN);
  pinMode(SNE_CAM_SIOC, OUTPUT_OPEN_DRAIN);
  digitalWrite(SNE_CAM_SIOD, HIGH); digitalWrite(SNE_CAM_SIOC, HIGH); delayMicroseconds(10);
  camSccbWrite(0x3C, 0xFE, 0x00);      // page 0
  camSccbWrite(0x3C, 0xFE, 0x80);      // bit 7 = software reset
  delay(10);                            // datasheet: 5 ms
  camSccbWrite(0x3C, 0xFE, 0x00);      // page 0 again
  ledc_stop(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0, 0);
}

bool SNE_Camera::begin(pixformat_t fmt, framesize_t size, int fbCount, bool force) {
  // Contract: same fmt/size does not re-init; it reports whether frames really arrive.
  if (_ready && !force && _fmt == fmt && _size == size) return alive();
  if (_ready) { end(); delay(50); }      // no PWDN/RESET on this board: quiet time before rebuild

  camera_config_t cfg = {};
  cfg.ledc_channel = LEDC_CHANNEL_0;
  cfg.ledc_timer = LEDC_TIMER_0;
  cfg.pin_pwdn = SNE_CAM_PWDN;
  cfg.pin_reset = SNE_CAM_RESET;
  cfg.pin_xclk = SNE_CAM_XCLK;
  cfg.pin_sccb_sda = SNE_CAM_SIOD;
  cfg.pin_sccb_scl = SNE_CAM_SIOC;
  cfg.pin_d0 = SNE_CAM_D0;
  cfg.pin_d1 = SNE_CAM_D1;
  cfg.pin_d2 = SNE_CAM_D2;
  cfg.pin_d3 = SNE_CAM_D3;
  cfg.pin_d4 = SNE_CAM_D4;
  cfg.pin_d5 = SNE_CAM_D5;
  cfg.pin_d6 = SNE_CAM_D6;
  cfg.pin_d7 = SNE_CAM_D7;
  cfg.pin_pclk = SNE_CAM_PCLK;
  cfg.pin_vsync = SNE_CAM_VSYNC;
  cfg.pin_href = SNE_CAM_HREF;
  cfg.xclk_freq_hz = SNE_CAM_XCLK_HZ;
  cfg.pixel_format = fmt;
  cfg.frame_size = size;
  cfg.jpeg_quality = 12;
  cfg.fb_count = fbCount;
  cfg.fb_location = psramFound() ? CAMERA_FB_IN_PSRAM : CAMERA_FB_IN_DRAM;
  cfg.grab_mode = CAMERA_GRAB_WHEN_EMPTY;

  _fellBack = false;
  _err = (int)esp_camera_init(&cfg);
  if (_err == ESP_OK) {
    _fmt = fmt;
    _size = size;
    _ready = true;
    return true;
  }

  // Failed: try a GC2145 software reset (reg 0xfe bit 7) and retry the requested setting once.
  esp_camera_deinit();
  camSoftReset();
  delay(50);
  _err = (int)esp_camera_init(&cfg);
  if (_err == ESP_OK) { _fmt = fmt; _size = size; _ready = true; return true; }

  // Fallback: GC2145 has no JPEG engine - retry with YUV422 + VGA.
  esp_camera_deinit();
  delay(50);
  cfg.pixel_format = PIXFORMAT_YUV422;
  cfg.frame_size = FRAMESIZE_VGA;
  cfg.fb_count = 1;
  _err = (int)esp_camera_init(&cfg);
  _ready = (_err == ESP_OK);
  _fellBack = _ready;            // fallback used: format()/frameSize() show the real mode
  if (_ready) {
    _fmt = PIXFORMAT_YUV422;
    _size = FRAMESIZE_VGA;
  }
  return _ready;
}

bool SNE_Camera::alive() {
  if (!_ready) return false;
  camera_fb_t *fb = esp_camera_fb_get();      // really grab a frame; _ready alone can lie
  if (!fb) return false;
  esp_camera_fb_return(fb);
  return true;
}

camera_fb_t *SNE_Camera::capture() {
  if (!_ready) return nullptr;
  return esp_camera_fb_get();
}

void SNE_Camera::release(camera_fb_t *fb) {
  if (fb) esp_camera_fb_return(fb);
}

void SNE_Camera::end() {
  if (!_ready) return;
  esp_camera_deinit();
  _ready = false;
}

uint8_t *SNE_Camera::captureJpeg(size_t *outLen, uint8_t quality, uint16_t rotateDeg) {
  if (outLen) *outLen = 0;
  camera_fb_t *fb = capture();
  if (!fb) return nullptr;

  uint8_t *jpg = nullptr;
  size_t jlen = 0;

  if (fb->format == PIXFORMAT_JPEG) {
    jpg = (uint8_t *)malloc(fb->len);
    if (jpg) { memcpy(jpg, fb->buf, fb->len); jlen = fb->len; }
  } else if (fb->format == PIXFORMAT_YUV422) {
    const int W = fb->width, H = fb->height;
    const int outCap = 2 * 1024 * 1024;
    uint8_t *out = (uint8_t *)malloc(outCap);
    if (out) {
      // Feed YUYV (YCbYCr) straight to the encoder, no RGB565 conversion buffer
      const uint8_t *in = fb->buf;
      uint8_t *aligned = nullptr;
      if (((uintptr_t)in) & 15) {
        aligned = (uint8_t *)heap_caps_aligned_alloc(16, fb->len, MALLOC_CAP_SPIRAM);
        if (aligned) { memcpy(aligned, in, fb->len); in = aligned; }
      }
      jpeg_enc_config_t ec = DEFAULT_JPEG_ENC_CONFIG();
      ec.width = W; ec.height = H;
      ec.src_type = JPEG_PIXEL_FORMAT_YCbYCr;
      ec.subsampling = JPEG_SUBSAMPLE_420;
      ec.quality = quality;
      const uint16_t effRotate = (uint16_t)((rotateDeg + SNE_CAM_BASE_ROTATION) % 360u);   // relative to the current module
      if (effRotate == 90) ec.rotate = JPEG_ROTATE_90D;
      else if (effRotate == 180) ec.rotate = JPEG_ROTATE_180D;
      else if (effRotate == 270) ec.rotate = JPEG_ROTATE_270D;
      jpeg_enc_handle_t eh = nullptr;
      if (jpeg_enc_open(&ec, &eh) == JPEG_ERR_OK) {
        int outSize = 0;
        if (jpeg_enc_process(eh, in, fb->len, out, outCap, &outSize) == JPEG_ERR_OK && outSize > 0) {
          jpg = out;
          jlen = outSize;
        }
        jpeg_enc_close(eh);
      }
      if (aligned) free(aligned);
      if (jpg == nullptr) free(out);
    }
  }

  release(fb);
  if (outLen) *outLen = jlen;
  return jpg;
}

/* ---------------- microSD ---------------- */

static SNE_SD *s_owner = nullptr;   // /sdcard is process-wide; remember the current owner

bool SNE_SD::begin() {
  return begin(Config());
}

bool SNE_SD::begin(const Config &cfg) {
  // Compatibility: 1.0.x code used begin() as "re-read the card".
  // Mounted + card healthy -> succeed immediately (does not disturb open files).
  // Mounted but card unhealthy (swap / removal) -> re-mount.
  if (_mounted) {
    if (_card && sdmmc_get_status(_card) == ESP_OK) return true;
    end();
  }
  if (s_owner && s_owner != this) { _err = ESP_ERR_INVALID_STATE; return false; }
  _cfg = cfg;
  _err = ESP_FAIL;

  // Probe at maxFreq, step down on failure; set the card clock explicitly after mount.
  const uint32_t freqs[3] = {cfg.maxFreqKhz, 4000, 400};
  for (int i = 0; i < 3; i++) {
    if (!tryMount(freqs[i])) continue;
    esp_err_t clkErr = sdmmc_host_set_card_clk(1, cfg.maxFreqKhz);
    _err = (clkErr == ESP_OK) ? 0 : (int)clkErr;   // clock failure = slower card, still mounted
    _mounted = true;
    s_owner = this;
    return true;
  }
  return false;
}

bool SNE_SD::tryMount(uint32_t freqKhz) {
  sdmmc_host_t host = SDMMC_HOST_DEFAULT();
  host.max_freq_khz = freqKhz;
  host.flags = SDMMC_HOST_FLAG_1BIT;
  sdmmc_slot_config_t slot = SDMMC_SLOT_CONFIG_DEFAULT();
  slot.clk = (gpio_num_t)SNE_SD_CLK;
  slot.cmd = (gpio_num_t)SNE_SD_CMD;
  slot.d0 = (gpio_num_t)SNE_SD_D0;
  slot.width = 1;
  slot.flags |= SDMMC_SLOT_FLAG_INTERNAL_PULLUP;

  esp_vfs_fat_sdmmc_mount_config_t mc = {};
  mc.format_if_mount_failed = _cfg.formatOnFail;   // destructive: default false
  mc.max_files = _cfg.maxFiles;

  esp_err_t err = esp_vfs_fat_sdmmc_mount("/sdcard", &host, &slot, &mc, &_card);
  if (err != ESP_OK) {
    _card = nullptr;
    _err = (int)err;
    return false;
  }
  return true;
}

bool SNE_SD::remount() {
  end();
  return begin(_cfg);
}

void SNE_SD::end() {
  if (!_mounted) return;             // no-op when not mounted
  esp_vfs_fat_sdmmc_unmount();
  _card = nullptr;
  _mounted = false;
  if (s_owner == this) s_owner = nullptr;
}

uint64_t SNE_SD::sizeMB() {
  if (!_mounted) return 0;
  FATFS *fs = nullptr;
  DWORD freeClusters = 0;
  if (f_getfree("0:", &freeClusters, &fs) == FR_OK && fs) {
    uint64_t totalBytes = (uint64_t)(fs->n_fatent - 2) * fs->csize * 512ULL;
    return totalBytes / (1024ULL * 1024ULL);
  }
  return 0;
}