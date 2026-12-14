#ifndef GW_TYPES_H
#define GW_TYPES_H

#include <stdint.h>
#include <time.h>
#include <string>

#define SAMPLES_PER_BURST   100       // Số gói mỗi mức payload (100 gói)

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
    uint32_t maxPacketId;     // Packet ID cao nhất (làm mẫu số tính PDR)
    double rssiSum;           // Tổng RSSI để tính trung bình
    double snrSum;            // Tổng SNR để tính trung bình
    bool cfgConfirmed;        // Đã xác nhận cấu hình tần số OTA ổn định
    double pendingFreq;       // Tần số đang chờ xác nhận cấu hình OTA
    uint32_t lastFcnt;        // Frame Counter (FCnt) LoRaWAN gần nhất
    uint8_t payloadSize;      // Kích thước payload hiện tại (0 = Auto 30-242B, hoặc cố định)
    std::string hoppingMode;  // Chế độ nhảy kênh: "TINYML" hoặc "RANDOM"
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

#endif // GW_TYPES_H
