# Hardware Wiring and Firmware Architecture

## 1. End-Node Hardware (ESP32 DevKit V1 + Ra-02 + SSD1306)

<p align="center">
  <img src="../figs/lora_node_wiring.png" alt="ESP32 End-Node Wiring" width="680"/>
</p>

| Component | Pin | ESP32 GPIO | Interface |
| :--- | :--- | :---: | :--- |
| Ra-02 (SX1278) | `MOSI` / `MISO` / `SCK` | `27 / 19 / 18` | VSPI |
| Ra-02 (SX1278) | `NSS` / `RST` / `DIO0` | `5 / 14 / 26` | Control / IRQ |
| Ra-02 (SX1278) | `VCC` / `GND` | `3.3 V / GND` | `+17 dBm` PA_BOOST TX (~120 mA peak) |
| OLED SSD1306 | `SDA` / `SCL` | `21 / 22` | I2C (`128x64`) |
| Built-ins | `LED` / `BOOT` | `2 / 0` | Status LED & manual TX toggle |

## 2. Multi-Channel Gateway Hardware (Raspberry Pi CM4 + 3x Ra-02)

<p align="center">
  <img src="../figs/lora_gateway_wiring.png" alt="CM4 Gateway Wiring" width="740"/>
</p>

All three SX1278 radios share `SPI0` (`SPI_NO_CS`, `2 MHz`): `MOSI` BCM 10 (Pin 19), `MISO` BCM 9 (Pin 21), `SCLK` BCM 11 (Pin 23). Chip Select is driven manually via WiringPi inside a recursive mutex so kernel SPI does not glitch across modules.

| Module | Channel | `CS` (BCM/WPi/Pin) | `RST` (BCM/WPi/Pin) | `DIO0` (BCM/WPi/Pin) |
| :--- | :---: | :---: | :---: | :---: |
| Module 1 | `433.175 MHz` | `8 / 10 / 24` | `27 / 2 / 13` | `22 / 3 / 15` |
| Module 2 | `433.375 MHz` | `7 / 11 / 26` | `17 / 0 / 11` | `18 / 1 / 12` |
| Module 3 | `433.575 MHz` | `25 / 6 / 22` | `24 / 5 / 18` | `23 / 4 / 16` |

## 3. Modular Firmware Structure

### `MCUCode/LoRaEN_CommTest`
- `comm_test_radio.{h,cpp}`: Minimal periodic TX verification.
- `lorawan.{h,cpp}`: Shared AES-128 CTR + CMAC MIC LoRaWAN 1.0.x ABP layer.
- `oled_display.{h,cpp}`: Status display.

### `MCUCode/LoRaEN_DataCollection`
- `data_collection_app.{h,cpp}`: State machine (`WAIT_CMD` -> `TRANSMITTING` -> `FINISHED`), 600-packet sweep (`30..242 B`).
- `lora_node_radio.{h,cpp}`: RadioLib SX1278 driver + downlink command parser (`PING`, `CFG`, `START`, `STOP`).

### `MCUCode/LoRaEN_TinyMLHopping`
- `rtos_tasks.{h,cpp}`: Dual-core FreeRTOS tasks (`vTaskLoRaRadio`, `vTaskTinyML`, `vTaskSensorApp`, `vTaskDisplayUI`).
- `tinyml_engine.{h,cpp}`: TFLite Micro interpreter wrapper (`48 KB` arena, `model.h`).
- `telemetry_history.{h,cpp}`: Mutex-protected `10 x 9` window buffer + NVS persistence (`"lora_cfg"`, `"hopping_mode"`).
- `lora_tinyml_radio.{h,cpp}`: Confirmed uplink, `1500 ms` ACK wait (`ACK:<node>:<seq>:<rssi>:<snr>`), downlink control (`START`, `STOP`, `PING`, `CFG`, `SIZE`, `MODE`).

### `GatewayCode` & `GatewayTinyMLHopping`
- `sx1278_wiringpi.{h,cpp}`: Direct register SX1278 SPI driver (`SPI_NO_CS`, DIO0 polling; `GatewayTinyMLHopping` releases `s_spiMutex` while waiting for `TxDone`).
- `gw_rf_tasks.{h,cpp}`: Three `SCHED_FIFO` (prio 80) RX threads + downlink command broadcast + `ACK:*` reply (`15 ms` delay on `GatewayTinyMLHopping`).
- `gw_logger.{h,cpp}`: Thread-safe CSV and TXT session logger.
- `http_server.{h,cpp}` & `gw_web_api.{h,cpp}`: Embedded HTTP REST API (`:8080`, proxied by Nginx `:80`) + console CLI.
