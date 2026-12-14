#include <Arduino.h>
#include "config.h"
#include "model.h"
#include "tinyml_engine.h"
#include "oled_display.h"
#include "telemetry_history.h"
#include "lora_tinyml_radio.h"
#include "rtos_tasks.h"

OledDisplay oled;
TinyMLChannelEngine tinymlEngine;
LoRaTinyMLRadio loraRadio;
TelemetryHistory telemetry;

void setup() {
  pinMode(LED_PIN, OUTPUT);
  pinMode(BOOT_PIN, INPUT_PULLUP);
  digitalWrite(LED_PIN, LOW);

  Serial.begin(115200);
  delay(500);

  telemetry.begin();
  telemetry.loadSavedMode();

  Serial.println("\n==================================================");
  Serial.printf("  LoRa TinyML Hopping Node [%c] (Dual-Core + ACK)\n", NODE_ID);
  Serial.printf("  Model: %s | Size: %u B | Mode: %d\n",
                TINYML_MODEL_NAME, model_len, telemetry.getHoppingMode());
  Serial.println("  State: WAIT (Gateway CMD:START, BOOT btn, or Serial START)");
  Serial.println("  Serial cmds: START | STOP | MODE=0/1/2 | SIZE=<bytes> | STAT | RESET");
  Serial.println("==================================================");

  if (oled.begin()) {
    oled.showBooting(NODE_ID);
  }

  if (!tinymlEngine.begin()) {
    Serial.println("[ERROR] TinyML Engine init failed!");
    oled.showError(NODE_ID, "ERROR: TFLM Failed!", "Check Arena/Ops.");
    while (true) {
      delay(1000);
    }
  }

  int state = loraRadio.begin(telemetry.getCurrentFreq());
  if (state != RADIOLIB_ERR_NONE) {
    Serial.printf("[ERROR] SX1278 Init Failed! Code: %d\n", state);
    char codeBuf[24];
    snprintf(codeBuf, sizeof(codeBuf), "Code: %d", state);
    oled.showError(NODE_ID, "ERROR: SX1278 Fail!", codeBuf);
    while (true) {
      delay(1000);
    }
  }

  randomSeed(analogRead(34) + (uint8_t)NODE_ID);
  startTinyMLRtosTasks(oled, tinymlEngine, loraRadio, telemetry);
}

void loop() {
  vTaskDelay(pdMS_TO_TICKS(1000));
}
