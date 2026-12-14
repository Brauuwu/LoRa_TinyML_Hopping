#ifndef TINYML_OLED_DISPLAY_H
#define TINYML_OLED_DISPLAY_H

#include <stdint.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include "config.h"

/**
 * @brief SSD1306 OLED UI renderer for LoRaEN_TinyMLHopping.
 */
class OledDisplay {
public:
  OledDisplay();
  bool begin();
  void showBooting(char nodeId);
  void showError(char nodeId, const char* line1, const char* line2);
  void renderTelemetry(NodeState state, int channel, float freq, int mode,
                       uint8_t configuredPayloadSize, uint32_t txCount,
                       uint32_t hopCount, unsigned long inferUs, uint8_t waitDots);

private:
  Adafruit_SSD1306 m_display;
  bool m_ready;
};

#endif // TINYML_OLED_DISPLAY_H
