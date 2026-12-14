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
            msg = "Tên phiên đo không được để trống";
            return false;
        }
        {
            std::lock_guard<std::mutex> lock(g_sessionMutex);
            g_sessionName = newName;
        }
        g_sessionChanged.store(true);
        char timeStr[32];
        getTimeStamp(timeStr, sizeof(timeStr));
        addEventLog(timeStr, "SYSTEM", "Đổi phiên đo thành: " + newName);
        msg = "Đã cập nhật phiên đo thành công: " + newName;
        return true;
    });

    webServer.setTriggerHandler([](const std::string& target, const std::string& action, std::string& msg) {
        std::string cmd;
        if (action == "STOP" || action == "stop" || action == "RESET" || action == "reset") {
            cmd = "CMD:STOP:" + target;
            broadcastCommand(cmd);
            msg = "Đã gửi lệnh DỪNG / RESET tới Node: " + target;
        } else {
            cmd = "CMD:START:" + target;
            broadcastCommand(cmd);
            msg = "Đã gửi lệnh PHÁT DỮ LIỆU (START) tới Node: " + target;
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

        msg = "Đang gửi lệnh cấu hình tần số " + std::to_string(freq) + " MHz tới Node " + std::string(1, node) + ". Chờ xác nhận...";
        return true;
    });

    webServer.setPingHandler([](const std::string& target, std::string& msg) {
        std::string cmd = "CMD:PING:" + target;
        broadcastCommand(cmd);
        msg = "Đã gửi yêu cầu Ping tới Node: " + target;
        return true;
    });
}

void task_console_controller() {
    usleep(1500000);
    printf("=============================================================================\n");
    printf(" [HỆ THỐNG ĐIỀU KHIỂN GATEWAY - HỖ TRỢ ĐỒNG THỜI BÀN PHÍM & WEB]\n");
    printf("   • Web Dashboard : http://<IP_CM4>/ (Port 80 qua Nginx) hoặc :8080\n");
    printf("   • Nhấn [ENTER]  : Phát kích hoạt TẤT CẢ các Node (START:ALL)\n");
    printf("   • Gõ 'start A'  : Phát kích hoạt riêng Node A\n");
    printf("   • Gõ 'stop'     : Dừng / Reset toàn bộ các Node về chế độ chờ\n");
    printf("   • Gõ 'ping'     : Kiểm tra trạng thái Online các Node\n");
    printf("   • Gõ 'q'/'exit' : Dừng Gateway an toàn\n");
    printf("=============================================================================\n\n");

    std::string line;
    while (g_running.load()) {
        if (!std::getline(std::cin, line)) break;

        while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) line.pop_back();

        if (line == "q" || line == "exit") {
            printf("[INFO] Người dùng yêu cầu dừng Gateway...\n");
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
