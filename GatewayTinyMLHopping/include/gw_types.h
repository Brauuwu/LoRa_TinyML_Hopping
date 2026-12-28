#ifndef GW_TYPES_H
#define GW_TYPES_H

#include <stdint.h>
#include <time.h>
#include <string>

#define SAMPLES_PER_BURST   100       // Packets per payload size burst (100 packets)

struct LoRaPacket {
    char timestamp[32];
    double frequency;
    char sourceNode;
    uint16_t packetId;
    uint8_t payloadSize;
    int rssi;
    float snr;
    int channelId; // 1, 2, or 3
    bool crcError;
    uint8_t payload[256];
    uint8_t rawLen;
};

struct NodeStateInfo {
    char id;                  // 'A', 'B', 'C'
    bool online;              // true if a packet arrived within 15 s
    std::string state;        // "WAIT", "TX", or "FINISHED"
    double frequency;         // Current node frequency (MHz)
    int channelId;            // Channel 1, 2, or 3
    int rssi;                 // Latest RSSI (dBm)
    float snr;                // Latest SNR (dB)
    time_t lastSeen;          // Timestamp of last received packet
    uint32_t packetsReceived; // Data packets received in current session
    uint32_t maxPacketId;     // Highest packet ID observed (PDR denominator)
    double rssiSum;           // Running RSSI sum
    double snrSum;            // Running SNR sum
    bool cfgConfirmed;        // OTA frequency configuration confirmed
    double pendingFreq;       // Pending OTA frequency awaiting ACK
    uint32_t lastFcnt;        // Latest LoRaWAN frame counter (FCnt)
    uint8_t payloadSize;      // Active payload size (0 = Auto 30-242 B, or fixed)
    std::string hoppingMode;  // Hopping mode: "TINYML" or "RANDOM"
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
