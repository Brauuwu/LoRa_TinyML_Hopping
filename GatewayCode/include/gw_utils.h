#ifndef GW_UTILS_H
#define GW_UTILS_H

#include <stddef.h>
#include <stdint.h>
#include <pthread.h>
#include <atomic>
#include <string>

#include "sx1278_wiringpi.h"

extern std::atomic<bool> g_running;

void sigintHandler(int sig);
void getTimeStamp(char* buffer, size_t size);
std::string toAsciiString(const uint8_t* data, size_t len, size_t maxLen = 40);
std::string toHexString(const uint8_t* data, size_t len, size_t maxLen = 16);
bool setRealtimePriority(pthread_t thread, int priority);
bool initGatewayRadiosHardware(SX1278_WiringPi& radio1, SX1278_WiringPi& radio2, SX1278_WiringPi& radio3);

#endif // GW_UTILS_H
