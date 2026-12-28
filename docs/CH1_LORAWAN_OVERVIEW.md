# Chapter 1: LoRaWAN Overview and Edge TinyML

<p align="center">
  <img src="../figs/iot_edge_cloud_architecture.png" alt="IoT Edge-Cloud Architecture" width="760"/>
</p>

## 1.1. IoT and LPWAN

Modern IoT telemetry networks connect massive numbers of low-cost, battery-powered sensors transmitting small periodic payloads. Short-range standards (BLE, Zigbee, Wi-Fi) lack multi-kilometer coverage, while cellular networks incur high power and subscription costs. **Low-Power Wide-Area Networks (LPWAN)** bridge this gap by trading data rate for long range and multi-year battery life.

## 1.2. LoRa CSS and LoRaWAN Architecture

### 1.2.1. Chirp Spread Spectrum (CSS)
LoRa encodes $SF$ bits per symbol using linearly swept chirps across bandwidth $BW$:

- **Symbol duration:** $T_s = \frac{2^{SF}}{BW}$ (`1.024 ms` at `SF7`, `BW = 125 kHz`).
- **Bit rate:** $R_b = SF \cdot \frac{BW}{2^{SF}} \cdot CR$ (~`5.47 kbps` raw at `SF7`, `CR = 4/5`).
- **Time-on-Air (ToA):** $T_{\text{pkt}} = T_{\text{preamble}} + T_{\text{payload}}$, growing linearly with application payload length (`30..242 B`).

### 1.2.2. LoRaWAN Star-of-Stars & Device Classes
A LoRaWAN network links End-Nodes over RF to multi-channel Gateways, which forward frames over IP to the Network and Application Servers.

<p align="center">
  <img src="../figs/class_a_rx_windows.png" alt="LoRaWAN Class A RX Windows" width="720"/>
</p>

- **Class A** (used in this project): Most power-efficient; opens RX windows immediately after each uplink TX to receive ACKs or downlink control commands.
- **Class B:** Scheduled beacon-synchronized receive slots.
- **Class C:** Continuous receive except while transmitting (typically mains-powered).

### 1.2.3. LoRaWAN 1.0.x Frame Overhead (SX1278)
On Semtech SX1278 (max PHY payload `255 B`), LoRaWAN 1.0.x adds `13 B` of MAC/crypto overhead (`MHDR 1B + DevAddr 4B + FCtrl 1B + FCnt 2B + FPort 1B + MIC 4B`), leaving **`242 B` max application payload**.

<p align="center">
  <img src="../figs/lorawan_frame_structure.png" alt="LoRaWAN Frame Structure" width="760"/>
</p>

## 1.3. Channel Quality, Pure ALOHA, and Selection Strategies

### 1.3.1. Contention and Capture Effect
Under Pure ALOHA, normalized throughput is $S = G e^{-2G}$, peaking at $S_{\max} \approx 18.4\%$ when $G = 0.5$. The vulnerable collision window equals $2 \cdot \text{ToA}$, so larger payloads sharply increase collision probability. In multi-distance deployments, the **capture effect** allows a stronger closer node (`Node A`, `10 m`) to survive collisions against weaker distant nodes (`Node C`, `60 m NLOS`) when the power margin exceeds ~`6 dB`.

### 1.3.2. Key Link Metrics
- **RSSI (dBm):** Received signal power (`-164 + RegPktRssiValue` in the 433 MHz LF band).
- **SNR (dB):** Signal-to-noise ratio (`RegPktSnrValue * 0.25`).
- **PDR (%):** Packet Delivery Ratio, $N_{\text{received}} / N_{\text{transmitted}} \times 100\%$.
- **Hop Rate (%):** Percentage of consecutive transmissions that change carrier frequency.

### 1.3.3. Channel Selection Strategies
| Strategy | Channel Awareness | Collision Resilience | Hop Overhead |
| :--- | :--- | :--- | :--- |
| Fixed channel | None | Poor under interference | 0% |
| Random hopping | Blind | Moderate | High (~68%) |
| **TinyML adaptive hopping** | Recent `10 x 9` link history | **High** | **Low (~10-24%)** |

## 1.4. Edge TinyML on Microcontrollers

Running inference on the end-node with **TensorFlow Lite Micro (TFLM)** avoids downlink airtime, eliminates server round-trip latency, and keeps channel decisions local. The ESP32 LX6 core provides a hardware single-precision FPU, making direct `float32` FlatBuffer execution practical for compact models (`<50 KB`).

## 1.5. Chapter Summary

LoRaWAN Class A's Pure ALOHA access and growing payload ToA motivate autonomous, link-aware channel selection. Compact sequence models deployed via TFLM directly on ESP32 address both contention and unnecessary hop overhead.
