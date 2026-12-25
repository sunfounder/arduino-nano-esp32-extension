// 02 Camera: show the live camera picture on the panel
// Trigger: runs on boot - live preview; nothing to press
// Needs: 24-pin camera FFC inserted (GC2145 / OV2640)
#include <SunFounder_NanoESP32_Extension.h>

SNE_Ext ext;                              // one object owns display / camera / SD

void setup() {   // runs once when the board powers up
  Serial.begin(115200);                   // serial monitor, used for the error code below

  ext.display.begin();                    // turn the panel on; every draw call needs this first

  // Start the camera. Uncomment the one setting you want:
  bool camOk = ext.camera.begin();                                       // 640x480, default
  // bool camOk = ext.camera.begin(PIXFORMAT_YUV422, FRAMESIZE_SVGA);    // 800x600, wider view
  // bool camOk = ext.camera.begin(PIXFORMAT_YUV422, FRAMESIZE_QVGA);    // 320x240, faster frames
  // bool camOk = ext.camera.begin(PIXFORMAT_JPEG, FRAMESIZE_VGA);       // JPEG - only OV2640/OV3660 (GC2145 has no JPEG engine)

  if (!camOk) {                           // false = the camera did not start
    ext.display.toastf("camera init failed: %d", ext.camera.lastError());  // show the reason, then it disappears
    return;                               // error 261 = camera not answering: unplug and replug power
  }
}

// ---- Other camera functions, with their parameters ----
// ext.camera.alive();                        grab one frame now: true = the camera really answers (~30-130 ms)
// ext.camera.ready();                        true only means "begin() succeeded in the past"
// ext.camera.fellBack();                     true = the setting above was not accepted, YUV422 640x480 is used
// ext.camera.format(), ext.camera.frameSize();  what is really running
// ext.camera.lastError();                    raw esp_err_t of the last begin() (261 = no answer -> power cycle)
// size_t len = 0;
// uint8_t *jpg = ext.camera.captureJpeg(&len, 85, 90);  JPEG bytes, quality 0-100, rotate 0/90/180/270, 0 = upright default (free() it)
// ext.camera.end();                          stop the camera - do this before an IDE upload
// ext.camera.begin(PIXFORMAT_YUV422, FRAMESIZE_QVGA, 1, true);  force a rebuild (last arg true)

void loop() {   // runs forever after setup()
  camera_fb_t *fb = ext.camera.capture(); // take one picture from the camera
  if (fb) {                               // null = nothing arrived this time
    ext.display.drawFrame(fb);            // draw it, scaled to fit the panel
    ext.camera.release(fb);               // give the picture back, or memory runs out
  }
}