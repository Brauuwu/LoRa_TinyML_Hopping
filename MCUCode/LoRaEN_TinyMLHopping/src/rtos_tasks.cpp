#include "rtos_tasks.h"
#include <Arduino.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <freertos/queue.h>
#include "config.h"

struct RtosContext {
  OledDisplay* oled;
  TinyMLChannelEngine* engine;
  LoRaTinyMLRadio* radio;
  TelemetryHistory* telemetry;
};

static RtosContext s_ctx = {nullptr, nullptr, nullptr, nullptr};
static QueueHandle_t s_txQueue = nullptr;
static QueueHandle_t s_hopDecisionQueue = nullptr;
static TaskHandle_t s_tinymlTaskHandle = nullptr;
static volatile bool s_resetSeqRequested = false;

static void vTaskLoRaRadio(void* pvParameters) {
  (void)pvParameters;
  TxJob job;
  unsigned long lastRxWatchdog = 0;

  s_ctx.radio->armReceive();

  for (;;) {
    if (s_ctx.radio->hasRxPacket()) {
      s_ctx.radio->clearRxFlag();
      String rxMsg;
      if (s_ctx.radio->readDownlink(rxMsg)) {
        s_ctx.radio->handleDownlinkCommand(rxMsg, *s_ctx.telemetry, s_txQueue,
                                           s_hopDecisionQueue, s_resetSeqRequested);
      }
      s_ctx.radio->armReceive();
    }

    if (millis() - lastRxWatchdog >= 2000) {
      lastRxWatchdog = millis();
      s_ctx.radio->armReceive();
    }

    if (xQueueReceive(s_txQueue, &job, pdMS_TO_TICKS(20)) == pdTRUE) {
      if (s_ctx.telemetry->getNodeState() != STATE_TRANSMITTING) {
        continue;
      }

      int mode = s_ctx.telemetry->getHoppingMode();
      int curCh = s_ctx.telemetry->getCurrentChannel();
      int nextCh = curCh;

      if (mode == 0) {
        nextCh = DEFAULT_CHANNEL_IDX;
      } else if (mode == 1) {
        nextCh = (int)random(0, TINYML_NUM_CHANNELS);
      } else {
        HopDecision dec;
        while (xQueueReceive(s_hopDecisionQueue, &dec, 0) == pdTRUE) {
          nextCh = dec.targetChannel;
        }
      }

      if (nextCh != curCh) {
        float nextFreq = CHANNELS[nextCh];
        s_ctx.radio->switchFrequency(nextFreq);
        s_ctx.telemetry->recordChannelHop(nextCh, nextFreq);
      }

      bool ackOk = false;
      float ackRssi = -120.0f;
      float ackSnr = -20.0f;
      unsigned long airTime = 0;

      s_ctx.radio->transmitConfirmedAndWaitAck(
          job, *s_ctx.telemetry, s_txQueue, s_hopDecisionQueue,
          s_resetSeqRequested, ackOk, ackRssi, ackSnr, airTime);
      lastRxWatchdog = millis();

      if (s_ctx.telemetry->getNodeState() != STATE_TRANSMITTING) {
        continue;
      }

      int activeCh = s_ctx.telemetry->getCurrentChannel();
      s_ctx.telemetry->pushObservation(ackOk, ackRssi, ackSnr, (float)job.size, activeCh);

      if (s_tinymlTaskHandle != nullptr && mode == 2) {
        xTaskNotifyGive(s_tinymlTaskHandle);
      }

      TelemetrySnapshot snap = s_ctx.telemetry->getSnapshot();
      float pdr = (snap.txCount > 0)
                      ? (100.0f * (float)snap.ackCount / (float)snap.txCount)
                      : 0.0f;

      Serial.printf("[TX] Node=%c | Mode=%d | Pkt=#%lu | CH=%d (%.3f MHz) | ACK=%s | RSSI=%.1f dBm | SNR=%.1f dB | PDR=%.1f%% | Hops=%lu | ToA=%lums | Inf=%luus\n",
                    NODE_ID, mode, (unsigned long)job.seq, activeCh + 1,
                    CHANNELS[activeCh], ackOk ? "OK" : "LOSS",
                    ackRssi, ackSnr, pdr, (unsigned long)snap.hopCount,
                    airTime, snap.lastInferUs);

      if (job.seq % 20 == 0) {
        s_ctx.telemetry->printSummaryReport();
      }

      if (job.seq >= MAX_EXPERIMENT_PACKETS) {
        s_ctx.telemetry->setNodeState(STATE_FINISHED);
        s_ctx.telemetry->printSummaryReport();
        Serial.printf("[EXPERIMENT] >>> REACHED %u PACKETS -> FINISHED! <<<\n", MAX_EXPERIMENT_PACKETS);
        char doneMsg[64];
        snprintf(doneMsg, sizeof(doneMsg), "CTRL:ACK:DONE:%c", NODE_ID);
        vTaskDelay(pdMS_TO_TICKS(random(50, 150)));
        s_ctx.radio->sendControlResponse(doneMsg);
      }
    }
  }
}

static void vTaskTinyML(void* pvParameters) {
  (void)pvParameters;
  float localMatrix[TINYML_WINDOW_STEPS][TINYML_NUM_FEATURES];

  for (;;) {
    ulTaskNotifyTake(pdTRUE, portMAX_DELAY);

    int curCh = 0;
    uint32_t consecLoss = 0;
    uint32_t pktsOnCh = 0;
    s_ctx.telemetry->copyFeatureMatrix(localMatrix, curCh, consecLoss, pktsOnCh);

    HopDecision dec;
    dec.targetChannel = s_ctx.engine->predict(localMatrix, dec.probs, dec.inferUs);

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

    s_ctx.telemetry->recordInference(dec.inferUs);
    xQueueSend(s_hopDecisionQueue, &dec, 0);
  }
}

static void vTaskSensorApp(void* pvParameters) {
  (void)pvParameters;
  uint32_t seqCounter = 0;
  unsigned long lastTx = 0;
  unsigned long nextDelay = 0;

  for (;;) {
    if (s_resetSeqRequested) {
      s_resetSeqRequested = false;
      seqCounter = 0;
      lastTx = 0;
      nextDelay = 0;
    }

    while (Serial.available() > 0) {
      String cmd = Serial.readStringUntil('\n');
      cmd.trim();
      cmd.toUpperCase();
      if (cmd == "START") {
        s_ctx.telemetry->reset();
        xQueueReset(s_hopDecisionQueue);
        xQueueReset(s_txQueue);
        seqCounter = 0;
        lastTx = 0;
        nextDelay = 0;
        s_ctx.telemetry->setNodeState(STATE_TRANSMITTING);
        Serial.println("[CMD] START -> Transmitting");
      } else if (cmd == "STOP") {
        s_ctx.telemetry->setNodeState(STATE_WAIT_CMD);
        xQueueReset(s_txQueue);
        s_ctx.telemetry->reset();
        xQueueReset(s_hopDecisionQueue);
        seqCounter = 0;
        Serial.println("[CMD] STOP -> Waiting for command");
      } else if (cmd == "MODE=0") {
        s_ctx.telemetry->setHoppingMode(0);
        s_ctx.telemetry->reset();
        xQueueReset(s_hopDecisionQueue);
        seqCounter = 0;
        Serial.println("[CMD] Switched to MODE 0 (FIXED)");
      } else if (cmd == "MODE=1") {
        s_ctx.telemetry->setHoppingMode(1);
        s_ctx.telemetry->reset();
        xQueueReset(s_hopDecisionQueue);
        seqCounter = 0;
        Serial.println("[CMD] Switched to MODE 1 (RANDOM)");
      } else if (cmd == "MODE=2") {
        s_ctx.telemetry->setHoppingMode(2);
        s_ctx.telemetry->reset();
        xQueueReset(s_hopDecisionQueue);
        seqCounter = 0;
        Serial.println("[CMD] Switched to MODE 2 (TINYML)");
      } else if (cmd.startsWith("SIZE=")) {
        int sz = cmd.substring(5).toInt();
        if (sz == 0 || (sz >= 4 && sz <= 242)) {
          s_ctx.telemetry->setConfiguredPayloadSize((uint8_t)sz);
          Serial.printf("[CMD] Configured Payload Size = %d B (%s)\n",
                        sz, (sz == 0) ? "AUTO 6-Tier Sweep" : "Fixed");
        } else {
          Serial.println("[CMD] Kích thước không hợp lệ (hợp lệ: 0 cho Tự động, hoặc 4..242)");
        }
      } else if (cmd == "RESET") {
        s_ctx.telemetry->reset();
        xQueueReset(s_hopDecisionQueue);
        seqCounter = 0;
      } else if (cmd == "STAT") {
        s_ctx.telemetry->printSummaryReport();
      }
    }

    if (digitalRead(BOOT_PIN) == LOW) {
      vTaskDelay(pdMS_TO_TICKS(50));
      if (digitalRead(BOOT_PIN) == LOW) {
        while (digitalRead(BOOT_PIN) == LOW) {
          vTaskDelay(pdMS_TO_TICKS(10));
        }
        NodeState curSt = s_ctx.telemetry->getNodeState();
        if (curSt == STATE_WAIT_CMD || curSt == STATE_FINISHED) {
          s_ctx.telemetry->reset();
          xQueueReset(s_hopDecisionQueue);
          xQueueReset(s_txQueue);
          seqCounter = 0;
          lastTx = 0;
          nextDelay = 0;
          s_ctx.telemetry->setNodeState(STATE_TRANSMITTING);
          Serial.println("[BOOT] Button pressed -> START transmitting");
        } else {
          s_ctx.telemetry->setNodeState(STATE_WAIT_CMD);
          xQueueReset(s_txQueue);
          s_ctx.telemetry->reset();
          xQueueReset(s_hopDecisionQueue);
          seqCounter = 0;
          Serial.println("[BOOT] Button pressed -> STOP (WAIT mode)");
        }
      }
    }

    if (s_ctx.telemetry->getNodeState() == STATE_TRANSMITTING && seqCounter < MAX_EXPERIMENT_PACKETS) {
      unsigned long now = millis();
      if (now - lastTx >= nextDelay && uxQueueMessagesWaiting(s_txQueue) == 0) {
        lastTx = now;
        nextDelay = TX_INTERVAL_MS + (unsigned long)random(0, 500);
        seqCounter++;

        TxJob job;
        job.seq = seqCounter;
        uint8_t cfgSz = s_ctx.telemetry->getConfiguredPayloadSize();
        if (cfgSz > 0) {
          job.size = cfgSz;
        } else {
          int tierIdx = (int)((seqCounter - 1) / 167);
          if (tierIdx > 5) tierIdx = 5;
          job.size = PAYLOAD_SIZES[tierIdx];
        }
        xQueueSend(s_txQueue, &job, 0);
      }
    }

    vTaskDelay(pdMS_TO_TICKS(50));
  }
}

static void vTaskDisplayUI(void* pvParameters) {
  (void)pvParameters;
  uint8_t waitDots = 0;
  for (;;) {
    TelemetrySnapshot snap = s_ctx.telemetry->getSnapshot();
    if (snap.state == STATE_WAIT_CMD) {
      waitDots = (waitDots + 1) % 4;
    }
    s_ctx.oled->renderTelemetry(
        snap.state, snap.channel, snap.freq, snap.mode,
        snap.configuredPayloadSize, snap.txCount, snap.hopCount,
        snap.lastInferUs, waitDots);
    vTaskDelay(pdMS_TO_TICKS(200));
  }
}

void startTinyMLRtosTasks(OledDisplay& oled, TinyMLChannelEngine& engine,
                          LoRaTinyMLRadio& radio, TelemetryHistory& telemetry) {
  s_ctx.oled = &oled;
  s_ctx.engine = &engine;
  s_ctx.radio = &radio;
  s_ctx.telemetry = &telemetry;

  s_txQueue = xQueueCreate(4, sizeof(TxJob));
  s_hopDecisionQueue = xQueueCreate(4, sizeof(HopDecision));

  xTaskCreatePinnedToCore(vTaskLoRaRadio, "LoRaRadio", 4096, nullptr, 3, nullptr, 0);
  xTaskCreatePinnedToCore(vTaskTinyML,    "TinyML",    8192, nullptr, 2, &s_tinymlTaskHandle, 1);
  xTaskCreatePinnedToCore(vTaskSensorApp, "SensorApp", 4096, nullptr, 1, nullptr, 1);
  xTaskCreatePinnedToCore(vTaskDisplayUI, "DisplayUI", 4096, nullptr, 0, nullptr, 1);
}
