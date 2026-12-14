#ifndef DATA_COLLECTION_CONFIG_H
#define DATA_COLLECTION_CONFIG_H

#include <stdint.h>

// Node identity and default startup channel (1..3)
#define NODE_ID               'A'
#define SELECTED_CHANNEL_NUM  1

static const float CHANNELS[3] = {433.175f, 433.375f, 433.575f};

// Traffic scenario configuration
#define SAMPLES_PER_BURST     100
static const int PAYLOAD_SIZES[6] = {30, 74, 118, 162, 206, 242};
static const int NUM_SIZES        = 6;

#define TX_BASE_INTERVAL_MS   3000
#define TX_JITTER_MS          500

// ESP32 hardware pin mapping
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

// LoRa PHY parameters (synced with Gateway)
#define LORA_BW              125.0f
#define LORA_SF                  7
#define LORA_CR                  5
#define LORA_SYNC_WORD        0x12
#define LORA_POWER              17
#define LORA_PREAMBLE            8

enum NodeState {
  STATE_WAIT_CMD,
  STATE_TRANSMITTING,
  STATE_FINISHED
};

#endif // DATA_COLLECTION_CONFIG_H
