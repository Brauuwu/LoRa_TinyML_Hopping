# Data Collection Scenarios

This document defines the 21 controlled RF measurement scenarios collected using `MCUCode/LoRaEN_DataCollection` and `GatewayCode`.

## Experimental Parameters

- **Band & Channels:** `CH1 = 433.175 MHz`, `CH2 = 433.375 MHz`, `CH3 = 433.575 MHz` (`200 kHz` channel spacing).
- **PHY Settings:** `SF = 7`, `BW = 125 kHz`, `CR = 4/5`, `Preamble = 8`, `Sync Word = 0x12`, `TX Power = +17 dBm`.
- **Node Positions:** `Node A` (`10 m`), `Node B` (`40 m`), `Node C` (`60 m`, NLOS).
- **Payload Tiers (6 sizes):** `30, 74, 118, 162, 206, 242 B` (LoRaWAN 1.0.x max application payload over SX1278).
- **Packets per Tier:** `100` packets (`packet_ID = 0..99`) -> `600` packets per node per session.
- **TX Interval:** `3000 ms` base + `0..500 ms` random jitter.

## Scenario Matrix (21 Sessions)

| Group | Nodes | CH1 (`433.175`) | CH2 (`433.375`) | CH3 (`433.575`) | Expected TX |
| :--- | :--- | :--- | :--- | :--- | ---: |
| Single-node | `A` | `A_433175` | `A_433375` | `A_433575` | 1,800 |
| Single-node | `B` | `B_433175` | `B_433375` | `B_433575` | 1,800 |
| Single-node | `C` | `C_433175` | `C_433375` | `C_433575` | 1,800 |
| 2-node contention | `A+B` | `A_B_433175` | `A_B_433375` | `A_B_433575` | 3,600 |
| 2-node contention | `A+C` | `A_C_433175` | `A_C_433375` | `A_C_433575` | 3,600 |
| 2-node contention | `B+C` | `B_C_433175` | `B_C_433375` | `B_C_433575` | 3,600 |
| 3-node contention | `A+B+C` | `A_B_C_433175` | `A_B_C_433375` | `A_B_C_433575` | 5,400 |
| **Total** | **7 combos** | **7 files** | **7 files** | **7 files** | **21,600** |

## Output Format

Each Gateway session writes two synchronized files under `GatewayCode/`:
- `csv/<session>.csv`: `time_slot,source,packet_ID,size_of_message,RSSI,SNR,frequency`
- `logs/<session>.txt`: `<timestamp> -> <node><pkt_id>*<digits> size_of_message <bytes> RSSI <dBm> SNR <dB> Frequency <MHz>`

Across all 21 scenarios, **15,672 valid packets** were received (`5,928` lost packets imputed with `RSSI = -1000`, `SNR = -1000` in Step 2), yielding **`19,440`** sliding-window samples (`10 x 9`).

## Execution Checklist

1. Start `sudo ./lora_gw_3ch` on Raspberry Pi CM4 and open `http://<CM4_IP>/`.
2. Set session name matching `<nodes>_<freq_no_dot>` (e.g., `A_B_433175`).
3. Verify target nodes report `ONLINE` via `Ping` and tune frequencies with `OTA Frequency`.
4. Trigger `Start Selected` or `Start All`; wait until each node reports `FINISHED` (`600` packets).
5. Copy raw logs/CSVs into `TinyML/data/logs/` and run `01_data_parser.py` -> `02_add_missed_packets.py` -> `03_generate_dataset.py`.
