#ifndef TINYML_ENGINE_H
#define TINYML_ENGINE_H

#include <stdint.h>
#include "model.h"

class TinyMLChannelEngine {
public:
  TinyMLChannelEngine();
  bool begin();
  int predict(const float rawHistory[TINYML_WINDOW_STEPS][TINYML_NUM_FEATURES],
              float outProbs[TINYML_NUM_CHANNELS],
              unsigned long& outLatencyUs);
  bool isReady() const { return m_ready; }

private:
  bool m_ready;
  float m_normalizedInput[TINYML_INPUT_DIM];
};

#endif // TINYML_ENGINE_H
