// 06 摄像头 HTTP 图传：连 WiFi 后浏览器打开 http://<板子IP>/ 看实时画面（MJPEG）
// 改下面的 WiFi 名称/密码；串口会打印分配到的 IP
#include <WiFi.h>
#include <WebServer.h>
#include <SunFounder_NanoESP32_Extension.h>

SNE_Ext ext;

const char *WIFI_SSID = "YOUR_SSID";
const char *WIFI_PASS = "YOUR_PASSWORD";

WebServer server(80);
const char *BOUNDARY = "sf-nanoesp32-frame";

void handleIndex() {
  String html = "<html><head><meta name='viewport' content='width=device-width,initial-scale=1'>";
  html += "<title>Nano ESP32 Camera</title></head>";
  html += "<body style='margin:0;background:#111;color:#eee;font-family:sans-serif;text-align:center'>";
  html += "<h3>SunFounder Nano ESP32 Extension</h3>";
  html += "<img src='/stream' style='width:100%;max-width:640px;height:auto'>";
  html += "</body></html>";
  server.send(200, "text/html", html);
}

void handleStream() {
  WiFiClient client = server.client();
  client.print("HTTP/1.1 200 OK\r\n");
  client.print("Content-Type: multipart/x-mixed-replace; boundary=");
  client.print(BOUNDARY);
  client.print("\r\n\r\n");

  while (client.connected()) {
    size_t jlen = 0;
    uint8_t *jpg = ext.camera.captureJpeg(&jlen, 60, false);  // YUV422 -> JPEG（QVGA，不做高分辨率切换）
    if (!jpg) { delay(20); continue; }
    client.printf("\r\n--%s\r\n", BOUNDARY);
    client.print("Content-Type: image/jpeg\r\n");
    client.printf("Content-Length: %u\r\n\r\n", (unsigned)jlen);
    client.write(jpg, jlen);
    free(jpg);
  }
}

void setup() {
  Serial.begin(115200);

  // QVGA 抓帧，帧率优先
  if (!ext.camera.begin(PIXFORMAT_YUV422, FRAMESIZE_QVGA, 2)) {
    Serial.printf("camera init failed: %d\n", ext.camera.lastError());
    return;
  }

  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  Serial.print("WiFi connecting");
  while (WiFi.status() != WL_CONNECTED) { Serial.print("."); delay(500); }
  Serial.printf("\nIP: http://%s/\n", WiFi.localIP().toString().c_str());

  server.on("/", handleIndex);
  server.on("/stream", handleStream);
  server.begin();
}

void loop() {
  server.handleClient();
}
