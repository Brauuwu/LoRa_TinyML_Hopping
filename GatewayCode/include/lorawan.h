#ifndef LORAWAN_H
#define LORAWAN_H

#include <stdint.h>
#include <stddef.h>

// ═══════════════════════════════════════════════════════════════════════════
// LORAWAN 1.0.x MAC & CRYPTO LAYER (AES-128 CTR + AES-128 CMAC MIC)
// Tương thích cả Raspberry Pi CM4 (Linux g++ C++11) và ESP32 (Arduino/RadioLib)
// ═══════════════════════════════════════════════════════════════════════════

// ── MType (LoRaWAN 1.0.x Spec Section 4.2.1) ────────────────────────────────
#define LORAWAN_MTYPE_JOIN_REQUEST       0x00
#define LORAWAN_MTYPE_JOIN_ACCEPT        0x20
#define LORAWAN_MTYPE_UNCONFIRMED_UP     0x40
#define LORAWAN_MTYPE_UNCONFIRMED_DOWN   0x60
#define LORAWAN_MTYPE_CONFIRMED_UP       0x80
#define LORAWAN_MTYPE_CONFIRMED_DOWN     0xA0

// ── FCtrl Bitmasks ──────────────────────────────────────────────────────────
#define LORAWAN_FCTRL_ADR                0x80
#define LORAWAN_FCTRL_ACK                0x20
#define LORAWAN_FCTRL_FPENDING           0x10

// ── FPort Quy ước cho Hệ thống LoRa TinyML Hopping ──────────────────────────
#define LORAWAN_FPORT_DATA               1     // Dữ liệu thực nghiệm / TinyML
#define LORAWAN_FPORT_CTRL               2     // Bản tin điều khiển (CMD, CTRL, ACK)

// ── Giới hạn kích thước khung LoRaWAN trên SX1278 (Max PHY = 255B) ──────────
#define LORAWAN_HEADER_BYTES             9     // MHDR(1) + DevAddr(4) + FCtrl(1) + FCnt(2) + FPort(1)
#define LORAWAN_MIC_BYTES                4     // MIC(4)
#define LORAWAN_OVERHEAD_BYTES           13    // 9 + 4 = 13 bytes
#define LORAWAN_MAX_PHY_LEN              255
#define LORAWAN_MAX_APP_PAYLOAD          (LORAWAN_MAX_PHY_LEN - LORAWAN_OVERHEAD_BYTES) // 242 bytes

// ── DevAddr ABP cho các End-Node ('A', 'B', 'C') và Broadcast Downlink ──────
#define LORAWAN_DEVADDR_NODE_A           0x2601100AUL
#define LORAWAN_DEVADDR_NODE_B           0x2601100BUL
#define LORAWAN_DEVADDR_NODE_C           0x2601100CUL
#define LORAWAN_DEVADDR_BROADCAST        0x260110FFUL

// ── Khóa phiên ABP mặc định (16 bytes AES-128) ──────────────────────────────
static const uint8_t LORAWAN_DEFAULT_NWKSKEY[16] = {
    0x2B, 0x7E, 0x15, 0x16, 0x28, 0xAE, 0xD2, 0xA6,
    0xAB, 0xF7, 0x15, 0x88, 0x09, 0xCF, 0x4F, 0x3C
};

static const uint8_t LORAWAN_DEFAULT_APPSKEY[16] = {
    0x2B, 0x7E, 0x15, 0x16, 0x28, 0xAE, 0xD2, 0xA6,
    0xAB, 0xF7, 0x15, 0x88, 0x09, 0xCF, 0x4F, 0x3C
};

// ── Cấu trúc khung LoRaWAN đã giải mã ───────────────────────────────────────
struct LoRaWANFrame {
    uint8_t  mtype;
    bool     isDownlink;
    bool     isConfirmed;
    uint32_t devAddr;
    uint8_t  fctrl;
    uint16_t fcnt;
    uint8_t  fport;
    uint8_t  appPayload[LORAWAN_MAX_APP_PAYLOAD + 1];
    size_t   appPayloadLen;
    uint8_t  mic[4];
    bool     micValid;
};

// ── Hàm ánh xạ Node ID ('A'..'C', '*') <-> DevAddr ──────────────────────────
uint32_t lorawan_node_to_devaddr(char nodeId);
char     lorawan_devaddr_to_node(uint32_t devAddr);

// ── Hàm mã hóa & giải mã khung LoRaWAN 1.0.x ────────────────────────────────
bool lorawan_encode_frame(
    uint8_t mtype,
    uint32_t devAddr,
    uint8_t fctrl,
    uint32_t fcnt,
    uint8_t fport,
    const uint8_t* appPayload,
    size_t appPayloadLen,
    const uint8_t nwkSKey[16],
    const uint8_t appSKey[16],
    uint8_t* outPhy,
    size_t* outPhyLen
);

bool lorawan_decode_frame(
    const uint8_t* phy,
    size_t phyLen,
    const uint8_t nwkSKey[16],
    const uint8_t appSKey[16],
    LoRaWANFrame* outFrame
);

// ── Hàm mật mã cấp thấp (AES-128, CMAC MIC, CTR Payload) ───────────────────
void lorawan_aes128_encrypt(const uint8_t key[16], const uint8_t in[16], uint8_t out[16]);

void lorawan_compute_mic(
    const uint8_t* msg,
    size_t msgLen,
    const uint8_t nwkSKey[16],
    uint32_t devAddr,
    uint8_t dir,
    uint32_t fcnt,
    uint8_t outMic[4]
);

void lorawan_crypt_payload(
    const uint8_t* in,
    uint8_t* out,
    size_t len,
    const uint8_t key[16],
    uint32_t devAddr,
    uint8_t dir,
    uint32_t fcnt
);

#endif // LORAWAN_H

