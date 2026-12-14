#include "oled_display.h"
#include "config.h"
#include <Wire.h>
#include <RadioLib.h>

OledDisplay::OledDisplay()
    : m_display(OLED_WIDTH, OLED_HEIGHT, &Wire, -1), m_ready(false) {}

bool OledDisplay::begin() {
  Wire.begin(OLED_SDA, OLED_SCL);
  if (m_display.begin(SSD1306_SWITCHCAPVCC, 0x3C)) {
    m_ready = true;
    return true;
  }
  return false;
}

void OledDisplay::showWaitingCommand(int dotCount, float freq, int chNum) {
  if (!m_ready) return;

  m_display.clearDisplay();
  m_display.fillRect(0, 0, 128, 11, SSD1306_WHITE);
  m_display.setTextColor(SSD1306_BLACK, SSD1306_WHITE);
  m_display.setTextSize(1);
  m_display.setCursor(2, 2);
  m_display.printf("NODE [%c] - CHO LENH", NODE_ID);
  m_display.setCursor(95, 2);
  m_display.printf("CH%d", chNum);

  m_display.setTextColor(SSD1306_WHITE);
  m_display.setCursor(0, 15);
  m_display.printf("Freq: %.3f MHz", freq);
  m_display.setCursor(0, 27);
  m_display.print("Trang thai: Cho GW");
  for (int i = 0; i < (dotCount % 4); i++) m_display.print(".");

  m_display.setCursor(0, 40);
  m_display.print(">> CHO LENH START <<");
  m_display.setCursor(0, 52);
  m_display.print("Hoac bam nut BOOT");
  m_display.display();
}

void OledDisplay::showTriggered(const char* cmdText, float freq) {
  if (!m_ready) return;

  m_display.clearDisplay();
  m_display.fillRect(0, 0, 128, 12, SSD1306_WHITE);
  m_display.setTextColor(SSD1306_BLACK, SSD1306_WHITE);
  m_display.setTextSize(1);
  m_display.setCursor(4, 2);
  m_display.printf("NODE [%c] - KICH HOAT!", NODE_ID);

  m_display.setTextColor(SSD1306_WHITE);
  m_display.setCursor(0, 18);
  m_display.printf("Lenh: %s", cmdText);
  m_display.setCursor(0, 32);
  m_display.print("Khoi dong 600 goi...");
  m_display.setCursor(0, 46);
  m_display.printf("Kenh: %.3f MHz", freq);
  m_display.display();
}

void OledDisplay::showConfigUpdated(float newFreq, int chNum) {
  if (!m_ready) return;

  m_display.clearDisplay();
  m_display.fillRect(0, 0, 128, 12, SSD1306_WHITE);
  m_display.setTextColor(SSD1306_BLACK, SSD1306_WHITE);
  m_display.setTextSize(1);
  m_display.setCursor(4, 2);
  m_display.printf("NODE [%c] - OTA CONFIG", NODE_ID);

  m_display.setTextColor(SSD1306_WHITE);
  m_display.setCursor(0, 18);
  m_display.print("Tan so moi thanh cong:");
  m_display.setCursor(0, 32);
  m_display.printf("%.3f MHz (CH%d)", newFreq, chNum);
  m_display.setCursor(0, 48);
  m_display.print("STABLE CONFIRMED OK");
  m_display.display();
}

void OledDisplay::updateProgress(int seq, int pSize, int sizeIdx, int status,
                                 unsigned long airTime, float freq, int chNum) {
  if (!m_ready) return;

  m_display.clearDisplay();
  m_display.fillRect(0, 0, 128, 11, SSD1306_WHITE);
  m_display.setTextColor(SSD1306_BLACK, SSD1306_WHITE);
  m_display.setTextSize(1);
  m_display.setCursor(2, 2);
  m_display.printf("NODE [%c] - RUNNING", NODE_ID);
  m_display.setCursor(95, 2);
  m_display.printf("CH%d", chNum);

  m_display.setTextColor(SSD1306_WHITE);
  m_display.setCursor(0, 15);
  m_display.printf("Freq: %.3f MHz", freq);
  m_display.setCursor(0, 27);
  m_display.printf("Pkt : #%02d / %d", seq, SAMPLES_PER_BURST);
  m_display.setCursor(0, 39);
  m_display.printf("Size: %3dB (%d/%d)", pSize, sizeIdx + 1, NUM_SIZES);
  m_display.setCursor(0, 51);
  if (status == RADIOLIB_ERR_NONE) {
    m_display.printf("OK | ToA: %lums", airTime);
  } else {
    m_display.printf("FAIL: ERR %d", status);
  }
  m_display.display();
}

void OledDisplay::showFinished(float freq, int chNum, uint32_t totalSent) {
  if (!m_ready) return;

  m_display.clearDisplay();
  m_display.fillRect(0, 0, 128, 12, SSD1306_WHITE);
  m_display.setTextColor(SSD1306_BLACK, SSD1306_WHITE);
  m_display.setTextSize(1);
  m_display.setCursor(4, 2);
  m_display.printf("NODE [%c] - HOAN THANH", NODE_ID);

  m_display.setTextColor(SSD1306_WHITE);
  m_display.setCursor(0, 16);
  m_display.printf("Freq : %.3f MHz (CH%d)", freq, chNum);
  m_display.setCursor(0, 28);
  m_display.printf("Tong : %u/600 Pkts", totalSent);
  m_display.setCursor(0, 40);
  m_display.print("Du 6 Sizes (30->242B)");
  m_display.setCursor(0, 52);
  m_display.print(">> DA DUNG PHAT <<");
  m_display.display();
}

void OledDisplay::showError(const char* msg) {
  if (!m_ready) return;
  m_display.clearDisplay();
  m_display.setTextColor(SSD1306_WHITE);
  m_display.setCursor(0, 20);
  m_display.println(msg);
  m_display.display();
}
