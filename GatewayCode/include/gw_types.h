#ifndef GW_TYPES_H
#define GW_TYPES_H

#include <stdint.h>
#include <time.h>
#include <string>

#define SAMPLES_PER_BURST   100       // Số gói mỗi mức payload (100 gói)
#define TARGET_TEST_PACKETS 100       // Mục tiêu test: 100 gói

struct LoRaPacket {
    char timestamp[32];
    double frequency;
    char sourceNode;
    uint16_t packetId;
    uint8_t payloadSize;
    int rssi;
    float snr;
    int channelId; // 1, 2, hoặc 3
    bool crcError;
    uint8_t payload[256];
    uint8_t rawLen;
};

struct NodeStateInfo {
    char id;                  // 'A', 'B', 'C'
    bool online;              // true nếu có gói tin trong vòng 15 giây
    std::string state;        // "WAIT" (Chờ lệnh), "TX" (Đang phát), "FINISHED" (Xong)
    double frequency;         // Tần số hiện tại của Node
    int channelId;            // Kênh 1, 2, hoặc 3
    int rssi;                 // RSSI gần nhất (dBm)
    float snr;                // SNR gần nhất (dB)
    time_t lastSeen;          // Thời điểm nhận gói tin cuối cùng
    uint32_t packetsReceived; // Số gói dữ liệu đã nhận từ Node này trong phiên
    bool cfgConfirmed;        // Đã xác nhận cấu hình tần số OTA ổn định
    double pendingFreq;       // Tần số đang chờ xác nhận cấu hình OTA
    uint32_t lastFcnt;        // Frame Counter (FCnt) LoRaWAN gần nhất
};

struct EventLogEntry {
    std::string timestamp;
    std::string type;         // "DATA", "DOWNLINK", "CTRL", "OTA", "SYSTEM"
    std::string message;
    char node;
    double freq;
    int rssi;
    float snr;
    int size;
    int pktId;
};

struct TestPacket {
    char     timestamp[32];
    int      channelId;     // 1, 2, 3
    double   frequency;
    char     nodeId;        // 'A', 'B', 'C' hoặc '?' nếu CRC error
    uint16_t packetId;
    uint8_t  payloadSize;
    int      rssi;
    float    snr;
    bool     crcError;
    uint8_t  payload[256];
    uint8_t  rawLen;
};

#endif // GW_TYPES_H
