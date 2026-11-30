// 03 microSD: mount, capacity, write/read, directory count
#include <SunFounder_NanoESP32_Extension.h>
#include <dirent.h>

SNE_Ext ext;

void showMessage(int y, uint16_t color, const char *fmt, ...) {
  char buf[80];
  va_list ap; va_start(ap, fmt); vsnprintf(buf, sizeof(buf), fmt, ap); va_end(ap);
  ext.display.setTextColor(color);
  ext.display.setTextSize(2);
  ext.display.setCursor(6, y);
  ext.display.print(buf);
}

void setup() {
  Serial.begin(115200);
  delay(300);
  ext.display.begin();
  ext.display.fillScreen(ST77XX_BLACK);
  showMessage(6, ST77XX_WHITE, "SD TEST");

  bool ok = ext.sd.begin();
  showMessage(40, ok ? ST77XX_GREEN : ST77XX_RED, "mount=%d", (int)ok);
  showMessage(70, ST77XX_YELLOW, "%u MB", (unsigned)ext.sd.sizeMB());

  if (!ok) {
    showMessage(120, ST77XX_RED, "check card");
    return;
  }

  FILE *w = ext.sd.open("/sdcard/hello.txt", "wb");
  bool wok = false;
  if (w) { wok = (fprintf(w, "Hello SunFounder SD") > 0); ext.sd.close(w); }
  showMessage(110, wok ? ST77XX_GREEN : ST77XX_RED, "write=%d", (int)wok);

  char buf[40] = {0};
  FILE *r = ext.sd.open("/sdcard/hello.txt", "rb");
  if (r) { fread(buf, 1, sizeof(buf) - 1, r); ext.sd.close(r); }
  showMessage(140, ST77XX_CYAN, "read=%.14s", buf[0] ? buf : "-");

  int files = 0;
  DIR *dir = opendir("/sdcard");
  if (dir) {
    struct dirent *e;
    while ((e = readdir(dir))) { if (e->d_name[0] != '.') files++; }
    closedir(dir);
  }
  showMessage(170, ST77XX_WHITE, "files=%d", files);
}

void loop() {
  delay(1000);
}
