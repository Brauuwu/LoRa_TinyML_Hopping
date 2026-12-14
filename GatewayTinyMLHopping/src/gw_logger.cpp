#include "gw_logger.h"
#include "gw_state.h"
#include "gw_utils.h"

#include <stdio.h>
#include <string.h>

void task_logger(SafeQueue<LoRaPacket>* queue, std::string initialCsvPath, std::string initialTxtPath) {
    std::string csvFilePath = initialCsvPath;
    std::string txtFilePath = initialTxtPath;

    FILE* csvFile = fopen(csvFilePath.c_str(), "w");
    if (!csvFile) {
        fprintf(stderr, "[FATAL] Task_Logger không thể mở file CSV: %s\n", csvFilePath.c_str());
    } else {
        fprintf(csvFile, "time_slot,source,packet_ID,size_of_message,RSSI,SNR,frequency\n");
        fflush(csvFile);
    }

    FILE* txtFile = fopen(txtFilePath.c_str(), "w");
    if (!txtFile) {
        fprintf(stderr, "[FATAL] Task_Logger không thể mở file TXT log: %s\n", txtFilePath.c_str());
    }

    printf("[RTOS] Task_Logger đã kích hoạt.\n");
    printf("       CSV : %s\n", csvFilePath.c_str());
    printf("       TXT : %s\n\n", txtFilePath.c_str());
    printf(" Timestamp    | Ch (MHz) | Node | Pkt ID | Size | RSSI (dBm) | SNR (dB)\n");
    printf("--------------+----------+------+--------+------+------------+---------\n");

    uint32_t sessionPackets = 0;
    uint32_t channelCounts[3] = {0, 0, 0};
    uint32_t nodeCounts[3] = {0, 0, 0};

    while (g_running.load() || !queue->empty()) {
        if (g_sessionChanged.load()) {
            g_sessionChanged.store(false);

            if (csvFile) { fflush(csvFile); fclose(csvFile); }
            if (txtFile) { fflush(txtFile); fclose(txtFile); }

            std::string currentSession;
            {
                std::lock_guard<std::mutex> lock(g_sessionMutex);
                currentSession = g_sessionName;
            }

            csvFilePath = "csv/" + currentSession + ".csv";
            txtFilePath = "logs/" + currentSession + ".txt";

            csvFile = fopen(csvFilePath.c_str(), "w");
            if (csvFile) {
                fprintf(csvFile, "time_slot,source,packet_ID,size_of_message,RSSI,SNR,frequency\n");
                fflush(csvFile);
            }
            txtFile = fopen(txtFilePath.c_str(), "w");

            sessionPackets = 0;
            g_totalPackets.store(0);
            memset(channelCounts, 0, sizeof(channelCounts));
            memset(nodeCounts, 0, sizeof(nodeCounts));
            {
                std::lock_guard<std::mutex> lock(g_nodesMutex);
                for (int i = 0; i < 3; i++) {
                    g_nodes[i].packetsReceived = 0;
                    g_nodes[i].maxPacketId = 0;
                    g_nodes[i].rssiSum = 0.0;
                    g_nodes[i].snrSum = 0.0;
                }
            }

            printf("\n=============================================================================\n");
            printf("[SESSION] >>> ĐÃ ĐỔI PHIÊN ĐO ĐẠC MỚI: \"%s\" <<<\n", currentSession.c_str());
            printf("          CSV : %s\n", csvFilePath.c_str());
            printf("          TXT : %s\n", txtFilePath.c_str());
            printf("=============================================================================\n\n");
        }

        LoRaPacket pkt;
        if (queue->pop(pkt, 100)) {
            if (pkt.crcError) {
                printf(" %-12s | %8.3f |   ?  | ------ | ---- | ---------- | CRC ERROR!\n",
                       pkt.timestamp, pkt.frequency);
                continue;
            }

            sessionPackets++;
            g_totalPackets.fetch_add(1);

            if (pkt.channelId >= 1 && pkt.channelId <= 3) {
                channelCounts[pkt.channelId - 1]++;
            }
            if (pkt.sourceNode >= 'A' && pkt.sourceNode <= 'C') {
                nodeCounts[pkt.sourceNode - 'A']++;
            }

            printf(" %-12s | %8.3f |   %c  | %6u | %4u | %10d | %7.1f\n",
                   pkt.timestamp, pkt.frequency, pkt.sourceNode,
                   pkt.packetId, pkt.payloadSize, pkt.rssi, pkt.snr);

            std::string safePayloadStr = toAsciiString(pkt.payload, pkt.rawLen, pkt.rawLen);
            std::string previewStr = toAsciiString(pkt.payload, pkt.rawLen, 40);
            printf("   └─ [Payload %uB] \"%s\"\n", pkt.rawLen, previewStr.c_str());

            if (csvFile) {
                fprintf(csvFile, "%s,%c,%u,%u,%d,%.2f,%.3f\n",
                        pkt.timestamp, pkt.sourceNode, pkt.packetId,
                        pkt.payloadSize, pkt.rssi, pkt.snr, pkt.frequency);
                fflush(csvFile);
            }

            if (txtFile) {
                fprintf(txtFile, "%s -> %s size_of_message %u RSSI %d SNR %.2f Frequency %.3f\n",
                        pkt.timestamp, safePayloadStr.c_str(), pkt.payloadSize, pkt.rssi, pkt.snr, pkt.frequency);
                fflush(txtFile);
            }

            if (sessionPackets % SAMPLES_PER_BURST == 0) {
                printf("--------------+----------+------+--------+------+------------+---------\n");
                printf(" [STATS %d PKTS] Ghi nhận:%u | CH1:%u CH2:%u CH3:%u | A:%u B:%u C:%u | CRC:%u\n",
                       SAMPLES_PER_BURST, sessionPackets, channelCounts[0], channelCounts[1], channelCounts[2],
                       nodeCounts[0], nodeCounts[1], nodeCounts[2], g_totalCrcErrors.load());
                printf("--------------+----------+------+--------+------+------------+---------\n");
            }

            if (sessionPackets == 1000) {
                printf("\n=============================================================================\n");
                printf("[EVAL TARGET REACHED] >>> PHIÊN ĐÃ THU ĐỦ 1000 GÓI TIN ĐÁNH GIÁ HIỆU NĂNG! <<<\n");
                printf("=============================================================================\n\n");
                char tStr[32];
                getTimeStamp(tStr, sizeof(tStr));
                addEventLog(tStr, "SYSTEM", "Phiên đo đã đạt mốc mục tiêu 1000 gói tin hoàn tất!");
            }
        }
    }

    if (csvFile) fclose(csvFile);
    if (txtFile) fclose(txtFile);

    printf("=============================================================================\n");
    printf("[RTOS] Đã đóng các file log an toàn: %s | %s\n", csvFilePath.c_str(), txtFilePath.c_str());
    printf("[THỐNG KÊ KẾT THÚC] Tổng gói dữ liệu ghi nhận: %u\n", sessionPackets);
    printf("=============================================================================\n");
}
