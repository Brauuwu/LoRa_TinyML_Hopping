#include "tinyml_engine.h"
#include <Arduino.h>
#include <Chirale_TensorFLowLite.h>
#include "tensorflow/lite/micro/micro_interpreter.h"
#include "tensorflow/lite/micro/micro_mutable_op_resolver.h"
#include "tensorflow/lite/schema/schema_generated.h"

namespace {
alignas(16) uint8_t g_tensorArena[TINYML_TENSOR_ARENA_SIZE];
const tflite::Model* g_tflModel = nullptr;
tflite::MicroMutableOpResolver<16> g_opResolver;
tflite::MicroInterpreter* g_interpreter = nullptr;
TfLiteTensor* g_inputTensor = nullptr;
TfLiteTensor* g_outputTensor = nullptr;
bool g_opsRegistered = false;
} // namespace

TinyMLChannelEngine::TinyMLChannelEngine() : m_ready(false) {}

bool TinyMLChannelEngine::begin() {
  if (m_ready) return true;

  g_tflModel = tflite::GetModel(model);
  if (g_tflModel == nullptr || g_tflModel->version() != TFLITE_SCHEMA_VERSION) {
    Serial.println("[TFLM] Model schema version mismatch!");
    return false;
  }

  if (!g_opsRegistered) {
    g_opResolver.AddAdd();
    g_opResolver.AddFill();
    g_opResolver.AddFullyConnected();
    g_opResolver.AddLogistic();
    g_opResolver.AddMul();
    g_opResolver.AddPack();
    g_opResolver.AddShape();
    g_opResolver.AddSoftmax();
    g_opResolver.AddSplit();
    g_opResolver.AddStridedSlice();
    g_opResolver.AddSub();
    g_opResolver.AddTanh();
    g_opResolver.AddTranspose();
    g_opResolver.AddUnpack();
    g_opsRegistered = true;
  }

  static tflite::MicroInterpreter staticInterpreter(
      g_tflModel, g_opResolver, g_tensorArena, TINYML_TENSOR_ARENA_SIZE);
  g_interpreter = &staticInterpreter;

  if (g_interpreter->AllocateTensors() != kTfLiteOk) {
    Serial.println("[TFLM] AllocateTensors() failed! Increase TINYML_TENSOR_ARENA_SIZE.");
    return false;
  }

  g_inputTensor = g_interpreter->input(0);
  g_outputTensor = g_interpreter->output(0);
  if (g_inputTensor == nullptr || g_outputTensor == nullptr) {
    Serial.println("[TFLM] Invalid input/output tensor pointers.");
    return false;
  }

  m_ready = true;
  Serial.printf("[TFLM] Initialized OK! Arena used: %u / %u bytes\n",
                (unsigned int)g_interpreter->arena_used_bytes(),
                (unsigned int)TINYML_TENSOR_ARENA_SIZE);
  return true;
}

int TinyMLChannelEngine::predict(const float rawHistory[TINYML_WINDOW_STEPS][TINYML_NUM_FEATURES],
                                 float outProbs[TINYML_NUM_CHANNELS],
                                 unsigned long& outLatencyUs) {
  if (!m_ready) {
    outLatencyUs = 0;
    return 0;
  }

  unsigned long t0 = micros();

  normalizeSlidingWindow(rawHistory, m_normalizedInput);
  for (int i = 0; i < TINYML_INPUT_DIM; i++) {
    g_inputTensor->data.f[i] = m_normalizedInput[i];
  }

  if (g_interpreter->Invoke() != kTfLiteOk) {
    outLatencyUs = micros() - t0;
    Serial.println("[TFLM] Invoke() failed!");
    return 0;
  }

  for (int c = 0; c < TINYML_NUM_CHANNELS; c++) {
    outProbs[c] = g_outputTensor->data.f[c];
  }
  int bestChannel = argmaxChannel(outProbs);

  outLatencyUs = micros() - t0;
  return bestChannel;
}
