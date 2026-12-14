#include "lora_tinyml_radio.h"
#include "lorawan.h"
#include <math.h>
#include <string.h>

static volatile bool s_rxDoneFlag = false;

static void IRAM_ATTR onLoRaDio0() {
  s_rxDoneFlag = true;
}

LoRaTinyMLRadio::LoRaTinyMLRadio()
    : m_spi(VSPI),
      m_radio(new Module(LORA_NSS, LORA_DIO0, LORA_RST, RADIOLIB_NC, m_spi)),
      m_ulFcnt(0) {}

int LoRaTinyMLRadio::begin(float initialFreq) {
  m_spi.begin(LORA_SCK, LORA_MISO, LORA_MOSI, LORA_NSS);
  return m_radio.begin(initialFreq, LORA_BW, LORA_SF, LORA_CR,
                       LORA_SYNC_WORD, LORA_POWER, LORA_PREAMBLE);
}

void LoRaTinyMLRadio::armReceive() {
  s_rxDoneFlag = false;
  m_radio.setDio0Action(onLoRaDio0, RISING);
  m_radio.startReceive();
}

void LoRaTinyMLRadio::switchFrequency(float freq) {
  m_radio.standby();
  m_radio.setFrequency(freq);
}

bool LoRaTinyMLRadio::hasRxPacket() const {
  return s_rxDoneFlag || (digitalRead(LORA_DIO0) == HIGH);
}

void LoRaTinyMLRadio::clearRxFlag() {
  s_rxDoneFlag = false;
}

bool LoRaTinyMLRadio::parseAckMessage(const String& msg, uint32_t expectedSeq,
                                      float& outRssi, float& outSnr) {
  String clean = msg;
  clean.trim();
  if (!clean.startsWith("ACK:")) return false;
  int p1 = clean.indexOf(':', 4);
  if (p1 < 0 || clean.charAt(4) != NODE_ID) return false;
  int p2 = clean.indexOf(':', p1 + 1);
  if (p2 < 0) return false;
  uint32_t pktId = (uint32_t)clean.substring(p1 + 1, p2).toInt();
  if (pktId != expectedSeq) return false;
  int p3 = clean.indexOf(':', p2 + 1);
  if (p3 < 0) return false;
  outRssi = clean.substring(p2 + 1, p3).toFloat();
  outSnr = clean.substring(p3 + 1).toFloat();
  return true;
}

bool LoRaTinyMLRadio::isTargetMatched(String targetStr, char myNodeId) {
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

void LoRaTinyMLRadio::sendControlResponse(const char* msg) {
  uint8_t lwPhy[256];
  size_t lwPhyLen = 0;
  size_t msgLen = strlen(msg);
  size_t appLen = (msgLen > LORAWAN_MAX_APP_PAYLOAD) ? LORAWAN_MAX_APP_PAYLOAD : msgLen;
  lorawan_encode_frame(LORAWAN_MTYPE_UNCONFIRMED_UP,
                       lorawan_node_to_devaddr(NODE_ID),
                       0,
                       m_ulFcnt++,
                       LORAWAN_FPORT_CTRL,
                       (const uint8_t*)msg,
                       appLen,
                       LORAWAN_DEFAULT_NWKSKEY,
                       LORAWAN_DEFAULT_APPSKEY,
                       lwPhy,
                       &lwPhyLen);

  m_radio.clearDio0Action();
  m_radio.standby();
  int state = m_radio.transmit(lwPhy, lwPhyLen);
  if (state == RADIOLIB_ERR_NONE) {
    Serial.printf("[CTRL TX LoRaWAN] Sent: %s\n", msg);
  } else {
    Serial.printf("[CTRL TX LoRaWAN] Error: %d\n", state);
  }
  armReceive();
}

bool LoRaTinyMLRadio::readDownlink(String& outPayload) {
  size_t rawLen = m_radio.getPacketLength();
  if (rawLen == 0 || rawLen > 255) return false;
  uint8_t rawBuf[256];
  int rxState = m_radio.readData(rawBuf, rawLen);
  if (rxState != RADIOLIB_ERR_NONE) return false;

  LoRaWANFrame lwFrame;
  if (!lorawan_decode_frame(rawBuf, rawLen, LORAWAN_DEFAULT_NWKSKEY, LORAWAN_DEFAULT_APPSKEY, &lwFrame)) {
    return false;
  }
  if (!lwFrame.isDownlink) return false;
  uint32_t myDevAddr = lorawan_node_to_devaddr(NODE_ID);
  if (lwFrame.devAddr != myDevAddr && lwFrame.devAddr != LORAWAN_DEVADDR_BROADCAST) {
    return false;
  }
  outPayload = String((const char*)lwFrame.appPayload);
  return (outPayload.length() > 0);
}

void LoRaTinyMLRadio::handleDownlinkCommand(const String& rxData, TelemetryHistory& telemetry,
                                            QueueHandle_t txQueue, QueueHandle_t hopQueue,
                                            volatile bool& resetSeqRequested) {
  String rxClean = rxData;
  rxClean.trim();
  String rxUpper = rxClean;
  rxUpper.toUpperCase();

  if (rxUpper.startsWith("CTRL:") || rxUpper.startsWith("ACK:") || rxUpper.indexOf('*') >= 0) {
    return;
  }

  float rxRssi = m_radio.getRSSI();
  float rxSnr = m_radio.getSNR();
  Serial.printf("[RX DOWNLINK] \"%s\" (RSSI: %.1f dBm, SNR: %.1f dB)\n",
                rxClean.c_str(), rxRssi, rxSnr);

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
      NodeState st = telemetry.getNodeState();
      const char* stateStr = (st == STATE_WAIT_CMD) ? "WAIT" :
                             (st == STATE_TRANSMITTING) ? "TX" : "FINISHED";
      char pongMsg[64];
      snprintf(pongMsg, sizeof(pongMsg), "CTRL:PONG:%c:%d:%.3f:%s",
               NODE_ID, telemetry.getCurrentChannel() + 1, telemetry.getCurrentFreq(), stateStr);
      vTaskDelay(pdMS_TO_TICKS(random(20, 100)));
      sendControlResponse(pongMsg);
    }
    return;
  }

  if (payload.startsWith("CFG:")) {
    int firstColon = payload.indexOf(':');
    int secondColon = payload.indexOf(':', firstColon + 1);
    if (firstColon >= 0 && secondColon > firstColon) {
      String targetNode = payload.substring(firstColon + 1, secondColon);
      float newFreq = payload.substring(secondColon + 1).toFloat();
      if (isTargetMatched(targetNode, NODE_ID) && newFreq > 400.0f && newFreq < 450.0f) {
        m_radio.standby();
        int res = m_radio.setFrequency(newFreq);
        if (res == RADIOLIB_ERR_NONE) {
          int matchedCh = -1;
          for (int i = 0; i < TINYML_NUM_CHANNELS; i++) {
            if (fabsf(newFreq - CHANNELS[i]) < 0.05f) {
              matchedCh = i;
              break;
            }
          }
          telemetry.setChannelAndFreq(matchedCh, newFreq);
          char ackMsg[64];
          snprintf(ackMsg, sizeof(ackMsg), "CTRL:ACK:CFG:%c:%.3f", NODE_ID, telemetry.getCurrentFreq());
          vTaskDelay(pdMS_TO_TICKS(50));
          sendControlResponse(ackMsg);
        }
      }
    }
    return;
  }

  if (payload.startsWith("SIZE:") || payload.startsWith("PAYLOAD:")) {
    int firstColon = payload.indexOf(':');
    int secondColon = payload.indexOf(':', firstColon + 1);
    if (firstColon >= 0 && secondColon > firstColon) {
      String targetNode = payload.substring(firstColon + 1, secondColon);
      int newSize = payload.substring(secondColon + 1).toInt();
      if (isTargetMatched(targetNode, NODE_ID)) {
        if (newSize == 0 || (newSize >= 4 && newSize <= 242)) {
          telemetry.setConfiguredPayloadSize((uint8_t)newSize);
          Serial.printf("[DOWNLINK] Cấu hình Payload size -> %d B (%s)\n",
                        newSize, (newSize == 0) ? "AUTO 6-Tier Sweep" : "Fixed");
          char ackSize[64];
          snprintf(ackSize, sizeof(ackSize), "CTRL:ACK:SIZE:%c:%d", NODE_ID, newSize);
          vTaskDelay(pdMS_TO_TICKS(random(30, 80)));
          sendControlResponse(ackSize);
        }
      }
    }
    return;
  }

  if (payload.startsWith("MODE:")) {
    int firstColon = payload.indexOf(':');
    int secondColon = payload.indexOf(':', firstColon + 1);
    if (firstColon >= 0 && secondColon > firstColon) {
      String targetNode = payload.substring(firstColon + 1, secondColon);
      String modeArg = payload.substring(secondColon + 1);
      modeArg.trim();
      if (isTargetMatched(targetNode, NODE_ID)) {
        int newMode = -1;
        if (modeArg == "TINYML" || modeArg == "2") newMode = 2;
        else if (modeArg == "RANDOM" || modeArg == "1") newMode = 1;
        else if (modeArg == "FIXED" || modeArg == "0") newMode = 0;

        if (newMode >= 0) {
          telemetry.saveHoppingMode(newMode);
          const char* mLabel = (newMode == 2) ? "TINYML" : (newMode == 1 ? "RANDOM" : "FIXED");
          Serial.printf("[DOWNLINK] >>> CMD:MODE -> %s (%d) (saved to NVS) <<<\n", mLabel, newMode);
          char ackMode[64];
          snprintf(ackMode, sizeof(ackMode), "CTRL:ACK:MODE:%c:%s", NODE_ID, mLabel);
          vTaskDelay(pdMS_TO_TICKS(random(30, 80)));
          sendControlResponse(ackMode);
        }
      }
    }
    return;
  }

  if (payload.startsWith("STOP") || payload.startsWith("RESET")) {
    String target = "ALL";
    int colon = payload.indexOf(':');
    if (colon >= 0) {
      target = payload.substring(colon + 1);
    }
    if (isTargetMatched(target, NODE_ID)) {
      static unsigned long lastAckStopTime = 0;
      bool wasRunning = (telemetry.getNodeState() != STATE_WAIT_CMD);

      telemetry.setNodeState(STATE_WAIT_CMD);
      resetSeqRequested = true;
      xQueueReset(txQueue);
      telemetry.reset();
      xQueueReset(hopQueue);
      digitalWrite(LED_PIN, LOW);

      if (wasRunning || millis() - lastAckStopTime > 2000) {
        lastAckStopTime = millis();
        Serial.println("[DOWNLINK] >>> CMD:STOP received -> WAIT mode <<<");
        char ackStop[64];
        snprintf(ackStop, sizeof(ackStop), "CTRL:ACK:STOP:%c", NODE_ID);
        vTaskDelay(pdMS_TO_TICKS(random(30, 100)));
        sendControlResponse(ackStop);
      }
    }
    return;
  }

  if (payload.startsWith("START")) {
    String target = "ALL";
    int colon = payload.indexOf(':');
    if (colon >= 0) {
      target = payload.substring(colon + 1);
    }
    if (isTargetMatched(target, NODE_ID)) {
      Serial.printf("[DOWNLINK] >>> CMD:START matched Node [%c] <<<\n", NODE_ID);
      char ackStart[64];
      snprintf(ackStart, sizeof(ackStart), "CTRL:ACK:START:%c", NODE_ID);
      sendControlResponse(ackStart);

      telemetry.reset();
      xQueueReset(hopQueue);
      xQueueReset(txQueue);
      resetSeqRequested = true;
      telemetry.setNodeState(STATE_TRANSMITTING);
    }
  }
}

bool LoRaTinyMLRadio::transmitConfirmedAndWaitAck(
    const TxJob& job, TelemetryHistory& telemetry, QueueHandle_t txQueue,
    QueueHandle_t hopQueue, volatile bool& resetSeqRequested,
    bool& outAckOk, float& outRssi, float& outSnr, unsigned long& outAirTime) {
  uint8_t payload[256];
  memset(payload, 'X', sizeof(payload));
  payload[0] = (uint8_t)NODE_ID;
  payload[1] = (uint8_t)((job.seq >> 8) & 0xFF);
  payload[2] = (uint8_t)(job.seq & 0xFF);
  payload[3] = job.size;

  uint8_t lwPhy[256];
  size_t lwPhyLen = 0;
  size_t appLen = (job.size > LORAWAN_MAX_APP_PAYLOAD) ? LORAWAN_MAX_APP_PAYLOAD : (size_t)job.size;
  lorawan_encode_frame(LORAWAN_MTYPE_CONFIRMED_UP,
                       lorawan_node_to_devaddr(NODE_ID),
                       0,
                       m_ulFcnt++,
                       LORAWAN_FPORT_DATA,
                       payload,
                       appLen,
                       LORAWAN_DEFAULT_NWKSKEY,
                       LORAWAN_DEFAULT_APPSKEY,
                       lwPhy,
                       &lwPhyLen);

  m_radio.clearDio0Action();
  m_radio.standby();
  digitalWrite(LED_PIN, HIGH);
  unsigned long tTx = millis();
  int txState = m_radio.transmit(lwPhy, lwPhyLen);
  outAirTime = millis() - tTx;

  outAckOk = false;
  outRssi = -120.0f;
  outSnr = -20.0f;

  if (txState == RADIOLIB_ERR_NONE) {
    s_rxDoneFlag = false;
    m_radio.setDio0Action(onLoRaDio0, RISING);
    int rxStart = m_radio.startReceive();
    digitalWrite(LED_PIN, LOW);

    if (rxStart == RADIOLIB_ERR_NONE) {
      unsigned long waitStart = millis();
      while (millis() - waitStart < ACK_TIMEOUT_MS) {
        if (hasRxPacket()) {
          clearRxFlag();
          String rxMsg;
          if (readDownlink(rxMsg)) {
            if (parseAckMessage(rxMsg, job.seq, outRssi, outSnr)) {
              outAckOk = true;
              break;
            }
            handleDownlinkCommand(rxMsg, telemetry, txQueue, hopQueue, resetSeqRequested);
            if (telemetry.getNodeState() != STATE_TRANSMITTING) {
              break;
            }
          }
          m_radio.startReceive();
        }
        vTaskDelay(pdMS_TO_TICKS(1));
      }
    }
  } else {
    digitalWrite(LED_PIN, LOW);
  }

  armReceive();
  return true;
}
