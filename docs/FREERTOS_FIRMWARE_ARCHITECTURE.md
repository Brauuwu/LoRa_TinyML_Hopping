# Dual-Core FreeRTOS Firmware Architecture

Applies to [`MCUCode/LoRaEN_TinyMLHopping/`](../MCUCode/LoRaEN_TinyMLHopping/).

<p align="center">
  <img src="../figs/esp32_freertos_dualcore.jpg" alt="ESP32 Dual-Core FreeRTOS Architecture" width="760"/>
</p>

## Task Allocation (`src/rtos_tasks.cpp`)

| Task | Core | Priority | Stack | Responsibility |
| :--- | :---: | :---: | :---: | :--- |
| `vTaskLoRaRadio` | **Core 0** (`PRO_CPU`) | **3** (highest) | `4,096 B` | Exclusive SX1278 SPI owner; transmits LoRaWAN frames, waits `ACK_TIMEOUT_MS = 1500 ms` for ACK, processes downlink `CMD:*` frames, switches RF frequency |
| `vTaskTinyML` | **Core 1** (`APP_CPU`) | **2** | `8,192 B` | Woken via `xTaskNotifyGive`; Z-score normalizes `10 x 9` window, runs `GRU-RNN` TFLite Micro inference (`48 KB` arena), applies hysteresis guard |
| `vTaskSensorApp` | **Core 1** (`APP_CPU`) | **1** | `4,096 B` | Generates `TxJob` every `3000 ms + 0..500 ms` jitter, handles Serial CLI (`START`, `STOP`, `MODE=0/1/2`, `SIZE=`, `RESET`, `STAT`) and `BOOT` button |
| `vTaskDisplayUI` | **Core 1** (`APP_CPU`) | **0** (lowest) | `4,096 B` | Refreshes SSD1306 OLED via I2C at `5 Hz` without blocking SPI RF operations |

Total FreeRTOS task stack allocation: **`20 KB`** static SRAM.

## Inter-Task Communication (IPC)

- **`xTxQueue`** (depth `4`, `TxJob`): `vTaskSensorApp` -> `vTaskLoRaRadio`.
- **Direct Task Notification**: `vTaskLoRaRadio` -> `vTaskTinyML` after every TX/ACK cycle (only when `mode == 2`).
- **`xHopDecisionQueue`** (depth `4`, `HopDecision`): `vTaskTinyML` -> `vTaskLoRaRadio`.
- **Thread-safe `TelemetryHistory`**: Mutex-protected `10 x 9` rolling buffer (`360 B` float32) plus NVS persistence (`"lora_cfg"`, `"hopping_mode"`).

## Closed-Loop Feedback & Hop Hysteresis

1. End-node transmits `CONFIRMED_UP` (`FPort = 1`, payload `[nodeId, seq_hi, seq_lo, size, 'X'...]`).
2. Gateway replies after `15 ms` with `UNCONFIRMED_DOWN` (`FPort = 2`, payload `ACK:<nodeId>:<seq>:<rssi>:<snr>`).
3. End-node polls `DIO0` every `1 ms` up to **`1500 ms`**.
   - ACK received: pushes `is_loss = 0.0`, actual `rssi`, `snr` into the sliding window.
   - Timeout: pushes `is_loss = 1.0`, `rssi = -120.0`, `snr = -20.0`.
4. **Hysteresis & cooldown guard** inside `vTaskTinyML`:
   - If `consecLoss < 2` or `pktsOnCh < 2`, stay on `curCh` to suppress single-packet transient losses and ping-pong hopping.
   - If `consecLoss >= 2` and `pktsOnCh >= 2` and the model still selects `curCh`, pick the highest-probability alternative channel.

## Supported Downlink Commands (`FPort = 2`)

- `CMD:PING:<target>` -> replies `CTRL:PONG:<node>:<ch>:<freq>:<state>`
- `CMD:START:<target>` -> replies `CTRL:ACK:START:<node>`
- `CMD:STOP:<target>` / `CMD:RESET:<target>` -> replies `CTRL:ACK:STOP:<node>`
- `CMD:CFG:<node>:<freq>` -> tunes SX1278, replies `CTRL:ACK:CFG:<node>:<freq>`
- `CMD:SIZE:<node>:<bytes>` (`0` = auto 6-tier sweep) -> replies `CTRL:ACK:SIZE:<node>:<size>`
- `CMD:MODE:<target>:<TINYML|RANDOM|FIXED>` -> persists in NVS, replies `CTRL:ACK:MODE:<node>:<mode>`

## Measured ESP32 Memory Footprint

| Component | Memory Region | Size |
| :--- | :--- | ---: |
| `GRU-RNN` FlatBuffer (`model.h`) | Flash | `41.03 KB` (`42,016 B`) |
| Total firmware image | Flash | **`493,221 / 1,310,720 B` (`37.6%`)** |
| Sliding-window buffer (`10 x 9` float32) | SRAM | `360 B` |
| TFLite Micro Tensor Arena | SRAM | `48 KB` |
| FreeRTOS task stacks (4 tasks) | SRAM | `20 KB` |
| Total static RAM | SRAM | **`74,500 / 327,680 B` (`22.7%`)** |
