# Chapter 4: Conclusion and Future Work

## 1. Key Achievements

- **Hardware & Protocol Stack:** Implemented a modular 3-channel 433 MHz LoRaWAN 1.0.x ABP testbed (3x ESP32 + SX1278 end-nodes, 1x Raspberry Pi CM4 gateway with `SPI_NO_CS`, Nginx + C++ HTTP control dashboards).
- **Dataset:** Collected 21 controlled scenarios across 7 node combinations and 6 payload sizes (`30..242 B`), producing `21,600` TX attempts, `15,672` valid received packets, and `19,440` sliding-window samples (`10 x 9`).
- **Model Benchmarking & Selection:** Evaluated five compact architectures under identical hyperparameters. Selected **`GRU-RNN`** (`1,619` params, **88.99%** Test Accuracy, **41.03 KB** `float32` FlatBuffer, balanced F1 `0.88-0.89` across all 3 channels).
- **Embedded Deployment:** Integrated `GRU-RNN` into dual-core FreeRTOS firmware with a `48 KB` Tensor Arena, `360 B` sliding window, `1500 ms` closed-loop ACK wait, and hysteresis guard, totaling **37.6% Flash** and **22.7% static SRAM**.
- **Performance Gains:** Reduced hop rate from `68.00%` to `10.20%` and raised mean PDR from `72.01%` to `94.12%` in dataset simulation (`49.78%` -> `86.06%` under 3-node contention).

## 2. Limitations

- **Limited scale:** Evaluated with 3 static end-nodes and 3 fixed 433 MHz channels.
- **Static offline training:** No on-device online learning when long-term RF interference shifts.
- **Combined-unit label heuristic:** `RSSI + SNR` sums dBm and dB directly as a unitless composite score; normalizing both terms would be cleaner theoretically.
- **Time-of-day variance:** Field comparisons conducted in different time windows can reflect ambient interference drift.

## 3. Future Work

1. **Normalized composite reward / multi-factor scoring:** Combine normalized RSSI, SNR, packet loss rate, and hop penalty explicitly.
2. **Wider network scale:** Test 8-16 channels and 10+ concurrent mobile end-nodes, including `868/915 MHz` regional plans.
3. **Joint TinyML + ADR:** Predict spreading factor (`SF`) and TX power jointly with channel selection.
4. **On-device adaptation / federated updates:** Periodically fine-tune or update model weights over-the-air when site interference patterns change.
5. **Hardware power profiling:** Measure actual mJ/packet across TX, RX ACK wait, PLL hop, and GRU-RNN inference states.
