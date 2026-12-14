#include "oled_display.h"
#include <Wire.h>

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

void OledDisplay::showBooting(char nodeId) {
  if (!m_ready) return;
  m_display.clearDisplay();
  m_display.setTextColor(SSD1306_WHITE);
  m_display.setCursor(0, 5);
  m_display.printf("TinyML Node [%c]\n", nodeId);
  m_display.println("Init TFLM + SX1278...");
  m_display.display();
}

void OledDisplay::showError(char nodeId, const char* line1, const char* line2) {
  if (!m_ready) return;
  m_display.clearDisplay();
  m_display.setTextColor(SSD1306_WHITE);
  m_display.setCursor(0, 5);
  m_display.printf("TinyML Node [%c]\n", nodeId);
  m_display.println(line1);
  m_display.println(line2);
  m_display.display();
}

void OledDisplay::renderTelemetry(NodeState state, int channel, float freq, int mode,
                                  uint8_t configuredPayloadSize, uint32_t txCount,
                                  uint32_t hopCount, unsigned long inferUs, uint8_t waitDots) {
  if (!m_ready) return;

  const char* modeName = (mode == 0) ? "FIXED" : (mode == 1 ? "RANDOM" : "TINYML");

  m_display.clearDisplay();
  m_display.fillRect(0, 0, 128, 11, SSD1306_WHITE);
  m_display.setTextColor(SSD1306_BLACK, SSD1306_WHITE);
  m_display.setTextSize(1);
  m_display.setCursor(2, 2);

  if (state == STATE_WAIT_CMD) {
    m_display.printf("NODE %c - %s", NODE_ID, modeName);
    m_display.setCursor(102, 2);
    m_display.printf("CH%d", channel + 1);

    m_display.setTextColor(SSD1306_WHITE);
    m_display.setCursor(0, 15);
    m_display.printf("Freq: %.3f MHz", freq);
    m_display.setCursor(0, 26);
    if (configuredPayloadSize == 0) {
      m_display.print("Payload: Auto 30-242B");
    } else {
      m_display.printf("Payload: %u Bytes", configuredPayloadSize);
    }
    m_display.setCursor(0, 38);
    m_display.print("Trang thai: Cho GW");
    for (uint8_t i = 0; i < waitDots; i++) m_display.print(".");
    m_display.setCursor(0, 52);
    m_display.println(">> CHO LENH START <<");
  } else if (state == STATE_FINISHED) {
    m_display.printf("NODE %c - %s", NODE_ID, modeName);
    m_display.setCursor(102, 2);
    m_display.printf("DONE");

    m_display.setTextColor(SSD1306_WHITE);
    m_display.setCursor(0, 14);
    m_display.printf("HOAN THANH %u GOI!", MAX_EXPERIMENT_PACKETS);
    m_display.setCursor(0, 25);
    m_display.printf("TX  : %lu / %u", (unsigned long)txCount, MAX_EXPERIMENT_PACKETS);
    m_display.setCursor(0, 36);
    m_display.printf("Hops: %lu lan", (unsigned long)hopCount);
    m_display.setCursor(0, 47);
    m_display.printf("Inf : %lu us", inferUs);
    m_display.setCursor(0, 56);
    m_display.printf("Bam BOOT de chay lai");
  } else {
    m_display.printf("NODE %c - %s", NODE_ID, modeName);
    m_display.setCursor(102, 2);
    m_display.printf("CH%d", channel + 1);

    m_display.setTextColor(SSD1306_WHITE);
    m_display.setCursor(0, 15);
    m_display.printf("Freq: %.3f MHz", freq);
    m_display.setCursor(0, 27);
    m_display.printf("TX  : %lu / %u", (unsigned long)txCount, MAX_EXPERIMENT_PACKETS);
    m_display.setCursor(0, 39);
    if (configuredPayloadSize == 0) {
      m_display.printf("Hops: %lu | Sz:Auto", (unsigned long)hopCount);
    } else {
      m_display.printf("Hops: %lu | Sz:%uB", (unsigned long)hopCount, configuredPayloadSize);
    }
    m_display.setCursor(0, 51);
    m_display.printf("Inf : %lu us", inferUs);
  }
  m_display.display();
}
