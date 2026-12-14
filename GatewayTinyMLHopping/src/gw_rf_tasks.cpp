#include "gw_rf_tasks.h"
#include "gw_state.h"
#include "gw_utils.h"
#include "lorawan.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <pthread.h>

static SX1278_WiringPi* g_radio1 = nullptr;
static SX1278_WiringPi* g_radio2 = nullptr;
static SX1278_WiringPi* g_radio3 = nullptr;

static uint32_t lorawanExtractTargetDevAddr(const std::string& cmd) {
    size_t pos = cmd.find(':');
    while (pos != std::string::npos && pos + 1 < cmd.length()) {
        char ch = cmd[pos + 1];
        if ((ch >= 'A' && ch <= 'C') && (pos + 2 == cmd.length() || cmd[pos + 2] == ':')) {
            return lorawan_node_to_devaddr(ch);
        }
        pos = cmd.find(':', pos + 1);
    }
    return LORAWAN_DEVADDR_BROADCAST;
}

void setGatewayRadios(SX1278_WiringPi* radio1, SX1278_WiringPi* radio2, SX1278_WiringPi* radio3) {
    g_radio1 = radio1;
    g_radio2 = radio2;
    g_radio3 = radio3;
}

void broadcastCommand(const std::string& cmd) {
    if (!g_radio1 || !g_radio2 || !g_radio3) return;

    uint32_t targetDevAddr = lorawanExtractTargetDevAddr(cmd);
    uint32_t fcnt = g_dlFcnt.fetch_add(1);
    uint8_t phyBuf[256];
    size_t phyLen = 0;

    if (!lorawan_encode_frame(LORAWAN_MTYPE_UNCONFIRMED_DOWN, targetDevAddr, 0, fcnt,
                              LORAWAN_FPORT_CTRL, (const uint8_t*)cmd.c_str(), cmd.length(),
                              LORAWAN_DEFAULT_NWKSKEY, LORAWAN_DEFAULT_APPSKEY,
                              phyBuf, &phyLen)) {
        printf("[DOWNLINK] Lỗi đóng gói LoRaWAN cho lệnh: %s\n", cmd.c_str());
        return;
    }

    printf("\n[DOWNLINK] >>> ĐANG GỬI LỆNH LORAWAN (DevAddr=0x%08X, FCnt=%u): \"%s\" <<<\n",
           targetDevAddr, fcnt, cmd.c_str());
    char timeStr[32];
    getTimeStamp(timeStr, sizeof(timeStr));
    addEventLog(timeStr, "DOWNLINK", cmd);

    bool ok1 = false, ok2 = false, ok3 = false;
    for (int rep = 0; rep < 2; rep++) {
        ok1 = g_radio1->sendPacket(phyBuf, phyLen, 250);
        ok2 = g_radio2->sendPacket(phyBuf, phyLen, 250);
        ok3 = g_radio3->sendPacket(phyBuf, phyLen, 250);
        usleep(25000);
    }
    printf("[DOWNLINK] Trạng thái phát: CH1 (%.3f MHz): %s | CH2 (%.3f MHz): %s | CH3 (%.3f MHz): %s\n\n",
           g_radio1->getFrequency(), ok1 ? "OK" : "TIMEOUT",
           g_radio2->getFrequency(), ok2 ? "OK" : "TIMEOUT",
           g_radio3->getFrequency(), ok3 ? "OK" : "TIMEOUT");
}

void handleControlPacket(const char* payload, int len, int channelId, double freq, int rssi, float snr) {
    g_totalControlPackets.fetch_add(1);
    std::string text(payload, len);
    char timeStr[32];
    getTimeStamp(timeStr, sizeof(timeStr));

    if (text.find("ACK:") == 0) {
        return;
    }

    if (text.find("CTRL:PONG:") == 0 && text.length() >= 12) {
        char nodeId = text[10];
        int idx = nodeId - 'A';
        std::string stateStr = "WAIT";
        size_t lastColon = text.rfind(':');
        if (lastColon != std::string::npos && lastColon + 1 < text.length()) {
            stateStr = text.substr(lastColon + 1);
        }

        if (idx >= 0 && idx < 3) {
            std::lock_guard<std::mutex> lock(g_nodesMutex);
            g_nodes[idx].online = true;
            g_nodes[idx].lastSeen = time(NULL);
            g_nodes[idx].rssi = rssi;
            g_nodes[idx].snr = snr;
            g_nodes[idx].channelId = channelId;
            g_nodes[idx].frequency = freq;
            g_nodes[idx].state = stateStr;
        }

        addEventLog(timeStr, "CTRL", "PONG từ Node " + std::string(1, nodeId) + " (" + stateStr + ")",
                    nodeId, freq, rssi, snr);
        printf(" %-12s | %8.3f |   %c  | [CTRL PONG] RSSI:%d SNR:%.1f | Node State: %s\n",
               timeStr, freq, nodeId, rssi, snr, stateStr.c_str());
        return;
    }

    if (text.find("CTRL:ACK:CFG:") == 0 && text.length() >= 15) {
        char nodeId = text[13];
        int idx = nodeId - 'A';
        if (idx >= 0 && idx < 3) {
            std::lock_guard<std::mutex> lock(g_nodesMutex);
            g_nodes[idx].online = true;
            g_nodes[idx].lastSeen = time(NULL);
            g_nodes[idx].cfgConfirmed = true;
            g_nodes[idx].frequency = freq;
            g_nodes[idx].channelId = channelId;
            g_nodes[idx].rssi = rssi;
            g_nodes[idx].snr = snr;
        }

        addEventLog(timeStr, "OTA", "Xác nhận đổi tần số Node " + std::string(1, nodeId) + " -> " + text.substr(15) + " MHz OK",
                    nodeId, freq, rssi, snr);
        printf("\n[OTA SUCCESS] >>> Node [%c] đã xác nhận cấu hình tần số mới STABLE OK! <<<\n\n", nodeId);
        return;
    }

    if (text.find("CTRL:ACK:START:") == 0 && text.length() >= 16) {
        char nodeId = text[15];
        int idx = nodeId - 'A';
        time_t now = time(NULL);
        static time_t lastStartLog[3] = {0, 0, 0};

        if (idx >= 0 && idx < 3) {
            std::lock_guard<std::mutex> lock(g_nodesMutex);
            g_nodes[idx].online = true;
            g_nodes[idx].lastSeen = now;
            g_nodes[idx].state = "TX";
            g_nodes[idx].packetsReceived = 0;
            g_nodes[idx].maxPacketId = 0;
            g_nodes[idx].rssiSum = 0.0;
            g_nodes[idx].snrSum = 0.0;

            if (now - lastStartLog[idx] < 2) return;
            lastStartLog[idx] = now;
        }
        addEventLog(timeStr, "CTRL", "Node " + std::string(1, nodeId) + " xác nhận START", nodeId, freq, rssi, snr);
        return;
    }

    if (text.find("CTRL:ACK:STOP:") == 0 && text.length() >= 15) {
        char nodeId = text[14];
        int idx = nodeId - 'A';
        time_t now = time(NULL);
        static time_t lastStopLog[3] = {0, 0, 0};

        if (idx >= 0 && idx < 3) {
            std::lock_guard<std::mutex> lock(g_nodesMutex);
            g_nodes[idx].online = true;
            g_nodes[idx].lastSeen = now;
            g_nodes[idx].state = "WAIT";

            if (now - lastStopLog[idx] < 2) return;
            lastStopLog[idx] = now;
        }
        addEventLog(timeStr, "CTRL", "Node " + std::string(1, nodeId) + " xác nhận STOP / RESET", nodeId, freq, rssi, snr);
        return;
    }

    if (text.find("CTRL:ACK:DONE:") == 0 && text.length() >= 15) {
        char nodeId = text[14];
        int idx = nodeId - 'A';
        time_t now = time(NULL);
        if (idx >= 0 && idx < 3) {
            std::lock_guard<std::mutex> lock(g_nodesMutex);
            g_nodes[idx].online = true;
            g_nodes[idx].lastSeen = now;
            g_nodes[idx].state = "FINISHED";
            g_nodes[idx].maxPacketId = 1000;
            g_nodes[idx].frequency = freq;
            g_nodes[idx].channelId = channelId;
            g_nodes[idx].cfgConfirmed = true;
        }
        addEventLog(timeStr, "CTRL", "Node " + std::string(1, nodeId) + " ĐÃ HOÀN THÀNH 1000 GÓI TIN", nodeId, freq, rssi, snr);
        printf("\n[SESSION COMPLETE] >>> Node [%c] ĐÃ HOÀN THÀNH ĐỦ 1000 GÓI TIN! <<<\n\n", nodeId);
        return;
    }

    if (text.find("CTRL:ACK:SIZE:") == 0 && text.length() >= 16) {
        char nodeId = text[14];
        int sizeVal = atoi(text.substr(16).c_str());
        int idx = nodeId - 'A';
        if (idx >= 0 && idx < 3) {
            std::lock_guard<std::mutex> lock(g_nodesMutex);
            g_nodes[idx].online = true;
            g_nodes[idx].lastSeen = time(NULL);
            g_nodes[idx].payloadSize = (uint8_t)sizeVal;
        }
        std::string szDesc = (sizeVal == 0) ? "Tự động (30-242B)" : (std::to_string(sizeVal) + " Bytes");
        addEventLog(timeStr, "CTRL", "Xác nhận đổi kích thước Payload Node " + std::string(1, nodeId) + " -> " + szDesc + " OK",
                    nodeId, freq, rssi, snr);
        printf("\n[PAYLOAD SIZE ACK] >>> Node [%c] đã xác nhận kích thước Payload: %s <<<\n\n", nodeId, szDesc.c_str());
        return;
    }

    if (text.find("CTRL:ACK:MODE:") == 0 && text.length() >= 17) {
        char nodeId = text[14];
        std::string modeVal = text.substr(16);
        int idx = nodeId - 'A';
        if (idx >= 0 && idx < 3) {
            std::lock_guard<std::mutex> lock(g_nodesMutex);
            g_nodes[idx].online = true;
            g_nodes[idx].lastSeen = time(NULL);
            g_nodes[idx].hoppingMode = modeVal;
        }
        addEventLog(timeStr, "CTRL", "Node " + std::string(1, nodeId) + " xác nhận chuyển chế độ -> " + modeVal, nodeId, freq, rssi, snr);
        printf("\n[MODE ACK] >>> Node [%c] đã chuyển sang chế độ: %s <<<\n\n", nodeId, modeVal.c_str());
        return;
    }

    addEventLog(timeStr, "CTRL", text, '?', freq, rssi, snr);
}

void task_lora_rx(int channelId, SX1278_WiringPi* radio, SafeQueue<LoRaPacket>* queue) {
    pthread_t thisThread = pthread_self();
    if (setRealtimePriority(thisThread, 80)) {
        printf("[RTOS] Task_RX_%d (%.3f MHz) khởi tạo thành công với SCHED_FIFO (Priority 80)\n",
               channelId, radio->getFrequency());
    } else {
        printf("[INFO] Task_RX_%d (%.3f MHz) khởi tạo dưới SCHED_OTHER (Chạy 'sudo' để bật RT Priority)\n",
               channelId, radio->getFrequency());
    }

    uint8_t rxBuffer[256];

    while (g_running.load()) {
        if (radio->isPacketAvailable()) {
            int rssi = 0;
            float snr = 0.0f;
            int len = radio->readPacket(rxBuffer, sizeof(rxBuffer), rssi, snr);

            if (len >= 12) {
                LoRaWANFrame lwFrame;
                if (!lorawan_decode_frame(rxBuffer, (size_t)len,
                                          LORAWAN_DEFAULT_NWKSKEY, LORAWAN_DEFAULT_APPSKEY,
                                          &lwFrame)) {
                    g_totalMicErrors.fetch_add(1);
                    continue;
                }
                if (lwFrame.isDownlink) {
                    continue;
                }

                const uint8_t* appBuf = lwFrame.appPayload;
                int appLen = (int)lwFrame.appPayloadLen;
                if (appLen < 4) {
                    continue;
                }

                if (lwFrame.fport == LORAWAN_FPORT_CTRL ||
                    memcmp(appBuf, "CTRL:", 5) == 0 || memcmp(appBuf, "ACK:", 4) == 0 || memcmp(appBuf, "CMD:", 4) == 0) {
                    handleControlPacket((const char*)appBuf, appLen, channelId, radio->getFrequency(), rssi, snr);
                    continue;
                }

                LoRaPacket pkt;
                getTimeStamp(pkt.timestamp, sizeof(pkt.timestamp));
                pkt.channelId = channelId;
                pkt.frequency = radio->getFrequency();
                pkt.rssi = rssi;
                pkt.snr = snr;
                pkt.crcError = false;
                pkt.rawLen = (uint8_t)(appLen > 255 ? 255 : appLen);
                memcpy(pkt.payload, appBuf, pkt.rawLen);

                char sourceNode = (char)appBuf[0];
                if (sourceNode >= 'A' && sourceNode <= 'C') {
                    pkt.sourceNode = sourceNode;
                    bool isAsciiFmt = false;
                    if (appLen >= 3 && isdigit(appBuf[1])) {
                        for (int k = 2; k < appLen && k < 8; k++) {
                            if (appBuf[k] == '*') {
                                char idBuf[8] = {0};
                                memcpy(idBuf, &appBuf[1], k - 1);
                                pkt.packetId = (uint16_t)atoi(idBuf);
                                pkt.payloadSize = (uint8_t)appLen;
                                isAsciiFmt = true;
                                break;
                            }
                        }
                    }
                    if (!isAsciiFmt) {
                        if (appLen >= 4) {
                            pkt.packetId = ((uint16_t)appBuf[1] << 8) | appBuf[2];
                            pkt.payloadSize = appBuf[3];
                        } else {
                            pkt.packetId = 0;
                            pkt.payloadSize = (uint8_t)appLen;
                        }
                    }
                } else if (appBuf[0] == 'T' && appLen >= 5 && appBuf[1] >= 'A' && appBuf[1] <= 'C') {
                    pkt.sourceNode = (char)appBuf[1];
                    pkt.packetId = ((uint16_t)appBuf[2] << 8) | appBuf[3];
                    pkt.payloadSize = appBuf[4];
                } else {
                    continue;
                }

                if (pkt.sourceNode >= 'A' && pkt.sourceNode <= 'C') {
                    int nIdx = pkt.sourceNode - 'A';
                    std::lock_guard<std::mutex> lock(g_nodesMutex);

                    if (pkt.packetId == 0 && g_nodes[nIdx].state != "TX") {
                        g_nodes[nIdx].packetsReceived = 0;
                        g_nodes[nIdx].maxPacketId = 0;
                        g_nodes[nIdx].rssiSum = 0.0;
                        g_nodes[nIdx].snrSum = 0.0;
                    }

                    g_nodes[nIdx].online = true;
                    g_nodes[nIdx].lastSeen = time(NULL);
                    g_nodes[nIdx].rssi = rssi;
                    g_nodes[nIdx].snr = snr;
                    g_nodes[nIdx].rssiSum += rssi;
                    g_nodes[nIdx].snrSum += snr;
                    g_nodes[nIdx].state = "TX";
                    g_nodes[nIdx].packetsReceived++;

                    if (pkt.packetId <= 1000 && pkt.packetId > g_nodes[nIdx].maxPacketId) {
                        g_nodes[nIdx].maxPacketId = pkt.packetId;
                    }

                    g_nodes[nIdx].frequency = radio->getFrequency();
                    g_nodes[nIdx].channelId = channelId;
                    g_nodes[nIdx].cfgConfirmed = true;
                    g_nodes[nIdx].lastFcnt = lwFrame.fcnt;
                }

                if (channelId >= 1 && channelId <= 3) {
                    g_channelPackets[channelId - 1].fetch_add(1);
                }

                char lwInfo[64];
                snprintf(lwInfo, sizeof(lwInfo), " [0x%08X FCnt=%u MIC=OK]", lwFrame.devAddr, lwFrame.fcnt);
                addEventLog(pkt.timestamp, "DATA", "Nhận gói #" + std::to_string(pkt.packetId) + lwInfo,
                            pkt.sourceNode, pkt.frequency, pkt.rssi, pkt.snr, pkt.payloadSize, pkt.packetId);

                queue->push(pkt);

                {
                    char ackBuf[48];
                    int ackLen = snprintf(ackBuf, sizeof(ackBuf), "ACK:%c:%u:%d:%.1f",
                                          pkt.sourceNode, (unsigned int)pkt.packetId, pkt.rssi, pkt.snr);
                    if (ackLen > 0) {
                        uint8_t ackPhy[128];
                        size_t ackPhyLen = 0;
                        uint32_t ackFcnt = g_dlFcnt.fetch_add(1);
                        if (lorawan_encode_frame(LORAWAN_MTYPE_UNCONFIRMED_DOWN, lwFrame.devAddr,
                                                 LORAWAN_FCTRL_ACK, ackFcnt, LORAWAN_FPORT_CTRL,
                                                 (const uint8_t*)ackBuf, (size_t)ackLen,
                                                 LORAWAN_DEFAULT_NWKSKEY, LORAWAN_DEFAULT_APPSKEY,
                                                 ackPhy, &ackPhyLen)) {
                            usleep(15000);
                            radio->sendPacket(ackPhy, ackPhyLen, 250);
                        }
                    }
                }
            } else if (len == -1) {
                g_totalCrcErrors.fetch_add(1);
                LoRaPacket pkt;
                getTimeStamp(pkt.timestamp, sizeof(pkt.timestamp));
                pkt.channelId = channelId;
                pkt.frequency = radio->getFrequency();
                pkt.sourceNode = '?';
                pkt.packetId = 0;
                pkt.payloadSize = 0;
                pkt.rssi = rssi;
                pkt.snr = snr;
                pkt.crcError = true;
                pkt.rawLen = 0;
                addEventLog(pkt.timestamp, "SYSTEM", "CRC ERROR!", '?', pkt.frequency);
                queue->push(pkt);
            }
        }

        usleep(1000);
    }

    printf("[RTOS] Task_RX_%d kết thúc an toàn.\n", channelId);
}

void task_node_monitor() {
    while (g_running.load()) {
        time_t now = time(NULL);
        {
            std::lock_guard<std::mutex> lock(g_nodesMutex);
            for (int i = 0; i < 3; i++) {
                if (g_nodes[i].lastSeen > 0 && (now - g_nodes[i].lastSeen > 15)) {
                    g_nodes[i].online = false;
                }
            }
        }

        static time_t lastPing = 0;
        if (now - lastPing >= 10 && g_totalPackets.load() == 0) {
            lastPing = now;
            broadcastCommand("CMD:PING:ALL");
        }

        sleep(2);
    }
}
