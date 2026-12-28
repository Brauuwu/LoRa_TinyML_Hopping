#include "sx1278_wiringpi.h"
#include <wiringPi.h>
#include <wiringPiSPI.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <linux/spi/spidev.h>

#ifndef SPI_NO_CS
#define SPI_NO_CS 0x40
#endif

#define SPI_CHANNEL 0

std::recursive_mutex SX1278_WiringPi::s_spiMutex;

bool SX1278_WiringPi::configureSpiNoCs() {
    int fd = wiringPiSPIGetFd(SPI_CHANNEL);
    if (fd < 0) {
        fprintf(stderr, "[WARN] Failed to get SPI0 file descriptor!\n");
        return false;
    }
    uint8_t mode = 0;
    if (ioctl(fd, SPI_IOC_RD_MODE, &mode) < 0) {
        perror("[WARN] Failed to read SPI mode");
        return false;
    }
    mode |= SPI_NO_CS;
    if (ioctl(fd, SPI_IOC_WR_MODE, &mode) < 0) {
        perror("[WARN] Failed to set SPI_NO_CS");
        return false;
    }
    printf("[SPI] Enabled SPI_NO_CS (manual CS GPIO control).\n");
    return true;
}

SX1278_WiringPi::SX1278_WiringPi(int csPin, int rstPin, int dio0Pin, double frequencyMHz)
    : m_csPin(csPin), m_rstPin(rstPin), m_dio0Pin(dio0Pin), m_frequency(frequencyMHz) {}

SX1278_WiringPi::~SX1278_WiringPi() {
    setMode(MODE_SLEEP);
}

void SX1278_WiringPi::writeRegister(uint8_t address, uint8_t value) {
    std::lock_guard<std::recursive_mutex> lock(s_spiMutex);
    uint8_t tx[2] = { (uint8_t)(address | 0x80), value };
    digitalWrite(m_csPin, LOW);
    wiringPiSPIDataRW(SPI_CHANNEL, tx, 2);
    digitalWrite(m_csPin, HIGH);
}

uint8_t SX1278_WiringPi::readRegister(uint8_t address) {
    std::lock_guard<std::recursive_mutex> lock(s_spiMutex);
    uint8_t tx[2] = { (uint8_t)(address & 0x7F), 0x00 };
    digitalWrite(m_csPin, LOW);
    wiringPiSPIDataRW(SPI_CHANNEL, tx, 2);
    digitalWrite(m_csPin, HIGH);
    return tx[1];
}

void SX1278_WiringPi::burstRead(uint8_t address, uint8_t* buffer, uint8_t len) {
    std::lock_guard<std::recursive_mutex> lock(s_spiMutex);
    uint8_t tx[256];
    tx[0] = address & 0x7F;
    memset(tx + 1, 0, len);
    digitalWrite(m_csPin, LOW);
    wiringPiSPIDataRW(SPI_CHANNEL, tx, len + 1);
    digitalWrite(m_csPin, HIGH);
    memcpy(buffer, tx + 1, len);
}

void SX1278_WiringPi::reset() {
    std::lock_guard<std::recursive_mutex> lock(s_spiMutex);
    digitalWrite(m_rstPin, LOW);
    delay(10);
    digitalWrite(m_rstPin, HIGH);
    delay(10);
}

void SX1278_WiringPi::setMode(uint8_t mode) {
    std::lock_guard<std::recursive_mutex> lock(s_spiMutex);
    writeRegister(REG_OP_MODE, MODE_LONG_RANGE_MODE | mode);
}

void SX1278_WiringPi::setFrequency(double freqMHz) {
    std::lock_guard<std::recursive_mutex> lock(s_spiMutex);
    m_frequency = freqMHz;
    uint32_t frf = (uint32_t)((freqMHz * 1000000.0) / 61.03515625);
    writeRegister(REG_FRF_MSB, (uint8_t)((frf >> 16) & 0xFF));
    writeRegister(REG_FRF_MID, (uint8_t)((frf >> 8) & 0xFF));
    writeRegister(REG_FRF_LSB, (uint8_t)(frf & 0xFF));
}

bool SX1278_WiringPi::begin() {
    std::lock_guard<std::recursive_mutex> lock(s_spiMutex);
    pinMode(m_csPin, OUTPUT);
    digitalWrite(m_csPin, HIGH);

    pinMode(m_rstPin, OUTPUT);
    pinMode(m_dio0Pin, INPUT);

    reset();

    // Check silicon version (SX1278 returns 0x12)
    uint8_t version = readRegister(REG_VERSION);
    if (version != 0x12) {
        printf("[WARN CS:%d] Silicon version 0x%02X (expected 0x12)\n", m_csPin, version);
    }

    // Enter Sleep mode then switch to LoRa mode
    writeRegister(REG_OP_MODE, MODE_SLEEP);
    delay(10);
    writeRegister(REG_OP_MODE, MODE_LONG_RANGE_MODE | MODE_SLEEP);
    delay(10);

    // Set RF carrier frequency
    setFrequency(m_frequency);

    // Configure PA_BOOST (+17 dBm) on Ra-02: PaSelect=1, MaxPower=7, OutputPower=15
    writeRegister(REG_PA_CONFIG, 0x8F);
    writeRegister(REG_PA_DAC, 0x84);

    // LoRa modem: BW=125 kHz, CR=4/5, SF=7, Preamble=8, SyncWord=0x12
    writeRegister(REG_MODEM_CONFIG_1, 0x72); // BW 125kHz, CR 4/5, Explicit header
    writeRegister(REG_MODEM_CONFIG_2, 0x74); // SF7, CRC enable
    writeRegister(REG_MODEM_CONFIG_3, 0x04); // LowDataRateOptimize off, AGC Auto on
    writeRegister(REG_SYNC_WORD, 0x12);      // Private sync word

    writeRegister(REG_PREAMBLE_MSB, 0x00);
    writeRegister(REG_PREAMBLE_LSB, 0x08);

    writeRegister(REG_FIFO_RX_BASE_ADDR, 0x00);
    writeRegister(REG_FIFO_ADDR_PTR, 0x00);

    writeRegister(REG_DIO_MAPPING_1, 0x00);

    writeRegister(REG_IRQ_FLAGS, 0xFF);

    setMode(MODE_RXCONTINUOUS);
    return true;
}

bool SX1278_WiringPi::isPacketAvailable() {
    // Poll hardware DIO0 pin only (HIGH on RxDone) to avoid SPI bus contention across 3 radios.
    return (digitalRead(m_dio0Pin) == HIGH);
}

int SX1278_WiringPi::readPacket(uint8_t* buffer, int maxLen, int& rssi, float& snr) {
    std::lock_guard<std::recursive_mutex> lock(s_spiMutex);
    uint8_t irqFlags = readRegister(REG_IRQ_FLAGS);

    writeRegister(REG_IRQ_FLAGS, 0xFF);

    // Check CRC error flag
    if (irqFlags & IRQ_PAYLOAD_CRC_ERROR_MASK) {
        setMode(MODE_RXCONTINUOUS);
        return -1; // CRC Error
    }

    if (!(irqFlags & IRQ_RXDONE_MASK)) {
        setMode(MODE_RXCONTINUOUS);
        return 0; // Not ready
    }

    // Read received payload length
    int nbBytes = readRegister(REG_RX_NB_BYTES);
    if (nbBytes > maxLen) nbBytes = maxLen;

    // Point FIFO address to current RX packet start
    uint8_t currentAddr = readRegister(REG_FIFO_RX_CURRENT_ADDR);
    writeRegister(REG_FIFO_ADDR_PTR, currentAddr);

    // Read payload bytes from FIFO
    burstRead(REG_FIFO, buffer, nbBytes);

    // Compute RSSI and SNR (LF band 433 MHz offset = -164)
    int rawRssi = readRegister(REG_PKT_RSSI_VALUE);
    rssi = -164 + rawRssi;

    int8_t rawSnr = (int8_t)readRegister(REG_PKT_SNR_VALUE);
    snr = rawSnr * 0.25f;

    // Return to continuous RX
    setMode(MODE_RXCONTINUOUS);
    return nbBytes;
}

void SX1278_WiringPi::burstWrite(uint8_t address, const uint8_t* buffer, uint8_t len) {
    std::lock_guard<std::recursive_mutex> lock(s_spiMutex);
    uint8_t tx[256];
    tx[0] = address | 0x80;
    memcpy(tx + 1, buffer, len);
    digitalWrite(m_csPin, LOW);
    wiringPiSPIDataRW(SPI_CHANNEL, tx, len + 1);
    digitalWrite(m_csPin, HIGH);
}

bool SX1278_WiringPi::sendPacket(const uint8_t* buffer, size_t len, uint32_t timeoutMs) {
    if (len > 255) len = 255;

    {
        std::lock_guard<std::recursive_mutex> lock(s_spiMutex);

        // 1. Switch to Standby
        setMode(MODE_STDBY);

        // 2. Ensure PA_BOOST (+17 dBm)
        writeRegister(REG_PA_CONFIG, 0x8F);
        writeRegister(REG_PA_DAC, 0x84);

        // 3. Reset FIFO pointer to TX base
        uint8_t txBase = readRegister(REG_FIFO_TX_BASE_ADDR);
        writeRegister(REG_FIFO_ADDR_PTR, txBase);

        // 4. Write payload into FIFO
        burstWrite(REG_FIFO, buffer, (uint8_t)len);

        // 5. Set payload length
        writeRegister(REG_PAYLOAD_LENGTH, (uint8_t)len);

        // 6. Map DIO0 to TxDone (0x40)
        writeRegister(REG_DIO_MAPPING_1, 0x40);

        // 7. Clear pending IRQ flags
        writeRegister(REG_IRQ_FLAGS, 0xFF);

        // 8. Enter TX mode
        setMode(MODE_TX);
    }

    // Wait for TxDone without holding s_spiMutex so RX threads are not blocked
    uint32_t waited = 0;
    bool success = false;
    while (waited < timeoutMs) {
        uint8_t irq = readRegister(REG_IRQ_FLAGS);
        if (irq & 0x08) { // TxDone
            success = true;
            break;
        }
        usleep(2000); // 2ms
        waited += 2;
    }

    {
        std::lock_guard<std::recursive_mutex> lock(s_spiMutex);
        // 9. Clear IRQ flags
        writeRegister(REG_IRQ_FLAGS, 0xFF);

        // 10. Restore DIO0 to RxDone (0x00)
        writeRegister(REG_DIO_MAPPING_1, 0x00);

        // 11. Return to continuous RX
        setMode(MODE_RXCONTINUOUS);
    }

    return success;
}
