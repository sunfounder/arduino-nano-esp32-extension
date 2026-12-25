// 05 All-in-one: live preview + BOOT saves a JPEG to /sdcard/photo.jpg
// Trigger: short press BOOT -> saves /sdcard/photo.jpg; long press BOOT -> upload mode
// Needs: FAT32 microSD + camera FFC
#include <SunFounder_NanoESP32_Extension.h>

SNE_Ext ext;                                  // one object owns display / camera / SD
uint32_t shots = 0;                           // how many photos were saved in this session

void overlay(const char *msg) {               // small status bar near the bottom
  int w = ext.display.width();                // panel width (240 in portrait)
  int h = 36;                                 // bar height
  int y = ext.display.height() - h - 14;      // 14 px above the bottom edge
  ext.display.fillRect(0, y, w, h, ST77XX_BLACK);   // clear the bar area
  ext.display.drawRect(0, y, w, h, ST77XX_WHITE);   // white outline
  ext.display.setTextColor(ST77XX_WHITE);           // white text
  ext.display.setTextSize(2);                       // 12x16 px per character
  int tw = strlen(msg) * 12;                        // rough width, to centre the text
  ext.display.setCursor((w - tw) / 2, y + 9);       // centre horizontally
  ext.display.print(msg);   // draw it
}

void savePhoto() {                            // capture one frame and write it to the card
  overlay("capture");                         // tell the user what is happening
  size_t len = 0;                             // JPEG size in bytes
  uint8_t *jpg = ext.camera.captureJpeg(&len, 60);   // quality 60, default 180 deg rotation (matches the preview)
  if (!jpg) {                                 // camera did not produce a frame
    overlay("fail");   // the camera produced no frame
    delay(1200);   // let the user read the message
    return;   // do not write anything
  }

  overlay("saving");   // second message while the file is written
  bool ok = false;                            // did the write succeed?
  if (ext.sd.mounted()) {                     // only try when the card is mounted
    FILE *f = ext.sd.open("/sdcard/photo.jpg", "wb");   // create or overwrite
    if (f) {   // file opened?
      ok = (fwrite(jpg, 1, len, f) == len);   // write every byte
      ext.sd.close(f);                        // close, otherwise the file stays empty
    }
  }
  free(jpg);                                  // the buffer is malloc'd: free it

  Serial.printf("photo %u %u bytes save=%d\n", shots, (unsigned)len, (int)ok);   // one line per photo on serial
  overlay(ok ? "saved" : "fail");             // show the result
  delay(800);                                 // let the user see it
  shots++;   // next file number
}

void setup() {   // runs once when the board powers up
  Serial.begin(115200);                       // serial monitor
  delay(300);  // 300 ms settle time only - nothing waits for USB; lines printed before a monitor is open are lost

  ext.display.begin();                        // turn the panel on; needed before drawing

  bool sdOk = ext.sd.begin();                 // init the SD card (see example 03 for settings)
  bool camOk = ext.camera.begin();            // init the camera (see example 02 for sizes)

  Serial.printf("sd=%d cam=%d\n", (int)sdOk, (int)camOk);   // report both results
  if (!camOk) {                               // no camera: nothing to preview
    ext.display.toastf("camera init failed: %d", ext.camera.lastError());   // show why the camera failed
    return;   // no camera: stop here
  }

  pinMode(SNE_BUTTON_BOOT, INPUT_PULLUP);     // BOOT button: pressed = LOW
}

void loop() {   // runs forever
  static bool last = true;                    // previous button state
  static unsigned long pressAt = 0;           // when the button went down
  static bool uploadMode = false;             // after a long press the preview stops

  if (uploadMode) { delay(50); return; }      // camera released, do nothing

  bool pressed = (digitalRead(SNE_BUTTON_BOOT) == LOW);   // read the button (LOW = pressed)
  if (pressed && !last) pressAt = millis();   // just pressed: remember the time
  if (!pressed && last) {                     // just released
    if (pressAt && millis() - pressAt >= 800) {   // pressAt != 0: a real press happened          // held 0.8 s = upload mode
      ext.camera.end();                       // release the camera so the IDE can upload
      overlay("UPLOAD MODE");   // tell the user the camera is released
      uploadMode = true;   // no more preview from now on
      return;   // skip the rest of this loop
    }
    savePhoto();                              // short press = take one photo
  }
  last = pressed;   // remember the state for next time

  camera_fb_t *fb = ext.camera.capture();     // one preview frame
  if (fb) {   // got a frame?
    ext.display.drawFrame(fb);                // draw it scaled to the panel
    ext.camera.release(fb);                   // give the buffer back
  }
}