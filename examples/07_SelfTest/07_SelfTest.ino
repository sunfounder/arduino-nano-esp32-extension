// 07 自检合集：按 BOOT 循环切换 4 页
//   P0 屏幕测试 / P1 摄像头预览 / P2 SD 卡测试 / P3 拍照+解码显示
#include <SunFounder_NanoESP32_Extension.h>
#include <dirent.h>

SNE_Ext ext;
int page = 0;
bool sdOk = false, camOk = false;
uint32_t frames = 0;
unsigned long tFps = 0;

void title(const char *s) {
  ext.display.fillRect(0, 0, ext.display.width(), 26, 0x0010);
  ext.display.setTextColor(ST77XX_WHITE);
  ext.display.setTextSize(2);
  ext.display.setCursor(4, 4);
  ext.display.print(s);
}

void pageDisplay() {
  ext.display.fillScreen(ST77XX_BLACK);
  title("1 display");
  ext.display.setTextColor(ST77XX_RED);    ext.display.setCursor(10, 40);  ext.display.print("RED");
  ext.display.setTextColor(ST77XX_GREEN);  ext.display.setCursor(10, 60);  ext.display.print("GREEN");
  ext.display.setTextColor(ST77XX_BLUE);   ext.display.setCursor(10, 80);  ext.display.print("BLUE");
  ext.display.setTextColor(ST77XX_WHITE);  ext.display.setCursor(10, 100); ext.display.print("WHITE");
  ext.display.fillRect(10, 130, 60, 40, ST77XX_YELLOW);
  ext.display.drawCircle(120, 150, 30, ST77XX_CYAN);
  ext.display.drawRect(170, 130, 60, 40, ST77XX_MAGENTA);
  ext.display.drawLine(10, 200, 230, 200, ST77XX_WHITE);
  ext.display.setCursor(10, 210); ext.display.setTextSize(1); ext.display.print("BOOT = next page");
}

void pageSD() {
  ext.display.fillScreen(ST77XX_BLACK);
  title("3 SD card");
  ext.display.setTextSize(1);
  ext.display.setCursor(6, 34);
  ext.display.printf("mount=%d size=%luMB", (int)sdOk, (unsigned long)(sdOk ? ext.sd.sizeMB() : 0));
  bool w = false, r = false;
  if (sdOk) {
    FILE *f = ext.sd.open("/sdcard/selftest.txt", "wb");
    if (f) { w = (fwrite("hello", 1, 5, f) == 5); ext.sd.close(f); }
    FILE *rf = ext.sd.open("/sdcard/selftest.txt", "rb");
    if (rf) { char b[8] = {0}; fread(b, 1, 5, rf); ext.sd.close(rf); r = (strcmp(b, "hello") == 0); }
  }
  ext.display.setCursor(6, 50);
  ext.display.printf("write=%d read=%d", (int)w, (int)r);
  ext.display.setCursor(6, 70);
  ext.display.print("files:");
  int y = 84;
  if (sdOk) {
    DIR *d = opendir("/sdcard");
    if (d) {
      struct dirent *e;
      while ((e = readdir(d)) && y < 220) {
        ext.display.setCursor(10, y);
        ext.display.print(e->d_name);
        y += 14;
      }
      closedir(d);
    }
  }
}

void pagePhoto() {
  ext.display.fillScreen(ST77XX_BLACK);
  title("4 photo");
  size_t jlen = 0;
  uint8_t *jpg = ext.camera.captureJpeg(&jlen, 60, 180);
  ext.display.setCursor(6, 34);
  ext.display.setTextSize(1);
  ext.display.printf("jpeg=%u bytes", (unsigned)jlen);
  if (jpg) {
    bool ok = ext.display.drawJpegFit(jpg, jlen, 0, 40);
    ext.display.setCursor(6, ext.display.height() - 14);
    ext.display.printf("decode=%d", (int)ok);
    free(jpg);
  }
}

void showPage() {
  switch (page) {
    case 0: pageDisplay(); break;
    case 1: ext.display.fillScreen(ST77XX_BLACK); title("2 camera"); break;
    case 2: pageSD(); break;
    case 3: pagePhoto(); break;
  }
}

void setup() {
  Serial.begin(115200);
  delay(300);
  ext.display.begin();
  sdOk = ext.sd.begin();
  camOk = ext.camera.begin();
  pinMode(SNE_BUTTON_BOOT, INPUT_PULLUP);
  Serial.printf("selftest sd=%d cam=%d\n", (int)sdOk, (int)camOk);
  showPage();
}

void loop() {
  static bool last = true;
  static unsigned long tPress = 0;
  bool pressed = (digitalRead(SNE_BUTTON_BOOT) == LOW);
  if (pressed && !last && millis() - tPress > 300) {
    page = (page + 1) % 4;
    tPress = millis();
    frames = 0; tFps = millis();
    showPage();
    Serial.printf("page=%d\n", page);
    delay(150);
  }
  last = pressed;

  if (page == 1 && camOk) {
    camera_fb_t *fb = ext.camera.capture();
    if (fb) { ext.display.drawFrame(fb, 0, 0); ext.camera.release(fb); frames++; title("2 camera"); }
    if (!tFps) tFps = millis();
    if (millis() - tFps > 5000) {
      Serial.printf("fps=%.1f\n", frames * 1000.0 / (millis() - tFps));
      frames = 0; tFps = millis();
    }
  }
  delay(10);
}