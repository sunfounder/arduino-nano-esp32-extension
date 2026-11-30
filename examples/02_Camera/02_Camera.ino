// 02 Camera preview with frame rate
#include <SunFounder_NanoESP32_Extension.h>

SNE_Ext ext;

void setup() {
  Serial.begin(115200);
  ext.display.begin();

  if (!ext.camera.begin()) {
    ext.display.fillScreen(ST77XX_RED);
    ext.display.setTextColor(ST77XX_WHITE);
    ext.display.setCursor(10, 10);
    ext.display.print("camera init failed");
    Serial.printf("camera init failed: %d\n", ext.camera.lastError());
    return;
  }
  Serial.println("camera ready");
}

void loop() {
  unsigned long t0 = millis();
  camera_fb_t *fb = ext.camera.capture();
  if (fb) {
    bool ok = ext.display.drawFrame(fb);
    uint32_t ms = millis() - t0;

    int y = ext.display.height() - 20;
    ext.display.fillRect(0, y, ext.display.width(), 20, ST77XX_BLACK);
    ext.display.setTextColor(ST77XX_WHITE);
    ext.display.setTextSize(1);
    ext.display.setCursor(4, y + 6);
    ext.display.printf("%ux%u %uB %ums %s", fb->width, fb->height, (unsigned)fb->len, ms, ok ? "OK" : "FAIL");
    ext.camera.release(fb);
  } else {
    Serial.println("capture failed");
    delay(200);
  }
}
