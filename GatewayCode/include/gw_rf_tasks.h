#ifndef GW_RF_TASKS_H
#define GW_RF_TASKS_H

#include <string>
#include "gw_types.h"
#include "safe_queue.h"
#include "sx1278_wiringpi.h"

void setGatewayRadios(SX1278_WiringPi* radio1, SX1278_WiringPi* radio2, SX1278_WiringPi* radio3);
void broadcastCommand(const std::string& cmd);
void handleControlPacket(const char* payload, int len, int channelId, double freq, int rssi, float snr);
void task_lora_rx(int channelId, SX1278_WiringPi* radio, SafeQueue<LoRaPacket>* queue);
void task_node_monitor();

#endif // GW_RF_TASKS_H
