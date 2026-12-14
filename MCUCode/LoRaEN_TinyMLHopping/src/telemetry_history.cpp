#include "telemetry_history.h"
#include <Preferences.h>

TelemetryHistory::TelemetryHistory()
    : m_mutex(nullptr),
      m_nodeState(STATE_WAIT_CMD),
      m_configuredPayloadSize(0),
      m_hoppingMode(DEFAULT_HOPPING_MODE),
      m_currentChannel(DEFAULT_CHANNEL_IDX),
      m_currentFreq(CHANNELS[DEFAULT_CHANNEL_IDX]),
      m_packetCount(0),
      m_ackCount(0),
      m_hopCount(0),
      m_packetsOnChannel(0),
      m_totalInferUs(0),
      m_inferSamples(0),
      m_sumRssi(0.0),
      m_sumSnr(0.0),
      m_lastRssi(-120.0f),
      m_lastSnr(-20.0f),
      m_lastInferUs(0),
      m_lastAckOk(false),
      m_historyCount(0),
      m_prevRssi(0.0f),
      m_prevSnr(0.0f),
      m_consecutiveLoss(0) {}

void TelemetryHistory::begin() {
  m_mutex = xSemaphoreCreateMutex();
}

void TelemetryHistory::loadSavedMode() {
  Preferences prefs;
  if (prefs.begin("lora_cfg", true)) {
    int savedMode = prefs.getInt("hopping_mode", DEFAULT_HOPPING_MODE);
    if (savedMode >= 0 && savedMode <= 2) {
      m_hoppingMode = savedMode;
    }
    prefs.end();
  }
}

void TelemetryHistory::saveHoppingMode(int newMode) {
  m_hoppingMode = newMode;
  Preferences prefs;
  if (prefs.begin("lora_cfg", false)) {
    prefs.putInt("hopping_mode", newMode);
    prefs.end();
  }
}

void TelemetryHistory::reset() {
  xSemaphoreTake(m_mutex, portMAX_DELAY);
  m_packetCount = 0;
  m_ackCount = 0;
  m_hopCount = 0;
  m_packetsOnChannel = 0;
  m_totalInferUs = 0;
  m_inferSamples = 0;
  m_sumRssi = 0.0;
  m_sumSnr = 0.0;
  m_lastInferUs = 0;
  m_lastAckOk = false;
  m_historyCount = 0;
  m_consecutiveLoss = 0;
  xSemaphoreGive(m_mutex);
  Serial.println("[SYS] Telemetry statistics and sliding window reset.");
}

void TelemetryHistory::pushObservation(bool ackOk, float rssiVal, float snrVal,
                                       float payloadSz, int chIdx) {
  xSemaphoreTake(m_mutex, portMAX_DELAY);

  ObservationStep step;
  step.is_loss = ackOk ? 0.0f : 1.0f;
  step.rssi = ackOk ? rssiVal : -120.0f;
  step.snr = ackOk ? snrVal : -20.0f;
  step.payload_size = payloadSz;
  step.current_channel = (float)chIdx;

  if (!ackOk) {
    m_consecutiveLoss++;
  } else {
    m_consecutiveLoss = 0;
  }
  step.consecutive_loss = (float)m_consecutiveLoss;

  if (m_historyCount == 0) {
    step.delta_rssi = 0.0f;
    step.delta_snr = 0.0f;
  } else {
    step.delta_rssi = step.rssi - m_prevRssi;
    step.delta_snr = step.snr - m_prevSnr;
  }
  m_prevRssi = step.rssi;
  m_prevSnr = step.snr;

  if (m_historyCount < TINYML_WINDOW_STEPS) {
    m_historyBuffer[m_historyCount++] = step;
  } else {
    for (int i = 0; i < TINYML_WINDOW_STEPS - 1; i++) {
      m_historyBuffer[i] = m_historyBuffer[i + 1];
    }
    m_historyBuffer[TINYML_WINDOW_STEPS - 1] = step;
  }

  float lossSum = 0.0f;
  for (int i = 0; i < m_historyCount; i++) {
    lossSum += m_historyBuffer[i].is_loss;
  }
  m_historyBuffer[m_historyCount - 1].rolling_loss_10 =
      (m_historyCount > 0) ? (lossSum / (float)m_historyCount) : 0.0f;

  m_packetCount++;
  m_packetsOnChannel++;
  m_lastAckOk = ackOk;
  if (ackOk) {
    m_ackCount++;
    m_sumRssi += (double)rssiVal;
    m_sumSnr += (double)snrVal;
    m_lastRssi = rssiVal;
    m_lastSnr = snrVal;
  } else {
    m_lastRssi = -120.0f;
    m_lastSnr = -20.0f;
  }

  xSemaphoreGive(m_mutex);
}

void TelemetryHistory::copyFeatureMatrix(
    float outMatrix[TINYML_WINDOW_STEPS][TINYML_NUM_FEATURES],
    int& outCurCh, uint32_t& outConsecLoss, uint32_t& outPktsOnCh) {
  xSemaphoreTake(m_mutex, portMAX_DELAY);
  int cnt = m_historyCount;
  outCurCh = m_currentChannel;
  outConsecLoss = m_consecutiveLoss;
  outPktsOnCh = m_packetsOnChannel;
  int startIdx = TINYML_WINDOW_STEPS - cnt;
  for (int step = 0; step < TINYML_WINDOW_STEPS; step++) {
    if (cnt == 0) {
      for (int f = 0; f < TINYML_NUM_FEATURES; f++) {
        outMatrix[step][f] = SCALER_MEAN[f];
      }
    } else {
      int b = (step < startIdx) ? 0 : (step - startIdx);
      outMatrix[step][0] = m_historyBuffer[b].is_loss;
      outMatrix[step][1] = m_historyBuffer[b].rssi;
      outMatrix[step][2] = m_historyBuffer[b].snr;
      outMatrix[step][3] = m_historyBuffer[b].payload_size;
      outMatrix[step][4] = m_historyBuffer[b].rolling_loss_10;
      outMatrix[step][5] = m_historyBuffer[b].consecutive_loss;
      outMatrix[step][6] = m_historyBuffer[b].delta_rssi;
      outMatrix[step][7] = m_historyBuffer[b].delta_snr;
      outMatrix[step][8] = m_historyBuffer[b].current_channel;
    }
  }
  xSemaphoreGive(m_mutex);
}

void TelemetryHistory::recordChannelHop(int nextCh, float nextFreq) {
  xSemaphoreTake(m_mutex, portMAX_DELAY);
  m_currentChannel = nextCh;
  m_currentFreq = nextFreq;
  m_hopCount++;
  m_packetsOnChannel = 0;
  xSemaphoreGive(m_mutex);
}

void TelemetryHistory::setChannelAndFreq(int ch, float freq) {
  xSemaphoreTake(m_mutex, portMAX_DELAY);
  if (ch >= 0) m_currentChannel = ch;
  m_currentFreq = freq;
  xSemaphoreGive(m_mutex);
}

void TelemetryHistory::recordInference(unsigned long inferUs) {
  xSemaphoreTake(m_mutex, portMAX_DELAY);
  m_lastInferUs = inferUs;
  m_totalInferUs += inferUs;
  m_inferSamples++;
  xSemaphoreGive(m_mutex);
}

void TelemetryHistory::printSummaryReport() {
  xSemaphoreTake(m_mutex, portMAX_DELAY);
  uint32_t tx = m_packetCount;
  uint32_t ack = m_ackCount;
  uint32_t hops = m_hopCount;
  float pdr = (tx > 0) ? (100.0f * (float)ack / (float)tx) : 0.0f;
  float rssiAvg = (ack > 0) ? (float)(m_sumRssi / (double)ack) : -120.0f;
  float snrAvg = (ack > 0) ? (float)(m_sumSnr / (double)ack) : -20.0f;
  float inferAvg = (m_inferSamples > 0)
                       ? (float)((double)m_totalInferUs / (double)m_inferSamples)
                       : 0.0f;
  int mode = m_hoppingMode;
  NodeState st = m_nodeState;
  xSemaphoreGive(m_mutex);

  const char* modeStr = (mode == 0) ? "FIXED" : (mode == 1 ? "RANDOM" : "TINYML");
  const char* stateStr = (st == STATE_WAIT_CMD) ? "WAIT" : "TX";
  Serial.printf("[SUMMARY] Node=%c | State=%s | Mode=%s | TX=%lu | ACK=%lu | PDR=%.2f%% | RSSI_TB=%.2f dBm | SNR_TB=%.2f dB | Hops=%lu | Infer_TB=%.1f us\n",
                NODE_ID, stateStr, modeStr, (unsigned long)tx, (unsigned long)ack,
                pdr, rssiAvg, snrAvg, (unsigned long)hops, inferAvg);
}

TelemetrySnapshot TelemetryHistory::getSnapshot() {
  TelemetrySnapshot snap;
  xSemaphoreTake(m_mutex, portMAX_DELAY);
  snap.state = m_nodeState;
  snap.channel = m_currentChannel;
  snap.freq = m_currentFreq;
  snap.mode = m_hoppingMode;
  snap.configuredPayloadSize = m_configuredPayloadSize;
  snap.txCount = m_packetCount;
  snap.ackCount = m_ackCount;
  snap.hopCount = m_hopCount;
  snap.lastInferUs = m_lastInferUs;
  snap.lastRssi = m_lastRssi;
  snap.lastSnr = m_lastSnr;
  snap.lastAckOk = m_lastAckOk;
  xSemaphoreGive(m_mutex);
  return snap;
}
