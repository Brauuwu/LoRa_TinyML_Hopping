# LoRa TinyML Channel Hopping

Autonomous adaptive channel hopping for **LoRaWAN 433 MHz** end-nodes using **Edge TinyML** (`GRU-RNN` deployed with TensorFlow Lite Micro on **ESP32**) paired with a parallel **3-channel Raspberry Pi CM4 Gateway**.

<p align="center">
  <img src="figs/proposed_system_architecture.png" alt="Proposed LoRa TinyML System Architecture" width="820"/>
</p>

## Table of Contents
- [1. Key Results](#1-key-results)
- [2. Repository Structure](#2-repository-structure)
- [3. Hardware Setup & Pinout](#3-hardware-setup--pinout)
- [4. Firmware Architecture (Dual-Core FreeRTOS)](#4-firmware-architecture-dual-core-freertos)
- [5. End-to-End Workflow](#5-end-to-end-workflow)
- [6. Documentation Index](#6-documentation-index)
- [7. Key Figures](#7-key-figures)

---

## 1. Key Results

All metrics below match the Group 62 Final Thesis and the CSV outputs in [`TinyML/models/`](TinyML/models/) and [`TinyML/data/ready/`](TinyML/data/ready/).

### TinyML Model Benchmark (5 Architectures)

Shared training configuration: `19,440` sliding-window samples (`10 x 9 = 90` features), `60% / 20% / 20%` split (`11,664 / 3,888 / 3,888`), `Adam (lr = 0.002)`, `batch_size = 16`, `max 500 epochs`, `EarlyStopping (patience = 30)`, `L2 = 2e-4`, `Dropout = 0.15`.

| Model | Params | Test Accuracy | Test Loss | Test MAE | `.keras` Size | `.tflite` (`float32`) | Python Ref Latency |
| :--- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| `FCNN` | 1,699 | 87.01% | 0.3399 | 0.1196 | 47.26 KB | 8.68 KB | 5.54 ms |
| `1D-CNN` | 2,659 | 88.55% | 0.3207 | 0.1097 | 73.81 KB | 16.51 KB | 13.40 ms |
| `Separable 1D-CNN` | 878 | 88.81% | 0.3126 | 0.1060 | 42.62 KB | 9.00 KB | 9.55 ms |
| `ResNet-1D` | 2,339 | 88.40% | 0.3224 | 0.1100 | 75.73 KB | 14.79 KB | 12.94 ms |
| **`GRU-RNN` (Selected)** | **1,619** | **88.99%** | **0.3097** | **0.1081** | **49.87 KB** | **41.03 KB** | **64.63 ms** |

> `GRU-RNN` is deployed directly as a `float32` FlatBuffer (`42,016 B` = `41.03 KB`) without pruning or INT8 quantization because the ESP32 LX6 includes a hardware FPU and the firmware remains comfortably within memory limits: **37.6% Flash** (`493,221 / 1,310,720 B`) and **22.7% static SRAM** (`74,500 / 327,680 B`, including a `48 KB` Tensor Arena, `360 B` history buffer, and `20 KB` FreeRTOS stacks).

### Channel Hopping Evaluation

| Evaluation Mode | Random Hopping | TinyML (`GRU-RNN`) | Notes |
| :--- | :---: | :---: | :--- |
| **Dataset simulation (all scenarios, mean)** | PDR **72.01%** · Hop **68.00%** | PDR **94.12%** · Hop **10.20%** | Thesis Table 3.10; RSSI gain `+3.9` to `+7.5 dB` |
| **Dataset simulation (3-node `A+B+C`)** | PDR **49.78%** · Hop **68.40%** | PDR **86.06%** · Hop **9.27%** | Matches [`comparison_metrics.csv`](TinyML/data/ready/comparison_metrics.csv) |
| **Gateway evaluation logs (6,000 pkts/mode)** | PDR **51.85%** · Hop **67.28%** | PDR **88.82%** · Hop **24.04%** | Illustrative run in [`GatewayTinyMLHopping/csv/`](GatewayTinyMLHopping/csv/) |

> **Data provenance note:** The CSV/log files stored inside `GatewayTinyMLHopping/csv/` and `GatewayTinyMLHopping/logs/` are illustrative evaluation runs (also noted inside [`plot_compact_comparison.py`](TinyML/scripts/plot_compact_comparison.py)). Real data-collection measurements across 21 scenarios (`21,600` TX attempts, `15,672` valid received packets) live in `GatewayCode/csv/` and `TinyML/data/`.

---

## 2. Repository Structure

```text
LoRa_TinyML_Hopping/
├── MCUCode/                               # ESP32 PlatformIO firmware projects
│   ├── LoRaEN_CommTest/                   # RF link & RX/TX sanity test
│   ├── LoRaEN_DataCollection/             # Data collection generator (600 pkts/node, 6 payload sizes)
│   └── LoRaEN_TinyMLHopping/              # Closed-loop TinyML hopping firmware (Dual-Core FreeRTOS)
│       ├── platformio.ini
│       ├── include/                       # config.h, lorawan.h, model.h, rtos_tasks.h, ...
│       └── src/                           # main.cpp, rtos_tasks.cpp, tinyml_engine.cpp, model.h, ...
├── GatewayCode/                           # CM4 3-channel gateway for data collection (WiringPi C++)
│   ├── Makefile                           # Builds lora_gw_3ch and test_comm
│   ├── setup_webserver.sh                 # Installs Nginx reverse proxy (port 80 -> 8080)
│   ├── nginx/loragw.conf
│   ├── include/ & src/                    # Modular RF threads, logger, LoRaWAN 1.0.x, HTTP API
│   ├── web/                               # Data collection web dashboard (600 pkts/node)
│   └── csv/ & logs/                       # Raw 21-scenario experimental measurements
├── GatewayTinyMLHopping/                  # CM4 3-channel gateway with closed-loop ACK replies
│   ├── Makefile                           # Builds lora_gw_tinyml
│   ├── setup_webserver.sh & nginx/
│   ├── include/ & src/                    # Adds ACK:<node>:<seq>:<rssi>:<snr>, MODE/SIZE downlinks
│   ├── web/                               # Evaluation dashboard (1,000 pkts/node + RF scope)
│   └── csv/ & logs/                       # Evaluation session logs
├── WebDashboard/                          # Standalone Web Serial & The Things Stack console
├── TinyML/                                # Python training, evaluation, and export pipeline
│   ├── LoRa_TinyML_Pipeline.ipynb         # End-to-end executed Jupyter notebook
│   ├── requirements.txt
│   ├── data/                              # logs/, parsed/, imputed/, MLData/, MLdataready/, ready/
│   ├── models/                            # .keras, .h5, .tflite, model.h, benchmark summary CSV
│   ├── figures/                           # Generated matplotlib/seaborn outputs
│   └── scripts/                           # 01..11 pipeline scripts + analysis & diagram generators
├── figs/                                  # 39 extracted thesis figures (PNG/JPG)
│   └── drawio/                            # 16 editable Draw.io XML source diagrams
├── img/                                   # Hardware photos, Fritzing diagrams, legacy exports
├── docs/                                  # English technical documentation & LaTeX tables
│   └── tables/                            # Auto-generated booktabs .tex tables
└── README.md
```

---

## 3. Hardware Setup & Pinout

### 3.1. End-Nodes (3x ESP32 DevKit V1 + Ra-02 SX1278 + SSD1306 OLED)

<p align="center">
  <img src="figs/lora_node_wiring.png" alt="ESP32 End-Node Wiring Diagram" width="680"/>
</p>

| Peripheral | Module Pin | ESP32 GPIO | Notes |
| :--- | :--- | :---: | :--- |
| **Ra-02 (SX1278)** | `MOSI` | **27** | Hardware VSPI |
| | `MISO` | **19** | Hardware VSPI |
| | `SCK` | **18** | Hardware VSPI |
| | `NSS` (CS) | **5** | Chip Select |
| | `RST` | **14** | Radio reset |
| | `DIO0` | **26** | RxDone / TxDone interrupt |
| | `VCC` / `GND` | **3.3 V / GND** | `+17 dBm` PA_BOOST TX (~120 mA peak) |
| **OLED SSD1306 (0.96")** | `SDA` / `SCL` | **21 / 22** | I2C (`128x64`) |
| **Status LED / BOOT** | `LED` / `BOOT` | **2 / 0** | Onboard LED & manual trigger button |

Testbed node distances: **Node A = 10 m**, **Node B = 40 m**, **Node C = 60 m (NLOS)**.

### 3.2. Multi-Channel Gateway (Raspberry Pi CM4 + 3x Ra-02 SX1278)

<p align="center">
  <img src="figs/lora_gateway_wiring.png" alt="CM4 3-Channel Gateway Wiring Diagram" width="740"/>
</p>

Shared SPI0 bus (`SPI_NO_CS`, 2 MHz): `MOSI` = BCM 10 (Pin 19), `MISO` = BCM 9 (Pin 21), `SCLK` = BCM 11 (Pin 23). Defined in [`GatewayCode/include/config.h`](GatewayCode/include/config.h).

| Ra-02 Module | Frequency | Signal | BCM GPIO | WiringPi Pin | 40-Pin Header |
| :--- | :---: | :--- | :---: | :---: | :---: |
| **Module 1 (CH1)** | `433.175 MHz` | `CS` / `RST` / `DIO0` | 8 / 27 / 22 | **10 / 2 / 3** | 24 / 13 / 15 |
| **Module 2 (CH2)** | `433.375 MHz` | `CS` / `RST` / `DIO0` | 7 / 17 / 18 | **11 / 0 / 1** | 26 / 11 / 12 |
| **Module 3 (CH3)** | `433.575 MHz` | `CS` / `RST` / `DIO0` | 25 / 24 / 23 | **6 / 5 / 4** | 22 / 18 / 16 |

Common RF parameters: `BW = 125 kHz`, `SF = 7`, `CR = 4/5`, `Preamble = 8`, `Sync Word = 0x12`, `TX Power = +17 dBm`, LoRaWAN 1.0.x ABP (`13 B` header+MIC overhead, **max `242 B` app payload**).

<p align="center">
  <img src="figs/hardware_full_system.jpg" alt="Full Experimental Hardware System" width="820"/>
</p>

---

## 4. Firmware Architecture (Dual-Core FreeRTOS)

See [`docs/FREERTOS_FIRMWARE_ARCHITECTURE.md`](docs/FREERTOS_FIRMWARE_ARCHITECTURE.md) for stack sizing, IPC primitives, and timing details.

```mermaid
flowchart TD
    subgraph CORE0["Core 0 (PRO_CPU): Real-Time Radio"]
        T_RAD["vTaskLoRaRadio (Priority 3)<br/>SPI SX1278, DIO0 IRQ, 1500 ms ACK wait"]
    end

    subgraph CORE1["Core 1 (APP_CPU): TinyML, App & UI"]
        T_ML["vTaskTinyML (Priority 2)<br/>10x9 Z-score scaling, GRU-RNN TFLM inference"]
        T_APP["vTaskSensorApp (Priority 1)<br/>3000 ms + 0..500 ms jitter, payload 30-242 B"]
        T_DISP["vTaskDisplayUI (Priority 0)<br/>SSD1306 OLED via I2C (5 Hz)"]
    end

    T_APP -->|"xTxQueue"| T_RAD
    T_RAD -->|"Direct Task Notification"| T_ML
    T_ML -->|"xHopDecisionQueue"| T_RAD
```

- **Closed-loop feedback protocol:** Gateways reply on LoRaWAN `UNCONFIRMED_DOWN` FPort `2` with `ACK:<nodeId>:<packetId>:<rssi>:<snr>` (`15 ms` delay after RX on `GatewayTinyMLHopping`).
- **Timeout & feature imputation:** The end-node waits up to `ACK_TIMEOUT_MS = 1500 ms`. On timeout, it pushes `is_loss = 1.0`, `rssi = -120.0`, `snr = -20.0` into the `10 x 9` sliding window (`360 B`).
- **Hysteresis & cooldown:** Switching channels requires `consecLoss >= 2` and `pktsOnCh >= 2` to filter transient losses and prevent ping-ponging.
- **Remote control commands (FPort 2):** `CMD:START:<target>`, `CMD:STOP:<target>`, `CMD:PING:<target>`, `CMD:CFG:<node>:<freq>`, `CMD:SIZE:<node>:<bytes>`, `CMD:MODE:<target>:<TINYML|RANDOM|FIXED>`.

---

## 5. End-to-End Workflow

### Step 1: Data Collection
1. Set `NODE_ID` (`'A'`, `'B'`, or `'C'`) and `SELECTED_CHANNEL_NUM` (`1..3`) in [`MCUCode/LoRaEN_DataCollection/include/config.h`](MCUCode/LoRaEN_DataCollection/include/config.h) and flash each ESP32 with PlatformIO.
2. Build and run the 3-channel gateway on Raspberry Pi CM4:
   ```bash
   cd GatewayCode
   make clean && make
   sudo ./lora_gw_3ch
   ```
   Optional Nginx reverse proxy on port 80: `sudo ./setup_webserver.sh`.
3. Trigger single-node (`A`, `B`, `C`), 2-node (`A+B`, `A+C`, `B+C`), and 3-node (`A+B+C`) sessions across all 3 channels (`21` sessions total, `600` packets/node per session: `100` packets at each of `30, 74, 118, 162, 206, 242 B`).

### Step 2: TinyML Training & Export
```bash
cd TinyML
pip install -r requirements.txt
python scripts/01_data_parser.py
python scripts/02_add_missed_packets.py
python scripts/03_generate_dataset.py
python scripts/04_train_model.py
```
`04_train_model.py` trains all 5 architectures, exports `float32` `.tflite` FlatBuffers, selects `GRU_RNN`, generates [`TinyML/models/model.h`](TinyML/models/model.h), and syncs it to `MCUCode/LoRaEN_TinyMLHopping/src/model.h`. You can also explore the complete pipeline interactively in [`TinyML/LoRa_TinyML_Pipeline.ipynb`](TinyML/LoRa_TinyML_Pipeline.ipynb).

### Step 3: Evaluation, Plots & LaTeX Tables
```bash
python scripts/05_evaluate_comparison.py
python scripts/06_benchmark_models.py
python scripts/07_evaluate_best_model.py
python scripts/08_pdr_calculation.py
python scripts/09_plot_hopping_comparison.py
python scripts/10_plot_model_sizes.py
python scripts/11_export_latex_tables.py
```
Outputs go to `TinyML/data/ready/`, `TinyML/figures/`, and `docs/tables/*.tex`.

### Step 4: Closed-Loop Deployment
1. Configure `NODE_ID` and `DEFAULT_HOPPING_MODE` (`0` Fixed, `1` Random, `2` TinyML) in [`MCUCode/LoRaEN_TinyMLHopping/include/config.h`](MCUCode/LoRaEN_TinyMLHopping/include/config.h) and flash via PlatformIO.
2. Build and launch the ACK-enabled gateway:
   ```bash
   cd GatewayTinyMLHopping
   make clean && make
   sudo ./lora_gw_tinyml
   ```
3. Monitor channel hopping, RSSI/SNR scope, PDR, and switch modes/payload sizes from `http://<CM4_IP>/`.

---

## 6. Documentation Index

See [`docs/README.md`](docs/README.md) for the full chapter-by-chapter index.

- [`docs/PROBLEM_STATEMENT.md`](docs/PROBLEM_STATEMENT.md) & [`docs/PROBLEM_STATEMENT.docx`](docs/PROBLEM_STATEMENT.docx) — Mathematical formulation and edge constraints
- [`docs/PROJECT_KNOWLEDGE_BASE.md`](docs/PROJECT_KNOWLEDGE_BASE.md) — Consolidated engineering reference
- [`docs/DATA_COLLECTION_SCENARIOS.md`](docs/DATA_COLLECTION_SCENARIOS.md) — 21-scenario experimental matrix
- [`docs/PROJECT_PIPELINE.md`](docs/PROJECT_PIPELINE.md) — End-to-end execution workflow
- [`docs/HARDWARE_WIRING_AND_FIRMWARE.md`](docs/HARDWARE_WIRING_AND_FIRMWARE.md) — Wiring diagrams and firmware modules
- [`docs/FREERTOS_FIRMWARE_ARCHITECTURE.md`](docs/FREERTOS_FIRMWARE_ARCHITECTURE.md) — Dual-core FreeRTOS task design
- [`docs/HYPERPARAMETER_SELECTION.md`](docs/HYPERPARAMETER_SELECTION.md) — Hyperparameter rationale
- [`docs/PAPER_REFERENCE_FULL.md`](docs/PAPER_REFERENCE_FULL.md) — Baseline paper summary (`arXiv:2412.01609v1`)
- [`docs/REFERENCES.md`](docs/REFERENCES.md) — IEEE bibliography

---

## 7. Key Figures

| Architecture & Data Pipeline | TinyML Model Results | System Evaluation |
| :---: | :---: | :---: |
| ![Data Pipeline](figs/dataset_pipeline.png) | ![Accuracy Comparison](figs/model_accuracy_comparison.png) | ![Simulation PDR](figs/sim_pdr_comparison.png) |
| ![FreeRTOS Dual-Core](figs/esp32_freertos_dualcore.jpg) | ![Format Sizes](figs/model_format_size_comparison.png) | ![Sim vs Hardware](figs/sim_vs_hardware_comparison.png) |

All 39 extracted report figures live in [`figs/`](figs/), editable Draw.io XML sources in [`figs/drawio/`](figs/drawio/), and raw hardware/Fritzing assets in [`img/`](img/).
