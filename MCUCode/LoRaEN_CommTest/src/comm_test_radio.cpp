#include "comm_test_radio.h"
#include "config.h"
#include "lorawan.h"
#include <Arduino.h>

CommTestRadio::CommTestRadio()
    : m_spi(VSPI),
      m_radio(new Module(LORA_NSS, LORA_DIO0, LORA_RST, RADIOLIB_NC, m_spi)) {}

int CommTestRadio::begin() {
  m_spi.begin(LORA_SCK, LORA_MISO, LORA_MOSI, LORA_NSS);
  return m_radio.begin(TEST_FREQ, LORA_BW, LORA_SF, LORA_CR,
                       LORA_SYNC_WORD, LORA_POWER, LORA_PREAMBLE);
}

int CommTestRadio::sendTestPacket(uint16_t packetId, unsigned long& outAirTime) {
  uint8_t txBuffer[256];
  txBuffer[0] = 'T';
  txBuffer[1] = (uint8_t)NODE_ID;
  txBuffer[2] = (uint8_t)((packetId >> 8) & 0xFF);
  txBuffer[3] = (uint8_t)(packetId & 0xFF);
  txBuffer[4] = (uint8_t)TEST_PAYLOAD_SIZE;
  if (TEST_PAYLOAD_SIZE > 5) {
    txBuffer[5] = '*';
    for (int i = 6; i < TEST_PAYLOAD_SIZE - 1; i++) {
      txBuffer[i] = (uint8_t)random(48, 58);
    }
    txBuffer[TEST_PAYLOAD_SIZE - 1] = '\0';
  }

  uint8_t lwPhy[256];
  size_t lwPhyLen = 0;
  size_t appLen = (TEST_PAYLOAD_SIZE > LORAWAN_MAX_APP_PAYLOAD)
                      ? LORAWAN_MAX_APP_PAYLOAD
                      : TEST_PAYLOAD_SIZE;
  lorawan_encode_frame(LORAWAN_MTYPE_UNCONFIRMED_UP,
                       lorawan_node_to_devaddr(NODE_ID),
                       0,
                       (uint32_t)packetId,
                       LORAWAN_FPORT_DATA,
                       txBuffer,
                       appLen,
                       LORAWAN_DEFAULT_NWKSKEY,
                       LORAWAN_DEFAULT_APPSKEY,
                       lwPhy,
                       &lwPhyLen);

  digitalWrite(LED_PIN, HIGH);
  unsigned long t0 = millis();
  int state = m_radio.transmit(lwPhy, lwPhyLen);
  outAirTime = millis() - t0;
  digitalWrite(LED_PIN, LOW);
  return state;
}
