# Baseline Paper Reference Summary (`arXiv:2412.01609v1`)

Reference: M. Bensalem, J. A. B. Morales, A. J. S. Ruiz, and A. J. Jara, *"LoRaEdgeTinyML: Predictive and Adaptive Channel Hopping for Scalable LPWANs using Edge AI"*, `arXiv:2412.01609v1`, Dec. 2024.

## Key Concepts Adopted

- **Problem framing:** Pure ALOHA collisions degrade LoRaWAN PDR as payload size and node count grow; autonomous channel hopping at the end-node avoids downlink scheduling bottlenecks.
- **Multi-node empirical data collection:** Controlled single-node, 2-node, and 3-node contention scenarios across orthogonal sub-GHz channels and increasing payload sizes.
- **Compact neural inference at the edge:** Evaluating lightweight sequence/tabular models (FCNN, 1D-CNN, GRU-RNN, Separable 1D-CNN, ResNet-1D) exported via TensorFlow Lite Micro.

## Key Differences in This Implementation

| Aspect | Baseline Paper (`2412.01609v1`) | This Repository (Group 62, PTIT) |
| :--- | :--- | :--- |
| Frequency band | 868 MHz (EU ISM) | **433 MHz** (`433.175`, `433.375`, `433.575 MHz`) |
| Max app payload | Up to `250 B` | **`242 B`** (`255 B` SX1278 PHY - `13 B` LoRaWAN 1.0.x overhead) |
| Features / window | Sliding-window RF history (`RSSI`, `SNR`, channel flags) | **`10 x 9` = `90` floats** (`is_loss, rssi, snr, payload_size, rolling_loss_10, consec_losses, delta_rssi, delta_snr, current_channel`) |
| Closed-loop feedback | Offline / simulation evaluation focus | **Live `ACK:<node>:<seq>:<rssi>:<snr>`** on FPort 2 (`1500 ms` timeout) |
| Gateway hardware | Single/standard setup | **Raspberry Pi CM4 + 3x SX1278** parallel `SPI_NO_CS` |
| End-node firmware | Prototype | **ESP32 Dual-Core FreeRTOS** (`vTaskLoRaRadio` on Core 0, `vTaskTinyML` on Core 1) |
| Deployed model | Evaluated variants | **`GRU-RNN`** (`1,619` params, `88.99%` accuracy, `41.03 KB` `float32` FlatBuffer) |

## Transparency Note on Feature Engineering

The dataset pipeline includes `delta_rssi` and `delta_snr` in the `10 x 9` input matrix, while the offline ground-truth label rule evaluates `RSSI + SNR` (or `-1000` on loss) on alternate channels. This distinction is documented transparently in [`PROBLEM_STATEMENT.md`](PROBLEM_STATEMENT.md) and [`CH4_CONCLUSION.md`](CH4_CONCLUSION.md).
