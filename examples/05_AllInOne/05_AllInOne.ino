// 05 All-in-one: live preview + BOOT captures a JPEG to /sdcard/photo.jpg
#include <SunFounder_NanoESP32_Extension.h>

SNE_Ext ext;
uint32_t shots = 0;

// Status bar at the bottom; the next preview frame overwrites it
void overlay(const char *msg) {
  int w = ext.display.width();
  int h = 36;
  int y = ext.display.height() - h - 14;
  ext.display.fillRect(0, y, w, h, ST77XX_BLACK);
  ext.display.drawRect(0, y, w, h, ST77XX_WHITE);
  ext.display.setTextColor(ST77XX_WHITE);
  ext.display.setTextSize(2);
  int tw = strlen(msg) * 12;
  ext.display.setCursor((w - tw) / 2, y + 9);
  ext.display.print(msg);
}

void savePhoto() {
  overlay("capture");
  size_t len = 0;
  uint8_t *jpg = ext.camera.captureJpeg(&len, 60, 180);
  if (!jpg) {
    overlay("fail");
    delay(1200);
    return;
  }

  overlay("saving");
  bool ok = false;
  if (ext.sd.ready()) {
    FILE *f = ext.sd.open("/sdcard/photo.jpg", "wb");
    if (f) {
      ok = (fwrite(jpg, 1, len, f) == len);
      ext.sd.close(f);
    }
  }
  free(jpg);

  Serial.printf("photo %u %u bytes save=%d\n", shots, (unsigned)len, (int)ok);
  overlay(ok ? "saved" : "fail");
  delay(800);
  shots++;
}

void setup() {
  Serial.begin(115200);
  delay(300);

  ext.display.begin();
  ext.display.fillScreen(ST77XX_BLACK);

  bool sdOk = ext.sd.begin();
  bool camOk = ext.camera.begin();
  Serial.printf("sd=%d cam=%d\n", (int)sdOk, (int)camOk);
  if (!camOk) {
    overlay("cam fail");
    return;
  }

  pinMode(SNE_BUTTON_BOOT, INPUT_PULLUP);
}

void loop() {
  static bool last = true;
  static uint32_t frames = 0;
  static uint32_t t0 = 0;

  bool pressed = (digitalRead(SNE_BUTTON_BOOT) == LOW);
  if (pressed && !last) {
    savePhoto();
    last = pressed;
    return;
  }
  last = pressed;

  camera_fb_t *fb = ext.camera.capture();
  if (fb) {
    ext.display.drawFrame(fb);
    ext.camera.release(fb);
    frames++;
  }

  // Print the frame rate once every 5 seconds
  if (t0 == 0) t0 = millis();
  if (millis() - t0 >= 5000) {
    Serial.printf("fps=%.1f\n", frames * 1000.0 / (millis() - t0));
    frames = 0;
    t0 = millis();
  }
}
