# SunFounder Nano ESP32 Extension（Arduino 库）

以 **Nano ESP32 扩展板**为主体的板级库：2.4 寸 TFT 屏（ST7789）+ 摄像头（GC2145，本套件）/ OV2640 / OV3660 + microSD（SDMMC 1-bit）。三步初始化，不用记引脚、不用调 MADCTL。

默认配置：**屏幕竖屏 240×320（rotation=2）**、**摄像头 VGA 640×480 + YUV422**、拍照存 **JPEG**（与预览同方向）。

## 安装

1. 装依赖（Arduino IDE → 库管理器）：**Adafruit GFX Library**、**Adafruit ST7735 and ST7789 Library**、**esp_new_jpeg**（JPEG 编解码，本库不内置）
2. 装本库：Arduino IDE → 项目 → 加载库 → 添加 .ZIP 库（或把 `SunFounder_NanoESP32_Extension` 放进 `libraries`）

开发板：**Arduino Nano ESP32**，`Pin Numbering = By Arduino pin`（默认，不要改成 By GPIO number）。

## 快速开始

```cpp
#include <SunFounder_NanoESP32_Extension.h>

SNE_Ext ext;

void setup() {
  ext.display.begin();    // 屏幕：方向/反色/MADCTL 都已标定；换方向传 0/1/2/3
  // ext.display.begin(1);   // 想自己定方向就这样
  ext.camera.begin();     // 摄像头：默认 VGA 640x480 + YUV422
  ext.sd.begin();         // SD 卡：SDMMC 1-bit

  ext.display.print("Hello SunFounder");      // display 就是 Adafruit_ST7789
  camera_fb_t *fb = ext.camera.capture();      // 拍一张
  if (fb) {
    ext.display.drawFrame(fb, 0, 0);           // YUV422 直接上屏（自动缩放）
    ext.camera.release(fb);
  }
}
```

## API

| 类 / 函数 | 说明 |
| --- | --- |
| `SunFounder_NanoESP32_Extension` | 总入口：`display` / `camera` / `sd` 三个成员 |
| `SNE_Display` | 继承 `Adafruit_ST7789`，GFX 函数全部可用；`begin(rotation=标定值)`、`setRotation(0..3)`、`drawFrame(fb,x,y,rot)`、`drawJpeg()`、`drawJpegFit()`、`drawRgb565()` |
| `SNE_Camera` | `begin(fmt, size, fbCount)`、`capture()`、`release()`、`captureJpeg(&len, quality, rotateDeg)`、`ready()`、`lastError()` |
| `SNE_SD` | `begin(formatOnFail)`、`fs()`、`sizeMB()`、`ready()` |
| `sfJpegDecodeRgb565()` / `sfJpegFree()` | 把 JPEG 解码成 16 字节对齐的 RGB565 缓冲（底层 esp_new_jpeg） |

## 示例（`examples/`）

| 示例 | 内容 |
| --- | --- |
| `01_Display` | 屏幕完整用法：初始化、文字、颜色、方块、圆、线、矩形框 |
| `02_Camera` | 摄像头完整用法：初始化、连续取帧、JPEG 解码上屏、显示帧率 |
| `03_SD` | SD 卡完整用法：挂载、容量、列目录、写入/读取文件 |
| `04_DisplaySDImage` | 从 SD 卡读 `/photo.jpg` → JPEG 解码 → 上屏（应用层示例） |
| `05_AllInOne` | 整合用法：屏幕 + 摄像头 + SD 一起跑，拍照 → 上屏 → 存 `/photo.jpg`，BOOT 键重拍 |
| `06_CameraWebStream` | 摄像头 HTTP 图传：连 WiFi，浏览器打开板子 IP 看实时 MJPEG 画面 |

## 引脚（已校准）

| 信号 | 引脚 |
| --- | --- |
| TFT CS / DC / SCK / MOSI | D13 / A0 / A1 / B0 |
| SD（SDMMC 1-bit） | CLK=A3、CMD=A4、D0=A2 |
| 摄像头 | XCLK=D7、PCLK=D10、VSYNC=D4、HREF=D5、SIOD=D2、SIOC=D3、D0~D7=D12,A6,A5,A7,D11,D9,D8,D6 |
| Qwiic | SDA=D2、SCL=D3 |
| BOOT 按键 | B1 |

## 分辨率支持（GC2145 + Arduino 相机库实测）

| 分辨率 | 结果 |
| --- | --- |
| VGA 640×480 / SVGA 800×600 / XGA 1024×768 / HD 1280×720 / SXGA 1280×1024 | ✅ 可用 |
| UXGA 1600×1200 | ❌ 初始化失败（Arduino 2.0.18 `err=-1`；3.3.10 `0x106`），全视野 200 万像素需自研驱动或换模块 |

低分辨率是传感器**窗口裁切**（subsample 表只有 1/1 才全视野），所以 VGA 与 SXGA 视野基本相同，差别在清晰度。

## 依赖说明

- `esp_new_jpeg`：Espressif 的 JPEG 编解码库（MIT），单独安装，本库把它当依赖，不重复打包
- 摄像头驱动 / SDMMC / FATFS：由 ESP32 板卡包提供
- 屏幕是 BGR 排布且需要反色：`MADCTL=0xA0`、`invertDisplay(true)` 已按实物校准；板上丝印表格是旧版，以本库为准