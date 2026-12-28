#include "data_collection_app.h"
#include <math.h>
#include <stdio.h>

DataCollectionApp::DataCollectionApp(OledDisplay& oled, LoRaNodeRadio& radio)
    : m_oled(oled),
      m_radio(radio),
      m_nodeState(STATE_WAIT_CMD),
      m_currentFrequency(CHANNELS[SELECTED_CHANNEL_NUM - 1]),
      m_currentChannelNum(SELECTED_CHANNEL_NUM),
      m_sizeIndex(0),
      m_packetCount(0),
      m_totalPacketsSent(0),
      m_lastTxTime(0),
      m_currentInterval(TX_BASE_INTERVAL_MS) {}

void DataCollectionApp::begin() {
  pinMode(LED_PIN, OUTPUT);
  digitalWrite(LED_PIN, LOW);
  pinMode(BOOT_PIN, INPUT_PULLUP);

  Serial.begin(115200);
  delay(500);

  Serial.println();
  Serial.println("==================================================");
  Serial.println("   LORA END-NODE - DATA COLLECTION TRAFFIC GENERATOR");
  Serial.printf("   Node ID       : [%c]\n", NODE_ID);
  Serial.printf("   Default freq  : %.3f MHz (CH%d)\n", m_currentFrequency, m_currentChannelNum);
  Serial.printf("   Pkts/size     : %d packets\n", SAMPLES_PER_BURST);
  Serial.printf("   Total packets : %d sizes x %d = %d packets\n",
                NUM_SIZES, SAMPLES_PER_BURST, NUM_SIZES * SAMPLES_PER_BURST);
  Serial.println("   MODE          : WAITING FOR GATEWAY COMMAND...");
  Serial.println("==================================================");

  if (m_oled.begin()) {
    m_oled.showWaitingCommand(0, m_currentFrequency, m_currentChannelNum);
  }

  Serial.printf("[INIT] Starting SX1278 at %.3f MHz...\n", m_currentFrequency);
  int state = m_radio.begin(m_currentFrequency);
  if (state == RADIOLIB_ERR_NONE) {
    Serial.println("[INIT] SX1278 initialized successfully!");
    int rxState = m_radio.startReceive();
    if (rxState == RADIOLIB_ERR_NONE) {
      Serial.println("[INIT] Listening for downlink commands...");
    } else {
      Serial.printf("[WARN] startReceive returned code: %d\n", rxState);
    }
  } else {
    Serial.printf("[ERROR] SX1278 init failed! Code: %d\n", state);
    m_oled.showError("SX1278 INIT ERROR!");
    while (true) {
      delay(1000);
    }
  }

  randomSeed(analogRead(34) + (uint8_t)NODE_ID + micros());
  delay(500);
  Serial.println();
  Serial.println("[READY] Node ready in WAIT mode...");
}

bool DataCollectionApp::isTargetMatched(String targetStr, char myNodeId) {
  targetStr.trim();
  targetStr.toUpperCase();
  if (targetStr.length() == 0 || targetStr == "ALL" || targetStr == "*") {
    return true;
  }
  for (unsigned int i = 0; i < targetStr.length(); i++) {
    if (targetStr.charAt(i) == myNodeId) {
      return true;
    }
  }
  return false;
}

bool DataCollectionApp::handleDownlinkPacket(const String& rxData, String& cmdReceived) {
  String rxClean = rxData;
  rxClean.trim();
  String rxUpper = rxClean;
  rxUpper.toUpperCase();

  if (rxUpper.startsWith("CTRL:") || rxUpper.indexOf('*') >= 0) {
    return false;
  }

  float rssi = m_radio.getRssi();
  float snr = m_radio.getSnr();
  Serial.println();
  Serial.printf("[RX DOWNLINK] \"%s\" (RSSI: %.1f dBm, SNR: %.1f dB)\n", rxData.c_str(), rssi, snr);

  String payload = rxUpper;
  if (payload.startsWith("CMD:")) {
    payload = payload.substring(4);
    payload.trim();
  }

  if (payload.startsWith("PING")) {
    String target = "ALL";
    int colon = payload.indexOf(':');
    if (colon >= 0) {
      target = payload.substring(colon + 1);
    }
    if (isTargetMatched(target, NODE_ID)) {
      const char* stateStr = (m_nodeState == STATE_WAIT_CMD) ? "WAIT" :
                             (m_nodeState == STATE_TRANSMITTING) ? "TX" : "DONE";
      char pongMsg[64];
      snprintf(pongMsg, sizeof(pongMsg), "CTRL:PONG:%c:%d:%.3f:%s",
               NODE_ID, m_currentChannelNum, m_currentFrequency, stateStr);
      delay(random(20, 100));
      m_radio.sendControlResponse(pongMsg);
    }
    return false;
  }

  if (payload.startsWith("CFG:")) {
    int firstColon = payload.indexOf(':');
    int secondColon = payload.indexOf(':', firstColon + 1);
    if (firstColon >= 0 && secondColon > firstColon) {
      String targetNode = payload.substring(firstColon + 1, secondColon);
      float newFreq = payload.substring(secondColon + 1).toFloat();

      if (isTargetMatched(targetNode, NODE_ID) && newFreq > 400.0f && newFreq < 450.0f) {
        Serial.printf("[OTA] Frequency change request -> %.3f MHz...\n", newFreq);
        int res = m_radio.setFrequency(newFreq);
        if (res == RADIOLIB_ERR_NONE) {
          m_currentFrequency = newFreq;
          if (fabsf(newFreq - 433.175f) < 0.05f) m_currentChannelNum = 1;
          else if (fabsf(newFreq - 433.375f) < 0.05f) m_currentChannelNum = 2;
          else if (fabsf(newFreq - 433.575f) < 0.05f) m_currentChannelNum = 3;

          m_oled.showConfigUpdated(m_currentFrequency, m_currentChannelNum);

          char ackMsg[64];
          snprintf(ackMsg, sizeof(ackMsg), "CTRL:ACK:CFG:%c:%.3f", NODE_ID, m_currentFrequency);
          delay(50);
          m_radio.sendControlResponse(ackMsg);

          delay(1500);
          if (m_nodeState == STATE_WAIT_CMD) {
            m_oled.showWaitingCommand(0, m_currentFrequency, m_currentChannelNum);
          }
        } else {
          Serial.printf("[OTA FAIL] Failed to set frequency! Code: %d\n", res);
        }
      }
    }
    return false;
  }

  if (payload.startsWith("STOP") || payload.startsWith("RESET")) {
    String target = "ALL";
    int colon = payload.indexOf(':');
    if (colon >= 0) {
      target = payload.substring(colon + 1);
    }
    if (isTargetMatched(target, NODE_ID)) {
      static unsigned long lastAckStopTime = 0;
      bool wasRunning = (m_nodeState != STATE_WAIT_CMD);

      m_nodeState = STATE_WAIT_CMD;
      m_packetCount = 0;
      m_sizeIndex = 0;
      m_totalPacketsSent = 0;
      m_lastTxTime = 0;
      m_oled.showWaitingCommand(0, m_currentFrequency, m_currentChannelNum);

      if (wasRunning || millis() - lastAckStopTime > 2000) {
        lastAckStopTime = millis();
        Serial.println("[DOWNLINK] >>> STOP/RESET COMMAND RECEIVED FROM GATEWAY! <<<");
        char ackStop[64];
        snprintf(ackStop, sizeof(ackStop), "CTRL:ACK:STOP:%c", NODE_ID);
        delay(random(30, 100));
        m_radio.sendControlResponse(ackStop);
      }
    }
    return false;
  }

  if (payload.startsWith("START")) {
    String target = "ALL";
    int colon = payload.indexOf(':');
    if (colon >= 0) {
      target = payload.substring(colon + 1);
      target.trim();
    }

    if (isTargetMatched(target, NODE_ID)) {
      cmdReceived = (target == "ALL" || target == "*") ? "START:ALL" : (String("START:") + NODE_ID);
      Serial.printf("[DOWNLINK] >>> TARGET MATCHED! Node [%c] starting TX (target='%s') <<<\n",
                    NODE_ID, target.c_str());
      char ackStart[64];
      snprintf(ackStart, sizeof(ackStart), "CTRL:ACK:START:%c", NODE_ID);
      m_radio.sendControlResponse(ackStart);
      return true;
    }
    Serial.printf("[DOWNLINK] START aimed at another node (target='%s'), Node [%c] stays idle.\n",
                  target.c_str(), NODE_ID);
    return false;
  }

  return false;
}

void DataCollectionApp::handleFinishedState() {
  digitalWrite(LED_PIN, LOW);

  if (m_radio.hasRxPacket()) {
    m_radio.clearRxFlag();
    String rxData;
    if (m_radio.readDownlink(rxData)) {
      String cmdReceived = "";
      if (handleDownlinkPacket(rxData, cmdReceived)) {
        m_nodeState = STATE_TRANSMITTING;
        m_lastTxTime = 0;
        m_packetCount = 0;
        m_sizeIndex = 0;
        m_totalPacketsSent = 0;
        m_oled.showTriggered(cmdReceived.c_str(), m_currentFrequency);
        return;
      }
    }
    m_radio.startReceive();
  }
  delay(200);
}

void DataCollectionApp::handleWaitCmdState() {
  bool triggered = false;
  String cmdReceived = "";

  if (m_radio.hasRxPacket()) {
    m_radio.clearRxFlag();
    String rxData;
    if (m_radio.readDownlink(rxData)) {
      if (handleDownlinkPacket(rxData, cmdReceived)) {
        triggered = true;
      }
    }
    if (!triggered) {
      m_radio.startReceive();
    }
  }

  if (!triggered && digitalRead(BOOT_PIN) == LOW) {
    delay(50);
    if (digitalRead(BOOT_PIN) == LOW) {
      Serial.println("[MANUAL] >>> BOOT button pressed! Starting manual TX. <<<");
      triggered = true;
      cmdReceived = "BOOT BTN";
      while (digitalRead(BOOT_PIN) == LOW) delay(10);
    }
  }

  if (triggered) {
    m_radio.standby();
    Serial.println();
    Serial.println("==================================================");
    Serial.printf(" >>> [TRIGGERED] Node [%c] STARTED TRANSMITTING! <<<\n", NODE_ID);
    Serial.printf(" Trigger source  : %s\n", cmdReceived.c_str());
    Serial.printf(" Operating freq  : %.3f MHz (CH%d)\n", m_currentFrequency, m_currentChannelNum);
    Serial.println("==================================================");

    m_oled.showTriggered(cmdReceived.c_str(), m_currentFrequency);

    for (int i = 0; i < 3; i++) {
      digitalWrite(LED_PIN, HIGH); delay(80);
      digitalWrite(LED_PIN, LOW);  delay(80);
    }
    delay(500);

    m_nodeState = STATE_TRANSMITTING;
    m_lastTxTime = 0;
    m_packetCount = 0;
    m_sizeIndex = 0;
    m_totalPacketsSent = 0;
    return;
  }

  static unsigned long lastRxWatchdog = 0;
  if (millis() - lastRxWatchdog >= 2000) {
    lastRxWatchdog = millis();
    m_radio.startReceive();
  }

  static unsigned long lastWaitTime = 0;
  static int dotCount = 0;
  if (millis() - lastWaitTime >= 600) {
    lastWaitTime = millis();
    dotCount++;
    m_oled.showWaitingCommand(dotCount, m_currentFrequency, m_currentChannelNum);
    if (dotCount % 2 == 0) {
      digitalWrite(LED_PIN, HIGH);
      delay(30);
      digitalWrite(LED_PIN, LOW);
    }
  }

  delay(20);
}

void DataCollectionApp::handleTransmittingState() {
  if (m_radio.hasRxPacket()) {
    m_radio.clearRxFlag();
    String rxData;
    if (m_radio.readDownlink(rxData)) {
      String unusedCmd = "";
      handleDownlinkPacket(rxData, unusedCmd);
      if (m_nodeState != STATE_TRANSMITTING) {
        return;
      }
    }
    m_radio.startReceive();
  }

  unsigned long now = millis();
  if (now - m_lastTxTime >= m_currentInterval || m_lastTxTime == 0) {
    m_lastTxTime = now;
    m_currentInterval = TX_BASE_INTERVAL_MS + random(0, TX_JITTER_MS);

    int currentPayloadSize = PAYLOAD_SIZES[m_sizeIndex];
    char txBuffer[256];
    int headerLen = snprintf(txBuffer, sizeof(txBuffer), "%c%u*", NODE_ID, m_packetCount);
    for (int i = headerLen; i < currentPayloadSize; i++) {
      txBuffer[i] = (char)random(48, 58);
    }
    txBuffer[currentPayloadSize] = '\0';

    unsigned long airTime = 0;
    int state = m_radio.transmitDataPacket((const uint8_t*)txBuffer, (size_t)currentPayloadSize, airTime);

    m_totalPacketsSent++;

    Serial.printf("NODE:%c | FREQ:%.3fMHz | SIZE:%3dB (%d/%d) | PKT:#%02u/%d | TOTAL:%3u/600 | ToA:%lums | Result:%d | DATA:\"%s\"\n",
                  NODE_ID, m_currentFrequency, currentPayloadSize, m_sizeIndex + 1, NUM_SIZES,
                  m_packetCount, SAMPLES_PER_BURST, m_totalPacketsSent, airTime, state, txBuffer);

    m_oled.updateProgress(m_packetCount, currentPayloadSize, m_sizeIndex, state,
                          airTime, m_currentFrequency, m_currentChannelNum);

    m_packetCount++;
    if (m_packetCount >= SAMPLES_PER_BURST) {
      m_packetCount = 0;
      m_sizeIndex++;

      if (m_sizeIndex >= NUM_SIZES) {
        m_nodeState = STATE_FINISHED;
        Serial.println();
        Serial.println("==================================================");
        Serial.printf(" >>> [COMPLETE] Node [%c] TRANSMITTED ALL %u PACKETS! <<<\n",
                      NODE_ID, m_totalPacketsSent);
        Serial.printf(" Operating freq  : %.3f MHz (CH%d)\n", m_currentFrequency, m_currentChannelNum);
        Serial.printf(" Details         : 6 payload tiers (30B -> 242B) x %d pkts\n", SAMPLES_PER_BURST);
        Serial.println(" >>> NODE FINISHED AND STOPPED TRANSMITTING! <<<");
        Serial.println(" (Listening for new RESET/START commands from Gateway)");
        Serial.println("==================================================");

        m_oled.showFinished(m_currentFrequency, m_currentChannelNum, m_totalPacketsSent);

        char ackDone[64];
        snprintf(ackDone, sizeof(ackDone), "CTRL:ACK:DONE:%c", NODE_ID);
        delay(random(50, 150));
        m_radio.sendControlResponse(ackDone);
        return;
      }

      Serial.println();
      Serial.println("--------------------------------------------------");
      Serial.printf("[PROGRESS] Advancing to next payload size: %d bytes (100 pkts)...\n",
                    PAYLOAD_SIZES[m_sizeIndex]);
      Serial.println("--------------------------------------------------");
      delay(2000);
    }
  }
}

void DataCollectionApp::tick() {
  if (m_nodeState == STATE_FINISHED) {
    handleFinishedState();
  } else if (m_nodeState == STATE_WAIT_CMD) {
    handleWaitCmdState();
  } else {
    handleTransmittingState();
  }
}
