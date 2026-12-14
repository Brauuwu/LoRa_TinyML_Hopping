#include "lora_node_radio.h"
#include "config.h"
#include "lorawan.h"

static volatile bool s_rxFlag = false;

#if defined(ESP8266) || defined(ESP32)
ICACHE_RAM_ATTR
#endif
static void onDio0Interrupt() {
  s_rxFlag = true;
}

LoRaNodeRadio::LoRaNodeRadio()
    : m_spi(VSPI),
      m_radio(new Module(LORA_NSS, LORA_DIO0, LORA_RST, RADIOLIB_NC, m_spi)),
      m_ulFcnt(0) {}

int LoRaNodeRadio::begin(float initialFreq) {
  m_spi.begin(LORA_SCK, LORA_MISO, LORA_MOSI, LORA_NSS);
  int state = m_radio.begin(initialFreq, LORA_BW, LORA_SF, LORA_CR,
                            LORA_SYNC_WORD, LORA_POWER, LORA_PREAMBLE);
  if (state == RADIOLIB_ERR_NONE) {
    m_radio.setPacketReceivedAction(onDio0Interrupt);
  }
  return state;
}

int LoRaNodeRadio::startReceive() {
  return m_radio.startReceive();
}

void LoRaNodeRadio::standby() {
  m_radio.standby();
}

int LoRaNodeRadio::setFrequency(float newFreq) {
  m_radio.standby();
  return m_radio.setFrequency(newFreq);
}

bool LoRaNodeRadio::hasRxPacket() const {
  return s_rxFlag || (digitalRead(LORA_DIO0) == HIGH);
}

void LoRaNodeRadio::clearRxFlag() {
  s_rxFlag = false;
}

bool LoRaNodeRadio::readDownlink(String& outPayload) {
  size_t rawLen = m_radio.getPacketLength();
  if (rawLen == 0 || rawLen > 255) return false;
  uint8_t rawBuf[256];
  int rxState = m_radio.readData(rawBuf, rawLen);
  if (rxState != RADIOLIB_ERR_NONE) {
    Serial.printf("[RX LORA] Lỗi đọc gói tin (Code: %d)\n", rxState);
    return false;
  }
  LoRaWANFrame lwFrame;
  if (!lorawan_decode_frame(rawBuf, rawLen, LORAWAN_DEFAULT_NWKSKEY, LORAWAN_DEFAULT_APPSKEY, &lwFrame)) {
    return false;
  }
  if (!lwFrame.isDownlink) return false;
  uint32_t myDevAddr = lorawan_node_to_devaddr(NODE_ID);
  if (lwFrame.devAddr != myDevAddr && lwFrame.devAddr != LORAWAN_DEVADDR_BROADCAST) {
    return false;
  }
  outPayload = String((const char*)lwFrame.appPayload);
  return (outPayload.length() > 0);
}

void LoRaNodeRadio::sendControlResponse(const String& ctrlMsg) {
  uint8_t lwPhy[256];
  size_t lwPhyLen = 0;
  size_t appLen = (ctrlMsg.length() > LORAWAN_MAX_APP_PAYLOAD) ? LORAWAN_MAX_APP_PAYLOAD : ctrlMsg.length();
  lorawan_encode_frame(LORAWAN_MTYPE_UNCONFIRMED_UP,
                       lorawan_node_to_devaddr(NODE_ID),
                       0,
                       m_ulFcnt++,
                       LORAWAN_FPORT_CTRL,
                       (const uint8_t*)ctrlMsg.c_str(),
                       appLen,
                       LORAWAN_DEFAULT_NWKSKEY,
                       LORAWAN_DEFAULT_APPSKEY,
                       lwPhy,
                       &lwPhyLen);

  digitalWrite(LED_PIN, HIGH);
  m_radio.standby();
  delay(10);
  m_radio.transmit(lwPhy, lwPhyLen);
  digitalWrite(LED_PIN, LOW);
  delay(10);
  m_radio.startReceive();
  Serial.printf("[CTRL TX LoRaWAN] Đã gửi phản hồi: \"%s\"\n", ctrlMsg.c_str());
}

int LoRaNodeRadio::transmitDataPacket(const uint8_t* appPayload, size_t len, unsigned long& outAirTime) {
  uint8_t lwPhy[256];
  size_t lwPhyLen = 0;
  size_t appLen = (len > LORAWAN_MAX_APP_PAYLOAD) ? LORAWAN_MAX_APP_PAYLOAD : len;
  lorawan_encode_frame(LORAWAN_MTYPE_UNCONFIRMED_UP,
                       lorawan_node_to_devaddr(NODE_ID),
                       0,
                       m_ulFcnt++,
                       LORAWAN_FPORT_DATA,
                       appPayload,
                       appLen,
                       LORAWAN_DEFAULT_NWKSKEY,
                       LORAWAN_DEFAULT_APPSKEY,
                       lwPhy,
                       &lwPhyLen);

  digitalWrite(LED_PIN, HIGH);
  m_radio.standby();
  unsigned long t0 = millis();
  int state = m_radio.transmit(lwPhy, lwPhyLen);
  outAirTime = millis() - t0;
  digitalWrite(LED_PIN, LOW);

  m_radio.startReceive();
  return state;
}

float LoRaNodeRadio::getRssi() {
  return m_radio.getRSSI();
}

float LoRaNodeRadio::getSnr() {
  return m_radio.getSNR();
}
