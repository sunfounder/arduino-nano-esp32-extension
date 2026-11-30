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
  bool begin(uint8_t rotation = SNE_TFT_ROTATION);
  // Rotation and matching MADCTL (this panel is BGR)
  void setRotation(uint8_t r);
  // Decode a JPEG and draw it at (x, y)
  bool drawJpeg(const uint8_t *jpeg, size_t len, int16_t x = 0, int16_t y = 0);
  // Draw one camera frame (JPEG or YUV422, the latter is converted to RGB565)
  // rot: 0 = none, 90 = 90 deg counter-clockwise, 270 = 90 deg clockwise (image only)
  bool drawFrame(camera_fb_t *fb, int16_t x = 0, int16_t y = 0, uint16_t rot = 0);
  // Decode a JPEG and scale it into the screen (keeps aspect ratio)
  bool drawJpegFit(const uint8_t *jpeg, size_t len, int16_t x = 0, int16_t y = 0, uint16_t maxW = 0, uint16_t maxH = 0);
  // Draw an RGB565 buffer
  void drawRgb565(const uint16_t *buf, int16_t w, int16_t h, int16_t x = 0, int16_t y = 0);
};

/* ---------------- Camera ---------------- */
class SNE_Camera {
 public:
  // Default: YUV422 + VGA. Pass PIXFORMAT_JPEG explicitly for JPEG sensors.
  bool begin(pixformat_t fmt = PIXFORMAT_YUV422, framesize_t size = FRAMESIZE_VGA, int fbCount = 1);
  camera_fb_t *capture();                 // grab one frame (call release when done)
  // Grab one frame and return JPEG bytes (YUV422 is encoded on the fly; free() the buffer)
  // rotateDeg: 0/90/180/270, applied by the encoder
  uint8_t *captureJpeg(size_t *outLen, uint8_t quality = 60, uint16_t rotateDeg = 0);
  void release(camera_fb_t *fb);
  bool ready() const { return _ready; }
  int lastError() const { return _err; }
  pixformat_t format() const { return _fmt; }
  framesize_t frameSize() const { return _size; }

 private:
  bool _ready = false;
  int _err = 0;
  pixformat_t _fmt = PIXFORMAT_JPEG;
  framesize_t _size = FRAMESIZE_QVGA;
};

/* ---------------- microSD ---------------- */
class SNE_SD {
 public:
  // SDMMC 1-bit mount via ESP-IDF (with internal pull-ups; Arduino SD_MMC lacks that flag)
  bool begin();
  bool ready() const { return _ready; }
  bool formatOnFail(bool enable) { _format = enable; return _format; }
  uint64_t sizeMB();
  FILE *open(const char *path, const char *mode) { return fopen(path, mode); }
  void close(FILE *f) { if (f) fclose(f); }

 private:
  bool _ready = false;
  bool _format = false;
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