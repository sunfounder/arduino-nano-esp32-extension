// 01 Display basics: initialise the panel, then draw text, colours and shapes
// Trigger: runs on boot - "SunFounder", three colour blocks, a circle, a line, a rectangle
// Needs: TFT board plugged into the 14P header
#include <SunFounder_NanoESP32_Extension.h>

SNE_Ext ext;                              // one object owns display / camera / SD

void setup() {   // runs once when the board powers up
  Serial.begin(115200);                   // serial monitor, only used for the status line below

  // Turn the panel on. Uncomment the orientation you want:
  ext.display.begin();                      // 0 = portrait 240x320 (default)
  // ext.display.begin(1);                  // 1 = landscape 320x240, USB at the bottom
  // ext.display.begin(2);                  // 2 = portrait, upside down
  // ext.display.begin(3);                  // 3 = landscape, USB at the top
  // Layout below assumes 0 (portrait): switching to 1/3 needs the x values adjusted.

  // ---- Colours ----
  // A colour is a 16-bit number called RGB565: 5 bits red, 6 bits green, 5 bits blue.
  // Write it in any of three ways:
  //   ST77XX_RED               ready-made name (0xF800)
  //   SNE_RGB565(255, 0, 0)    from 8-bit r, g, b (0..255 each)
  //   SNE_HEX565(0xFF0000)     from the usual 24-bit hex value
  // Fill the whole screen with a colour first - a dark background for this demo:
  ext.display.fillScreen(SNE_HEX565(0x101820));   // 0x101820 = very dark blue-grey

  // ---- Text ----
  // To change colour for what follows, call setTextColor (or fillRect's colour argument, ...):
  ext.display.setTextColor(ST77XX_GREEN); // now the next text will be green
  ext.display.setTextSize(3);             // character size: 1 = 6x8 px, 3 = 18x24 px
  ext.display.setCursor(10, 10);          // where the text starts: x, y in pixels from top-left
  ext.display.print("SunFounder");        // draw the string at the cursor

  ext.display.setTextSize(2);             // smaller size for the second line
  ext.display.setTextColor(ST77XX_WHITE); // white text
  ext.display.setCursor(10, 50);          // move down the screen
  ext.display.print("240x320 ST7789");    // panel size and driver, printed as a reference

  // ---- Filled rectangles ----
  ext.display.fillRect(10, 90, 70, 70, ST77XX_RED);    // x, y, width, height, colour (0xF800 = red)
  ext.display.fillRect(90, 90, 70, 70, ST77XX_GREEN);  // next block, same size
  ext.display.fillRect(170, 90, 60, 70, ST77XX_BLUE);  // third block, slightly narrower to fit 240 px
  ext.display.fillRect(10, 170, 60, 26, SNE_HEX565(0xFF8000));   // custom colour: orange, from a 24-bit hex value 0xFF8000
  ext.display.fillRect(76, 170, 60, 26, SNE_RGB565(0, 255, 128)); // custom colour: spring green, from 8-bit r, g, b

  // ---- Outlines ----
  ext.display.drawCircle(60, 210, 40, ST77XX_YELLOW);        // centre x, centre y, radius
  ext.display.drawLine(120, 170, 230, 250, ST77XX_CYAN);     // start x, start y, end x, end y
  ext.display.drawRect(130, 175, 90, 65, ST77XX_MAGENTA);    // top-left x, y, width, height

  // ---- Other display functions, with their parameters ----
  // ext.display.setRotation(0..3);              change orientation later (same numbers as begin)
  // ext.display.width(), ext.display.height();  panel size in pixels: 240 x 320 in rotation 0
  // ext.display.toast("saved");                 one-line message at the bottom centre, clears itself
  // ext.display.toast("bad card", ST77XX_RED, 2000);  colour + how long it stays (ms)
  // ext.display.toastf("err %d", ext.camera.lastError());  printf-style version
  // ext.display.logLine("line one");             terminal-style log: one line per call, oldest scrolls off when full
  // ext.display.logf("value %d", 42);            printf-style log line (max 19 chars, size 2)
  // ext.display.logClear();                      clear the screen and the stored lines
  // ext.display.drawJpeg(jpeg, len);            draw a JPEG at the cursor (see example 04)
  // ext.display.drawJpegFit(jpeg, len);         same, scaled to fit and centred
  // ext.display.drawFrame(cameraFrame);         draw one camera frame (see example 02)
  // ext.display.drawRgb565(buf, w, h, x, y);    draw your own 16-bit pixel buffer

  Serial.println("display demo ready");   // one line on the serial monitor, so you know setup finished
}

void loop() {   // runs forever after setup()
  delay(1000);                            // the picture is static, nothing to redraw
}