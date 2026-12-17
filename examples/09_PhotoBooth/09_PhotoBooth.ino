// 09 Photo booth (landscape): live preview, BOOT saves a JPEG to the SD card
// Trigger: short press BOOT -> /sdcard/IMG_0001.jpg (green border flashes); long press BOOT = upload mode
// Needs: FAT32 microSD inserted + camera FFC
#include <SunFounder_NanoESP32_Extension.h>

SNE_Ext ext;                                  // one object owns display / camera / SD
uint32_t shots = 0;                           // how many photos have been saved so far

void overlay(const char *msg) {               // status strip at the bottom of the screen
  int w = ext.display.width();                // panel width in pixels (320 in landscape)
  int h = 40;                                 // strip height
  int y = ext.display.height() - h - 10;      // 10 px above the bottom edge
  ext.display.fillRect(0, y, w, h, ST77XX_BLACK);   // clear the strip
  ext.display.drawRect(0, y, w, h, ST77XX_WHITE);   // white border
  ext.display.setTextColor(ST77XX_WHITE);           // white text
  ext.display.setTextSize(3);                       // 18x24 px per character
  int tw = strlen(msg) * 18;                        // rough text width, to centre it
  ext.display.setCursor((w - tw) / 2, y + 8);       // centred horizontally, 8 px down
  ext.display.print(msg);   // draw the text
}

void takePhoto() {                            // capture one frame, encode it, write it to the card
  overlay("SAVE");                            // tell the user something is happening
  char path[32];                              // file name buffer
  snprintf(path, sizeof(path), "/sdcard/IMG_%04lu.jpg", (unsigned long)(shots + 1));  // IMG_0001.jpg

  size_t len = 0;                             // will hold the JPEG size in bytes
  uint8_t *jpg = ext.camera.captureJpeg(&len, 85);   // convert one frame to JPEG, quality 85
  if (!jpg) {                                 // conversion failed (camera stalled?)
    overlay("FAIL");   // tell the user it failed
    delay(1200);   // let them read it
    return;   // nothing was saved
  }

  bool ok = false;                            // did the file write succeed?
  FILE *f = ext.sd.open(path, "wb");          // "wb" = create or overwrite
  if (f) {   // file opened?
    ok = (fwrite(jpg, 1, len, f) == len);     // write all bytes
    ext.sd.close(f);                          // close, otherwise the file stays empty
  }
  free(jpg);                                  // the JPEG buffer is malloc'd: free it

  shots++;                                    // only count successful attempts
  Serial.printf("photo %s %u bytes ok=%d\n", path, (unsigned)len, (int)ok);   // log one line per photo
  overlay(ok ? "SAVED" : "FAIL");             // show the result on the strip
  delay(1000);   // let the user see SAVED
}

void setup() {   // runs once when the board powers up
  Serial.begin(115200);                       // serial monitor, for the per-photo log line
  delay(300);  // 300 ms settle time only - nothing waits for USB; lines printed before a monitor is open are lost

  ext.display.begin(1);                       // init the panel, landscape 320x240 (see example 01)

  bool sdOk = ext.sd.begin();                 // init the SD card (see example 03 for settings)
  bool camOk = ext.camera.begin(PIXFORMAT_YUV422, FRAMESIZE_SVGA);   // init the camera, 800x600 (see example 02)

  Serial.printf("sd=%d cam=%d\n", (int)sdOk, (int)camOk);   // report the init results
  if (!camOk) {                               // no camera: nothing to preview
    overlay("CAM FAIL");   // no camera: tell the user on screen
    return;   // stop here
  }
  if (!sdOk) overlay("NO SD");                // camera works, but photos cannot be saved

  pinMode(SNE_BUTTON_BOOT, INPUT_PULLUP);     // BOOT button, pressed = LOW
}

void loop() {   // runs forever
  static bool last = true;                    // previous button state
  static unsigned long pressAt = 0;           // when the button went down
  static bool uploadMode = false;             // long press stops the preview so the IDE can upload

  if (uploadMode) { delay(50); return; }      // camera is released, do nothing

  bool pressed = (digitalRead(SNE_BUTTON_BOOT) == LOW);   // read the button (LOW = pressed)
  if (pressed && !last) pressAt = millis();   // just pressed: remember the time
  if (!pressed && last) {                     // just released
    if (pressAt && millis() - pressAt >= 800) {   // pressAt != 0: a real press happened          // held for 0.8 s = upload mode
      ext.camera.end();                       // release the camera, USB DFU needs it free
      overlay("UPLOAD MODE");   // tell the user
      uploadMode = true;   // no more preview from now on
      return;   // skip the rest of this loop
    }
    takePhoto();                              // short press = take a photo
  }
  last = pressed;   // remember the state

  camera_fb_t *fb = ext.camera.capture();     // one preview frame
  if (fb) {   // got a frame?
    ext.display.drawFrame(fb);                // draw it full screen
    ext.camera.release(fb);                   // give the buffer back
  }
}