#ifndef TINYML_RTOS_TASKS_H
#define TINYML_RTOS_TASKS_H

#include "oled_display.h"
#include "tinyml_engine.h"
#include "lora_tinyml_radio.h"
#include "telemetry_history.h"

/**
 * @brief Creates FreeRTOS queues and launches all Core 0 / Core 1 tasks.
 */
void startTinyMLRtosTasks(OledDisplay& oled, TinyMLChannelEngine& engine,
                          LoRaTinyMLRadio& radio, TelemetryHistory& telemetry);

#endif // TINYML_RTOS_TASKS_H
