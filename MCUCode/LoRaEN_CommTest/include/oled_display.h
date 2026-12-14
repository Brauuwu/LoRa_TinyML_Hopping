#ifndef COMM_TEST_OLED_DISPLAY_H
#define COMM_TEST_OLED_DISPLAY_H

#include <stdint.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

/**
 * @brief Manages SSD1306 OLED status output for LoRaEN_CommTest.
 */
class OledDisplay {
public:
  OledDisplay();
  bool begin();
  void showInit(char nodeId);
  void updateStatus(uint16_t pktId, int state, unsigned long airTime,
                    uint32_t totalSent, uint32_t totalFailed);

private:
  Adafruit_SSD1306 m_display;
  bool m_ready;
};

#endif // COMM_TEST_OLED_DISPLAY_H
