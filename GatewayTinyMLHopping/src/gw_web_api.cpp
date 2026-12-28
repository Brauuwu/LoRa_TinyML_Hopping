#include "gw_web_api.h"
#include "gw_rf_tasks.h"
#include "gw_state.h"
#include "gw_utils.h"

#include <ctype.h>
#include <stdio.h>
#include <unistd.h>
#include <iostream>
#include <sstream>
#include <string>

void configureWebServer(HttpServer& webServer) {
    webServer.setStatusHandler([]() {
        return buildStatusJson();
    });

    webServer.setSessionHandler([](const std::string& newName, std::string& msg) {
        if (newName.empty()) {
            msg = "Session name must not be empty";
            return false;
        }
        {
            std::lock_guard<std::mutex> lock(g_sessionMutex);
            g_sessionName = newName;
        }
        g_sessionChanged.store(true);
        char timeStr[32];
        getTimeStamp(timeStr, sizeof(timeStr));
        addEventLog(timeStr, "SYSTEM", "Session changed to: " + newName);
        msg = "Session updated: " + newName;
        return true;
    });

    webServer.setTriggerHandler([](const std::string& target, const std::string& action, std::string& msg) {
        std::string cmd;
        if (action == "STOP" || action == "stop" || action == "RESET" || action == "reset") {
            cmd = "CMD:STOP:" + target;
            broadcastCommand(cmd);
            msg = "Sent STOP / RESET command to node: " + target;
            std::lock_guard<std::mutex> lock(g_nodesMutex);
            for (int i = 0; i < 3; i++) {
                if (target == "ALL" || target.find(g_nodes[i].id) != std::string::npos) {
                    g_nodes[i].state = "WAIT";
                }
            }
        } else {
            cmd = "CMD:START:" + target;
            broadcastCommand(cmd);
            msg = "Sent START command to node: " + target;
            std::lock_guard<std::mutex> lock(g_nodesMutex);
            for (int i = 0; i < 3; i++) {
                if (target == "ALL" || target.find(g_nodes[i].id) != std::string::npos) {
                    g_nodes[i].packetsReceived = 0;
                    g_nodes[i].maxPacketId = 0;
                    g_nodes[i].rssiSum = 0.0;
                    g_nodes[i].snrSum = 0.0;
                    g_nodes[i].state = "TX";
                }
            }
        }
        return true;
    });

    webServer.setConfigHandler([](char node, double freq, std::string& msg) {
        int idx = node - 'A';
        if (idx >= 0 && idx < 3) {
            std::lock_guard<std::mutex> lock(g_nodesMutex);
            g_nodes[idx].cfgConfirmed = false;
            g_nodes[idx].pendingFreq = freq;
        }

        char cmdBuf[64];
        snprintf(cmdBuf, sizeof(cmdBuf), "CMD:CFG:%c:%.3f", node, freq);
        broadcastCommand(cmdBuf);

        msg = "Sending frequency config " + std::to_string(freq) + " MHz to Node " + std::string(1, node) + ". Waiting for ACK...";
        return true;
    });

    webServer.setPayloadSizeHandler([](char node, int size, std::string& msg) {
        int idx = node - 'A';
        if (idx >= 0 && idx < 3) {
            std::lock_guard<std::mutex> lock(g_nodesMutex);
            g_nodes[idx].payloadSize = (uint8_t)size;
        }

        char cmdBuf[64];
        snprintf(cmdBuf, sizeof(cmdBuf), "CMD:SIZE:%c:%d", node, size);
        broadcastCommand(cmdBuf);

        std::string szDesc = (size == 0) ? "Auto (30-242B)" : (std::to_string(size) + " Bytes");
        msg = "Sending payload size config " + szDesc + " to Node " + std::string(1, node) + ". Waiting for ACK...";
        return true;
    });

    webServer.setModeHandler([](const std::string& target, const std::string& mode, std::string& msg) {
        std::string upperMode = mode;
        for (auto& c : upperMode) c = toupper(c);
        if (upperMode != "TINYML" && upperMode != "RANDOM" && upperMode != "FIXED") {
            msg = "Invalid mode (supported: TINYML or RANDOM)";
            return false;
        }
        {
            std::lock_guard<std::mutex> lock(g_nodesMutex);
            if (target == "ALL") {
                for (int i = 0; i < 3; i++) g_nodes[i].hoppingMode = upperMode;
            } else if (!target.empty()) {
                int idx = target[0] - 'A';
                if (idx >= 0 && idx < 3) g_nodes[idx].hoppingMode = upperMode;
            }
        }
        std::string cmd = "CMD:MODE:" + target + ":" + upperMode;
        broadcastCommand(cmd);
        msg = "Sending mode switch " + upperMode + " to node: " + target;
        return true;
    });

    webServer.setPingHandler([](const std::string& target, std::string& msg) {
        std::string cmd = "CMD:PING:" + target;
        broadcastCommand(cmd);
        msg = "Sent PING request to node: " + target;
        return true;
    });
}

void task_console_controller() {
    usleep(1500000);
    printf("=============================================================================\n");
    printf(" [GATEWAY CONTROLLER - CONSOLE & WEB DASHBOARD]\n");
    printf("   - Web Dashboard : http://<CM4_IP>/ (Port 80 via Nginx) or :8080\n");
    printf("   - [ENTER]       : Start all nodes (START:ALL)\n");
    printf("   - 'start A'     : Start Node A only\n");
    printf("   - 'stop'        : Stop / reset all nodes to WAIT\n");
    printf("   - 'ping'        : Ping all nodes for online status\n");
    printf("   - 'q'/'exit'    : Shut down gateway safely\n");
    printf("=============================================================================\n\n");

    std::string line;
    while (g_running.load()) {
        if (!std::getline(std::cin, line)) break;

        while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) line.pop_back();

        if (line == "q" || line == "exit") {
            printf("[INFO] User requested gateway shutdown...\n");
            g_running.store(false);
            break;
        }

        if (line.empty() || line == "start" || line == "START") {
            broadcastCommand("CMD:START:ALL");
        } else if (line == "stop" || line == "STOP" || line == "reset") {
            broadcastCommand("CMD:STOP:ALL");
        } else if (line == "ping" || line == "PING") {
            broadcastCommand("CMD:PING:ALL");
        } else if (line == "start A" || line == "A") {
            broadcastCommand("CMD:START:A");
        } else if (line == "start B" || line == "B") {
            broadcastCommand("CMD:START:B");
        } else if (line == "start C" || line == "C") {
            broadcastCommand("CMD:START:C");
        } else if (line.rfind("size", 0) == 0 || line.rfind("SIZE", 0) == 0) {
            std::stringstream ss(line);
            std::string cmdName, p1, p2;
            ss >> cmdName >> p1 >> p2;
            if (p2.empty() && !p1.empty()) {
                broadcastCommand("CMD:SIZE:ALL:" + p1);
            } else if (!p2.empty() && !p1.empty()) {
                broadcastCommand("CMD:SIZE:" + p1 + ":" + p2);
            } else {
                printf("[CMD] Usage: size <Node> <Bytes> or size <Bytes> (0 = Auto)\n");
            }
        } else {
            broadcastCommand(line);
        }
    }
}
