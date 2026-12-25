# SunFounder Nano ESP32 Extension

Arduino library for the SunFounder Nano ESP32 extension board: a 2.4" ST7789 TFT, a 24-pin FFC camera (GC2145 on this kit, also works with OV2640 / OV3660) and a microSD card in SDMMC 1-bit mode. Three begin() calls and you are ready - no pin tables, no MADCTL tuning.

Default configuration: **portrait 240x320 display**, **VGA 640x480 YUV422 camera**. Camera rotation arguments are **relative to the current GC2145 module**: `0` means upright/default, and 90/180/270 add rotation from there. The module is mounted 180° from the previous orientation; `drawFrame()` and `captureJpeg()` apply that base orientation internally.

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
    ext.display.drawFrame(fb, 0, 0);   // YUV422 -> screen, auto scaled; rot 0 = upright default
    ext.camera.release(fb);
  }
}
```

## API

| Class / function | Description |
| --- | --- |
| `SunFounder_NanoESP32_Extension` | Entry point: `display` / `camera` / `sd` members |
| `SNE_Display` | Inherits `Adafruit_ST7789`, all GFX calls available; `begin(rotation)`, `setRotation(0..3)`, `drawFrame(fb,x,y,rot,flip)`, `drawJpeg()`, `drawJpegFit()`, `drawRgb565()`, `toast(msg,color,hold,clear)`, `toastf(fmt,...)` |
| `SNE_Camera` | `begin(fmt, size, fbCount, force)`, `capture()`, `release()`, `captureJpeg(&len, quality, rotateDeg)`, `alive()`, `ready()`, `fellBack()`, `lastError()` |
| `SNE_SD` | `begin()`, `begin(Config)`, `remount()`, `end()`, `mounted()`, `lastError()`, `sizeMB()`, `open(path, mode)`, `close(f)`; `Config{maxFreqKhz, maxFiles, formatOnFail}` |
| `sfJpegDecodeRgb565()` / `sfJpegFree()` | Decode JPEG into a 16-byte aligned RGB565 buffer (esp_new_jpeg) |

## Examples

| Example | Content |
| --- | --- |
| `01_Display` | Display basics: text, colors, rectangles, circles, lines |
| `02_Camera` | Camera preview; every line commented, camera size options listed |
| `03_SD` | SD card: mount, capacity, directory listing, write/read |
| `04_DisplaySDImage` | Read `/photo.jpg` from SD, decode and show |
| `05_AllInOne` | Preview + BOOT button captures a JPEG to `/sdcard/photo.jpg` |
| `06_CameraWebStream` | WiFi MJPEG web stream (set your SSID/password) |
| `07_SelfTest` | Self test: press BOOT to cycle display / camera / SD / photo pages |
| `08_LVGL` | LVGL 9 demo: label / slider / switch / bar / chart (requires the lvgl library) |
| `09_PhotoBooth` | Landscape photo booth: preview, BOOT saves `/sdcard/IMG_xxxx.jpg`, long press = upload mode |

## Pinout (calibrated)

| Signal | Pin |
| --- | --- |
| TFT CS / DC / SCK / MOSI | D13 / A0 / A1 / B0 |
| SD (SDMMC 1-bit) | CLK=A3, CMD=A4, D0=A2 |
| Camera | XCLK=D7, PCLK=D10, VSYNC=D4, HREF=D5, SIOD=D2, SIOC=D3, D0-D7=D12,A6,A5,A7,D11,D9,D8,D6 |
| Qwiic | SDA=D2, SCL=D3 |
| BOOT button | B1 |

## Resolution support (GC2145 with the Arduino camera driver)

At the default 20 MHz XCLK:

| Resolution | Result |
| --- | --- |
| QVGA 320x240, VGA 640x480, SVGA 800x600, XGA 1024x768, HD 1280x720, SXGA 1280x1024 | Work (verified) |
| UXGA 1600x1200 | **Not usable**: initialization returns success, then capture returns null and the board hangs until the watchdog resets it |

Resolution settings are windowed or decimated by the sensor driver, so the field of view differs between modes. VGA is the default. At 16 MHz only VGA was clean on the test module; the other modes showed horizontal stripes or green/magenta corruption. Use the default 20 MHz.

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
- Camera rotation arguments (`drawFrame` rot and `captureJpeg` rotateDeg) are relative to the current module orientation: **0 = upright/default**, 90/180/270 = extra rotation from there. The module's 180° base orientation is applied internally.
- Camera XCLK defaults to **20 MHz** (`SNE_CAM_XCLK_HZ`). It is compiled into the library `.cpp`; a sketch-level `#define` cannot change it. With the GC2145 module tested on 2026-12-25, 20 MHz produced clean frames from QVGA through SXGA; 16 MHz (the 1.1.1 default) produced striped or corrupted images on every tested mode except VGA. UXGA is not usable - see the resolution table above.

## Colour helpers

The panel takes **16-bit RGB565** (5 bits red, 6 green, 5 blue). Three equivalent ways to write a colour:

```cpp
ext.display.fillRect(10, 10, 40, 40, ST77XX_RED);          // ready-made name (0xF800)
ext.display.fillRect(60, 10, 40, 40, SNE_RGB565(255, 0, 0)); // from 8-bit components
ext.display.fillRect(110, 10, 40, 40, SNE_HEX565(0xFF0000)); // from a 24-bit hex value
```

Add the library to a sketch and use `Adafruit_GFX` helpers as well - the display object is a full `Adafruit_ST7789`.

## Display helpers

```cpp
// One-line message near the bottom centre; blocks hold_ms then clears itself.
ext.display.toast("camera init failed", ST77XX_RED);          // white by default
ext.display.toastf("sd mount failed: 0x%X", ext.sd.lastError());
```

- Drawn over the current content: in a preview loop the next frame redraws that area.
- Blocking (`hold_ms`, default 1200 ms); `clearAfter = false` keeps the box on screen.
- Not for ISR use.

**Terminal-style log** (for multi-line results):

```cpp
ext.display.begin();
ext.display.logf("mount=%d", ok);   // one line under the previous one, text size 2
ext.display.logLine("check card", ST77XX_RED);
ext.display.logClear();            // clear and start at the top again
```

- Starts at the top-left after `begin()` / `logClear()`. Up to 16 lines are kept in memory: when the screen is full the oldest line drops off the top and the rest scroll up one row (redrawn), so the newest line always has its predecessor visible above it. Lines are cut at 19 characters (text size 2).
- Use `toast` for a single transient message, `log*` for a list of results that should stay visible.

## API contract (1.1.0)

These are promises, not implementation notes — scripts rely on them.

**SNE_SD**
- `begin()` / `begin(Config)` are **idempotent** while the mounted card is healthy: a mounted card is left untouched (never unmounted from inside `begin`). If the mounted card stops responding (hot swap / removal), `begin()` re-mounts automatically, so 1.0.x code that used `begin()` as "re-read the card" keeps working.
- `end()` only unmounts what this object mounted; calling it when not mounted is a no-op.
- `remount()` is the explicit "re-read the card" call (hot swap / different card). Remount takes ~70 ms.
- Card clock is raised to `Config.maxFreqKhz` (default 10 MHz) **after** mount; if that fails the card stays mounted at a lower speed and `lastError()` reports why.
- `lastError()` returns the raw `esp_err_t`; mount failures are never swallowed.
- `Config.formatOnFail` defaults to **false** — formatting is destructive and must be opted in.
- Limitation: the VFS mount point `/sdcard` is process-wide, so only one `SNE_SD` may be in use.

**SNE_Camera**
- `begin()` with the same format/size does **not** re-initialise; it returns the result of `alive()`, i.e. "can it really deliver a frame right now".
- `force = true` rebuilds the camera (`end()` + 50 ms quiet time + `begin()`). Use it after a failure, not in a loop.
- This board has no PWDN/RESET wired: once SCCB stops answering (err 261) only a power cycle recovers it. `alive()` exists so callers can detect that state instead of trusting `ready()`.
- `end()` must be called before an IDE upload, otherwise the USB DFU transfer times out.
- If `begin()` fails, it makes one recovery attempt: the GC2145 software reset register is written over SCCB (0xfe bit 7 = 1, frame clock restarted for the write), then the requested setting is retried once before the YUV422/VGA fallback. This only helps when the sensor still answers on SCCB; a sensor that no longer ACKs (err 261) needs the RESET pin or a power cycle. The reset sequence is GC2145-specific.

### Migration from 1.0.x
- `ext.sd.begin()` keeps working; to restore the old "re-mount every call" behaviour use `ext.sd.remount()`.
- `ext.camera.begin(fmt, size, fbCount)` keeps working; add `true` as the 4th argument to force a rebuild.

## Troubleshooting

**After a DFU upload the sketch does not start (screen unchanged, no COM19)**
Press the board's RESET button once and the new sketch starts. If it instead prints `Recovery firmware started, waiting for USB`, the native USB of the Nano module is not connected: plug the Nano's own USB-C (not the extension board's CH340 port), then press RESET again. Reading the boot log through the CH340 (UART0 / `Serial0`) requires `Serial0` in the sketch; plain `Serial` goes to the native USB.

**Upload fails with "No DFU capable USB device available"**
Only the extension board's USB-C (CH340) is connected. It carries UART0 only - it does not power the board and cannot flash. Use the USB-C on the Nano module itself (that one also exposes the native USB / DFU).