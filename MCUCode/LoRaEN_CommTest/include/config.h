#ifndef COMM_TEST_CONFIG_H
#define COMM_TEST_CONFIG_H

// Node and RF test scenario configuration
#define NODE_ID             'C'
#define TEST_FREQ           433.575f // MHz (CH1: 433.175, CH2: 433.375, CH3: 433.575)
#define TX_INTERVAL_MS      2000     // Transmit interval (ms)
#define TEST_PAYLOAD_SIZE   100      // Payload size (bytes)
#define TEST_TOTAL_PACKETS  100      // Target packet count for display

// ESP32 hardware pin mapping
#define LORA_MOSI            27
#define LORA_MISO            19
#define LORA_SCK             18
#define LORA_NSS              5
#define LORA_RST             14
#define LORA_DIO0            26

#define OLED_SDA             21
#define OLED_SCL             22
#define OLED_WIDTH          128
#define OLED_HEIGHT          64
#define LED_PIN               2

// LoRa PHY parameters (synced with Gateway)
#define LORA_BW             125.0f
#define LORA_SF                 7
#define LORA_CR                 5
#define LORA_SYNC_WORD       0x12
#define LORA_POWER             17
#define LORA_PREAMBLE           8

#endif // COMM_TEST_CONFIG_H
