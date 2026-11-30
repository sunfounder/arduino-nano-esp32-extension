// 02 摄像头完整示例：初始化、连续取帧、JPEG 解码上屏、显示帧率
#include <SunFounder_NanoESP32_Extension.h>

SNE_Ext ext;

void setup() {
  Serial.begin(115200);
  ext.display.begin();

  // 默认 PIXFORMAT_JPEG + FRAMESIZE_QVGA；也可以改 begin(PIXFORMAT_RGB565, FRAMESIZE_VGA)
  if (!ext.camera.begin()) {
    ext.display.fillScreen(ST77XX_RED);
    ext.display.setTextColor(ST77XX_WHITE);
    ext.display.setCursor(10, 10);
    ext.display.print("camera init failed");
    Serial.printf("camera init failed: %d\n", ext.camera.lastError());
    return;
  }
  Serial.printf("camera %dx%d JPEG\n", ext.display.width(), ext.display.height());
}

void loop() {
  unsigned long t0 = millis();

  camera_fb_t *fb = ext.camera.capture();
  if (fb) {
    bool ok = ext.display.drawFrame(fb);
    uint32_t ms = millis() - t0;
    ext.display.fillRect(0, 300, 240, 20, ST77XX_BLACK);
    ext.display.setTextColor(ST77XX_WHITE);
    ext.display.setTextSize(1);
    ext.display.setCursor(4, 306);
    ext.display.printf("%ux%u %uB %ums %s", fb->width, fb->height, (unsigned)fb->len, ms, ok ? "OK" : "DEC FAIL");
    ext.camera.release(fb);
  } else {
    Serial.println("capture failed");
    delay(200);
  }
}
