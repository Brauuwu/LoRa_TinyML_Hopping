#ifndef DATA_COLLECTION_OLED_DISPLAY_H
#define DATA_COLLECTION_OLED_DISPLAY_H

#include <stdint.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

/**
 * @brief SSD1306 OLED UI wrapper for LoRaEN_DataCollection.
 */
class OledDisplay {
public:
  OledDisplay();
  bool begin();
  void showWaitingCommand(int dotCount, float freq, int chNum);
  void showTriggered(const char* cmdText, float freq);
  void showConfigUpdated(float newFreq, int chNum);
  void updateProgress(int seq, int pSize, int sizeIdx, int status,
                      unsigned long airTime, float freq, int chNum);
  void showFinished(float freq, int chNum, uint32_t totalSent);
  void showError(const char* msg);

private:
  Adafruit_SSD1306 m_display;
  bool m_ready;
};

#endif // DATA_COLLECTION_OLED_DISPLAY_H
