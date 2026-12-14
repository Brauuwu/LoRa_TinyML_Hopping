#ifndef COMM_TEST_RADIO_H
#define COMM_TEST_RADIO_H

#include <stdint.h>
#include <SPI.h>
#include <RadioLib.h>

/**
 * @brief Wraps SX1278 LoRa transmission and LoRaWAN frame encoding for CommTest.
 */
class CommTestRadio {
public:
  CommTestRadio();
  int begin();
  int sendTestPacket(uint16_t packetId, unsigned long& outAirTime);

private:
  SPIClass m_spi;
  SX1278 m_radio;
};

#endif // COMM_TEST_RADIO_H
