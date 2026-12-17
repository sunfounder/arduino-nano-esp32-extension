// 06 WiFi MJPEG stream: the board streams its camera as a web page
// Trigger: open the IP printed on serial in a browser -> live MJPEG stream
// Needs: 2.4 GHz WiFi SSID/password filled in below (5 GHz is not supported by ESP32)
#include <WiFi.h>                            // WiFi client mode
#include <WebServer.h>                       // tiny HTTP server on the board
#include <SunFounder_NanoESP32_Extension.h>

SNE_Ext ext;                                 // one object owns display / camera / SD

const char *WIFI_SSID = "YOUR_SSID";         // <- put your 2.4 GHz network name here
const char *WIFI_PASS = "YOUR_PASSWORD";     // <- and the password
// This example needs no screen; if you want one, call ext.display.begin() in setup().

WebServer server(80);                        // HTTP server on port 80
const char *BOUNDARY = "sf-nanoesp32-frame"; // marker between JPEG frames in the stream

void handleIndex() {                         // GET / : a very small HTML page
  String html = "<html><head><meta name='viewport' content='width=device-width,initial-scale=1'>";   // page starts
  html += "<title>Nano ESP32 Camera</title></head>";   // browser tab title
  html += "<body style='margin:0;background:#111;color:#eee;font-family:sans-serif;text-align:center'>";   // dark page, centred text
  html += "<h3>SunFounder Nano ESP32 Extension</h3>";   // heading
  html += "<img src='/stream' style='width:100%;max-width:640px;height:auto'>";   // the stream shown as an image
  html += "</body></html>";   // end of the page
  server.send(200, "text/html", html);       // send the page
}

void handleStream() {                        // GET /stream : endless multipart JPEG stream
  WiFiClient client = server.client();       // the browser connection
  client.print("HTTP/1.1 200 OK\r\n");   // status line
  client.print("Content-Type: multipart/x-mixed-replace; boundary=");   // tells the browser it is a multipart stream
  client.print(BOUNDARY);                    // tells the browser frames are separated by BOUNDARY
  client.print("\r\n\r\n");   // empty line = end of headers

  while (client.connected()) {               // keep sending until the browser leaves
    size_t len = 0;                          // JPEG size in bytes
    uint8_t *jpg = ext.camera.captureJpeg(&len, 60);   // one frame, quality 60
    if (!jpg) { delay(20); continue; }        // camera hiccup: try again
    client.printf("\r\n--%s\r\n", BOUNDARY);         // frame header
    client.print("Content-Type: image/jpeg\r\n");   // each part is a JPEG image
    client.printf("Content-Length: %u\r\n\r\n", (unsigned)len);   // its length in bytes, then an empty line
    client.write(jpg, len);                  // frame body
    free(jpg);                               // the buffer is malloc'd: free it
  }
}

void setup() {   // runs once when the board powers up
  Serial.begin(115200);                      // serial monitor: IP address and errors

  // init the camera at 320x240 with 2 buffers (keeps the stream smooth); see example 02 for sizes
  if (!ext.camera.begin(PIXFORMAT_YUV422, FRAMESIZE_QVGA, 2)) {   // init the camera
    Serial.printf("camera init failed: %d\n", ext.camera.lastError());   // tell why it failed
    return;   // no camera: stop here
  }

  WiFi.mode(WIFI_STA);                       // join an existing network, not an access point
  WiFi.begin(WIFI_SSID, WIFI_PASS);   // join the network
  Serial.print("WiFi connecting");   // show progress on serial
  while (WiFi.status() != WL_CONNECTED) { Serial.print("."); delay(500); }   // wait until connected
  Serial.printf("\nIP: http://%s/\n", WiFi.localIP().toString().c_str());   // open this in a browser

  server.on("/", handleIndex);               // page with the <img> tag
  server.on("/stream", handleStream);        // the stream itself
  server.begin();                            // start listening
}

void loop() {   // runs forever
  server.handleClient();                     // serve incoming requests
}