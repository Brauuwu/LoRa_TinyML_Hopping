#ifndef TELEMETRY_HISTORY_H
#define TELEMETRY_HISTORY_H

#include <Arduino.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include "config.h"

struct TelemetrySnapshot {
  NodeState state;
  int channel;
  float freq;
  int mode;
  uint8_t configuredPayloadSize;
  uint32_t txCount;
  uint32_t ackCount;
  uint32_t hopCount;
  unsigned long lastInferUs;
  float lastRssi;
  float lastSnr;
  bool lastAckOk;
};

/**
 * @brief Thread-safe telemetry counters, NVS mode storage, and 10x9 sliding window buffer.
 */
class TelemetryHistory {
public:
  TelemetryHistory();
  void begin();
  void loadSavedMode();
  void saveHoppingMode(int newMode);

  void reset();
  void pushObservation(bool ackOk, float rssiVal, float snrVal, float payloadSz, int chIdx);
  void copyFeatureMatrix(float outMatrix[TINYML_WINDOW_STEPS][TINYML_NUM_FEATURES],
                         int& outCurCh, uint32_t& outConsecLoss, uint32_t& outPktsOnCh);
  void recordChannelHop(int nextCh, float nextFreq);
  void recordInference(unsigned long inferUs);
  void printSummaryReport();
  TelemetrySnapshot getSnapshot();

  NodeState getNodeState() const { return m_nodeState; }
  void setNodeState(NodeState st) { m_nodeState = st; }

  int getHoppingMode() const { return m_hoppingMode; }
  void setHoppingMode(int m) { m_hoppingMode = m; }

  int getCurrentChannel() const { return m_currentChannel; }
  float getCurrentFreq() const { return m_currentFreq; }
  void setChannelAndFreq(int ch, float freq);

  uint8_t getConfiguredPayloadSize() const { return m_configuredPayloadSize; }
  void setConfiguredPayloadSize(uint8_t sz) { m_configuredPayloadSize = sz; }

private:
  SemaphoreHandle_t m_mutex;
  volatile NodeState m_nodeState;
  volatile uint8_t m_configuredPayloadSize;
  volatile int m_hoppingMode;
  int m_currentChannel;
  float m_currentFreq;

  uint32_t m_packetCount;
  uint32_t m_ackCount;
  uint32_t m_hopCount;
  uint32_t m_packetsOnChannel;
  uint64_t m_totalInferUs;
  uint32_t m_inferSamples;
  double m_sumRssi;
  double m_sumSnr;
  float m_lastRssi;
  float m_lastSnr;
  unsigned long m_lastInferUs;
  bool m_lastAckOk;

  ObservationStep m_historyBuffer[TINYML_WINDOW_STEPS];
  int m_historyCount;
  float m_prevRssi;
  float m_prevSnr;
  int m_consecutiveLoss;
};

#endif // TELEMETRY_HISTORY_H
