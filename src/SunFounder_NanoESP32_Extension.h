/*
 * SunFounder Nano ESP32 Extension —— 一体化 Arduino 库
 * 一块板搞定：2.4 寸 TFT 屏（ST7789）+ 摄像头（OV2640/OV3660/GC2145）+ microSD（SDMMC 1-bit）
 * 内含 esp_new_jpeg（Espressif，MIT）用于 JPEG 解码
 *
 * 用法：
 *   SNE_Ext ext;
 *   ext.display.begin();   // 初始化屏幕
 *   ext.camera.begin();    // 初始化摄像头（默认 QVGA JPEG）
 *   ext.sd.begin();        // 初始化 SD 卡（SDMMC 1-bit）
 *   ext.display.print("Hello");   // display 就是 Adafruit_ST7789，GFX 函数都能用
 *
 * 注意：Arduino IDE 开发板选 Arduino Nano ESP32，Pin Numbering = By Arduino pin
 * 作者：SunFounder / MIT License（内置 esp_new_jpeg 版权归 Espressif，见 third_party）
 */
#ifndef SUNFOUNDER_NANOESP32_EXTENSION_H
#define SUNFOUNDER_NANOESP32_EXTENSION_H

#include <Arduino.h>
#include <SPI.h>
#include <SD_MMC.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ST7789.h>
#include "esp_camera.h"
#include "esp_jpeg_dec.h"
#include "esp_jpeg_enc.h"

/* ---------------- 引脚定义（已按实物校准） ---------------- */
// 注意：TFT 用 Arduino 引脚号（Adafruit/SPI 会做重映射）；摄像头和 SD 由 ESP-IDF 驱动直接吃 GPIO 号，必须写 GPIO。
#define SNE_TFT_CS          D13        // Arduino 引脚 13
#define SNE_TFT_DC          A0         // 17
#define SNE_TFT_SCK         A1         // 18
#define SNE_TFT_MOSI        14         // B0 = GPIO46
#define SNE_TFT_RST         -1
#define SNE_TFT_WIDTH       240
#define SNE_TFT_HEIGHT      320
#define SNE_TFT_SPEED       27000000UL   // 27MHz：40MHz 下部分屏会出现右边缘丢数据/花条
#define SNE_TFT_ROTATION    0            // 默认屏幕方向：0/1/2/3（本套件装配方向用 0）
#define SNE_TFT_INVERT      true
#define SNE_TFT_MADCTL_VAL  0xA0

// SD 卡（SDMMC 1-bit）：GPIO 号
#define SNE_SD_CLK          4          // A3
#define SNE_SD_CMD          11         // A4
#define SNE_SD_D0           3          // A2

// 摄像头（24P FFC）：GPIO 号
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

#define SNE_QWIIC_SDA       5          // D2（GPIO5）
#define SNE_QWIIC_SCL       6          // D3（GPIO6）
#define SNE_BUTTON_BOOT     15         // B1 = GPIO0（Arduino 引脚 15）

/* ---------------- 屏幕 ---------------- */
class SNE_Display : public Adafruit_ST7789 {
 public:
  SNE_Display() : Adafruit_ST7789(&bus(), SNE_TFT_CS, SNE_TFT_DC, SNE_TFT_RST) {}
  // 专用 FSPI 实例（不要用全局 SPI：Nano ESP32 上实测会点不亮）
  static SPIClass &bus() {
    static SPIClass instance(FSPI);
    return instance;
  }
  // 初始化屏幕：SPI 引脚、ST7789、10MHz、横屏、反色、MADCTL=0xA0
  // rotation: 0/1/2/3，默认用库内标定值
  bool begin(uint8_t rotation = SNE_TFT_ROTATION);
  // 屏幕方向：0=0°, 1=90°, 2=180°, 3=270°（物理旋转屏幕后调这个）
  void setRotation(uint8_t r);   // 同时写入对应的 MADCTL（本屏为 BGR 排布）
  // 把一段 JPEG 解码成 RGB565 并画到屏上（左上角起，整幅）
  bool drawJpeg(const uint8_t *jpeg, size_t len, int16_t x = 0, int16_t y = 0);
  // 直接显示一帧摄像头画面（自动识别 JPEG / YUV422，后者会转 RGB565）
  // rot: 0=原样, 90=逆时针90°, 270=顺时针90°（只转图像，文字不转）
  bool drawFrame(camera_fb_t *fb, int16_t x = 0, int16_t y = 0, uint16_t rot = 0);
  // 解码 JPEG 并按屏幕宽度缩放显示（保持比例，居中区域）
  bool drawJpegFit(const uint8_t *jpeg, size_t len, int16_t x = 0, int16_t y = 0, uint16_t maxW = 0, uint16_t maxH = 0);
  // 画 RGB565 缓冲区（宽高由参数给出）
  void drawRgb565(const uint16_t *buf, int16_t w, int16_t h, int16_t x = 0, int16_t y = 0);
};

/* ---------------- 摄像头 ---------------- */
class SNE_Camera {
 public:
  // 初始化（默认 QVGA + JPEG）；失败返回 false，可用 lastError() 看错误码
  // 默认 YUV422 + VGA（GC2145/OV3660 通用）；需要 JPEG 时显式传 PIXFORMAT_JPEG
  bool begin(pixformat_t fmt = PIXFORMAT_YUV422, framesize_t size = FRAMESIZE_VGA, int fbCount = 1);
  camera_fb_t *capture();                 // 取一帧（用完要 release）
  // 取一帧并输出 JPEG 字节（YUV422 会自动编码；返回的缓冲用 free() 释放；失败返回 nullptr）
  // 拍一张高分辨率照片并编码为 JPEG（会临时切到 UXGA，拍完恢复预览分辨率）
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

/* ---------------- SD 卡 ---------------- */
class SNE_SD {
 public:
  // SDMMC 1-bit 挂载（ESP-IDF 原生挂载，带内部上拉；Arduino SD_MMC 缺少该标志）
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

/* ---------------- 整套 ---------------- */
class SNE_Ext {
 public:
  SNE_Display display;
  SNE_Camera camera;
  SNE_SD sd;
};

// JPEG 工具：解码到 16 字节对齐的 RGB565 缓冲（调用方用 freeJpegBuffer 释放）
bool sfJpegDecodeRgb565(const uint8_t *jpeg, size_t len, uint8_t **outBuf, int *outW, int *outH, int *outLen);
void sfJpegFree(uint8_t *buf);

#endif // SUNFOUNDER_NANOESP32_EXTENSION_H