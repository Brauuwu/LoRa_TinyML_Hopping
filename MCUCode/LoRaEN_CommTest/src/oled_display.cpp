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

void OledDisplay::showInit(char nodeId) {
  if (!m_ready) return;
  m_display.clearDisplay();
  m_display.setTextColor(SSD1306_WHITE);
  m_display.setCursor(0, 5);
  m_display.printf("Node [%c] Init...\n", nodeId);
  m_display.display();
}

void OledDisplay::updateStatus(uint16_t pktId, int state, unsigned long airTime,
                               uint32_t totalSent, uint32_t totalFailed) {
  if (!m_ready) return;

  m_display.clearDisplay();
  m_display.fillRect(0, 0, 128, 12, SSD1306_WHITE);
  m_display.setTextColor(SSD1306_BLACK, SSD1306_WHITE);
  m_display.setTextSize(1);
  m_display.setCursor(2, 2);
  m_display.printf(" COMM TEST [%c] TX", NODE_ID);

  m_display.setTextColor(SSD1306_WHITE);
  m_display.setCursor(0, 15);
  m_display.printf("Freq: %.3f MHz", TEST_FREQ);
  m_display.setCursor(0, 27);
  m_display.printf("Pkt : #%d/%d Size:%dB", pktId + 1, TEST_TOTAL_PACKETS, TEST_PAYLOAD_SIZE);
  m_display.setCursor(0, 39);
  m_display.printf("ToA : %lu ms", airTime);
  m_display.setCursor(0, 51);
  if (state == RADIOLIB_ERR_NONE) {
    m_display.printf("Sent:%lu  Fail:%lu", totalSent, totalFailed);
  } else {
    m_display.printf("TX ERROR: %d", state);
  }
  m_display.display();
}
