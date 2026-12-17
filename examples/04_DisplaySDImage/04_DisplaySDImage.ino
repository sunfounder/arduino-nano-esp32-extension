// 04 Show a JPEG from the SD card, fitted to the panel
// Trigger: runs on boot - /sdcard/photo.jpg fills the screen
// Needs: FAT32 microSD with a JPEG at /sdcard/photo.jpg
#include <SunFounder_NanoESP32_Extension.h>

SNE_Ext ext;                                 // one object owns display / camera / SD

bool showJpegFile(const char *path) {        // read a file and draw it, returns false on failure
  FILE *f = ext.sd.open(path, "rb");         // "rb" = read, binary
  if (!f) { Serial.printf("open %s failed\n", path); return false; }   // could not open the file
  fseek(f, 0, SEEK_END);                     // jump to the end of the file
  long len = ftell(f);                       // file size in bytes
  fseek(f, 0, SEEK_SET);                     // back to the start
  if (len <= 0) { ext.sd.close(f); return false; }   // empty file: nothing to show

  uint8_t *jpeg = (uint8_t *)ps_malloc(len); // buffer in the board's extra RAM: a photo can be hundreds of KB
  if (!jpeg) { ext.sd.close(f); return false; }   // out of memory
  size_t rd = fread(jpeg, 1, len, f);        // read the whole file
  ext.sd.close(f);                           // close as soon as the data is in memory

  // "Fit" keeps the aspect ratio and centres the picture on the panel.
  bool ok = (rd == (size_t)len) && ext.display.drawJpegFit(jpeg, len);   // true only if every byte was read and the picture decoded
  free(jpeg);                                // always free the buffer
  return ok;   // tell the caller
}

void setup() {   // runs once when the board powers up
  Serial.begin(115200);                      // serial monitor, for the failure message below

  ext.display.begin();                       // turn the panel on; every draw call needs this first

  bool ok = ext.sd.begin();                  // init the SD card (see example 03 for settings)

  if (!ok) { Serial.println("SD mount failed"); return; }   // no card: stop here

  if (!showJpegFile("/sdcard/photo.jpg")) {  // nothing to show
    ext.display.fillScreen(ST77XX_RED);      // red screen = the file was not found
    ext.display.setTextColor(ST77XX_WHITE);   // white text on the red screen
    ext.display.print("photo.jpg missing");  // tells you what to put on the card
  }
}

void loop() {   // runs forever; the picture stays on screen
  delay(1000);                               // the picture stays on screen
}