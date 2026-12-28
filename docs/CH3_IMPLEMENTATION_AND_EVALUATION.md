# Chapter 3: Implementation, Deployment, and Evaluation

## 3.1. Data Preprocessing and Model Training

<p align="center">
  <img src="../figs/dataset_pipeline.png" alt="Dataset Preprocessing Pipeline" width="780"/>
</p>

1. **Parsing (`01_data_parser.py`):** Extract `time_slot, source, packet_ID, size_of_message, RSSI, SNR, frequency` from 21 raw Gateway logs (**15,672 valid packets** out of **21,600** expected transmissions).
2. **Imputation (`02_add_missed_packets.py`):** Restore missing `packet_ID` slots (`0..99`) with sentinel values `RSSI = -1000`, `SNR = -1000`.
3. **Windowing & Labeling (`03_generate_dataset.py`):** Build **19,440** sliding-window samples (`10 x 9 = 90` features). Class balance: `Stay = 71.65%`, `Hop = 28.35%`; target counts `CH0 = 6,140`, `CH1 = 8,177`, `CH2 = 5,123`.
4. **Standardization & Split:** Apply Z-score scaling (`StandardScaler`) and split `60% / 20% / 20%` (`11,664` Train / `3,888` Val / `3,888` Test). Export `SCALER_MEAN` and `SCALER_SCALE` directly into `model.h`.

<p align="center">
  <img src="../figs/dataset_split_diagram.png" alt="Dataset Split Diagram" width="700"/>
</p>

### Shared Training Hyperparameters
`Adam (lr = 0.002)`, `batch_size = 16`, `max_epochs = 500`, `EarlyStopping (monitor = val_loss, patience = 30, restore_best_weights = True)`, `L2 = 2e-4`, `Dropout = 0.15`.

### 5-Model Benchmark Results (`TinyML/models/models_benchmark_summary.csv`)

| Model | Params | Test Accuracy | Test Loss | Test MAE | `.keras` | `.tflite` (`float32`) | Python Latency | Train Time |
| :--- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| `FCNN` | 1,699 | 87.01% | 0.3399 | 0.1196 | 47.26 KB | 8.68 KB | 5.54 ms | 152.0 s |
| `1D-CNN` | 2,659 | 88.55% | 0.3207 | 0.1097 | 73.81 KB | 16.51 KB | 13.40 ms | 163.9 s |
| `Separable 1D-CNN` | 878 | 88.81% | 0.3126 | 0.1060 | 42.62 KB | 9.00 KB | 9.55 ms | 510.6 s |
| `ResNet-1D` | 2,339 | 88.40% | 0.3224 | 0.1100 | 75.73 KB | 14.79 KB | 12.94 ms | 195.4 s |
| **`GRU-RNN`** | **1,619** | **88.99%** | **0.3097** | **0.1081** | **49.87 KB** | **41.03 KB** | **64.63 ms** | **146.9 s** |

<p align="center">
  <img src="../figs/model_accuracy_comparison.png" alt="Model Accuracy Comparison" width="700"/>
</p>

<p align="center">
  <img src="../figs/all_models_confusion_matrices.png" alt="Confusion Matrices for All 5 Models" width="780"/>
</p>

### Selected Model (`GRU-RNN`) Justification
`GRU-RNN` achieves the **highest Test Accuracy (88.99%)**, lowest Test Loss (`0.3097`), and balanced per-channel One-vs-Rest performance (`CH0` F1 `0.89`, `CH1` F1 `0.89`, `CH2` F1 `0.88`). Although `Separable 1D-CNN` is smaller (`9.00 KB`), `GRU-RNN`'s `41.03 KB` `float32` FlatBuffer still fits comfortably inside the ESP32's Flash budget.

### TFLite Conversion & Why Quantization/Distillation Were Skipped
Each Keras model is saved (`.keras` / `.h5`) and converted directly via `TFLiteConverter` to a `float32` FlatBuffer, then serialized to a 16-byte aligned C array in [`model.h`](../TinyML/models/model.h) (`42,016 B` binary; `260.31 KB` source text). Knowledge distillation and INT8 post-training quantization are intentionally omitted because the model has only `1,619` parameters, the ESP32 LX6 executes `float32` in hardware FPU, and accuracy stays intact without calibration loss.

<p align="center">
  <img src="../figs/model_format_size_comparison.png" alt="Keras vs TFLite Format Sizes" width="760"/>
</p>

## 3.2. ESP32 Deployment & Testbed

- **Dual-Core FreeRTOS Firmware (`MCUCode/LoRaEN_TinyMLHopping`):**
  - `Core 0`: `vTaskLoRaRadio` (Priority 3, 4 KB stack) handles SX1278 SPI, TX, `1500 ms` ACK wait, and downlink control.
  - `Core 1`: `vTaskTinyML` (Priority 2, 8 KB stack), `vTaskSensorApp` (Priority 1, 4 KB stack), `vTaskDisplayUI` (Priority 0, 4 KB stack).
- **Measured ESP32 Resource Usage (Final Thesis Table 3.11):**
  - `model.h` FlatBuffer: `41.03 KB` Flash
  - Sliding-window history buffer: `360 B` SRAM (`10 x 9 x 4 B`)
  - Tensor Arena: `48 KB` static SRAM
  - FreeRTOS task stacks: `20 KB` SRAM
  - **Total Flash:** **37.6%** (`493,221 / 1,310,720 B`)
  - **Total static SRAM:** **22.7%** (`74,500 / 327,680 B`)

<p align="center">
  <img src="../figs/campus_deployment_map.png" alt="Campus Deployment Map" width="700"/>
</p>

## 3.3. Performance Evaluation

### 3.3.1. Dataset-Based Simulation
- **Overall mean across all scenarios (Thesis Table 3.10):**
  - `TinyML`: PDR **94.12%** (`97.2, 96.2, 95.2, 89.4, 94.5, 92.2%`), Hop Rate **10.20%**
  - `Random`: PDR **72.01%** (`76.4, 74.8, 73.7, 66.8, 70.9, 69.5%`), Hop Rate **68.00%**
  - Average RSSI improves by **`+3.9` to `+7.5 dB`**.
- **High-contention 3-node scenario (`A+B+C`, [`comparison_metrics.csv`](../TinyML/data/ready/comparison_metrics.csv)):**
  - `TinyML`: mean PDR **86.06%** (`92.3, 91.3, 87.7, 77.0, 91.0, 77.0%`), Hop Rate **9.27%**
  - `Random`: mean PDR **49.78%** (`56.3, 51.0, 47.7, 44.3, 64.3, 35.0%`), Hop Rate **68.40%**

<p align="center">
  <img src="../figs/sim_pdr_comparison.png" alt="Simulation PDR Comparison" width="700"/>
</p>

<p align="center">
  <img src="../figs/sim_hop_rate_comparison.png" alt="Simulation Hop Rate Comparison" width="700"/>
</p>

### 3.3.2. Closed-Loop Gateway Evaluation (`GatewayTinyMLHopping`)
Across `6,000` packets per mode (`1,000` packets/tier across `30..242 B`):
- `TinyML`: PDR **88.82%** (`5,329 / 6,000`), Hop Rate **24.04%**, avg RSSI `-67.83 dBm`, avg SNR `+6.73 dB`
- `Random`: PDR **51.85%** (`3,111 / 6,000`), Hop Rate **67.28%**, avg RSSI `-79.69 dBm`, avg SNR `+6.46 dB`

> Note: The CSV/log files in `GatewayTinyMLHopping/{csv,logs}/` are illustrative simulation runs (see [`../TinyML/scripts/regenerate_gateway_illustrative_data.py`](../TinyML/scripts/regenerate_gateway_illustrative_data.py)), and morning vs. late-afternoon RF conditions affect field comparisons.

<p align="center">
  <img src="../figs/sim_vs_hardware_comparison.png" alt="Simulation vs Gateway Evaluation" width="760"/>
</p>

## 3.4. Chapter Summary

`GRU-RNN` provides the best overall classification accuracy (`88.99%`), fits easily within ESP32 Flash (`37.6%`) and static SRAM (`22.7%`), and sharply raises PDR while cutting unnecessary channel hops compared to random hopping.
