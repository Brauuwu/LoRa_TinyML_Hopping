#include "gw_state.h"
#include "config.h"
#include "lorawan.h"

#include <stdio.h>
#include <algorithm>
#include <sstream>

std::atomic<uint32_t> g_totalPackets(0);
std::atomic<uint32_t> g_totalCrcErrors(0);
std::atomic<uint32_t> g_totalMicErrors(0);
std::atomic<uint32_t> g_totalControlPackets(0);
time_t g_startTime = time(NULL);

std::mutex g_sessionMutex;
std::string g_sessionName = "A_433.175";
std::atomic<bool> g_sessionChanged(false);

std::mutex g_nodesMutex;
NodeStateInfo g_nodes[3] = {
    {'A', false, "WAIT", MODULE1_FREQ, 1, -120, 0.0f, 0, 0, 0, 0.0, 0.0, true, MODULE1_FREQ, 0, 0, "TINYML"},
    {'B', false, "WAIT", MODULE2_FREQ, 2, -120, 0.0f, 0, 0, 0, 0.0, 0.0, true, MODULE2_FREQ, 0, 0, "TINYML"},
    {'C', false, "WAIT", MODULE3_FREQ, 3, -120, 0.0f, 0, 0, 0, 0.0, 0.0, true, MODULE3_FREQ, 0, 0, "TINYML"}
};

std::atomic<uint32_t> g_channelPackets[3];

std::mutex g_eventsMutex;
std::deque<EventLogEntry> g_eventsLog;

std::atomic<uint32_t> g_dlFcnt(0);

void initGatewayState(const std::string& initialSessionName) {
    g_startTime = time(NULL);
    for (int i = 0; i < 3; i++) {
        g_channelPackets[i].store(0);
    }
    std::lock_guard<std::mutex> lock(g_sessionMutex);
    g_sessionName = initialSessionName;
}

void addEventLog(const std::string& timeStr, const std::string& type, const std::string& msg,
                 char node, double freq, int rssi, float snr, int size, int pktId) {
    std::lock_guard<std::mutex> lock(g_eventsMutex);
    EventLogEntry entry;
    entry.timestamp = timeStr;
    entry.type = type;
    entry.message = msg;
    entry.node = node;
    entry.freq = freq;
    entry.rssi = rssi;
    entry.snr = snr;
    entry.size = size;
    entry.pktId = pktId;

    g_eventsLog.push_back(entry);
    if (g_eventsLog.size() > 50) {
        g_eventsLog.pop_front();
    }
}

std::string buildStatusJson() {
    std::stringstream ss;
    time_t uptime = time(NULL) - g_startTime;

    std::string session;
    {
        std::lock_guard<std::mutex> lock(g_sessionMutex);
        session = g_sessionName;
    }

    uint64_t sumRx = 0;
    uint64_t sumExpected = 0;
    {
        std::lock_guard<std::mutex> lock(g_nodesMutex);
        for (int i = 0; i < 3; i++) {
            sumRx += g_nodes[i].packetsReceived;
            uint32_t exp = (g_nodes[i].state == "FINISHED" || g_nodes[i].packetsReceived >= 1000)
                ? 1000
                : std::max(g_nodes[i].packetsReceived, std::min(g_nodes[i].maxPacketId, (uint32_t)1000));
            sumExpected += exp;
        }
    }
    double avgPdr = (sumExpected > 0)
        ? std::min(100.0, 100.0 * (double)sumRx / (double)sumExpected)
        : 0.0;

    ss << "{\n";
    ss << "  \"gateway\": {\n";
    ss << "    \"status\": \"ONLINE\",\n";
    ss << "    \"uptime_sec\": " << uptime << ",\n";
    ss << "    \"session_name\": \"" << session << "\",\n";
    ss << "    \"total_packets\": " << g_totalPackets.load() << ",\n";
    ss << "    \"avg_pdr\": " << avgPdr << ",\n";
    ss << "    \"total_crc_errors\": " << g_totalCrcErrors.load() << ",\n";
    ss << "    \"total_mic_errors\": " << g_totalMicErrors.load() << ",\n";
    ss << "    \"control_packets\": " << g_totalControlPackets.load() << ",\n";
    ss << "    \"channels\": [\n";
    ss << "      {\"id\": 1, \"freq\": " << MODULE1_FREQ << ", \"packets\": " << g_channelPackets[0].load() << "},\n";
    ss << "      {\"id\": 2, \"freq\": " << MODULE2_FREQ << ", \"packets\": " << g_channelPackets[1].load() << "},\n";
    ss << "      {\"id\": 3, \"freq\": " << MODULE3_FREQ << ", \"packets\": " << g_channelPackets[2].load() << "}\n";
    ss << "    ]\n";
    ss << "  },\n";

    ss << "  \"nodes\": [\n";
    {
        std::lock_guard<std::mutex> lock(g_nodesMutex);
        time_t now = time(NULL);
        for (int i = 0; i < 3; i++) {
            long lastSeenSec = (g_nodes[i].lastSeen > 0) ? (long)(now - g_nodes[i].lastSeen) : -1;
            uint32_t exp = (g_nodes[i].state == "FINISHED" || g_nodes[i].packetsReceived >= 1000)
                ? 1000
                : std::max(g_nodes[i].packetsReceived, std::min(g_nodes[i].maxPacketId, (uint32_t)1000));
            double nodePdr = (exp > 0)
                ? std::min(100.0, 100.0 * (double)g_nodes[i].packetsReceived / (double)exp)
                : 0.0;
            double rssiAvg = (g_nodes[i].packetsReceived > 0)
                ? (g_nodes[i].rssiSum / (double)g_nodes[i].packetsReceived)
                : 0.0;
            double snrAvg = (g_nodes[i].packetsReceived > 0)
                ? (g_nodes[i].snrSum / (double)g_nodes[i].packetsReceived)
                : 0.0;

            ss << "    {\n";
            ss << "      \"id\": \"" << g_nodes[i].id << "\",\n";
            ss << "      \"online\": " << (g_nodes[i].online ? "true" : "false") << ",\n";
            ss << "      \"state\": \"" << g_nodes[i].state << "\",\n";
            ss << "      \"frequency\": " << g_nodes[i].frequency << ",\n";
            ss << "      \"channel_id\": " << g_nodes[i].channelId << ",\n";
            ss << "      \"rssi\": " << g_nodes[i].rssi << ",\n";
            ss << "      \"snr\": " << g_nodes[i].snr << ",\n";
            ss << "      \"rssi_avg\": " << rssiAvg << ",\n";
            ss << "      \"snr_avg\": " << snrAvg << ",\n";
            ss << "      \"last_seen_sec\": " << lastSeenSec << ",\n";
            char devAddrBuf[16];
            snprintf(devAddrBuf, sizeof(devAddrBuf), "0x%08X", lorawan_node_to_devaddr(g_nodes[i].id));
            ss << "      \"packets\": " << g_nodes[i].packetsReceived << ",\n";
            ss << "      \"dev_addr\": \"" << devAddrBuf << "\",\n";
            ss << "      \"fcnt\": " << g_nodes[i].lastFcnt << ",\n";
            ss << "      \"expected\": " << g_nodes[i].maxPacketId << ",\n";
            ss << "      \"pdr\": " << nodePdr << ",\n";
            ss << "      \"cfg_confirmed\": " << (g_nodes[i].cfgConfirmed ? "true" : "false") << ",\n";
            ss << "      \"payload_size\": " << (int)g_nodes[i].payloadSize << ",\n";
            ss << "      \"hopping_mode\": \"" << g_nodes[i].hoppingMode << "\"\n";
            ss << "    }" << (i < 2 ? "," : "") << "\n";
        }
    }
    ss << "  ],\n";

    ss << "  \"recent_events\": [\n";
    {
        std::lock_guard<std::mutex> lock(g_eventsMutex);
        for (size_t i = 0; i < g_eventsLog.size(); i++) {
            const auto& ev = g_eventsLog[i];
            ss << "    {\n";
            ss << "      \"time\": \"" << ev.timestamp << "\",\n";
            ss << "      \"type\": \"" << ev.type << "\",\n";
            ss << "      \"msg\": \"" << ev.message << "\",\n";
            ss << "      \"node\": \"" << std::string(1, ev.node) << "\",\n";
            ss << "      \"freq\": " << ev.freq << ",\n";
            ss << "      \"rssi\": " << ev.rssi << ",\n";
            ss << "      \"snr\": " << ev.snr << ",\n";
            ss << "      \"size\": " << ev.size << ",\n";
            ss << "      \"pkt_id\": " << ev.pktId << "\n";
            ss << "    }" << (i + 1 < g_eventsLog.size() ? "," : "") << "\n";
        }
    }
    ss << "  ]\n";
    ss << "}\n";

    return ss.str();
}
