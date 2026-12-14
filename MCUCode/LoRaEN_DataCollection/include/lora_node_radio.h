#ifndef DATA_COLLECTION_LORA_RADIO_H
#define DATA_COLLECTION_LORA_RADIO_H

#include <Arduino.h>
#include <SPI.h>
#include <RadioLib.h>

/**
 * @brief Encapsulates SX1278 LoRa PHY and LoRaWAN frame I/O for DataCollection.
 */
class LoRaNodeRadio {
public:
  LoRaNodeRadio();
  int begin(float initialFreq);
  int startReceive();
  void standby();
  int setFrequency(float newFreq);

  bool hasRxPacket() const;
  void clearRxFlag();
  bool readDownlink(String& outPayload);

  void sendControlResponse(const String& ctrlMsg);
  int transmitDataPacket(const uint8_t* appPayload, size_t len, unsigned long& outAirTime);

  float getRssi();
  float getSnr();

private:
  SPIClass m_spi;
  SX1278 m_radio;
  uint32_t m_ulFcnt;
};

#endif // DATA_COLLECTION_LORA_RADIO_H
