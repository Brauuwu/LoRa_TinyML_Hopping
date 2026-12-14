/*
 * TinyML Closed-Loop ACK LoRa Gateway on Raspberry Pi CM4 + 3x Ra-02 (SX1278)
 * Entry point điều phối các module RTOS, RF, Logger và Web API.
 */

#include <stdio.h>
#include <time.h>
#include <unistd.h>
#include <signal.h>
#include <sys/stat.h>

#include <string>
#include <thread>

#include "config.h"
#include "sx1278_wiringpi.h"
#include "http_server.h"
#include "safe_queue.h"
#include "gw_types.h"
#include "gw_utils.h"
#include "gw_state.h"
#include "gw_rf_tasks.h"
#include "gw_logger.h"
#include "gw_web_api.h"

int main(int argc, char* argv[]) {
    signal(SIGINT, sigintHandler);
    signal(SIGTERM, sigintHandler);

    printf("=========================================================\n");
    printf("   LoRa Multi-Channel Gateway (Raspberry Pi CM4 + 3x Ra-02)\n");
    printf("   Hệ điều hành: Webserver Nginx (Port 80) + POSIX RTOS\n");
    printf("   Kênh: %.3f MHz | %.3f MHz | %.3f MHz\n", MODULE1_FREQ, MODULE2_FREQ, MODULE3_FREQ);
    printf("=========================================================\n\n");

    SX1278_WiringPi radio1(MODULE1_CS_PIN, MODULE1_RST_PIN, MODULE1_DIO0_PIN, MODULE1_FREQ);
    SX1278_WiringPi radio2(MODULE2_CS_PIN, MODULE2_RST_PIN, MODULE2_DIO0_PIN, MODULE2_FREQ);
    SX1278_WiringPi radio3(MODULE3_CS_PIN, MODULE3_RST_PIN, MODULE3_DIO0_PIN, MODULE3_FREQ);

    if (!initGatewayRadiosHardware(radio1, radio2, radio3)) {
        return 1;
    }
    setGatewayRadios(&radio1, &radio2, &radio3);

    mkdir("csv", 0777);
    mkdir("logs", 0777);

    std::string initialSession;
    if (argc > 1) {
        initialSession = argv[1];
    } else {
        time_t rawtime;
        time(&rawtime);
        struct tm* timeinfo = localtime(&rawtime);
        char buf[64];
        strftime(buf, sizeof(buf), "gw_%Y%m%d_%H%M%S", timeinfo);
        initialSession = buf;
    }
    initGatewayState(initialSession);

    std::string csvPath = "csv/" + initialSession + ".csv";
    std::string txtPath = "logs/" + initialSession + ".txt";

    SafeQueue<LoRaPacket> packetQueue;

    printf("[RTOS] Đang kích hoạt các Task thời gian thực...\n");
    std::thread tLogger(task_logger, &packetQueue, csvPath, txtPath);
    std::thread tRx1(task_lora_rx, 1, &radio1, &packetQueue);
    std::thread tRx2(task_lora_rx, 2, &radio2, &packetQueue);
    std::thread tRx3(task_lora_rx, 3, &radio3, &packetQueue);
    std::thread tMonitor(task_node_monitor);

    HttpServer webServer(8080);
    configureWebServer(webServer);
    webServer.start();

    std::thread tCmd(task_console_controller);
    tCmd.detach();

    printf("\n[RTOS] Toàn bộ hệ thống Gateway & Web Server đã sẵn sàng!\n");
    printf("[WEB]  Truy cập giao diện quản trị tại: http://<IP_CM4>/ (Port 80)\n\n");

    usleep(500000);
    broadcastCommand("CMD:PING:ALL");

    tRx1.join();
    tRx2.join();
    tRx3.join();
    tMonitor.join();
    tLogger.join();
    webServer.stop();

    printf("\n[SUCCESS] Gateway đã tắt an toàn. Tạm biệt!\n");
    return 0;
}
