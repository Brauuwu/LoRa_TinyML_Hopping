#ifndef GW_STATE_H
#define GW_STATE_H

#include <stdint.h>
#include <time.h>
#include <atomic>
#include <deque>
#include <mutex>
#include <string>

#include "gw_types.h"

extern std::atomic<uint32_t> g_totalPackets;
extern std::atomic<uint32_t> g_totalCrcErrors;
extern std::atomic<uint32_t> g_totalMicErrors;
extern std::atomic<uint32_t> g_totalControlPackets;
extern time_t g_startTime;

extern std::mutex g_sessionMutex;
extern std::string g_sessionName;
extern std::atomic<bool> g_sessionChanged;

extern std::mutex g_nodesMutex;
extern NodeStateInfo g_nodes[3];

extern std::atomic<uint32_t> g_channelPackets[3];

extern std::mutex g_eventsMutex;
extern std::deque<EventLogEntry> g_eventsLog;

extern std::atomic<uint32_t> g_dlFcnt;

void initGatewayState(const std::string& initialSessionName);
void addEventLog(const std::string& timeStr, const std::string& type, const std::string& msg,
                 char node = '?', double freq = 0.0, int rssi = 0, float snr = 0.0f, int size = 0, int pktId = -1);
std::string buildStatusJson();

#endif // GW_STATE_H
