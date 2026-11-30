// 04 Show a JPEG from the SD card
#include <SunFounder_NanoESP32_Extension.h>

SNE_Ext ext;

bool showJpegFile(const char *path) {
  FILE *f = ext.sd.open(path, "rb");
  if (!f) { Serial.printf("open %s failed\n", path); return false; }
  fseek(f, 0, SEEK_END);
  long len = ftell(f);
  fseek(f, 0, SEEK_SET);
  if (len <= 0) { ext.sd.close(f); return false; }

  uint8_t *jpeg = (uint8_t *)ps_malloc(len);
  if (!jpeg) { ext.sd.close(f); return false; }
  size_t rd = fread(jpeg, 1, len, f);
  ext.sd.close(f);

  bool ok = (rd == (size_t)len) && ext.display.drawJpegFit(jpeg, len);
  free(jpeg);
  return ok;
}

void setup() {
  Serial.begin(115200);
  ext.display.begin();
  if (!ext.sd.begin()) { Serial.println("SD mount failed"); return; }
  if (!showJpegFile("/sdcard/photo.jpg")) {
    ext.display.fillScreen(ST77XX_RED);
    ext.display.setTextColor(ST77XX_WHITE);
    ext.display.print("photo.jpg missing");
  }
}

void loop() {
  delay(1000);
}
