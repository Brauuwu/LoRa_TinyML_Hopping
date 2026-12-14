#ifndef DATA_COLLECTION_APP_H
#define DATA_COLLECTION_APP_H

#include <Arduino.h>
#include "config.h"
#include "oled_display.h"
#include "lora_node_radio.h"

/**
 * @brief Coordinates data collection traffic scenario, downlink commands, and UI.
 */
class DataCollectionApp {
public:
  DataCollectionApp(OledDisplay& oled, LoRaNodeRadio& radio);
  void begin();
  void tick();

private:
  static bool isTargetMatched(String targetStr, char myNodeId);
  bool handleDownlinkPacket(const String& rxData, String& cmdReceived);
  void handleFinishedState();
  void handleWaitCmdState();
  void handleTransmittingState();

  OledDisplay& m_oled;
  LoRaNodeRadio& m_radio;

  NodeState m_nodeState;
  float m_currentFrequency;
  int m_currentChannelNum;
  int m_sizeIndex;
  uint32_t m_packetCount;
  uint32_t m_totalPacketsSent;
  unsigned long m_lastTxTime;
  unsigned long m_currentInterval;
};

#endif // DATA_COLLECTION_APP_H
