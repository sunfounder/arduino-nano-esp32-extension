/*
 * SunFounder Nano ESP32 Extension - all-in-one Arduino library
 * One board: 2.4 inch ST7789 TFT + camera (GC2145 on this kit, OV2640/OV3660 compatible)
 * + microSD in SDMMC 1-bit mode. JPEG encode/decode uses esp_new_jpeg (Espressif, MIT).
 *
 * Usage:
 *   SNE_Ext ext;
 *   ext.display.begin();   // display
 *   ext.camera.begin();    // camera (YUV422, VGA by default)
 *   ext.sd.begin();        // microSD
 *   ext.display.print("Hello");   // display is an Adafruit_ST7789, all GFX calls work
 *
 * Board: Arduino Nano ESP32, Pin Numbering = By Arduino pin
 * Author: SunFounder / MIT License
 */
#ifndef SUNFOUNDER_NANOESP32_EXTENSION_H
#define SUNFOUNDER_NANOESP32_EXTENSION_H

#include <Arduino.h>
#include <SPI.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ST7789.h>
#include "esp_camera.h"
#include "esp_jpeg_dec.h"
#include "esp_jpeg_enc.h"
#include "sdmmc_cmd.h"   // sdmmc_card_t held by SNE_SD

/* ---------------- Pin map (calibrated on the real board) ---------------- */
// TFT uses Arduino pin numbers (Adafruit/SPI remap them); camera and SD use raw GPIO numbers.
#define SNE_TFT_CS          D13        // Arduino pin 13
#define SNE_TFT_DC          A0
#define SNE_TFT_SCK         A1
#define SNE_TFT_MOSI        14         // B0 = GPIO46
#define SNE_TFT_RST         -1
#define SNE_TFT_WIDTH       240
#define SNE_TFT_HEIGHT      320
#define SNE_TFT_SPEED       27000000UL   // 27 MHz: 40 MHz caused corrupted columns on some panels
#define SNE_TFT_ROTATION    0            // default orientation: 0/1/2/3
#define SNE_TFT_INVERT      true
#define SNE_TFT_MADCTL_VAL  0xA0

// microSD (SDMMC 1-bit): GPIO numbers
#define SNE_SD_CLK          4          // A3
#define SNE_SD_CMD          11         // A4
#define SNE_SD_D0           3          // A2

// Camera (24-pin FFC): GPIO numbers
#ifndef SNE_CAM_XCLK_HZ
// 20 MHz: clean GC2145 frames from QVGA through SXGA on the 2026-12-25 test.
// At 16 MHz the ESP32-S3 PSRAM direct-capture path produced striped/corrupted
// images on non-VGA modes; UXGA hangs at 20 MHz (do not use).
// Compiled into the library .cpp: a #define in your sketch does not change this clock.
#define SNE_CAM_XCLK_HZ     20000000
#endif

// Current GC2145 module sits 180 deg from the previous orientation. Rotation arguments are
// relative to this module: 0 = upright (this offset is applied internally by drawFrame/captureJpeg).
#define SNE_CAM_BASE_ROTATION 180

#define SNE_CAM_PWDN        -1
#define SNE_CAM_RESET       -1
#define SNE_CAM_XCLK        10         // D7
#define SNE_CAM_PCLK        21         // D10
#define SNE_CAM_VSYNC       7          // D4
#define SNE_CAM_HREF        8          // D5
#define SNE_CAM_SIOD        5          // D2
#define SNE_CAM_SIOC        6          // D3
#define SNE_CAM_D0          47         // D12
#define SNE_CAM_D1          13         // A6
#define SNE_CAM_D2          12         // A5
#define SNE_CAM_D3          14         // A7
#define SNE_CAM_D4          38         // D11
#define SNE_CAM_D5          18         // D9
#define SNE_CAM_D6          17         // D8
#define SNE_CAM_D7          9          // D6

#define SNE_QWIIC_SDA       5          // D2
#define SNE_QWIIC_SCL       6          // D3
#define SNE_BUTTON_BOOT     15         // B1 = GPIO0
#define SNE_FLIP_H          1          // drawFrame flip bit: mirror horizontally
#define SNE_FLIP_V          2          // drawFrame flip bit: mirror vertically

// Colour helpers. The panel takes 16-bit RGB565 (5 red / 6 green / 5 blue).
//   SNE_RGB565(0xFF, 0x80, 0x00)  and  SNE_HEX565(0xFF8000)  both give 0xFC00 (orange).
#define SNE_RGB565(r, g, b) \
  ((uint16_t)(((((uint16_t)(r)) & 0xF8u) << 8) | ((((uint16_t)(g)) & 0xFCu) << 3) | ((((uint16_t)(b)) & 0xFFu) >> 3)))
#define SNE_HEX565(rgb) \
  ((uint16_t)(((((rgb) >> 16) & 0xF8u) << 8) | ((((rgb) >> 8) & 0xFCu) << 3) | (((rgb) & 0xFFu) >> 3)))

/* ---------------- Display ---------------- */
class SNE_Display : public Adafruit_ST7789 {
 public:
  SNE_Display() : Adafruit_ST7789(&bus(), SNE_TFT_CS, SNE_TFT_DC, SNE_TFT_RST) {}
  // Dedicated FSPI instance (the global SPI instance does not drive this panel)
  static SPIClass &bus() {
    static SPIClass instance(FSPI);
    return instance;
  }
  // rotation: 0/1/2/3, defaults to the calibrated value
  // Turns the panel on and clears it to black (no separate fillScreen needed).
  bool begin(uint8_t rotation = SNE_TFT_ROTATION);
  // Rotation and matching MADCTL (this panel is BGR)
  void setRotation(uint8_t r);
  // Decode a JPEG and draw it at (x, y)
  bool drawJpeg(const uint8_t *jpeg, size_t len, int16_t x = 0, int16_t y = 0);
  // Draw one camera frame (JPEG or YUV422, the latter is converted to RGB565)
  // rot: 0 = upright/default, 90 = 90 deg counter-clockwise, 180 = 180 deg, 270 = 90 deg clockwise.
  // Rotation is relative to the current module orientation (SNE_CAM_BASE_ROTATION is added internally).
  // YUV422 image only. flip: SNE_FLIP_H mirrors horizontally, SNE_FLIP_V vertically (combine with |)
  bool drawFrame(camera_fb_t *fb, int16_t x = 0, int16_t y = 0, uint16_t rot = 0, uint8_t flip = 0);
  // Decode a JPEG and scale it into the screen (keeps aspect ratio)
  bool drawJpegFit(const uint8_t *jpeg, size_t len, int16_t x = 0, int16_t y = 0, uint16_t maxW = 0, uint16_t maxH = 0);
  // Draw an RGB565 buffer
  void drawRgb565(const uint16_t *buf, int16_t w, int16_t h, int16_t x = 0, int16_t y = 0);

  // One-line message near the bottom centre, e.g. an error after a failed init.
  // Blocks for hold_ms, then paints the box black (set clearAfter=false to keep it).
  // The box is drawn over the current content: in a preview loop the next frame redraws it.
  // Not for ISR use; ~hold_ms + a few ms.
  void toast(const char *msg, uint16_t color = ST77XX_WHITE, uint16_t hold_ms = 1200, bool clearAfter = true);
  // printf-style shortcut (96-byte buffer, truncated).
  void toastf(const char *fmt, ...);

  // Terminal-style log: each call adds one line below the previous one (text size 2).
  // Up to SNE_LOG_LINES lines are kept in memory. When the screen is full the oldest
  // line drops off the top: the remaining lines are redrawn one row higher (scroll),
  // so the newest line always has its predecessor visible above it.
  // Lines are cut at SNE_LOG_COLS-1 characters (240 px / 12 px per char at size 2).
  void logLine(const char *msg, uint16_t color = ST77XX_WHITE);
  void logf(const char *fmt, ...);       // printf-style shortcut (96-byte buffer, truncated)
  void logClear();                        // clear the screen and the stored lines

 private:
  static const uint8_t SNE_LOG_LINES = 16;   // 16 x 20 px = 320 px = the whole portrait screen
  static const uint8_t SNE_LOG_COLS = 20;    // 19 characters + terminator
  char _logText[SNE_LOG_LINES][SNE_LOG_COLS] = {};
  uint16_t _logColor[SNE_LOG_LINES] = {};
  uint8_t _logCount = 0;                     // how many lines are stored right now
  void logRedraw();
};

/* ---------------- Camera ---------------- */
class SNE_Camera {
 public:
  // Default YUV422 + VGA. Pass PIXFORMAT_JPEG for sensors with a JPEG engine.
  // Contract:
  //   - Idempotent: same fmt/size does not re-initialise (this board has no PWDN/RESET wired;
  //     repeated deinit/init kills SCCB and needs a power cycle). Returns alive(), i.e.
  //     "can really deliver a frame now", not just "was initialised".
  //   - force = true rebuilds (end() + begin()); use it after a failure, not in a loop.
  //   - Timing: first init ~300 ms (SCCB probe); wait 50 ms after end() before rebuilding.
  //   - On failure lastError() returns the raw esp_err_t (261 = ESP_ERR_NOT_FOUND, no SCCB ACK).
  bool begin(pixformat_t fmt = PIXFORMAT_YUV422, framesize_t size = FRAMESIZE_VGA,
             int fbCount = 1, bool force = false);
  // Grab one frame and return it: "is it really streaming now" (~30-130 ms; not for tight loops).
  bool alive();
  camera_fb_t *capture();                 // grab one frame (call release when done)
  // Grab one frame and return JPEG bytes (YUV422 encoded on the fly; free() when done).
  // rotateDeg: 0/90/180/270, relative to the current module orientation (0 = upright/default).
  uint8_t *captureJpeg(size_t *outLen, uint8_t quality = 60, uint16_t rotateDeg = 0);
  void release(camera_fb_t *fb);
  // Stop streaming and release the camera. Required before an IDE upload: USB DFU times out otherwise.
  void end();
  bool ready() const { return _ready; }   // "was initialised"; use alive() to test usability
  // true when begin() fell back to YUV422+VGA because the requested mode was refused
  // (e.g. PIXFORMAT_JPEG on GC2145, which has no JPEG engine). Check format() to see
  // what is actually running.
  bool fellBack() const { return _fellBack; }
  int lastError() const { return _err; }
  pixformat_t format() const { return _fmt; }
  framesize_t frameSize() const { return _size; }

 private:
  bool _ready = false;
  bool _fellBack = false;
  int _err = 0;
  pixformat_t _fmt = PIXFORMAT_JPEG;
  framesize_t _size = FRAMESIZE_QVGA;
};

/* ---------------- microSD ---------------- */
class SNE_SD {
 public:
  struct Config {
    uint32_t maxFreqKhz   = 10000;  // card clock set after mount; probe starts here and steps down on failure
    int      maxFiles     = 4;
    bool     formatOnFail = false;  // destructive: opt-in only
  };

  // Contract:
  //   - Idempotent while the mounted card is healthy: never unmounts a FS in use.
  //     If the card stops responding (swap / removal) it re-mounts, so 1.0.x code that
  //     used begin() as "re-read the card" keeps working. Explicit remount() is still preferred.
  //   - Mount ~70 ms. Card clock is raised to maxFreqKhz after mount; if that fails it stays slower (still mounted).
  //   - Failure reason in lastError() (raw esp_err_t), never swallowed.
  //   - Limitation: the VFS mount point /sdcard is process-wide; one SNE_SD instance only.
  bool begin();
  bool begin(const Config &cfg);
  bool remount();                   // end() + begin(last cfg); call after hot swap
  void end();                       // unmounts only what this instance mounted; no-op otherwise
  bool mounted() const { return _mounted; }
  bool ready() const { return _mounted; }        // legacy alias of mounted()
  int  lastError() const { return _err; }
  const Config &config() const { return _cfg; }
  bool formatOnFail(bool enable) { _cfg.formatOnFail = enable; return _cfg.formatOnFail; }
  uint64_t sizeMB();
  FILE *open(const char *path, const char *mode) { return fopen(path, mode); }
  void close(FILE *f) { if (f) fclose(f); }

 private:
  bool tryMount(uint32_t freqKhz);
  bool _mounted = false;
  int  _err = 0;
  Config _cfg;
  sdmmc_card_t *_card = nullptr;    // needs sdmmc_cmd.h; kept here instead of a global static
};

/* ---------------- All-in-one ---------------- */
class SNE_Ext {
 public:
  SNE_Display display;
  SNE_Camera camera;
  SNE_SD sd;
};

// JPEG helpers: decode into a 16-byte aligned RGB565 buffer (free with sfJpegFree)
bool sfJpegDecodeRgb565(const uint8_t *jpeg, size_t len, uint8_t **outBuf, int *outW, int *outH, int *outLen);
void sfJpegFree(uint8_t *buf);

#endif // SUNFOUNDER_NANOESP32_EXTENSION_H