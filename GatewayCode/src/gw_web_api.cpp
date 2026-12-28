#include "gw_web_api.h"
#include "gw_rf_tasks.h"
#include "gw_state.h"
#include "gw_utils.h"

#include <stdio.h>
#include <unistd.h>
#include <iostream>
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
        } else {
            cmd = "CMD:START:" + target;
            broadcastCommand(cmd);
            msg = "Sent START command to node: " + target;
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
        } else {
            broadcastCommand(line);
        }
    }
}
