#ifndef TINYML_NODE_CONFIG_H
#define TINYML_NODE_CONFIG_H

#include <stdint.h>
#include "model.h"

// Node & experiment configuration
#define NODE_ID               'B'    // 'A', 'B', or 'C'
#define DEFAULT_CHANNEL_IDX   ((NODE_ID == 'A') ? 0 : ((NODE_ID == 'B') ? 1 : 2))
#define DEFAULT_HOPPING_MODE   2     // 0: Fixed, 1: Random, 2: TinyML
#define PAYLOAD_SIZE          30     // Default payload size (bytes)
static const uint8_t PAYLOAD_SIZES[6] = {30, 74, 118, 162, 206, 242};
#define MAX_EXPERIMENT_PACKETS 1000  // Maximum packets per evaluation session
#define TX_INTERVAL_MS      3000     // Base TX period (ms) + 0..500 ms jitter
#define ACK_TIMEOUT_MS      1500     // Closed-loop ACK wait window (ms)

// ESP32 DevKit V1 hardware pin mapping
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

// LoRa PHY parameters (synced with 3-channel Gateway CM4)
static const float CHANNELS[TINYML_NUM_CHANNELS] = {433.175f, 433.375f, 433.575f};
#define LORA_BW            125.0f
#define LORA_SF                7
#define LORA_CR                5
#define LORA_SYNC_WORD      0x12
#define LORA_POWER            17
#define LORA_PREAMBLE          8

enum NodeState {
  STATE_WAIT_CMD = 0,
  STATE_TRANSMITTING = 1,
  STATE_FINISHED = 2
};

// Observation feature struct (10 x 9 aligned with 03_generate_dataset.py)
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

#endif // TINYML_NODE_CONFIG_H
