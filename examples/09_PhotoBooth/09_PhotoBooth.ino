// 09 Photo booth (landscape): full-screen preview, BOOT saves a JPEG to the SD card
// Files are named /sdcard/IMG_0001.jpg, IMG_0002.jpg, ...
#include <SunFounder_NanoESP32_Extension.h>

SNE_Ext ext;
uint32_t shots = 0;

void overlay(const char *msg) {
  int w = ext.display.width();
  int h = 40;
  int y = ext.display.height() - h - 10;
  ext.display.fillRect(0, y, w, h, ST77XX_BLACK);
  ext.display.drawRect(0, y, w, h, ST77XX_WHITE);
  ext.display.setTextColor(ST77XX_WHITE);
  ext.display.setTextSize(3);
  int tw = strlen(msg) * 18;
  ext.display.setCursor((w - tw) / 2, y + 8);
  ext.display.print(msg);
}

void takePhoto() {
  overlay("SAVE");

  char path[32];
  snprintf(path, sizeof(path), "/sdcard/IMG_%04lu.jpg", (unsigned long)(shots + 1));

  size_t len = 0;
  uint8_t *jpg = ext.camera.captureJpeg(&len, 85);
  if (!jpg) {
    overlay("FAIL");
    delay(1200);
    return;
  }

  bool ok = false;
  FILE *f = ext.sd.open(path, "wb");
  if (f) {
    ok = (fwrite(jpg, 1, len, f) == len);
    ext.sd.close(f);
  }
  free(jpg);

  shots++;
  Serial.printf("photo %s %u bytes ok=%d\n", path, (unsigned)len, (int)ok);
  overlay(ok ? "SAVED" : "FAIL");
  delay(1000);
}

void setup() {
  Serial.begin(115200);
  delay(300);

  ext.display.begin(1);           // landscape 320x240
  ext.display.fillScreen(ST77XX_BLACK);

  bool sdOk = ext.sd.begin();
  bool camOk = ext.camera.begin(PIXFORMAT_YUV422, FRAMESIZE_SVGA);
  Serial.printf("sd=%d cam=%d\n", (int)sdOk, (int)camOk);
  if (!camOk) {
    overlay("CAM FAIL");
    return;
  }
  if (!sdOk) overlay("NO SD");

  pinMode(SNE_BUTTON_BOOT, INPUT_PULLUP);
}

void loop() {
  static bool last = true;

  bool pressed = (digitalRead(SNE_BUTTON_BOOT) == LOW);
  if (pressed && !last) {
    takePhoto();
    last = pressed;
    return;
  }
  last = pressed;

  camera_fb_t *fb = ext.camera.capture();
  if (fb) {
    ext.display.drawFrame(fb);
    ext.camera.release(fb);
  }
}