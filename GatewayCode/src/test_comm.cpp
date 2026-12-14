/*
 * LoRa Communication Test - Raspberry Pi CM4 (3-Channel RX)
 * Entry point điều phối nhận và thống kê 3 kênh song song.
 */

#include <stdio.h>
#include <signal.h>
#include <thread>

#include "config.h"
#include "sx1278_wiringpi.h"
#include "safe_queue.h"
#include "gw_types.h"
#include "gw_utils.h"
#include "test_comm_tasks.h"

int main() {
    signal(SIGINT, sigintHandler);
    signal(SIGTERM, sigintHandler);

    printf("\n");
    printf("╔══════════════════════════════════════════════════════════╗\n");
    printf("║   LoRa Comm Test - Raspberry Pi (3-Channel RX)         ║\n");
    printf("║   CH1: %.3f MHz | CH2: %.3f MHz | CH3: %.3f MHz  ║\n",
           MODULE1_FREQ, MODULE2_FREQ, MODULE3_FREQ);
    printf("╚══════════════════════════════════════════════════════════╝\n\n");

    SX1278_WiringPi radio1(MODULE1_CS_PIN, MODULE1_RST_PIN, MODULE1_DIO0_PIN, MODULE1_FREQ);
    SX1278_WiringPi radio2(MODULE2_CS_PIN, MODULE2_RST_PIN, MODULE2_DIO0_PIN, MODULE2_FREQ);
    SX1278_WiringPi radio3(MODULE3_CS_PIN, MODULE3_RST_PIN, MODULE3_DIO0_PIN, MODULE3_FREQ);

    if (!initGatewayRadiosHardware(radio1, radio2, radio3)) {
        return 1;
    }

    SafeQueue<TestPacket> packetQueue;
    printf("[RTOS] Khởi tạo Task_Logger & 3x Task_RX (Ctrl+C để dừng)...\n");

    std::thread tLogger(test_comm_task_logger, &packetQueue);
    std::thread tRx1(test_comm_task_rx, 1, &radio1, &packetQueue);
    std::thread tRx2(test_comm_task_rx, 2, &radio2, &packetQueue);
    std::thread tRx3(test_comm_task_rx, 3, &radio3, &packetQueue);

    tRx1.join();
    tRx2.join();
    tRx3.join();
    tLogger.join();

    printf("[DONE] Test kết thúc an toàn.\n");
    return 0;
}
