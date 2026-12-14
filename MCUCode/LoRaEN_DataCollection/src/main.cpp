#include <Arduino.h>
#include "oled_display.h"
#include "lora_node_radio.h"
#include "data_collection_app.h"

OledDisplay oled;
LoRaNodeRadio loraRadio;
DataCollectionApp app(oled, loraRadio);

void setup() {
  app.begin();
}

void loop() {
  app.tick();
}
