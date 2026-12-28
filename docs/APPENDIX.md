# Appendix

## Appendix A: Hardware Pinouts

### A.1. ESP32 End-Node (`MCUCode/*/include/config.h`)

| Module | Signal | ESP32 GPIO | Bus / Notes |
| :--- | :--- | :---: | :--- |
| SX1278 (Ra-02) | `MOSI` / `MISO` / `SCK` | `27 / 19 / 18` | VSPI |
| SX1278 (Ra-02) | `NSS` / `RST` / `DIO0` | `5 / 14 / 26` | CS, reset, IRQ |
| SSD1306 OLED | `SDA` / `SCL` | `21 / 22` | I2C (`128x64`) |
| Controls | `LED` / `BOOT` | `2 / 0` | Status & manual trigger |

### A.2. Raspberry Pi CM4 Gateway (`Gateway*/include/config.h`)

Shared SPI0 (`SPI_NO_CS`, 2 MHz): `MOSI` BCM 10 (Pin 19), `MISO` BCM 9 (Pin 21), `SCLK` BCM 11 (Pin 23).

| Module | Frequency | `CS` (BCM / WPi / Pin) | `RST` (BCM / WPi / Pin) | `DIO0` (BCM / WPi / Pin) |
| :--- | :---: | :---: | :---: | :---: |
| Module 1 (CH1) | `433.175 MHz` | `8 / 10 / 24` | `27 / 2 / 13` | `22 / 3 / 15` |
| Module 2 (CH2) | `433.375 MHz` | `7 / 11 / 26` | `17 / 0 / 11` | `18 / 1 / 12` |
| Module 3 (CH3) | `433.575 MHz` | `25 / 6 / 22` | `24 / 5 / 18` | `23 / 4 / 16` |

## Appendix B: RF Parameters & Dataset Schema

- **PHY:** `SF7`, `BW = 125 kHz`, `CR = 4/5`, `Preamble = 8`, `Sync Word = 0x12`, `+17 dBm`.
- **LoRaWAN 1.0.x ABP:** `MHDR(1) + DevAddr(4) + FCtrl(1) + FCnt(2) + FPort(1) + MIC(4) = 13 B` overhead; max app payload `242 B`.
- **DevAddr:** Node A `0x2601100A`, Node B `0x2601100B`, Node C `0x2601100C`, Broadcast `0x260110FF`.
- **`TinyML/data/ready/dataset_ready.csv`:** `19,440` rows x `94` columns (`feat_0..feat_89`, `target_channel`, `current_channel`, `source`, `size_of_message`).
- **Per-channel `GRU-RNN` One-vs-Rest Metrics (Final Thesis):**
  - `CH0 (433.175 MHz)`: Acc `0.93`, Prec `0.89`, Rec `0.90`, F1 `0.89`, support `1,255`
  - `CH1 (433.375 MHz)`: Acc `0.91`, Prec `0.86`, Rec `0.92`, F1 `0.89`, support `1,593`
  - `CH2 (433.575 MHz)`: Acc `0.94`, Prec `0.94`, Rec `0.82`, F1 `0.88`, support `1,040`

## Appendix C: Generated LaTeX Tables & Build Commands

- Auto-generated tables in [`tables/`](tables/): `table_benchmark_models.tex`, `table_hopping_comparison.tex`, `table_pdr_summary.tex`.
- Gateway build (CM4): `make clean && make && sudo ./lora_gw_3ch` (data collection) or `sudo ./lora_gw_tinyml` (closed-loop ACK).
- Firmware build (PlatformIO): `pio run -t upload` inside `MCUCode/LoRaEN_CommTest`, `MCUCode/LoRaEN_DataCollection`, or `MCUCode/LoRaEN_TinyMLHopping`.
