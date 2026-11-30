# SunFounder Nano ESP32 Extension

Arduino library for the SunFounder Nano ESP32 extension board: a 2.4" ST7789 TFT, a 24-pin FFC camera (GC2145 on this kit, also works with OV2640 / OV3660) and a microSD card in SDMMC 1-bit mode. Three begin() calls and you are ready - no pin tables, no MADCTL tuning.

Default configuration: **portrait 240x320 display**, **VGA 640x480 YUV422 camera**, photos saved as **JPEG in the same orientation as the preview**.

## Install

**Arduino Library Manager (recommended)**

1. Open Arduino IDE -> Sketch -> Include Library -> Manage Libraries
2. Search for **SunFounder Nano ESP32 Extension** and click Install
3. When prompted, install the dependencies: **Adafruit GFX Library**, **Adafruit ST7735 and ST7789 Library**, **esp_new_jpeg**

**Manual**

1. Download the repository as a ZIP
2. Arduino IDE -> Sketch -> Include Library -> Add .ZIP Library

Board: **Arduino Nano ESP32**, `Pin Numbering = By Arduino pin` (default).

## Quick start

```cpp
#include <SunFounder_NanoESP32_Extension.h>

SNE_Ext ext;

void setup() {
  ext.display.begin();    // display: orientation, inversion and MADCTL already calibrated
  // ext.display.begin(1); // or pick your own rotation: 0/1/2/3
  ext.camera.begin();     // camera: VGA 640x480 YUV422
  ext.sd.begin();         // microSD over SDMMC 1-bit

  ext.display.print("Hello SunFounder");
  camera_fb_t *fb = ext.camera.capture();
  if (fb) {
    ext.display.drawFrame(fb, 0, 0);   // YUV422 -> screen, auto scaled
    ext.camera.release(fb);
  }
}
```

## API

| Class / function | Description |
| --- | --- |
| `SunFounder_NanoESP32_Extension` | Entry point: `display` / `camera` / `sd` members |
| `SNE_Display` | Inherits `Adafruit_ST7789`, all GFX calls available; `begin(rotation)`, `setRotation(0..3)`, `drawFrame(fb,x,y,rot)`, `drawJpeg()`, `drawJpegFit()`, `drawRgb565()` |
| `SNE_Camera` | `begin(fmt, size, fbCount)`, `capture()`, `release()`, `captureJpeg(&len, quality, rotateDeg)`, `ready()`, `lastError()` |
| `SNE_SD` | `begin()`, `ready()`, `sizeMB()`, `open(path, mode)`, `close(f)` |
| `sfJpegDecodeRgb565()` / `sfJpegFree()` | Decode JPEG into a 16-byte aligned RGB565 buffer (esp_new_jpeg) |

## Examples

| Example | Content |
| --- | --- |
| `01_Display` | Display basics: text, colors, rectangles, circles, lines |
| `02_Camera` | Camera preview with frame rate on screen |
| `03_SD` | SD card: mount, capacity, directory listing, write/read |
| `04_DisplaySDImage` | Read `/photo.jpg` from SD, decode and show |
| `05_AllInOne` | Preview + BOOT button captures a JPEG to `/sdcard/photo.jpg` |
| `06_CameraWebStream` | WiFi MJPEG web stream (set your SSID/password) |
| `07_SelfTest` | Self test: press BOOT to cycle display / camera / SD / photo pages |
| `08_LVGL` | LVGL 9 demo: label updated by the BOOT key (requires the lvgl library) |

## Pinout (calibrated)

| Signal | Pin |
| --- | --- |
| TFT CS / DC / SCK / MOSI | D13 / A0 / A1 / B0 |
| SD (SDMMC 1-bit) | CLK=A3, CMD=A4, D0=A2 |
| Camera | XCLK=D7, PCLK=D10, VSYNC=D4, HREF=D5, SIOD=D2, SIOC=D3, D0-D7=D12,A6,A5,A7,D11,D9,D8,D6 |
| Qwiic | SDA=D2, SCL=D3 |
| BOOT button | B1 |

## Resolution support (GC2145 with the Arduino camera driver)

| Resolution | Result |
| --- | --- |
| VGA 640x480 / SVGA 800x600 / XGA 1024x768 / HD 1280x720 / SXGA 1280x1024 | Works |
| UXGA 1600x1200 | Not supported by the driver (init fails, `err=-1` on core 2.0.18, `0x106` on 3.3.10) |

Lower resolutions are windowed crops of the sensor, so VGA and SXGA show almost the same field of view - the difference is detail.

## LVGL

The library does not bundle LVGL, but it is easy to add:

1. Install **lvgl** (9.x) from Library Manager
2. Copy `lv_conf_template.h` from the lvgl library to `lvgl/lv_conf.h`, set the first `#if 0` to `#if 1`, and keep `LV_COLOR_DEPTH 16`
3. In your sketch: allocate a draw buffer in PSRAM, create a display with `lv_display_create()`, set `LV_COLOR_FORMAT_RGB565`, and flush with `ext.display.drawRgb565()`
4. Feed the tick with `lv_tick_set_cb([] { return millis(); })` and call `lv_timer_handler()` from `loop()`

See `examples/08_LVGL` for a complete example. A 240x60 line buffer (about 29 KB) is a good starting point at 27 MHz SPI.

## Notes

- The panel is BGR and needs inversion; the library applies the matching MADCTL per rotation.
- SPI runs at 27 MHz; 40 MHz caused occasional corrupted columns on some panels.
- `esp_new_jpeg` is a separate dependency (MIT). The camera driver and SDMMC/FATFS come from the ESP32 core.