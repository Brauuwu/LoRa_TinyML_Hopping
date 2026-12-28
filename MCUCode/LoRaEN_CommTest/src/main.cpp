#include <Arduino.h>
#include "config.h"
#include "oled_display.h"
#include "comm_test_radio.h"

OledDisplay oled;
CommTestRadio commRadio;

uint16_t packetId = 0;
uint32_t totalSent = 0;
uint32_t totalFailed = 0;
unsigned long lastTxTime = 0;

void setup() {
  pinMode(LED_PIN, OUTPUT);
  digitalWrite(LED_PIN, LOW);

  Serial.begin(115200);
  delay(500);

  Serial.println();
  Serial.println("==================================================");
  Serial.printf("   LoRa Comm Test - Node [%c] TX Only\n", NODE_ID);
  Serial.printf("   Freq: %.3f MHz | Size: %d bytes\n", TEST_FREQ, TEST_PAYLOAD_SIZE);
  Serial.println("==================================================");
  Serial.println();

  if (oled.begin()) {
    oled.showInit(NODE_ID);
  }

  Serial.printf("[INIT] SX1278 at %.3f MHz...\n", TEST_FREQ);
  int state = commRadio.begin();
  if (state == RADIOLIB_ERR_NONE) {
    Serial.println("[INIT] SX1278 OK!");
  } else {
    Serial.printf("[FATAL] SX1278 init error: %d\n", state);
    while (true) {
      delay(1000);
    }
  }

  Serial.println();
  Serial.println(" PKT_ID | SIZE | ToA(ms) | STATUS");
  Serial.println("--------|------|---------|-------");
  delay(1000);
}

void loop() {
  unsigned long now = millis();
  if (now - lastTxTime < TX_INTERVAL_MS && lastTxTime != 0) return;
  lastTxTime = now;

  unsigned long airTime = 0;
  int state = commRadio.sendTestPacket(packetId, airTime);

  if (state == RADIOLIB_ERR_NONE) {
    totalSent++;
    Serial.printf(" %5u  | %4d | %7lu | OK\n", packetId, TEST_PAYLOAD_SIZE, airTime);
  } else {
    totalFailed++;
    Serial.printf(" %5u  | %4d | %7lu | ERR=%d\n", packetId, TEST_PAYLOAD_SIZE, airTime, state);
  }

  oled.updateStatus(packetId, state, airTime, totalSent, totalFailed);

  if ((totalSent + totalFailed) % 10 == 0 && (totalSent + totalFailed) > 0) {
    Serial.println("--------|------|---------|-------");
    Serial.printf(" [STATS] Sent: %lu | Failed: %lu\n", totalSent, totalFailed);
    Serial.println("--------|------|---------|-------");
  }

  packetId++;
}
