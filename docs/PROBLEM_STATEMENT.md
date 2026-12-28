# Problem Statement & Mathematical Formulation

## 1. System Context

Under LoRaWAN Class A **Pure ALOHA** access, nodes transmit without Listen-Before-Talk (LBT). As payload length rises from `30 B` to `242 B` (SX1278 max PHY `255 B` minus `13 B` LoRaWAN 1.0.x overhead), Time-on-Air (ToA) increases and widens the vulnerable collision period ($2 \cdot \text{ToA}$).

- Fixed-channel allocation suffers sustained loss during interference or congestion.
- Random channel hopping spreads traffic blindly, yielding high unnecessary hop overhead (~`68%`).

## 2. Network & RF Model

- **End-Nodes:** $\mathcal{N} = \{A, B, C\}$ at `10 m`, `40 m`, and `60 m (NLOS)`.
- **Channels:** $\mathcal{F} = \{433.175, 433.375, 433.575\}\text{ MHz}$ (`200 kHz` spacing).
- **PHY:** `BW = 125 kHz`, `SF = 7`, `CR = 4/5`, `Preamble = 8`, `Sync Word = 0x12`, `+17 dBm`.
- **Pure ALOHA throughput:** $S = G e^{-2G}$, maximum $S_{\max} \approx 18.4\%$ at $G = 0.5$.
- **Capture effect:** When two packets overlap on the same channel, the stronger signal can survive if $\text{RSSI}_i - \text{RSSI}_j \ge \gamma_{\text{cap}} \approx 6\text{ dB}$.

## 3. Optimization Objectives

- **O1 (Collision / Loss Minimization):** Minimize packet loss across nodes, channels, and time slots.
- **O2 (Hop Overhead Minimization):** Minimize channel switches between consecutive packets to save retuning latency and energy.

## 4. Supervised TinyML Reformulation

Each node observes a `10 x 9` rolling window $X_t$ (`is_loss, rssi, snr, payload_size, rolling_loss_10, consec_losses, delta_rssi, delta_snr, current_channel`) and predicts channel probabilities $p(c \mid X_t)$ for $c \in \{0, 1, 2\}$:

$$\hat{c}_{t+1} = \arg\max_{c \in \{0,1,2\}} p(c \mid X_t)$$

**Training label rule:**
- If the packet on `cur_ch` succeeds: $y_{t+1} = c_{\text{cur}}$.
- If the packet on `cur_ch` is lost: $y_{t+1} = \arg\max_{c \ne c_{\text{cur}}} S_{i,c}$, where $S_{i,c} = -1000$ on loss, else `RSSI + SNR` as a composite unitless score.

> Note: `rssi = -120 dBm` / `snr = -20 dB` are imputed **input features** for lost slots; `-1000` is the **label-scoring penalty** used only offline inside `03_generate_dataset.py`.

## 5. Embedded Constraints (ESP32)

| Constraint | Measured (`GRU-RNN` Build) |
| :--- | :--- |
| Model FlatBuffer | `41.03 KB` (`42,016 B` `float32`) |
| Total Flash | **37.6%** (`493,221 / 1,310,720 B`) |
| Static SRAM (`48 KB` arena + `360 B` buffer + `20 KB` stacks) | **22.7%** (`74,500 / 327,680 B`) |
| Decision timing | Non-blocking relative to `3000 ms + 0..500 ms` TX interval |
| Autonomy | Local inference on ESP32; no cloud round-trip required |
