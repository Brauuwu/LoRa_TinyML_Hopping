# Project Knowledge Base (Single Source of Truth)

Consolidated engineering facts for **Optimal Channel Selection for LoRaWAN Systems Based on TinyML** (Group 62, PTIT). Every number matches the verified final thesis and CSV artifacts in this repository.

## 1. System Architecture

- **End-Nodes (`3x`):** ESP32 DevKit V1 (Dual-Core LX6 @ 240 MHz, 520 KB SRAM, 4 MB Flash) + Semtech SX1278 (Ra-02, 433 MHz) + SSD1306 OLED (`128x64`).
  - Distances: `Node A = 10 m`, `Node B = 40 m`, `Node C = 60 m (NLOS)`.
- **Gateway (`1x`):** Raspberry Pi CM4 + 3x Ra-02 SX1278 on shared `SPI0` (`SPI_NO_CS`, 2 MHz) receiving `433.175`, `433.375`, and `433.575 MHz` concurrently.
- **Protocol:** LoRaWAN 1.0.x ABP (`AES-128 CTR` + `AES-128 CMAC MIC`), `FPort 1` for data, `FPort 2` for control/ACK. Max PHY `255 B`, overhead `13 B`, **max app payload `242 B`**.
- **RF Settings:** `BW = 125 kHz`, `SF = 7`, `CR = 4/5`, `Preamble = 8`, `Sync Word = 0x12`, `+17 dBm` (`PA_BOOST`).
- **Node DevAddr:** `A = 0x2601100A`, `B = 0x2601100B`, `C = 0x2601100C`, Broadcast `= 0x260110FF`.

## 2. Subprojects

- `MCUCode/LoRaEN_CommTest` — RF link verification firmware.
- `MCUCode/LoRaEN_DataCollection` — 600-packet/node traffic generator (`30, 74, 118, 162, 206, 242 B` x `100`).
- `MCUCode/LoRaEN_TinyMLHopping` — Dual-Core FreeRTOS closed-loop TinyML hopping (`GRU-RNN`, `48 KB` arena, `1500 ms` ACK wait, hysteresis `consecLoss >= 2` and `pktsOnCh >= 2`, modes `0=FIXED`, `1=RANDOM`, `2=TINYML`).
- `GatewayCode` — CM4 3-channel data collection daemon (`lora_gw_3ch`, `test_comm`), Nginx `:80 -> :8080`, web UI, raw 21-scenario CSVs/logs.
- `GatewayTinyMLHopping` — CM4 closed-loop ACK daemon (`lora_gw_tinyml`), replies `ACK:<node>:<seq>:<rssi>:<snr>` after `15 ms`, supports `CMD:SIZE` and `CMD:MODE`. See [`../GatewayTinyMLHopping/SIMULATION_NOTICE.md`](../GatewayTinyMLHopping/SIMULATION_NOTICE.md) for data provenance of its `csv/` and `logs/`.
- `WebDashboard` — Standalone Web Serial & The Things Stack console.
- `TinyML` — Python scripts `01..11`, Jupyter notebook `LoRa_TinyML_Pipeline.ipynb`, models, and figures.

## 3. Dataset Summary

- **21 scenarios:** 7 node combos (`A, B, C, A_B, A_C, B_C, A_B_C`) x 3 channels.
- **Total TX attempts:** `21,600` (`15,672` valid received packets, `5,928` lost packets imputed with `RSSI = -1000`, `SNR = -1000`).
- **Sliding-window dataset (`dataset_ready.csv`):** `19,440` samples (`10 x 9 = 90` features).
  - Features per step: `is_loss, rssi (-120 on loss), snr (-20 on loss), payload_size, rolling_loss_10, consecutive_losses, delta_rssi, delta_snr, current_channel`.
  - Label balance: `Stay = 71.65%`, `Hop = 28.35%`; `CH0 = 6,140`, `CH1 = 8,177`, `CH2 = 5,123`.
  - Split (`SEED = 1337`): `60% / 20% / 20%` (`11,664 / 3,888 / 3,888`).

## 4. Model Benchmark (`TinyML/models/models_benchmark_summary.csv`)

Shared hyperparameters: `Adam (lr = 0.002)`, `batch_size = 16`, `max 500 epochs`, `EarlyStopping (patience = 30)`, `L2 = 2e-4`, `Dropout = 0.15`.

| Model | Params | Acc (%) | Loss | MAE | `.keras` (KB) | `.tflite` (KB) | Python Ref Latency |
| :--- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| `FCNN` | 1,699 | 87.01 | 0.3399 | 0.1196 | 47.26 | 8.68 | 5.54 ms |
| `1D-CNN` | 2,659 | 88.55 | 0.3207 | 0.1097 | 73.81 | 16.51 | 13.40 ms |
| `Separable 1D-CNN` | 878 | 88.81 | 0.3126 | 0.1060 | 42.62 | 9.00 | 9.55 ms |
| `ResNet-1D` | 2,339 | 88.40 | 0.3224 | 0.1100 | 75.73 | 14.79 | 12.94 ms |
| **`GRU-RNN`** | **1,619** | **88.99** | **0.3097** | **0.1081** | **49.87** | **41.03** | **64.63 ms** |

**`GRU-RNN` OvR per-channel metrics (Thesis):**
- `CH0`: Acc `0.93`, Prec `0.89`, Rec `0.90`, F1 `0.89` (`1,255`)
- `CH1`: Acc `0.91`, Prec `0.86`, Rec `0.92`, F1 `0.89` (`1,593`)
- `CH2`: Acc `0.94`, Prec `0.94`, Rec `0.82`, F1 `0.88` (`1,040`)

**ESP32 Measured Memory Footprint (Thesis Table 3.11):**
- `model.h`: `41.03 KB` Flash (`42,016 B` binary `float32`)
- History buffer: `360 B` SRAM
- Tensor Arena: `48 KB` SRAM
- FreeRTOS stacks: `20 KB` SRAM
- **Total Flash:** **37.6%** (`493,221 / 1,310,720 B`)
- **Total static SRAM:** **22.7%** (`74,500 / 327,680 B`)

## 5. Evaluation Metrics

- **Simulation (all scenarios, Thesis Table 3.10):** TinyML PDR **`94.12%`** (Hop **`10.20%`**) vs. Random PDR **`72.01%`** (Hop **`68.00%`**); RSSI gain `+3.9` to `+7.5 dB`.
- **Simulation (3-node `A+B+C`, `comparison_metrics.csv`):** TinyML PDR **`86.06%`** (`92.3, 91.3, 87.7, 77.0, 91.0, 77.0%`, Hop `9.27%`) vs. Random **`49.78%`** (`56.3, 51.0, 47.7, 44.3, 64.3, 35.0%`, Hop `68.40%`).
- **Gateway evaluation logs (`6,000` pkts/mode, illustrative simulation — see `SIMULATION_NOTICE.md`):** TinyML PDR **`88.82%`** (Hop `24.04%`, RSSI `-67.83 dBm`, SNR `+6.73 dB`) vs. Random **`51.85%`** (Hop `67.28%`, RSSI `-79.69 dBm`, SNR `+6.46 dB`).
