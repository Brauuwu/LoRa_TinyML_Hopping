#include "test_comm_tasks.h"
#include "gw_utils.h"
#include "config.h"
#include "lorawan.h"

#include <stdio.h>
#include <string.h>
#include <sys/time.h>
#include <unistd.h>
#include <pthread.h>

void test_comm_task_rx(int channelId, SX1278_WiringPi* radio, SafeQueue<TestPacket>* queue) {
    pthread_t thisThread = pthread_self();
    if (setRealtimePriority(thisThread, 80)) {
        printf("[RTOS] Task_RX_%d (%.3f MHz) -> SCHED_FIFO Priority 80\n",
               channelId, radio->getFrequency());
    } else {
        printf("[INFO] Task_RX_%d (%.3f MHz) -> SCHED_OTHER (chạy 'sudo' để bật RT)\n",
               channelId, radio->getFrequency());
    }

    uint8_t rxBuffer[256];

    while (g_running.load()) {
        if (radio->isPacketAvailable()) {
            int rssi = 0;
            float snr = 0.0f;
            int len = radio->readPacket(rxBuffer, sizeof(rxBuffer), rssi, snr);

            TestPacket pkt;
            getTimeStamp(pkt.timestamp, sizeof(pkt.timestamp));
            pkt.channelId = channelId;
            pkt.frequency = radio->getFrequency();
            pkt.rssi = rssi;
            pkt.snr = snr;
            pkt.rawLen = 0;

            if (len == -1) {
                pkt.crcError = true;
                pkt.nodeId = '?';
                pkt.packetId = 0;
                pkt.payloadSize = 0;
                queue->push(pkt);
                continue;
            }

            if (len >= 12) {
                LoRaWANFrame lwFrame;
                if (!lorawan_decode_frame(rxBuffer, (size_t)len,
                                          LORAWAN_DEFAULT_NWKSKEY, LORAWAN_DEFAULT_APPSKEY,
                                          &lwFrame) || lwFrame.isDownlink) {
                    continue;
                }

                const uint8_t* appBuf = lwFrame.appPayload;
                int appLen = (int)lwFrame.appPayloadLen;
                pkt.rawLen = (uint8_t)(appLen > 255 ? 255 : appLen);
                memcpy(pkt.payload, appBuf, pkt.rawLen);

                if (appBuf[0] == 'T' && appLen >= 5 && appBuf[1] >= 'A' && appBuf[1] <= 'C') {
                    pkt.crcError = false;
                    pkt.nodeId = (char)appBuf[1];
                    pkt.packetId = ((uint16_t)appBuf[2] << 8) | appBuf[3];
                    pkt.payloadSize = appBuf[4];
                    queue->push(pkt);
                } else if (appLen >= 4 && appBuf[0] >= 'A' && appBuf[0] <= 'C') {
                    pkt.crcError = false;
                    pkt.nodeId = (char)appBuf[0];
                    pkt.packetId = ((uint16_t)appBuf[1] << 8) | appBuf[2];
                    pkt.payloadSize = appBuf[3];
                    queue->push(pkt);
                }
            }
        }
        usleep(1000);
    }
    printf("[RTOS] Task_RX_%d kết thúc.\n", channelId);
}

void test_comm_task_logger(SafeQueue<TestPacket>* queue) {
    printf("\n");
    printf(" Timestamp    | CH | Freq(MHz) | Node | Pkt ID | Size | RSSI(dBm) | SNR(dB)\n");
    printf("──────────────┼────┼───────────┼──────┼────────┼──────┼───────────┼────────\n");

    uint32_t totalOk = 0;
    uint32_t totalCrc = 0;
    uint32_t chCount[3] = {0, 0, 0};
    int64_t rssiSum = 0;
    float snrSum = 0.0f;
    int rssiMin = 0, rssiMax = -200;
    float snrMin = 100.0f, snrMax = -100.0f;
    struct timeval startTime;
    gettimeofday(&startTime, NULL);

    while (g_running.load() || !queue->empty()) {
        TestPacket pkt;
        if (queue->pop(pkt, 100)) {
            if (pkt.crcError) {
                totalCrc++;
                printf(" %-12s | %2d | %9.3f | ---- | ------ | ---- | --------- | CRC!\n",
                       pkt.timestamp, pkt.channelId, pkt.frequency);
                continue;
            }

            totalOk++;
            if (pkt.channelId >= 1 && pkt.channelId <= 3) {
                chCount[pkt.channelId - 1]++;
            }

            rssiSum += pkt.rssi;
            snrSum += pkt.snr;
            if (pkt.rssi < rssiMin) rssiMin = pkt.rssi;
            if (pkt.rssi > rssiMax) rssiMax = pkt.rssi;
            if (pkt.snr < snrMin) snrMin = pkt.snr;
            if (pkt.snr > snrMax) snrMax = pkt.snr;

            printf(" %-12s | %2d | %9.3f |   %c  | %6u | %4u | %9d | %7.1f\n",
                   pkt.timestamp, pkt.channelId, pkt.frequency,
                   pkt.nodeId, pkt.packetId, pkt.payloadSize,
                   pkt.rssi, pkt.snr);

            size_t dataOffset = (pkt.payload[0] == 'T') ? 5 : 4;
            std::string hexStr = toHexString(pkt.payload, pkt.rawLen, 16);
            if (pkt.rawLen > dataOffset) {
                std::string dataStr = toAsciiString(pkt.payload + dataOffset, pkt.rawLen - dataOffset, 40);
                printf("   └─ [Payload %uB] Data: \"%s\" | Raw Hex: [%s]\n",
                       pkt.rawLen, dataStr.c_str(), hexStr.c_str());
            } else {
                std::string fullAscii = toAsciiString(pkt.payload, pkt.rawLen, 40);
                printf("   └─ [Payload %uB] Text: \"%s\" | Raw Hex: [%s]\n",
                       pkt.rawLen, fullAscii.c_str(), hexStr.c_str());
            }

            if (totalOk % 20 == 0) {
                double avgRssi = (double)rssiSum / totalOk;
                float avgSnr = snrSum / totalOk;
                printf("──────────────┼────┼───────────┼──────┼────────┼──────┼───────────┼────────\n");
                printf(" [STATS] Tổng:%u/%d | CH1:%u CH2:%u CH3:%u | RSSI:%.1f | SNR:%.1f | CRC:%u\n",
                       totalOk, TARGET_TEST_PACKETS, chCount[0], chCount[1], chCount[2],
                       avgRssi, avgSnr, totalCrc);
                if (totalOk % TARGET_TEST_PACKETS == 0) {
                    printf(" >>> ĐÃ ĐẠT MỤC TIÊU TEST %d GÓI (Nhấn Ctrl+C để xem tổng kết) <<<\n", TARGET_TEST_PACKETS);
                }
                printf("──────────────┼────┼───────────┼──────┼────────┼──────┼───────────┼────────\n");
            }
        }
    }

    struct timeval now;
    gettimeofday(&now, NULL);
    double elapsed = (now.tv_sec - startTime.tv_sec) +
                     (now.tv_usec - startTime.tv_usec) / 1000000.0;

    printf("\n");
    printf("╔══════════════════════════════════════════════════════════╗\n");
    printf("║            THỐNG KÊ KẾT QUẢ TEST TRUYỀN THÔNG         ║\n");
    printf("╠══════════════════════════════════════════════════════════╣\n");
    printf("║  Thời gian chạy     : %10.1f giây                  ║\n", elapsed);
    printf("║  Tổng gói nhận      : %10u                        ║\n", totalOk);
    printf("║  Lỗi CRC            : %10u                        ║\n", totalCrc);
    printf("╠──────────────────────────────────────────────────────────╣\n");
    printf("║  Kênh 1 (%.3f MHz): %10u gói                     ║\n", MODULE1_FREQ, chCount[0]);
    printf("║  Kênh 2 (%.3f MHz): %10u gói                     ║\n", MODULE2_FREQ, chCount[1]);
    printf("║  Kênh 3 (%.3f MHz): %10u gói                     ║\n", MODULE3_FREQ, chCount[2]);
    if (totalOk > 0) {
        double avgRssi = (double)rssiSum / totalOk;
        float avgSnr = snrSum / totalOk;
        printf("╠──────────────────────────────────────────────────────────╣\n");
        printf("║  RSSI trung bình   : %10.1f dBm                    ║\n", avgRssi);
        printf("║  RSSI (min / max)  : %4d / %4d dBm                ║\n", rssiMin, rssiMax);
        printf("║  SNR trung bình    : %10.1f dB                     ║\n", avgSnr);
        printf("║  SNR  (min / max)  : %5.1f / %5.1f dB               ║\n", snrMin, snrMax);
        printf("║  Throughput        : %10.2f gói/phút               ║\n",
               totalOk / (elapsed / 60.0));
    }
    printf("╚══════════════════════════════════════════════════════════╝\n");
}
