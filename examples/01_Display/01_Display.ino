// 01 屏幕完整示例：初始化、颜色、文字、图形、清屏
#include <SunFounder_NanoESP32_Extension.h>

SNE_Ext ext;

void setup() {
  Serial.begin(115200);
  ext.display.begin();

  ext.display.fillScreen(ST77XX_BLACK);
  ext.display.setTextColor(ST77XX_GREEN);
  ext.display.setTextSize(3);
  ext.display.setCursor(10, 10);
  ext.display.print("SunFounder");

  ext.display.setTextSize(2);
  ext.display.setTextColor(ST77XX_WHITE);
  ext.display.setCursor(10, 50);
  ext.display.print("240x320 ST7789");

  // 三原色方块
  ext.display.fillRect(10, 90, 70, 70, ST77XX_RED);
  ext.display.fillRect(90, 90, 70, 70, ST77XX_GREEN);
  ext.display.fillRect(170, 90, 60, 70, ST77XX_BLUE);

  // 圆、线、矩形框
  ext.display.drawCircle(60, 210, 40, ST77XX_YELLOW);
  ext.display.drawLine(120, 170, 230, 250, ST77XX_CYAN);
  ext.display.drawRect(130, 175, 90, 65, ST77XX_MAGENTA);

  Serial.println("display demo ready");
}

void loop() {
  delay(1000);
}
