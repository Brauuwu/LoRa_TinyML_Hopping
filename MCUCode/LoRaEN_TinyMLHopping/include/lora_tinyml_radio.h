#ifndef LORA_TINYML_RADIO_H
#define LORA_TINYML_RADIO_H

#include <Arduino.h>
#include <SPI.h>
#include <RadioLib.h>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include "config.h"
#include "telemetry_history.h"

/**
 * @brief Handles SX1278 LoRaWAN TX/RX, ACK waiting, and Gateway downlink commands.
 */
class LoRaTinyMLRadio {
public:
  LoRaTinyMLRadio();
  int begin(float initialFreq);

  void armReceive();
  void switchFrequency(float freq);
  bool hasRxPacket() const;
  void clearRxFlag();

  bool readDownlink(String& outPayload);
  void sendControlResponse(const char* msg);
  void handleDownlinkCommand(const String& rxData, TelemetryHistory& telemetry,
                             QueueHandle_t txQueue, QueueHandle_t hopQueue,
                             volatile bool& resetSeqRequested);

  bool transmitConfirmedAndWaitAck(const TxJob& job, TelemetryHistory& telemetry,
                                   QueueHandle_t txQueue, QueueHandle_t hopQueue,
                                   volatile bool& resetSeqRequested,
                                   bool& outAckOk, float& outRssi, float& outSnr,
                                   unsigned long& outAirTime);

private:
  static bool parseAckMessage(const String& msg, uint32_t expectedSeq,
                              float& outRssi, float& outSnr);
  static bool isTargetMatched(String targetStr, char myNodeId);

  SPIClass m_spi;
  SX1278 m_radio;
  uint32_t m_ulFcnt;
};

#endif // LORA_TINYML_RADIO_H
