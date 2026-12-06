/*
 * LoRa End-Node with Real TinyML Channel Hopping (ESP32 + Ra-02 + OLED)
 * -------------------------------------------------------------------------
 * - TFLite Micro (GRU_RNN FlatBuffer) via TinyMLChannelEngine
 * - Dual-Core FreeRTOS SMP (Core 0: Real-Time RF + ACK, Core 1: TinyML/Sensor/OLED)
 * - Closed-loop Gateway ACK parsing: "ACK:<Node>:<PktID>:<RSSI>:<SNR>"
 * - Feature alignment: W = 10 steps x 9 features (rolling_loss_10, Z-score O(1))
 * - Modes: 0 = Fixed, 1 = Random Hopping, 2 = TinyML Predictive Hopping
 *   Control: Gateway LoRa CMD (START/STOP/PING/CFG), BOOT button, or Serial
 *   (START, STOP, MODE=0, MODE=1, MODE=2, RESET, STAT)
 */

#include <Arduino.h>
#include <SPI.h>
#include <Wire.h>
#include <Preferences.h>
#include <RadioLib.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include "model.h"
#include "tinyml_engine.h"
#include "lorawan.h"

static uint32_t g_ulFcnt = 0;

// ── Node & Experiment Configuration ─────────────────────────────────────────
#define NODE_ID               'B'    // 'A', 'B', or 'C'
#define DEFAULT_CHANNEL_IDX   ((NODE_ID == 'A') ? 0 : ((NODE_ID == 'B') ? 1 : 2))
#define DEFAULT_HOPPING_MODE   2     // 0: Fixed, 1: Random, 2: TinyML
#define PAYLOAD_SIZE          30     // Default payload size (bytes)
static const uint8_t PAYLOAD_SIZES[6] = {30, 74, 118, 162, 206, 242};
#define MAX_EXPERIMENT_PACKETS 1000  // Maximum packets per evaluation session
#define TX_INTERVAL_MS      3000     // Base TX period (ms) + 0..500 ms jitter
#define ACK_TIMEOUT_MS      1500     // Closed-loop ACK wait window (ms)

// ── Hardware Pin Mapping (ESP32 DevKit V1) ──────────────────────────────────
#define LORA_MOSI             27
#define LORA_MISO             19
#define LORA_SCK              18
#define LORA_NSS               5
#define LORA_RST              14
#define LORA_DIO0             26

#define OLED_SDA              21
#define OLED_SCL              22
#define OLED_WIDTH           128
#define OLED_HEIGHT           64
#define LED_PIN                2
#define BOOT_PIN               0

enum NodeState {
  STATE_WAIT_CMD = 0,
  STATE_TRANSMITTING = 1,
  STATE_FINISHED = 2
};

// ── LoRa PHY Parameters (Synced with 3-channel Gateway CM4) ─────────────────
const float CHANNELS[TINYML_NUM_CHANNELS] = {433.175f, 433.375f, 433.575f};
#define LORA_BW            125.0f
#define LORA_SF                7
#define LORA_CR                5
#define LORA_SYNC_WORD      0x12
#define LORA_POWER            17
#define LORA_PREAMBLE          8

// ── Hardware & TFLM Objects ─────────────────────────────────────────────────
SPIClass loRaSPI(VSPI);
SX1278 radio = new Module(LORA_NSS, LORA_DIO0, LORA_RST, RADIOLIB_NC, loRaSPI);
Adafruit_SSD1306 display(OLED_WIDTH, OLED_HEIGHT, &Wire, -1);
TinyMLChannelEngine tinymlEngine;
bool oledOk = false;

// ── Observation Feature Struct (10 x 9 aligned with 03_generate_dataset.py) ─
struct ObservationStep {
  float is_loss;
  float rssi;
  float snr;
  float payload_size;
  float rolling_loss_10;
  float consecutive_loss;
  float delta_rssi;
  float delta_snr;
  float current_channel;
};

struct TxJob {
  uint32_t seq;
  uint8_t size;
};

struct HopDecision {
  int targetChannel;
  unsigned long inferUs;
  float probs[TINYML_NUM_CHANNELS];
};

// ── FreeRTOS Synchronization Primitives ─────────────────────────────────────
QueueHandle_t xTxQueue = nullptr;
QueueHandle_t xHopDecisionQueue = nullptr;
SemaphoreHandle_t xHistoryMutex = nullptr;
TaskHandle_t hTinyMLTask = nullptr;

// ── Shared Telemetry & History State (Protected by xHistoryMutex) ───────────
volatile NodeState g_nodeState = STATE_WAIT_CMD;
volatile bool g_resetSeqRequested = false;
volatile uint8_t g_configuredPayloadSize = 0;  // 0 = Auto 6-tier sweep (30..242B), >0 = fixed size
volatile int g_hoppingMode = DEFAULT_HOPPING_MODE;
int g_currentChannel = DEFAULT_CHANNEL_IDX;
float g_currentFreq = CHANNELS[DEFAULT_CHANNEL_IDX];
uint32_t g_packetCount = 0;
uint32_t g_ackCount = 0;
uint32_t g_hopCount = 0;
uint32_t g_packetsOnChannel = 0;
uint64_t g_totalInferUs = 0;
uint32_t g_inferSamples = 0;
double g_sumRssi = 0.0;
double g_sumSnr = 0.0;
float g_lastRssi = -120.0f;
float g_lastSnr = -20.0f;
unsigned long g_lastInferUs = 0;
bool g_lastAckOk = false;

ObservationStep g_historyBuffer[TINYML_WINDOW_STEPS];
int g_historyCount = 0;
float g_prevRssi = 0.0f;
float g_prevSnr = 0.0f;
int g_consecutiveLoss = 0;

// ── DIO0 Interrupt Flag for RadioLib Non-Blocking ACK Receive ───────────────
volatile bool g_rxDoneFlag = false;
void IRAM_ATTR onLoRaDio0() {
  g_rxDoneFlag = true;
}

void resetTelemetryStats() {
  xSemaphoreTake(xHistoryMutex, portMAX_DELAY);
  g_packetCount = 0;
  g_ackCount = 0;
  g_hopCount = 0;
  g_packetsOnChannel = 0;
  g_totalInferUs = 0;
  g_inferSamples = 0;
  g_sumRssi = 0.0;
  g_sumSnr = 0.0;
  g_lastInferUs = 0;
  g_lastAckOk = false;
  g_historyCount = 0;
  g_consecutiveLoss = 0;
  xSemaphoreGive(xHistoryMutex);
  xQueueReset(xHopDecisionQueue);
  Serial.println("[SYS] Telemetry statistics and sliding window reset.");
}

void printSummaryReport() {
  xSemaphoreTake(xHistoryMutex, portMAX_DELAY);
  uint32_t tx = g_packetCount;
  uint32_t ack = g_ackCount;
  uint32_t hops = g_hopCount;
  float pdr = (tx > 0) ? (100.0f * (float)ack / (float)tx) : 0.0f;
  float rssiAvg = (ack > 0) ? (float)(g_sumRssi / (double)ack) : -120.0f;
  float snrAvg = (ack > 0) ? (float)(g_sumSnr / (double)ack) : -20.0f;
  float inferAvg = (g_inferSamples > 0) ? (float)((double)g_totalInferUs / (double)g_inferSamples) : 0.0f;
  int mode = g_hoppingMode;
  NodeState st = g_nodeState;
  xSemaphoreGive(xHistoryMutex);

  const char* modeStr = (mode == 0) ? "FIXED" : (mode == 1 ? "RANDOM" : "TINYML");
  const char* stateStr = (st == STATE_WAIT_CMD) ? "WAIT" : "TX";
  Serial.printf("[SUMMARY] Node=%c | State=%s | Mode=%s | TX=%lu | ACK=%lu | PDR=%.2f%% | RSSI_TB=%.2f dBm | SNR_TB=%.2f dB | Hops=%lu | Infer_TB=%.1f us\n",
                NODE_ID, stateStr, modeStr, (unsigned long)tx, (unsigned long)ack,
                pdr, rssiAvg, snrAvg, (unsigned long)hops, inferAvg);
}

void pushObservation(bool ackOk, float rssiVal, float snrVal, float payloadSz, int chIdx) {
  xSemaphoreTake(xHistoryMutex, portMAX_DELAY);

  ObservationStep step;
  step.is_loss = ackOk ? 0.0f : 1.0f;
  step.rssi = ackOk ? rssiVal : -120.0f;
  step.snr = ackOk ? snrVal : -20.0f;
  step.payload_size = payloadSz;
  step.current_channel = (float)chIdx;

  if (!ackOk) {
    g_consecutiveLoss++;
  } else {
    g_consecutiveLoss = 0;
  }
  step.consecutive_loss = (float)g_consecutiveLoss;

  if (g_historyCount == 0) {
    step.delta_rssi = 0.0f;
    step.delta_snr = 0.0f;
  } else {
    step.delta_rssi = step.rssi - g_prevRssi;
    step.delta_snr = step.snr - g_prevSnr;
  }
  g_prevRssi = step.rssi;
  g_prevSnr = step.snr;

  if (g_historyCount < TINYML_WINDOW_STEPS) {
    g_historyBuffer[g_historyCount++] = step;
  } else {
    for (int i = 0; i < TINYML_WINDOW_STEPS - 1; i++) {
      g_historyBuffer[i] = g_historyBuffer[i + 1];
    }
    g_historyBuffer[TINYML_WINDOW_STEPS - 1] = step;
  }

  float lossSum = 0.0f;
  for (int i = 0; i < g_historyCount; i++) {
    lossSum += g_historyBuffer[i].is_loss;
  }
  g_historyBuffer[g_historyCount - 1].rolling_loss_10 =
      (g_historyCount > 0) ? (lossSum / (float)g_historyCount) : 0.0f;

  g_packetCount++;
  g_packetsOnChannel++;
  g_lastAckOk = ackOk;
  if (ackOk) {
    g_ackCount++;
    g_sumRssi += (double)rssiVal;
    g_sumSnr += (double)snrVal;
    g_lastRssi = rssiVal;
    g_lastSnr = snrVal;
  } else {
    g_lastRssi = -120.0f;
    g_lastSnr = -20.0f;
  }

  xSemaphoreGive(xHistoryMutex);
}

bool parseAckMessage(const String& msg, uint32_t expectedSeq, float& outRssi, float& outSnr) {
  // Expected format: "ACK:<Node>:<PktID>:<RSSI>:<SNR>"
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

bool isTargetMatched(String targetStr, char myNodeId) {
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

void sendControlResponse(const char* msg) {
  uint8_t lwPhy[256];
  size_t lwPhyLen = 0;
  size_t msgLen = strlen(msg);
  size_t appLen = (msgLen > LORAWAN_MAX_APP_PAYLOAD) ? LORAWAN_MAX_APP_PAYLOAD : msgLen;
  lorawan_encode_frame(LORAWAN_MTYPE_UNCONFIRMED_UP,
                       lorawan_node_to_devaddr(NODE_ID),
                       0,
                       g_ulFcnt++,
                       LORAWAN_FPORT_CTRL,
                       (const uint8_t*)msg,
                       appLen,
                       LORAWAN_DEFAULT_NWKSKEY,
                       LORAWAN_DEFAULT_APPSKEY,
                       lwPhy,
                       &lwPhyLen);

  radio.clearDio0Action();
  radio.standby();
  int state = radio.transmit(lwPhy, lwPhyLen);
  if (state == RADIOLIB_ERR_NONE) {
    Serial.printf("[CTRL TX LoRaWAN] Sent: %s\n", msg);
  } else {
    Serial.printf("[CTRL TX LoRaWAN] Error: %d\n", state);
  }
  g_rxDoneFlag = false;
  radio.setDio0Action(onLoRaDio0, RISING);
  radio.startReceive();
}

bool readLoRaWANDownlink(String& outPayload) {
  size_t rawLen = radio.getPacketLength();
  if (rawLen == 0 || rawLen > 255) return false;
  uint8_t rawBuf[256];
  int rxState = radio.readData(rawBuf, rawLen);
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

void handleDownlinkCommand(const String& rxData) {
  String rxClean = rxData;
  rxClean.trim();
  String rxUpper = rxClean;
  rxUpper.toUpperCase();

  // Ignore CTRL echoes, telemetry data packets, or ACK frames
  if (rxUpper.startsWith("CTRL:") || rxUpper.startsWith("ACK:") || rxUpper.indexOf('*') >= 0) {
    return;
  }

  float rxRssi = radio.getRSSI();
  float rxSnr = radio.getSNR();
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
      const char* stateStr = (g_nodeState == STATE_WAIT_CMD) ? "WAIT" :
                             (g_nodeState == STATE_TRANSMITTING) ? "TX" : "FINISHED";
      char pongMsg[64];
      snprintf(pongMsg, sizeof(pongMsg), "CTRL:PONG:%c:%d:%.3f:%s",
               NODE_ID, g_currentChannel + 1, g_currentFreq, stateStr);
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
        radio.standby();
        int res = radio.setFrequency(newFreq);
        if (res == RADIOLIB_ERR_NONE) {
          g_currentFreq = newFreq;
          for (int i = 0; i < TINYML_NUM_CHANNELS; i++) {
            if (fabsf(newFreq - CHANNELS[i]) < 0.05f) {
              g_currentChannel = i;
              break;
            }
          }
          char ackMsg[64];
          snprintf(ackMsg, sizeof(ackMsg), "CTRL:ACK:CFG:%c:%.3f", NODE_ID, g_currentFreq);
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
          g_configuredPayloadSize = (uint8_t)newSize;
          Serial.printf("[DOWNLINK] Cấu hình Payload size -> %d B (%s)\n",
                        g_configuredPayloadSize,
                        (g_configuredPayloadSize == 0) ? "AUTO 6-Tier Sweep" : "Fixed");
          char ackSize[64];
          snprintf(ackSize, sizeof(ackSize), "CTRL:ACK:SIZE:%c:%d", NODE_ID, g_configuredPayloadSize);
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
          g_hoppingMode = newMode;
          Preferences prefs;
          if (prefs.begin("lora_cfg", false)) {
            prefs.putInt("hopping_mode", newMode);
            prefs.end();
          }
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
      bool wasRunning = (g_nodeState != STATE_WAIT_CMD);

      g_nodeState = STATE_WAIT_CMD;
      g_resetSeqRequested = true;
      xQueueReset(xTxQueue);
      resetTelemetryStats();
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

      resetTelemetryStats();
      xQueueReset(xTxQueue);
      g_resetSeqRequested = true;
      g_nodeState = STATE_TRANSMITTING;
    }
  }
}

// ── Core 0 Task: Real-Time LoRa Radio TX + ACK RX + Downlink CMD (Prio 3) ──
void vTaskLoRaRadio(void* pvParameters) {
  TxJob job;
  uint8_t payload[256];
  unsigned long lastRxWatchdog = 0;

  g_rxDoneFlag = false;
  radio.setDio0Action(onLoRaDio0, RISING);
  radio.startReceive();

  for (;;) {
    // Poll RX packets while waiting for TxJob (covers both WAIT_CMD and inter-TX gaps)
    if (g_rxDoneFlag || digitalRead(LORA_DIO0) == HIGH) {
      g_rxDoneFlag = false;
      String rxMsg;
      if (readLoRaWANDownlink(rxMsg)) {
        handleDownlinkCommand(rxMsg);
      }
      radio.startReceive();
    }

    if (millis() - lastRxWatchdog >= 2000) {
      lastRxWatchdog = millis();
      radio.startReceive();
    }

    if (xQueueReceive(xTxQueue, &job, pdMS_TO_TICKS(20)) == pdTRUE) {
      if (g_nodeState != STATE_TRANSMITTING) {
        continue;
      }

      int mode = g_hoppingMode;
      int nextCh = g_currentChannel;

      if (mode == 0) {
        nextCh = DEFAULT_CHANNEL_IDX;
      } else if (mode == 1) {
        nextCh = (int)random(0, TINYML_NUM_CHANNELS);
      } else {
        HopDecision dec;
        while (xQueueReceive(xHopDecisionQueue, &dec, 0) == pdTRUE) {
          nextCh = dec.targetChannel;
        }
      }

      if (nextCh != g_currentChannel) {
        g_currentChannel = nextCh;
        g_currentFreq = CHANNELS[g_currentChannel];
        radio.standby();
        radio.setFrequency(g_currentFreq);
        xSemaphoreTake(xHistoryMutex, portMAX_DELAY);
        g_hopCount++;
        g_packetsOnChannel = 0;
        xSemaphoreGive(xHistoryMutex);
      }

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
                           g_ulFcnt++,
                           LORAWAN_FPORT_DATA,
                           payload,
                           appLen,
                           LORAWAN_DEFAULT_NWKSKEY,
                           LORAWAN_DEFAULT_APPSKEY,
                           lwPhy,
                           &lwPhyLen);

      radio.clearDio0Action();
      radio.standby();
      digitalWrite(LED_PIN, HIGH);
      unsigned long tTx = millis();
      int txState = radio.transmit(lwPhy, lwPhyLen);
      unsigned long airTime = millis() - tTx;

      bool ackReceived = false;
      float ackRssi = -120.0f;
      float ackSnr = -20.0f;

      if (txState == RADIOLIB_ERR_NONE) {
        // Switch immediately to RX before LED/logging so no ACK preamble is missed
        g_rxDoneFlag = false;
        radio.setDio0Action(onLoRaDio0, RISING);
        int rxStart = radio.startReceive();
        digitalWrite(LED_PIN, LOW);

        if (rxStart == RADIOLIB_ERR_NONE) {
          unsigned long waitStart = millis();
          while (millis() - waitStart < ACK_TIMEOUT_MS) {
            if (g_rxDoneFlag || digitalRead(LORA_DIO0) == HIGH) {
              g_rxDoneFlag = false;
              String rxMsg;
              if (readLoRaWANDownlink(rxMsg)) {
                if (parseAckMessage(rxMsg, job.seq, ackRssi, ackSnr)) {
                  ackReceived = true;
                  break;
                }
                handleDownlinkCommand(rxMsg);
                if (g_nodeState != STATE_TRANSMITTING) {
                  break;
                }
              }
              radio.startReceive();
            }
            vTaskDelay(pdMS_TO_TICKS(1));
          }
        }
      } else {
        digitalWrite(LED_PIN, LOW);
      }

      // Keep listening continuously after TX+ACK for Gateway CMD:STOP / CMD:PING
      g_rxDoneFlag = false;
      radio.setDio0Action(onLoRaDio0, RISING);
      radio.startReceive();
      lastRxWatchdog = millis();

      if (g_nodeState != STATE_TRANSMITTING) {
        continue;
      }

      pushObservation(ackReceived, ackRssi, ackSnr, (float)job.size, g_currentChannel);

      if (hTinyMLTask != nullptr && mode == 2) {
        xTaskNotifyGive(hTinyMLTask);
      }

      xSemaphoreTake(xHistoryMutex, portMAX_DELAY);
      float pdr = (g_packetCount > 0) ? (100.0f * (float)g_ackCount / (float)g_packetCount) : 0.0f;
      uint32_t hops = g_hopCount;
      unsigned long infUs = g_lastInferUs;
      xSemaphoreGive(xHistoryMutex);

      Serial.printf("[TX] Node=%c | Mode=%d | Pkt=#%lu | CH=%d (%.3f MHz) | ACK=%s | RSSI=%.1f dBm | SNR=%.1f dB | PDR=%.1f%% | Hops=%lu | ToA=%lums | Inf=%luus\n",
                    NODE_ID, mode, (unsigned long)job.seq, g_currentChannel + 1,
                    CHANNELS[g_currentChannel], ackReceived ? "OK" : "LOSS",
                    ackRssi, ackSnr, pdr, (unsigned long)hops, airTime, infUs);

      if (job.seq % 20 == 0) {
        printSummaryReport();
      }

      if (job.seq >= MAX_EXPERIMENT_PACKETS) {
        g_nodeState = STATE_FINISHED;
        printSummaryReport();
        Serial.printf("[EXPERIMENT] >>> REACHED %u PACKETS -> FINISHED! <<<\n", MAX_EXPERIMENT_PACKETS);
        char doneMsg[64];
        snprintf(doneMsg, sizeof(doneMsg), "CTRL:ACK:DONE:%c", NODE_ID);
        vTaskDelay(pdMS_TO_TICKS(random(50, 150)));
        sendControlResponse(doneMsg);
      }
    }
  }
}

// ── Core 1 Task: TinyML Inference Engine (Priority 2, 8192 B) ───────────────
void vTaskTinyML(void* pvParameters) {
  float localMatrix[TINYML_WINDOW_STEPS][TINYML_NUM_FEATURES];

  for (;;) {
    ulTaskNotifyTake(pdTRUE, portMAX_DELAY);

    xSemaphoreTake(xHistoryMutex, portMAX_DELAY);
    int cnt = g_historyCount;
    int curCh = g_currentChannel;
    uint32_t consecLoss = g_consecutiveLoss;
    uint32_t pktsOnCh = g_packetsOnChannel;
    int startIdx = TINYML_WINDOW_STEPS - cnt;
    for (int step = 0; step < TINYML_WINDOW_STEPS; step++) {
      if (cnt == 0) {
        for (int f = 0; f < TINYML_NUM_FEATURES; f++) {
          localMatrix[step][f] = SCALER_MEAN[f];
        }
      } else {
        int b = (step < startIdx) ? 0 : (step - startIdx);
        localMatrix[step][0] = g_historyBuffer[b].is_loss;
        localMatrix[step][1] = g_historyBuffer[b].rssi;
        localMatrix[step][2] = g_historyBuffer[b].snr;
        localMatrix[step][3] = g_historyBuffer[b].payload_size;
        localMatrix[step][4] = g_historyBuffer[b].rolling_loss_10;
        localMatrix[step][5] = g_historyBuffer[b].consecutive_loss;
        localMatrix[step][6] = g_historyBuffer[b].delta_rssi;
        localMatrix[step][7] = g_historyBuffer[b].delta_snr;
        localMatrix[step][8] = g_historyBuffer[b].current_channel;
      }
    }
    xSemaphoreGive(xHistoryMutex);

    HopDecision dec;
    dec.targetChannel = tinymlEngine.predict(localMatrix, dec.probs, dec.inferUs);

    // Hysteresis + hop cooldown: ignore single transient loss and avoid ping-ponging right after a hop
    if (consecLoss < 2 || pktsOnCh < 2) {
      dec.targetChannel = curCh;
    } else if (dec.targetChannel == curCh) {
      int bestAlt = (curCh + 1) % TINYML_NUM_CHANNELS;
      for (int c = 0; c < TINYML_NUM_CHANNELS; c++) {
        if (c != curCh && dec.probs[c] > dec.probs[bestAlt]) {
          bestAlt = c;
        }
      }
      dec.targetChannel = bestAlt;
    }

    xSemaphoreTake(xHistoryMutex, portMAX_DELAY);
    g_lastInferUs = dec.inferUs;
    g_totalInferUs += dec.inferUs;
    g_inferSamples++;
    xSemaphoreGive(xHistoryMutex);

    xQueueSend(xHopDecisionQueue, &dec, 0);
  }
}

// ── Core 1 Task: Sensor App + BOOT Button + Serial Control (Priority 1) ─────
void vTaskSensorApp(void* pvParameters) {
  uint32_t seqCounter = 0;
  unsigned long lastTx = 0;
  unsigned long nextDelay = 0;

  for (;;) {
    if (g_resetSeqRequested) {
      g_resetSeqRequested = false;
      seqCounter = 0;
      lastTx = 0;
      nextDelay = 0;
    }

    while (Serial.available() > 0) {
      String cmd = Serial.readStringUntil('\n');
      cmd.trim();
      cmd.toUpperCase();
      if (cmd == "START") {
        resetTelemetryStats();
        xQueueReset(xTxQueue);
        seqCounter = 0;
        lastTx = 0;
        nextDelay = 0;
        g_nodeState = STATE_TRANSMITTING;
        Serial.println("[CMD] START -> Transmitting");
      } else if (cmd == "STOP") {
        g_nodeState = STATE_WAIT_CMD;
        xQueueReset(xTxQueue);
        resetTelemetryStats();
        seqCounter = 0;
        Serial.println("[CMD] STOP -> Waiting for command");
      } else if (cmd == "MODE=0") {
        g_hoppingMode = 0;
        resetTelemetryStats();
        seqCounter = 0;
        Serial.println("[CMD] Switched to MODE 0 (FIXED)");
      } else if (cmd == "MODE=1") {
        g_hoppingMode = 1;
        resetTelemetryStats();
        seqCounter = 0;
        Serial.println("[CMD] Switched to MODE 1 (RANDOM)");
      } else if (cmd == "MODE=2") {
        g_hoppingMode = 2;
        resetTelemetryStats();
        seqCounter = 0;
        Serial.println("[CMD] Switched to MODE 2 (TINYML)");
      } else if (cmd.startsWith("SIZE=")) {
        int sz = cmd.substring(5).toInt();
        if (sz == 0 || (sz >= 4 && sz <= 242)) {
          g_configuredPayloadSize = (uint8_t)sz;
          Serial.printf("[CMD] Configured Payload Size = %d B (%s)\n",
                        g_configuredPayloadSize,
                        (g_configuredPayloadSize == 0) ? "AUTO 6-Tier Sweep" : "Fixed");
        } else {
          Serial.println("[CMD] Kích thước không hợp lệ (hợp lệ: 0 cho Tự động, hoặc 4..242)");
        }
      } else if (cmd == "RESET") {
        resetTelemetryStats();
        seqCounter = 0;
      } else if (cmd == "STAT") {
        printSummaryReport();
      }
    }

    if (digitalRead(BOOT_PIN) == LOW) {
      vTaskDelay(pdMS_TO_TICKS(50));
      if (digitalRead(BOOT_PIN) == LOW) {
        while (digitalRead(BOOT_PIN) == LOW) {
          vTaskDelay(pdMS_TO_TICKS(10));
        }
        if (g_nodeState == STATE_WAIT_CMD || g_nodeState == STATE_FINISHED) {
          resetTelemetryStats();
          xQueueReset(xTxQueue);
          seqCounter = 0;
          lastTx = 0;
          nextDelay = 0;
          g_nodeState = STATE_TRANSMITTING;
          Serial.println("[BOOT] Button pressed -> START transmitting");
        } else {
          g_nodeState = STATE_WAIT_CMD;
          xQueueReset(xTxQueue);
          resetTelemetryStats();
          seqCounter = 0;
          Serial.println("[BOOT] Button pressed -> STOP (WAIT mode)");
        }
      }
    }

    if (g_nodeState == STATE_TRANSMITTING && seqCounter < MAX_EXPERIMENT_PACKETS) {
      unsigned long now = millis();
      if (now - lastTx >= nextDelay && uxQueueMessagesWaiting(xTxQueue) == 0) {
        lastTx = now;
        nextDelay = TX_INTERVAL_MS + (unsigned long)random(0, 500);
        seqCounter++;

        TxJob job;
        job.seq = seqCounter;
        if (g_configuredPayloadSize > 0) {
          job.size = g_configuredPayloadSize;
        } else {
          int tierIdx = (int)((seqCounter - 1) / 167);
          if (tierIdx > 5) tierIdx = 5;
          job.size = PAYLOAD_SIZES[tierIdx];
        }
        xQueueSend(xTxQueue, &job, 0);
      }
    }

    vTaskDelay(pdMS_TO_TICKS(50));
  }
}

// ── Core 1 Task: OLED 5 Hz UI Display (Priority 0, 3072 B) ──────────────────
void vTaskDisplayUI(void* pvParameters) {
  uint8_t waitDots = 0;
  for (;;) {
    if (oledOk) {
      xSemaphoreTake(xHistoryMutex, portMAX_DELAY);
      NodeState st = g_nodeState;
      int ch = g_currentChannel;
      float freq = g_currentFreq;
      int mode = g_hoppingMode;
      uint32_t tx = g_packetCount;
      uint32_t ack = g_ackCount;
      uint32_t hops = g_hopCount;
      unsigned long infUs = g_lastInferUs;
      float rssi = g_lastRssi;
      float snr = g_lastSnr;
      bool ackOk = g_lastAckOk;
      xSemaphoreGive(xHistoryMutex);

      const char* modeName = (mode == 0) ? "FIXED" : (mode == 1 ? "RANDOM" : "TINYML");

      display.clearDisplay();
      display.fillRect(0, 0, 128, 11, SSD1306_WHITE);
      display.setTextColor(SSD1306_BLACK, SSD1306_WHITE);
      display.setTextSize(1);
      display.setCursor(2, 2);

      if (st == STATE_WAIT_CMD) {
        waitDots = (waitDots + 1) % 4;
        display.printf("NODE %c - %s", NODE_ID, modeName);
        display.setCursor(102, 2);
        display.printf("CH%d", ch + 1);

        display.setTextColor(SSD1306_WHITE);
        display.setCursor(0, 15);
        display.printf("Freq: %.3f MHz", freq);
        display.setCursor(0, 26);
        if (g_configuredPayloadSize == 0) {
          display.print("Payload: Auto 30-242B");
        } else {
          display.printf("Payload: %u Bytes", g_configuredPayloadSize);
        }
        display.setCursor(0, 38);
        display.print("Trang thai: Cho GW");
        for (uint8_t i = 0; i < waitDots; i++) display.print(".");
        display.setCursor(0, 52);
        display.println(">> CHO LENH START <<");
      } else if (st == STATE_FINISHED) {
        display.printf("NODE %c - %s", NODE_ID, modeName);
        display.setCursor(102, 2);
        display.printf("DONE");

        display.setTextColor(SSD1306_WHITE);
        display.setCursor(0, 14);
        display.printf("HOAN THANH %u GOI!", MAX_EXPERIMENT_PACKETS);
        display.setCursor(0, 25);
        display.printf("TX  : %lu / %u", (unsigned long)tx, MAX_EXPERIMENT_PACKETS);
        display.setCursor(0, 36);
        display.printf("Hops: %lu lan", (unsigned long)hops);
        display.setCursor(0, 47);
        display.printf("Inf : %lu us", infUs);
        display.setCursor(0, 56);
        display.printf("Bam BOOT de chay lai");
      } else {
        display.printf("NODE %c - %s", NODE_ID, modeName);
        display.setCursor(102, 2);
        display.printf("CH%d", ch + 1);

        display.setTextColor(SSD1306_WHITE);
        display.setCursor(0, 15);
        display.printf("Freq: %.3f MHz", freq);
        display.setCursor(0, 27);
        display.printf("TX  : %lu / %u", (unsigned long)tx, MAX_EXPERIMENT_PACKETS);
        display.setCursor(0, 39);
        if (g_configuredPayloadSize == 0) {
          display.printf("Hops: %lu | Sz:Auto", (unsigned long)hops);
        } else {
          display.printf("Hops: %lu | Sz:%uB", (unsigned long)hops, g_configuredPayloadSize);
        }
        display.setCursor(0, 51);
        display.printf("Inf : %lu us", infUs);
      }
      display.display();
    }
    vTaskDelay(pdMS_TO_TICKS(200));
  }
}

void setup() {
  pinMode(LED_PIN, OUTPUT);
  pinMode(BOOT_PIN, INPUT_PULLUP);
  digitalWrite(LED_PIN, LOW);

  Serial.begin(115200);
  delay(500);

  {
    Preferences prefs;
    if (prefs.begin("lora_cfg", true)) {
      int savedMode = prefs.getInt("hopping_mode", DEFAULT_HOPPING_MODE);
      if (savedMode >= 0 && savedMode <= 2) {
        g_hoppingMode = savedMode;
      }
      prefs.end();
    }
  }

  Serial.println("\n==================================================");
  Serial.printf("  LoRa TinyML Hopping Node [%c] (Dual-Core + ACK)\n", NODE_ID);
  Serial.printf("  Model: %s | Size: %u B | Mode: %d\n",
                TINYML_MODEL_NAME, model_len, g_hoppingMode);
  Serial.println("  State: WAIT (Gateway CMD:START, BOOT btn, or Serial START)");
  Serial.println("  Serial cmds: START | STOP | MODE=0/1/2 | SIZE=<bytes> | STAT | RESET");
  Serial.println("==================================================");

  Wire.begin(OLED_SDA, OLED_SCL);
  if (display.begin(SSD1306_SWITCHCAPVCC, 0x3C)) {
    oledOk = true;
    display.clearDisplay();
    display.setTextColor(SSD1306_WHITE);
    display.setCursor(0, 5);
    display.printf("TinyML Node [%c]\n", NODE_ID);
    display.println("Init TFLM + SX1278...");
    display.display();
  }

  if (!tinymlEngine.begin()) {
    Serial.println("[ERROR] TinyML Engine init failed!");
    if (oledOk) {
      display.clearDisplay();
      display.setTextColor(SSD1306_WHITE);
      display.setCursor(0, 5);
      display.printf("TinyML Node [%c]\n", NODE_ID);
      display.println("ERROR: TFLM Failed!");
      display.println("Check Arena/Ops.");
      display.display();
    }
    while (true) { delay(1000); }
  }

  loRaSPI.begin(LORA_SCK, LORA_MISO, LORA_MOSI, LORA_NSS);
  int state = radio.begin(CHANNELS[g_currentChannel], LORA_BW, LORA_SF, LORA_CR,
                          LORA_SYNC_WORD, LORA_POWER, LORA_PREAMBLE);
  if (state != RADIOLIB_ERR_NONE) {
    Serial.printf("[ERROR] SX1278 Init Failed! Code: %d\n", state);
    if (oledOk) {
      display.clearDisplay();
      display.setTextColor(SSD1306_WHITE);
      display.setCursor(0, 5);
      display.printf("TinyML Node [%c]\n", NODE_ID);
      display.println("ERROR: SX1278 Fail!");
      display.printf("Code: %d\n", state);
      display.display();
    }
    while (true) { delay(1000); }
  }

  randomSeed(analogRead(34) + (uint8_t)NODE_ID);

  xTxQueue = xQueueCreate(4, sizeof(TxJob));
  xHopDecisionQueue = xQueueCreate(4, sizeof(HopDecision));
  xHistoryMutex = xSemaphoreCreateMutex();

  xTaskCreatePinnedToCore(vTaskLoRaRadio, "LoRaRadio", 4096, nullptr, 3, nullptr, 0);
  xTaskCreatePinnedToCore(vTaskTinyML,    "TinyML",    8192, nullptr, 2, &hTinyMLTask, 1);
  xTaskCreatePinnedToCore(vTaskSensorApp, "SensorApp", 4096, nullptr, 1, nullptr, 1);
  xTaskCreatePinnedToCore(vTaskDisplayUI, "DisplayUI", 4096, nullptr, 0, nullptr, 1);
}

void loop() {
  vTaskDelay(pdMS_TO_TICKS(1000));
}
