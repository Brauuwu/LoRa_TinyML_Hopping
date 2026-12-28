# Chapter 2: TinyML Models and Data Collection System

## 2.1. Problem Formulation

Consider $N = 3$ end-nodes (`A`, `B`, `C`) sharing $F = 3$ orthogonal channels (`433.175`, `433.375`, `433.575 MHz`). At each transmission step, the node chooses a channel $c \in \{0, 1, 2\}$ to balance two objectives:

- **O1 (Reliability):** Minimize packet loss / collisions across nodes and channels.
- **O2 (Stability):** Minimize unnecessary channel switches to conserve PLL retuning time and energy.

Each node maintains a sliding window of $T = 10$ recent observations with `9` features (`90` floats total):

| # | Feature | Description | Loss Imputation |
| :---: | :--- | :--- | :---: |
| 0 | `is_loss` | Binary delivery indicator (`0.0` OK, `1.0` lost) | `1.0` |
| 1 | `rssi` | Received signal strength (dBm) | `-120.0` |
| 2 | `snr` | Signal-to-noise ratio (dB) | `-20.0` |
| 3 | `payload_size` | Application payload size (`30..242 B`) | Actual size |
| 4 | `rolling_loss_10` | Loss ratio over the last 10 packets | Computed |
| 5 | `consecutive_losses` | Current consecutive loss streak | Incremented |
| 6 | `delta_rssi` | RSSI difference vs. previous packet | Computed |
| 7 | `delta_snr` | SNR difference vs. previous packet | Computed |
| 8 | `current_channel` | Active channel index (`0, 1, 2`) | Actual channel |

**Ground-truth labeling (`03_generate_dataset.py`):** Aligned by `(scenario, source, size_of_message, packet_ID)` across all 3 frequencies:
- If the current channel succeeds, keep `target_channel = current_channel` (minimizes `O2`).
- If the current channel loses the packet, select `argmax_{c != cur_ch} (RSSI_c + SNR_c)` using a combined link-quality score (`-1000` penalty for lost alternate packets).

<p align="center">
  <img src="../figs/channel_selection_flowchart.png" alt="TinyML Channel Selection Flowchart" width="760"/>
</p>

## 2.2. Data Collection System

<p align="center">
  <img src="../figs/system_block_diagram.png" alt="Experimental System Block Diagram" width="780"/>
</p>

- **End-Nodes (`MCUCode/LoRaEN_DataCollection`):** 3x ESP32 DevKit V1 + Ra-02 (SX1278) + SSD1306 OLED placed at `A = 10 m`, `B = 40 m`, `C = 60 m (NLOS)`.
- **Gateway (`GatewayCode`):** Raspberry Pi CM4 with 3x Ra-02 radios sharing SPI0 (`SPI_NO_CS`) and dedicated CS/RST/DIO0 pins, listening simultaneously on all 3 channels.
- **Traffic Pattern:** 7 node combinations (`A`, `B`, `C`, `A_B`, `A_C`, `B_C`, `A_B_C`) x 3 channels = **21 scenarios**. Each node transmits `100` packets per payload tier (`30, 74, 118, 162, 206, 242 B` = `600` packets/node/session) at `3000 ms + 0..500 ms` jitter.
- **Control Dashboard (`GatewayCode/web`):** Nginx reverse proxy (port 80) -> C++ HTTP API (port 8080) supporting `START`, `STOP`, `PING`, OTA `CFG`, and live CSV/TXT logging.

<p align="center">
  <img src="../figs/data_collection_sequence.png" alt="Data Collection Sequence" width="760"/>
</p>

## 2.3. Candidate TinyML Architectures

All five models take either flat `(90,)` (`FCNN`) or sequence `(10, 9)` inputs and output 3-class `Softmax` channel probabilities:

1. **`FCNN` (`1,699` params):** `Dense(16, relu) -> Dropout(0.15) -> Dense(12, relu) -> Dense(3, softmax)`.
   ![FCNN Architecture](../figs/arch_fcnn.png)
2. **`1D-CNN` (`2,659` params):** `Conv1D(16, k=3) -> BatchNorm -> MaxPool1D(2) -> Conv1D(32, k=3) -> GAP -> Dropout(0.15) -> Dense(16, relu) -> Dense(3, softmax)`.
   ![1D-CNN Architecture](../figs/arch_1d_cnn.png)
3. **`Separable 1D-CNN` (`878` params):** `SeparableConv1D(16, k=3) -> SeparableConv1D(32, k=3) -> GAP -> Dropout(0.15) -> Dense(3, softmax)`.
   ![Separable 1D-CNN Architecture](../figs/arch_separable_1d_cnn.png)
4. **`ResNet-1D` (`2,339` params):** `Conv1D(16, k=3) + Residual(2x Conv1D(16, k=3)) -> ReLU -> GAP -> Dropout(0.15) -> Dense(16, relu) -> Dense(3, softmax)`.
   ![ResNet-1D Architecture](../figs/arch_resnet_1d.png)
5. **`GRU-RNN` (`1,619` params, Selected):** `GRU(16, unroll=True) -> Dropout(0.15) -> Dense(16, relu) -> Dense(3, softmax)`.
   ![GRU-RNN Architecture](../figs/arch_gru_rnn.png)

## 2.4. Chapter Summary

Formulating channel selection as a `10 x 9` sequence classification task enables compact neural networks (under `2,700` parameters) to learn congestion and link-quality dynamics directly from empirical LoRaWAN logs.
