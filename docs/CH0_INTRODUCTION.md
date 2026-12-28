# Introduction

## 1. Motivation

Low-Power Wide-Area Networks (LPWAN) enable long-range, battery-operated telemetry for Internet of Things (IoT) deployments. LoRaWAN, built on Semtech's Chirp Spread Spectrum (CSS) modulation, achieves strong link budgets in sub-GHz ISM bands (433 MHz in Vietnam/Asia). However, Class A end-nodes rely on uncoordinated **Pure ALOHA** channel access without Listen-Before-Talk. As network density or payload size increases, overlapping transmissions cause destructive collisions, degrading Packet Delivery Ratio (PDR).

Static channel assignment fails when a channel experiences persistent interference or congestion. Pseudo-random channel hopping spreads traffic blindly without tracking channel quality or prior collisions, producing excessive unnecessary hops (~68%). Running lightweight machine learning directly on the microcontroller (**TinyML**) allows each end-node to adaptively select channels based on recent link history without cloud round-trips or downlink scheduling overhead.

## 2. Research Objectives

1. Build an experimental **3-channel 433 MHz LoRaWAN testbed** using three ESP32 + SX1278 end-nodes and a parallel Raspberry Pi CM4 gateway.
2. Collect and normalize a multi-scenario RF dataset spanning single-node, 2-node, and 3-node contention across six payload tiers (`30, 74, 118, 162, 206, 242 B`).
3. Design, train, and compare five compact neural architectures (`FCNN`, `1D-CNN`, `Separable 1D-CNN`, `ResNet-1D`, `GRU-RNN`) for sliding-window channel selection (`10 x 9` inputs).
4. Export and deploy the selected `GRU-RNN` model as a `float32` TFLite FlatBuffer (`41.03 KB`) on ESP32 using dual-core FreeRTOS and TensorFlow Lite Micro.
5. Evaluate PDR, RSSI, SNR, and hop rate against random channel hopping in both dataset replay and closed-loop gateway evaluation.

## 3. Scope

- **Band & Channels:** `433.175`, `433.375`, and `433.575 MHz` (`SF7`, `BW = 125 kHz`, `CR = 4/5`, `+17 dBm`).
- **Topology:** Star topology with 3 static end-nodes (`A = 10 m`, `B = 40 m`, `C = 60 m NLOS`) and 1 parallel 3-channel gateway.
- **Inference Model:** Offline-trained `GRU-RNN` deployed directly in `float32` without on-device incremental retraining, pruning, or INT8 quantization.

## 4. Methodology

- **Empirical Measurement:** Gather 21 controlled scenarios (`21,600` TX attempts, `15,672` valid received packets).
- **Supervised Sequence Modeling:** Build `19,440` sliding-window samples (`10` steps x `9` features), split `60% / 20% / 20%`, and standardize with Z-score scaling.
- **Embedded Engineering:** Separate real-time radio I/O (`Core 0`) from TinyML inference, traffic generation, and OLED rendering (`Core 1`).

## 5. Document Outline

- **Chapter 1 ([`CH1_LORAWAN_OVERVIEW.md`](CH1_LORAWAN_OVERVIEW.md)):** IoT/LPWAN context, LoRa CSS, LoRaWAN architecture, link metrics, and Edge TinyML.
- **Chapter 2 ([`CH2_TINYML_MODELS.md`](CH2_TINYML_MODELS.md)):** Problem formulation, data collection system, and the five candidate neural architectures.
- **Chapter 3 ([`CH3_IMPLEMENTATION_AND_EVALUATION.md`](CH3_IMPLEMENTATION_AND_EVALUATION.md)):** Preprocessing, model training and selection, ESP32 deployment, and experimental evaluation.
- **Chapter 4 ([`CH4_CONCLUSION.md`](CH4_CONCLUSION.md)):** Summary of results, limitations, and future work.
