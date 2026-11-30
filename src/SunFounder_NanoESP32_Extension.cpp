#include "SunFounder_NanoESP32_Extension.h"
#include <esp32-hal-psram.h>
#include "driver/sdmmc_host.h"
#include "sdmmc_cmd.h"
#include "esp_vfs_fat.h"

/* ---------------- 屏幕 ---------------- */

void SNE_Display::setRotation(uint8_t r) {
  // 本屏为 BGR 排布：MADCTL 用标准表，不带 RGB 位（bit3=0）
  static const uint8_t madctlTab[4] = {0x00, 0x60, 0xC0, 0xA0};
  Adafruit_ST7789::setRotation(r & 3);
  uint8_t madctl = madctlTab[r & 3];
  sendCommand(ST77XX_MADCTL, &madctl, 1);
}

bool SNE_Display::begin(uint8_t rotation) {
  bus().begin(SNE_TFT_SCK, -1, SNE_TFT_MOSI, SNE_TFT_CS);
  init(SNE_TFT_WIDTH, SNE_TFT_HEIGHT);
  setSPISpeed(SNE_TFT_SPEED);
  invertDisplay(SNE_TFT_INVERT);
  setRotation(rotation);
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
  const uint32_t need = dw * dh;
  static size_t dstCap = 0;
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
bool SNE_Display::drawFrame(camera_fb_t *fb, int16_t ox, int16_t oy, uint16_t rot) {
  if (!fb || !fb->buf || fb->len == 0) return false;
  if (fb->format == PIXFORMAT_JPEG) return drawJpeg(fb->buf, fb->len, ox, oy);
  if (fb->format != PIXFORMAT_YUV422) return false;

  const int SW = fb->width, SH = fb->height;
  const int W = width(), H = height();
  static uint16_t *rgb = nullptr;
  static size_t rgbCap = 0;
  const size_t need = (size_t)W * H * 2;
  if (!rgb || rgbCap < need) { if (rgb) free(rgb); rgb = (uint16_t *)ps_malloc(need); rgbCap = need; }
  if (!rgb) return false;

  const bool swap = (rot == 90 || rot == 270);
  const int rw = swap ? SH : SW;    // 旋转后的图像尺寸
  const int rh = swap ? SW : SH;
  const float k = (rw * H <= rh * W) ? (float)H / rh : (float)W / rw;
  const int dw = (int)(rw * k), dh = (int)(rh * k);
  const int x0 = (W - dw) / 2, y0 = (H - dh) / 2;
  memset(rgb, 0, (size_t)W * H * 2);
  const uint8_t *src = fb->buf;

  for (int dy = 0; dy < dh; dy++) {
    int ey = (int)(dy / k);
    uint16_t *drow = rgb + (size_t)(y0 + dy) * W + x0;
    for (int dx = 0; dx < dw; dx++) {
      int ex = (int)(dx / k);
      int sx, sy;
      if (rot == 90)      { sx = SW - 1 - ey; sy = ex; }        // 逆时针 90
      else if (rot == 270) { sx = ey; sy = SH - 1 - ex; }       // 顺时针 90
      else if (rot == 180) { sx = SW - 1 - ex; sy = SH - 1 - ey; } // 180
      else                 { sx = ex; sy = ey; }      if (sx < 0) sx = 0; if (sx >= SW) sx = SW - 1;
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
/* ---------------- JPEG 解码（esp_new_jpeg） ---------------- */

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

/* ---------------- 摄像头 ---------------- */

bool SNE_Camera::begin(pixformat_t fmt, framesize_t size, int fbCount) {
  if (_ready) {
    esp_camera_deinit();
    _ready = false;
  }
  camera_config_t cfg = {};
  cfg.ledc_channel = LEDC_CHANNEL_0;
  cfg.ledc_timer = LEDC_TIMER_0;
  cfg.pin_pwdn = -1;
  cfg.pin_reset = -1;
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
  cfg.xclk_freq_hz = 20000000;
  cfg.pixel_format = fmt;
  cfg.frame_size = size;
  cfg.jpeg_quality = 12;
  cfg.fb_count = fbCount;
  cfg.fb_location = psramFound() ? CAMERA_FB_IN_PSRAM : CAMERA_FB_IN_DRAM;
  cfg.grab_mode = CAMERA_GRAB_WHEN_EMPTY;
  _fmt = fmt;
  _size = size;
  _err = (int)esp_camera_init(&cfg);
  if (_err == ESP_OK) {
    _ready = true;
    return true;
  }

  // 回退：GC2145 不支持 JPEG，自动改用 YUV422 + VGA + 双缓冲
  esp_camera_deinit();
  delay(50);
  camera_config_t fb = {};
  fb.ledc_channel = LEDC_CHANNEL_0;
  fb.ledc_timer = LEDC_TIMER_0;
  fb.pin_pwdn = SNE_CAM_PWDN;
  fb.pin_reset = SNE_CAM_RESET;
  fb.pin_xclk = SNE_CAM_XCLK;
  fb.pin_sccb_sda = SNE_CAM_SIOD;
  fb.pin_sccb_scl = SNE_CAM_SIOC;
  fb.pin_d0 = SNE_CAM_D0;
  fb.pin_d1 = SNE_CAM_D1;
  fb.pin_d2 = SNE_CAM_D2;
  fb.pin_d3 = SNE_CAM_D3;
  fb.pin_d4 = SNE_CAM_D4;
  fb.pin_d5 = SNE_CAM_D5;
  fb.pin_d6 = SNE_CAM_D6;
  fb.pin_d7 = SNE_CAM_D7;
  fb.pin_pclk = SNE_CAM_PCLK;
  fb.pin_vsync = SNE_CAM_VSYNC;
  fb.pin_href = SNE_CAM_HREF;
  fb.xclk_freq_hz = 20000000;
  fb.pixel_format = PIXFORMAT_YUV422;
  fb.frame_size = FRAMESIZE_VGA;
  fb.fb_count = 2;
  fb.fb_location = CAMERA_FB_IN_PSRAM;
  fb.grab_mode = CAMERA_GRAB_WHEN_EMPTY;
  _err = (int)esp_camera_init(&fb);
  _ready = (_err == ESP_OK);
  if (_ready) {
    _fmt = PIXFORMAT_YUV422;
    _size = FRAMESIZE_VGA;
  }
  return _ready;
}

camera_fb_t *SNE_Camera::capture() {
  if (!_ready) return nullptr;
  return esp_camera_fb_get();
}

void SNE_Camera::release(camera_fb_t *fb) {
  if (fb) esp_camera_fb_return(fb);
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
      // 直接用 YUYV(YCbYCr) 输入，省掉 RGB565 转换缓冲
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
      if (rotateDeg == 90) ec.rotate = JPEG_ROTATE_90D;
      else if (rotateDeg == 180) ec.rotate = JPEG_ROTATE_180D;
      else if (rotateDeg == 270) ec.rotate = JPEG_ROTATE_270D;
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
/* ---------------- SD 卡 ---------------- */

static sdmmc_card_t *s_card = nullptr;

bool SNE_SD::begin() {
  if (_ready) return true;
  const uint32_t freqs[] = {400, 4000, 10000};
  for (int i = 0; i < 3; i++) {
    sdmmc_host_t host = SDMMC_HOST_DEFAULT();
    host.max_freq_khz = freqs[i];
    host.flags = SDMMC_HOST_FLAG_1BIT;
    sdmmc_slot_config_t slot = SDMMC_SLOT_CONFIG_DEFAULT();
    slot.clk = (gpio_num_t)SNE_SD_CLK;
    slot.cmd = (gpio_num_t)SNE_SD_CMD;
    slot.d0 = (gpio_num_t)SNE_SD_D0;
    slot.width = 1;
    slot.flags |= SDMMC_SLOT_FLAG_INTERNAL_PULLUP;
    esp_vfs_fat_sdmmc_mount_config_t mc = {};
    mc.format_if_mount_failed = _format;
    mc.max_files = 4;
    esp_err_t err = esp_vfs_fat_sdmmc_mount("/sdcard", &host, &slot, &mc, &s_card);
    if (err == ESP_OK) { _ready = true; return true; }
    s_card = nullptr;
  }
  return false;
}

uint64_t SNE_SD::sizeMB() {
  if (!_ready) return 0;
  FATFS *fs = nullptr;
  DWORD freeClusters = 0;
  if (f_getfree("0:", &freeClusters, &fs) == FR_OK && fs) {
    uint64_t totalBytes = (uint64_t)(fs->n_fatent - 2) * fs->csize * 512ULL;
    return totalBytes / (1024ULL * 1024ULL);
  }
  return 0;
}