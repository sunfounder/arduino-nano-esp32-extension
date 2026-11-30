// 05 整合示例（全功能）：屏幕 + 摄像头 + SD
// 实时预览；按 BOOT 停一下拍一张，编码成 JPEG 存 /sdcard/photo.jpg，然后继续预览
#include <SunFounder_NanoESP32_Extension.h>

SNE_Ext ext;
uint32_t shots = 0;
const int OVERLAY_H = 36;

// 底部居中提示（只在操作时显示，预览下一帧会自然覆盖）
void overlay(const char *msg) {
  int W = ext.display.width();
  int y = ext.display.height() - 50;     // 底部居中，随方向自动
  ext.display.fillRect(0, y, W, OVERLAY_H, 0x0000);
  ext.display.setTextColor(ST77XX_WHITE);
  ext.display.setTextSize(2);
  int tw = strlen(msg) * 12;              // size2 每字符 12px
  ext.display.setCursor((W - tw) / 2, y + 9);
  ext.display.print(msg);
}
void savePhoto() {
  overlay("capture");
  size_t jlen = 0;
  uint8_t *jpg = ext.camera.captureJpeg(&jlen, 60, 180);  // 照片与预览同样翻 180°
  if (!jpg) { overlay("fail"); delay(1200); return; }

  overlay("saving");
  bool ok = false;
  if (ext.sd.ready()) {
    FILE *f = ext.sd.open("/sdcard/photo.jpg", "wb");
    if (f) {
      ok = (fwrite(jpg, 1, jlen, f) == jlen);
      ext.sd.close(f);
    }
  }
  Serial.printf("photo %u %u bytes save=%d\n", shots, (unsigned)jlen, (int)ok);
  free(jpg);

  overlay(ok ? "saved" : "fail");
  delay(800);

  delay(600);
  shots++;
}

void setup() {
  Serial.begin(115200);
  delay(300);

  ext.display.begin();
  ext.display.setRotation(2);   // 竖屏 + 文字转 180°（正立）
  ext.display.fillScreen(ST77XX_BLACK);

  bool sdOk = ext.sd.begin();
  bool camOk = ext.camera.begin(PIXFORMAT_YUV422, FRAMESIZE_VGA, 1);  // VGA 640x480
  sensor_t *s = esp_camera_sensor_get();
  if (s) { s->set_brightness(s, 1); s->set_contrast(s, 1); s->set_saturation(s, 0); s->set_sharpness(s, 2); }
  Serial.printf("sd=%d cam=%d\n", (int)sdOk, (int)camOk);

  if (!camOk) {
    ext.display.fillScreen(ST77XX_RED);
    overlay("cam fail");
    return;
  }
  pinMode(SNE_BUTTON_BOOT, INPUT_PULLUP);
  
}

void loop() {
  static bool last = true;
  static uint32_t frames = 0, t0 = 0;
  static uint16_t lw = 0, lh = 0;

  bool pressed = (digitalRead(SNE_BUTTON_BOOT) == LOW);
  if (pressed && !last) {
    savePhoto();
    last = pressed;
    return;
  }
  last = pressed;

  camera_fb_t *fb = ext.camera.capture();
  if (fb) {
    lw = fb->width; lh = fb->height;
    ext.display.drawFrame(fb, 0, 0, 0);   // 搭配屏幕 180° → 净 180°
    ext.camera.release(fb);
    frames++;
  }

  // 每 5 秒慢速打印一次状态
  if (t0 == 0) t0 = millis();
  if (millis() - t0 >= 5000) {
    Serial.printf("fps=%.1f frame=%ux%u\n", frames * 1000.0 / (millis() - t0), lw, lh);
    frames = 0; t0 = millis();
  }
}