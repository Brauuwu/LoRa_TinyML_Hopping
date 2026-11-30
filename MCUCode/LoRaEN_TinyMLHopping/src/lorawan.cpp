#include "lorawan.h"
#include <string.h>

// ═══════════════════════════════════════════════════════════════════════════
// BẢNG HẰNG SỐ AES-128 (FIPS-197)
// ═══════════════════════════════════════════════════════════════════════════
static const uint8_t AES_SBOX[256] = {
    0x63,0x7c,0x77,0x7b,0xf2,0x6b,0x6f,0xc5,0x30,0x01,0x67,0x2b,0xfe,0xd7,0xab,0x76,
    0xca,0x82,0xc9,0x7d,0xfa,0x59,0x47,0xf0,0xad,0xd4,0xa2,0xaf,0x9c,0xa4,0x72,0xc0,
    0xb7,0xfd,0x93,0x26,0x36,0x3f,0xf7,0xcc,0x34,0xa5,0xe5,0xf1,0x71,0xd8,0x31,0x15,
    0x04,0xc7,0x23,0xc3,0x18,0x96,0x05,0x9a,0x07,0x12,0x80,0xe2,0xeb,0x27,0xb2,0x75,
    0x09,0x83,0x2c,0x1a,0x1b,0x6e,0x5a,0xa0,0x52,0x3b,0xd6,0xb3,0x29,0xe3,0x2f,0x84,
    0x53,0xd1,0x00,0xed,0x20,0xfc,0xb1,0x5b,0x6a,0xcb,0xbe,0x39,0x4a,0x4c,0x58,0xcf,
    0xd0,0xef,0xaa,0xfb,0x43,0x4d,0x33,0x85,0x45,0xf9,0x02,0x7f,0x50,0x3c,0x9f,0xa8,
    0x51,0xa3,0x40,0x8f,0x92,0x9d,0x38,0xf5,0xbc,0xb6,0xda,0x21,0x10,0xff,0xf3,0xd2,
    0xcd,0x0c,0x13,0xec,0x5f,0x97,0x44,0x17,0xc4,0xa7,0x7e,0x3d,0x64,0x5d,0x19,0x73,
    0x60,0x81,0x4f,0xdc,0x22,0x2a,0x90,0x88,0x46,0xee,0xb8,0x14,0xde,0x5e,0x0b,0xdb,
    0xe0,0x32,0x3a,0x0a,0x49,0x06,0x24,0x5c,0xc2,0xd3,0xac,0x62,0x91,0x95,0xe4,0x79,
    0xe7,0xc8,0x37,0x6d,0x8d,0xd5,0x4e,0xa9,0x6c,0x56,0xf4,0xea,0x65,0x7a,0xae,0x08,
    0xba,0x78,0x25,0x2e,0x1c,0xa6,0xb4,0xc6,0xe8,0xdd,0x74,0x1f,0x4b,0xbd,0x8b,0x8a,
    0x70,0x3e,0xb5,0x66,0x48,0x03,0xf6,0x0e,0x61,0x35,0x57,0xb9,0x86,0xc1,0x1d,0x9e,
    0xe1,0xf8,0x98,0x11,0x69,0xd9,0x8e,0x94,0x9b,0x1e,0x87,0xe9,0xce,0x55,0x28,0xdf,
    0x8c,0xa1,0x89,0x0d,0xbf,0xe6,0x42,0x68,0x41,0x99,0x2d,0x0f,0xb0,0x54,0xbb,0x16
};

static const uint8_t AES_RCON[11] = {
    0x00, 0x01, 0x02, 0x04, 0x08, 0x10, 0x20, 0x40, 0x80, 0x1B, 0x36
};

static inline uint8_t aes_xtime(uint8_t x) {
    return (uint8_t)((x << 1) ^ ((x & 0x80) ? 0x1B : 0x00));
}

static void aes_key_expansion(const uint8_t key[16], uint8_t roundKeys[176]) {
    memcpy(roundKeys, key, 16);
    uint8_t temp[4];
    for (int i = 4; i < 44; i++) {
        int prev = (i - 1) * 4;
        temp[0] = roundKeys[prev + 0];
        temp[1] = roundKeys[prev + 1];
        temp[2] = roundKeys[prev + 2];
        temp[3] = roundKeys[prev + 3];

        if (i % 4 == 0) {
            uint8_t t = temp[0];
            temp[0] = AES_SBOX[temp[1]] ^ AES_RCON[i / 4];
            temp[1] = AES_SBOX[temp[2]];
            temp[2] = AES_SBOX[temp[3]];
            temp[3] = AES_SBOX[t];
        }

        int cur = i * 4;
        int prev4 = (i - 4) * 4;
        roundKeys[cur + 0] = roundKeys[prev4 + 0] ^ temp[0];
        roundKeys[cur + 1] = roundKeys[prev4 + 1] ^ temp[1];
        roundKeys[cur + 2] = roundKeys[prev4 + 2] ^ temp[2];
        roundKeys[cur + 3] = roundKeys[prev4 + 3] ^ temp[3];
    }
}

static void aes_add_round_key(uint8_t state[16], const uint8_t* rk) {
    for (int i = 0; i < 16; i++) {
        state[i] ^= rk[i];
    }
}

static void aes_sub_bytes(uint8_t state[16]) {
    for (int i = 0; i < 16; i++) {
        state[i] = AES_SBOX[state[i]];
    }
}

static void aes_shift_rows(uint8_t s[16]) {
    uint8_t t;
    // Row 1: shift left 1
    t = s[1]; s[1] = s[5]; s[5] = s[9]; s[9] = s[13]; s[13] = t;
    // Row 2: shift left 2
    t = s[2]; s[2] = s[10]; s[10] = t;
    t = s[6]; s[6] = s[14]; s[14] = t;
    // Row 3: shift left 3 (right 1)
    t = s[15]; s[15] = s[11]; s[11] = s[7]; s[7] = s[3]; s[3] = t;
}

static void aes_mix_columns(uint8_t s[16]) {
    for (int c = 0; c < 4; c++) {
        int i = c * 4;
        uint8_t a0 = s[i + 0];
        uint8_t a1 = s[i + 1];
        uint8_t a2 = s[i + 2];
        uint8_t a3 = s[i + 3];
        uint8_t xr = a0 ^ a1 ^ a2 ^ a3;
        s[i + 0] = a0 ^ xr ^ aes_xtime(a0 ^ a1);
        s[i + 1] = a1 ^ xr ^ aes_xtime(a1 ^ a2);
        s[i + 2] = a2 ^ xr ^ aes_xtime(a2 ^ a3);
        s[i + 3] = a3 ^ xr ^ aes_xtime(a3 ^ a0);
    }
}

void lorawan_aes128_encrypt(const uint8_t key[16], const uint8_t in[16], uint8_t out[16]) {
    uint8_t roundKeys[176];
    aes_key_expansion(key, roundKeys);
    memcpy(out, in, 16);

    aes_add_round_key(out, roundKeys);
    for (int round = 1; round <= 9; round++) {
        aes_sub_bytes(out);
        aes_shift_rows(out);
        aes_mix_columns(out);
        aes_add_round_key(out, roundKeys + round * 16);
    }
    aes_sub_bytes(out);
    aes_shift_rows(out);
    aes_add_round_key(out, roundKeys + 160);
}

// ═══════════════════════════════════════════════════════════════════════════
// AES-128 CMAC MIC (RFC 4493 + LoRaWAN 1.0.x Section 4.4)
// ═══════════════════════════════════════════════════════════════════════════
static void cmac_left_shift_1(const uint8_t in[16], uint8_t out[16]) {
    uint8_t overflow = 0;
    for (int i = 15; i >= 0; i--) {
        uint8_t nextOverflow = (in[i] & 0x80) ? 1 : 0;
        out[i] = (uint8_t)((in[i] << 1) | overflow);
        overflow = nextOverflow;
    }
}

static void cmac_generate_subkeys(const uint8_t key[16], uint8_t k1[16], uint8_t k2[16]) {
    uint8_t zero[16] = {0};
    uint8_t L[16];
    lorawan_aes128_encrypt(key, zero, L);

    cmac_left_shift_1(L, k1);
    if (L[0] & 0x80) {
        k1[15] ^= 0x87;
    }

    cmac_left_shift_1(k1, k2);
    if (k1[0] & 0x80) {
        k2[15] ^= 0x87;
    }
}

void lorawan_compute_mic(
    const uint8_t* msg,
    size_t msgLen,
    const uint8_t nwkSKey[16],
    uint32_t devAddr,
    uint8_t dir,
    uint32_t fcnt,
    uint8_t outMic[4]
) {
    uint8_t k1[16], k2[16];
    cmac_generate_subkeys(nwkSKey, k1, k2);

    // Khối B0 theo chuẩn LoRaWAN 1.0.x
    uint8_t b0[16] = {
        0x49, 0x00, 0x00, 0x00, 0x00,
        dir,
        (uint8_t)(devAddr & 0xFF),
        (uint8_t)((devAddr >> 8) & 0xFF),
        (uint8_t)((devAddr >> 16) & 0xFF),
        (uint8_t)((devAddr >> 24) & 0xFF),
        (uint8_t)(fcnt & 0xFF),
        (uint8_t)((fcnt >> 8) & 0xFF),
        (uint8_t)((fcnt >> 16) & 0xFF),
        (uint8_t)((fcnt >> 24) & 0xFF),
        0x00,
        (uint8_t)msgLen
    };

    uint8_t X[16] = {0};
    uint8_t Y[16];

    // Xử lý khối đầu tiên B0
    for (int i = 0; i < 16; i++) Y[i] = X[i] ^ b0[i];
    lorawan_aes128_encrypt(nwkSKey, Y, X);

    // Xử lý các khối tiếp theo của msg
    size_t nBlocks = (msgLen == 0) ? 1 : ((msgLen + 15) / 16);
    bool lastComplete = (msgLen > 0) && ((msgLen % 16) == 0);

    for (size_t b = 0; b < nBlocks; b++) {
        uint8_t block[16] = {0};
        size_t offset = b * 16;
        size_t rem = (msgLen > offset) ? (msgLen - offset) : 0;
        size_t copyLen = (rem >= 16) ? 16 : rem;

        if (copyLen > 0) {
            memcpy(block, msg + offset, copyLen);
        }

        if (b == nBlocks - 1) {
            if (lastComplete) {
                for (int i = 0; i < 16; i++) block[i] ^= k1[i];
            } else {
                block[copyLen] = 0x80;
                for (int i = 0; i < 16; i++) block[i] ^= k2[i];
            }
        }

        for (int i = 0; i < 16; i++) Y[i] = X[i] ^ block[i];
        lorawan_aes128_encrypt(nwkSKey, Y, X);
    }

    memcpy(outMic, X, 4);
}

// ═══════════════════════════════════════════════════════════════════════════
// MÃ HÓA / GIẢI MÃ FRMPAYLOAD (AES-128 CTR, LoRaWAN 1.0.x Section 4.3.3)
// ═══════════════════════════════════════════════════════════════════════════
void lorawan_crypt_payload(
    const uint8_t* in,
    uint8_t* out,
    size_t len,
    const uint8_t key[16],
    uint32_t devAddr,
    uint8_t dir,
    uint32_t fcnt
) {
    if (len == 0 || !in || !out) return;

    size_t nBlocks = (len + 15) / 16;
    uint8_t aBlock[16] = {
        0x01, 0x00, 0x00, 0x00, 0x00,
        dir,
        (uint8_t)(devAddr & 0xFF),
        (uint8_t)((devAddr >> 8) & 0xFF),
        (uint8_t)((devAddr >> 16) & 0xFF),
        (uint8_t)((devAddr >> 24) & 0xFF),
        (uint8_t)(fcnt & 0xFF),
        (uint8_t)((fcnt >> 8) & 0xFF),
        (uint8_t)((fcnt >> 16) & 0xFF),
        (uint8_t)((fcnt >> 24) & 0xFF),
        0x00,
        0x00
    };
    uint8_t sBlock[16];

    for (size_t b = 0; b < nBlocks; b++) {
        aBlock[15] = (uint8_t)(b + 1);
        lorawan_aes128_encrypt(key, aBlock, sBlock);

        size_t offset = b * 16;
        size_t chunk = ((len - offset) >= 16) ? 16 : (len - offset);
        for (size_t j = 0; j < chunk; j++) {
            out[offset + j] = in[offset + j] ^ sBlock[j];
        }
    }
}

// ═══════════════════════════════════════════════════════════════════════════
// ÁNH XẠ NODE ID <-> DEVADDR
// ═══════════════════════════════════════════════════════════════════════════
uint32_t lorawan_node_to_devaddr(char nodeId) {
    switch (nodeId) {
        case 'A': return LORAWAN_DEVADDR_NODE_A;
        case 'B': return LORAWAN_DEVADDR_NODE_B;
        case 'C': return LORAWAN_DEVADDR_NODE_C;
        default:  return LORAWAN_DEVADDR_BROADCAST;
    }
}

char lorawan_devaddr_to_node(uint32_t devAddr) {
    switch (devAddr) {
        case LORAWAN_DEVADDR_NODE_A:    return 'A';
        case LORAWAN_DEVADDR_NODE_B:    return 'B';
        case LORAWAN_DEVADDR_NODE_C:    return 'C';
        case LORAWAN_DEVADDR_BROADCAST: return '*';
        default:                        return '?';
    }
}

// ═══════════════════════════════════════════════════════════════════════════
// ĐÓNG GÓI & GIẢI MÃ KHUNG LORAWAN PHYPAYLOAD
// ═══════════════════════════════════════════════════════════════════════════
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
) {
    if (!outPhy || !outPhyLen) return false;
    if (appPayloadLen > LORAWAN_MAX_APP_PAYLOAD) return false;

    uint8_t dir = (mtype == LORAWAN_MTYPE_UNCONFIRMED_DOWN || mtype == LORAWAN_MTYPE_CONFIRMED_DOWN) ? 1 : 0;

    // 1. MHDR (1 byte)
    outPhy[0] = (uint8_t)(mtype & 0xE0);

    // 2. FHDR (7 bytes, FOptsLen = 0)
    outPhy[1] = (uint8_t)(devAddr & 0xFF);
    outPhy[2] = (uint8_t)((devAddr >> 8) & 0xFF);
    outPhy[3] = (uint8_t)((devAddr >> 16) & 0xFF);
    outPhy[4] = (uint8_t)((devAddr >> 24) & 0xFF);
    outPhy[5] = (uint8_t)(fctrl & 0xF0);
    outPhy[6] = (uint8_t)(fcnt & 0xFF);
    outPhy[7] = (uint8_t)((fcnt >> 8) & 0xFF);

    size_t msgLen = 8;

    // 3. FPort + Encrypted FRMPayload
    if (appPayloadLen > 0 && appPayload != nullptr) {
        outPhy[8] = fport;
        const uint8_t* encKey = (fport == 0) ? nwkSKey : appSKey;
        lorawan_crypt_payload(appPayload, outPhy + 9, appPayloadLen, encKey, devAddr, dir, fcnt);
        msgLen = 9 + appPayloadLen;
    }

    // 4. MIC (4 bytes)
    uint8_t mic[4];
    lorawan_compute_mic(outPhy, msgLen, nwkSKey, devAddr, dir, fcnt, mic);
    memcpy(outPhy + msgLen, mic, 4);

    *outPhyLen = msgLen + 4;
    return true;
}

bool lorawan_decode_frame(
    const uint8_t* phy,
    size_t phyLen,
    const uint8_t nwkSKey[16],
    const uint8_t appSKey[16],
    LoRaWANFrame* outFrame
) {
    if (!phy || !outFrame || phyLen < 12) return false;

    memset(outFrame, 0, sizeof(LoRaWANFrame));

    uint8_t mhdr = phy[0];
    uint8_t mtype = mhdr & 0xE0;
    uint8_t major = mhdr & 0x03;
    if (major != 0x00) return false;

    if (mtype != LORAWAN_MTYPE_UNCONFIRMED_UP &&
        mtype != LORAWAN_MTYPE_UNCONFIRMED_DOWN &&
        mtype != LORAWAN_MTYPE_CONFIRMED_UP &&
        mtype != LORAWAN_MTYPE_CONFIRMED_DOWN) {
        return false;
    }

    uint8_t dir = (mtype == LORAWAN_MTYPE_UNCONFIRMED_DOWN || mtype == LORAWAN_MTYPE_CONFIRMED_DOWN) ? 1 : 0;
    uint32_t devAddr = ((uint32_t)phy[1]) |
                       ((uint32_t)phy[2] << 8) |
                       ((uint32_t)phy[3] << 16) |
                       ((uint32_t)phy[4] << 24);
    uint8_t fctrl = phy[5];
    uint8_t foptsLen = fctrl & 0x0F;
    uint16_t fcnt = (uint16_t)phy[6] | ((uint16_t)phy[7] << 8);

    size_t fhdrLen = 7 + (size_t)foptsLen;
    size_t msgLen = phyLen - 4; // MHDR + MACPayload
    if (1 + fhdrLen > msgLen) return false;

    // Kiểm tra MIC (4 byte cuối)
    uint8_t expectedMic[4];
    lorawan_compute_mic(phy, msgLen, nwkSKey, devAddr, dir, (uint32_t)fcnt, expectedMic);
    memcpy(outFrame->mic, phy + msgLen, 4);

    if (memcmp(outFrame->mic, expectedMic, 4) != 0) {
        outFrame->micValid = false;
        return false;
    }

    outFrame->mtype = mtype;
    outFrame->isDownlink = (dir == 1);
    outFrame->isConfirmed = (mtype == LORAWAN_MTYPE_CONFIRMED_UP || mtype == LORAWAN_MTYPE_CONFIRMED_DOWN);
    outFrame->devAddr = devAddr;
    outFrame->fctrl = fctrl;
    outFrame->fcnt = fcnt;
    outFrame->micValid = true;

    size_t fportOffset = 1 + fhdrLen;
    if (msgLen > fportOffset) {
        outFrame->fport = phy[fportOffset];
        size_t encLen = msgLen - (fportOffset + 1);
        if (encLen > LORAWAN_MAX_APP_PAYLOAD) return false;

        if (encLen > 0) {
            const uint8_t* decKey = (outFrame->fport == 0) ? nwkSKey : appSKey;
            lorawan_crypt_payload(phy + fportOffset + 1, outFrame->appPayload, encLen, decKey, devAddr, dir, (uint32_t)fcnt);
            outFrame->appPayload[encLen] = '\0';
        }
        outFrame->appPayloadLen = encLen;
    }

    return true;
}
