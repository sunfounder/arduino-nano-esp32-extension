// 07 Self test: press BOOT to cycle through display / camera / SD / photo pages
// Trigger: short press BOOT = next page; camera page also prints fps to serial every 5 s
// Needs: TFT + camera; the SD page needs a FAT32 card
#include <SunFounder_NanoESP32_Extension.h>
#include <dirent.h>                          // opendir / readdir, used on the SD page

SNE_Ext ext;                                 // one object owns display / camera / SD
int page = 0;                                // 0 display, 1 camera, 2 SD, 3 photo
bool sdOk = false, camOk = false;            // results of the two init calls

void title(const char *s) {                  // blue title bar on top of every page
  ext.display.fillRect(0, 0, ext.display.width(), 26, SNE_HEX565(0x001030));   // dark blue title bar: 0x001030 converted to panel colour
  ext.display.setTextColor(ST77XX_WHITE);    // white text
  ext.display.setTextSize(2);                // 12x16 px per character
  ext.display.setCursor(4, 4);               // 4 px in from the corner
  ext.display.print(s);   // draw the title text
}

void pageDisplay() {                         // page 1: colours and shapes
  ext.display.fillScreen(ST77XX_BLACK);      // clear
  title("1 display");   // page heading
  ext.display.setTextSize(2);                // text size for the three colour names
  ext.display.setTextColor(ST77XX_RED);   ext.display.setCursor(10, 40);  ext.display.print("RED");   // red line
  ext.display.setTextColor(ST77XX_GREEN); ext.display.setCursor(10, 64);  ext.display.print("GREEN");   // green line
  ext.display.setTextColor(ST77XX_BLUE);  ext.display.setCursor(10, 88);  ext.display.print("BLUE");   // blue line
  ext.display.fillRect(10, 120, 60, 40, ST77XX_YELLOW);      // filled rectangle
  ext.display.drawCircle(120, 140, 28, ST77XX_CYAN);         // circle: centre + radius
  ext.display.drawRect(170, 120, 55, 40, ST77XX_MAGENTA);    // outline rectangle
  ext.display.drawLine(10, 180, 230, 180, ST77XX_WHITE);     // horizontal line
  ext.display.setTextSize(1);                // small text for the hint
  ext.display.setTextColor(ST77XX_WHITE);   // white hint text
  ext.display.setCursor(10, 200);   // near the bottom
  ext.display.print("BOOT = next page");   // tell the user how to move on
}

void pageSD() {                              // page 3: mount, write/read, file list
  ext.display.fillScreen(ST77XX_BLACK);   // clear the page
  title("3 SD card");   // page heading
  ext.display.setTextSize(1);                // 6x8 px per character, fits more text
  ext.display.setCursor(6, 34);   // position under the title
  ext.display.printf("mount=%d size=%uMB", (int)sdOk, (unsigned)(sdOk ? ext.sd.sizeMB() : 0));   // mount result and card size

  bool w = false, r = false;                 // write and read-back results
  if (sdOk) {   // only touch the card when it is mounted
    FILE *f = ext.sd.open("/sdcard/selftest.txt", "wb");            // write 5 bytes
    if (f) { w = (fwrite("hello", 1, 5, f) == 5); ext.sd.close(f); }   // write 5 bytes, then close
    FILE *rf = ext.sd.open("/sdcard/selftest.txt", "rb");           // read them back
    if (rf) { char b[8] = {0}; fread(b, 1, 5, rf); ext.sd.close(rf); r = (strcmp(b, "hello") == 0); }   // read them back and compare
  }
  ext.display.setCursor(6, 50);   // next line
  ext.display.printf("write=%d read=%d", (int)w, (int)r);   // show both results

  ext.display.setCursor(6, 70);   // position for the file list
  ext.display.print("files:");               // then list the root folder
  int y = 84;                                // first line of the list
  if (sdOk) {   // only list when the card is mounted
    DIR *d = opendir("/sdcard");   // open the card's root folder
    if (d) {   // opened?
      struct dirent *e;   // one folder entry
      while ((e = readdir(d)) && y < 210) {  // stop before the bottom edge
        ext.display.setCursor(10, y);   // one entry per line
        ext.display.print(e->d_name);   // file name
        y += 14;                             // one line per entry
      }
      closedir(d);   // done with the folder
    }
  }
}

void pagePhoto() {                           // page 4: capture one frame, show it, report size
  ext.display.fillScreen(ST77XX_BLACK);   // clear the page
  title("4 photo");   // page heading
  size_t len = 0;                            // JPEG size in bytes
  uint8_t *jpg = ext.camera.captureJpeg(&len, 60);   // quality 60, upright default orientation
  ext.display.setTextSize(1);   // small text
  ext.display.setCursor(6, 34);   // position under the title
  ext.display.printf("jpeg=%u bytes", (unsigned)len);   // show the JPEG size
  if (jpg) {   // decoded?
    bool ok = ext.display.drawJpegFit(jpg, len, 0, 44);   // draw below the header
    ext.display.setCursor(6, ext.display.height() - 14);   // last line of the screen
    ext.display.printf("decode=%d", (int)ok);             // 1 = decoded and drawn
    free(jpg);                               // release the JPEG buffer
  }
}

void showPage() {                            // draw the current page
  switch (page) {   // pick the page to draw
    case 0: pageDisplay(); break;   // colours and shapes page
    case 1: ext.display.fillScreen(ST77XX_BLACK); title("2 camera"); break;   // live view is drawn in loop()
    case 2: pageSD(); break;   // SD card page
    case 3: pagePhoto(); break;   // photo page
  }
}

void setup() {   // runs once when the board powers up
  Serial.begin(115200);                      // serial monitor: init results and fps
  delay(300);  // 300 ms settle time only - nothing waits for USB; lines printed before a monitor is open are lost
  ext.display.begin();                       // turn the panel on; needed before drawing
  sdOk = ext.sd.begin();                     // mount the card (10 MHz default)
  camOk = ext.camera.begin();                // start the camera (640x480 default)
  pinMode(SNE_BUTTON_BOOT, INPUT_PULLUP);    // BOOT button: pressed = LOW
  Serial.printf("selftest sd=%d cam=%d\n", (int)sdOk, (int)camOk);   // report the init results
  showPage();   // draw the first page
}

void loop() {   // runs forever
  static bool last = true;                   // previous button state
  static uint32_t frames = 0;                // frames counted on the camera page
  static uint32_t t0 = 0;                    // window start for the fps print

  bool pressed = (digitalRead(SNE_BUTTON_BOOT) == LOW);   // read the button (LOW = pressed)
  if (pressed && !last) {                    // just pressed: next page
    page = (page + 1) % 4;   // next page, wrap around after 4
    frames = 0;   // restart the frame counter
    t0 = millis();   // restart the fps window
    showPage();   // draw it
    Serial.printf("page=%d\n", page);   // log the page change
    delay(200);                              // debounce
  }
  last = pressed;   // remember the button state

  if (page == 1 && camOk) {                  // camera page: live preview + fps
    camera_fb_t *fb = ext.camera.capture();   // try to get a preview frame
    if (fb) {   // got one?
      ext.display.drawFrame(fb);             // draw the frame
      ext.camera.release(fb);                // give the buffer back
      title("2 camera");                     // the frame covers the title bar
      frames++;   // count it
    }
    if (t0 == 0) t0 = millis();              // start the window on first frame
    if (millis() - t0 > 5000) {              // every 5 s: print fps to serial
      Serial.printf("fps=%.1f\n", frames * 1000.0 / (millis() - t0));   // frames per second over the window
      frames = 0;   // reset the frame counter
      t0 = millis();   // reset the window
    }
  }
  delay(10);                                 // do not hog the CPU
}