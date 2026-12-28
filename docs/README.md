# Technical Documentation Index

This directory contains the English technical documentation, chapter summaries, engineering guides, and LaTeX tables for **Optimal Channel Selection for LoRaWAN Systems Based on TinyML** (Group 62, PTIT).

## Core Specifications

- **End-Nodes (3x):** ESP32 DevKit V1 (Dual-Core LX6 @ 240 MHz, 520 KB SRAM, 4 MB Flash) + Semtech SX1278 (Ra-02 433 MHz) + SSD1306 OLED (`128x64`).
- **Gateway (1x):** Raspberry Pi CM4 + 3x Ra-02 SX1278 listening in parallel on `433.175`, `433.375`, and `433.575 MHz` (`SPI_NO_CS` shared SPI0 bus).
- **RF & Frame Format:** `SF7`, `BW = 125 kHz`, `CR = 4/5`, `Preamble = 8`, `Sync Word = 0x12`, `+17 dBm`, LoRaWAN 1.0.x ABP (`13 B` overhead, max `242 B` payload).
- **Selected Model:** `GRU-RNN` (`1,619` params, `88.99%` Test Accuracy, `41.03 KB` `float32` FlatBuffer, `48 KB` Tensor Arena, **37.6% Flash / 22.7% SRAM**).

## Chapters

1. [`CH0_INTRODUCTION.md`](CH0_INTRODUCTION.md) — Motivation, objectives, scope, methodology, and thesis outline
2. [`CH1_LORAWAN_OVERVIEW.md`](CH1_LORAWAN_OVERVIEW.md) — IoT/LPWAN, LoRa CSS, LoRaWAN architecture, link metrics, and Edge TinyML
3. [`CH2_TINYML_MODELS.md`](CH2_TINYML_MODELS.md) — Problem formulation, data collection system, and the 5 TinyML architectures
4. [`CH3_IMPLEMENTATION_AND_EVALUATION.md`](CH3_IMPLEMENTATION_AND_EVALUATION.md) — Preprocessing, training, model selection, ESP32 deployment, and evaluation results
5. [`CH4_CONCLUSION.md`](CH4_CONCLUSION.md) — Key achievements, limitations, and future work
6. [`REFERENCES.md`](REFERENCES.md) — 15 IEEE references
7. [`APPENDIX.md`](APPENDIX.md) — Pinouts, RF config, dataset schema, and firmware snippets

## Engineering Guides & References

- [`PROBLEM_STATEMENT.md`](PROBLEM_STATEMENT.md) & [`PROBLEM_STATEMENT.docx`](PROBLEM_STATEMENT.docx) — Mathematical problem formulation
- [`PROJECT_KNOWLEDGE_BASE.md`](PROJECT_KNOWLEDGE_BASE.md) — Single-source engineering summary
- [`DATA_COLLECTION_SCENARIOS.md`](DATA_COLLECTION_SCENARIOS.md) — 21-scenario matrix across `A`, `B`, `C`
- [`PROJECT_PIPELINE.md`](PROJECT_PIPELINE.md) — End-to-end build, train, evaluate, and deploy steps
- [`HARDWARE_WIRING_AND_FIRMWARE.md`](HARDWARE_WIRING_AND_FIRMWARE.md) — Wiring diagrams and firmware module layout
- [`FREERTOS_FIRMWARE_ARCHITECTURE.md`](FREERTOS_FIRMWARE_ARCHITECTURE.md) — Dual-core FreeRTOS task scheduling & IPC
- [`HYPERPARAMETER_SELECTION.md`](HYPERPARAMETER_SELECTION.md) — Rationale for window size, optimizer, regularization, and training budget
- [`PAPER_REFERENCE_FULL.md`](PAPER_REFERENCE_FULL.md) — Baseline study notes (`arXiv:2412.01609v1`)
- [`tables/`](tables/) — Auto-generated `booktabs` LaTeX tables (`table_benchmark_models.tex`, `table_hopping_comparison.tex`, `table_pdr_summary.tex`)

## Verified Final Metrics Summary

| Metric | Fixed / Random Baseline | TinyML (`GRU-RNN`) |
| :--- | :---: | :---: |
| **Dataset (`10 x 9` sliding window)** | — | `21,600` TX -> `15,672` valid -> `19,440` samples |
| **Test Accuracy / Loss / MAE** | — | **88.99%** / `0.3097` / `0.1081` |
| **Model Flash / Tensor Arena** | — | `41.03 KB` (`float32`) / `48 KB` SRAM |
| **Total ESP32 Footprint** | — | **37.6% Flash** / **22.7% static SRAM** |
| **Simulation PDR (all scenarios)** | Random: `72.01%` (Hop `68.00%`) | **94.12%** (Hop **10.20%**) |
| **Simulation PDR (3-node `A+B+C`)** | Random: `49.78%` | **86.06%** |
| **Gateway run PDR (6,000 pkts/mode)** | Random: `51.85%` (Hop `67.28%`) | **88.82%** (Hop **24.04%**) |

## Editable Diagrams & Figures

All thesis diagrams are stored in [`../figs/`](../figs/) (39 extracted PNG/JPG figures), editable Draw.io XML files in [`../figs/drawio/`](../figs/drawio/) (16 `.drawio` files including `full_project_diagrams.drawio`), and raw hardware photos in [`../img/`](../img/).

| File | Description |
| :--- | :--- |
| [`01_iot_4_layer_architecture.drawio`](../figs/drawio/01_iot_4_layer_architecture.drawio) | 4-layer IoT architecture |
| [`02_lora_css_modulation.drawio`](../figs/drawio/02_lora_css_modulation.drawio) | LoRa CSS chirp modulation |
| [`03_lorawan_star_architecture.drawio`](../figs/drawio/03_lorawan_star_architecture.drawio) | Multi-channel LoRaWAN star topology |
| [`04_cloud_ai_vs_edge_tinyml.drawio`](../figs/drawio/04_cloud_ai_vs_edge_tinyml.drawio) | Cloud AI vs. Edge TinyML |
| [`05_tinyml_channel_selection.drawio`](../figs/drawio/05_tinyml_channel_selection.drawio) | TinyML channel selection framework |
| [`06_system_block_diagram.drawio`](../figs/drawio/06_system_block_diagram.drawio) | Experimental system block diagram |
| [`07_packet_frame_format.drawio`](../figs/drawio/07_packet_frame_format.drawio) | LoRaWAN frame & payload format |
| [`08_five_tinyml_architectures.drawio`](../figs/drawio/08_five_tinyml_architectures.drawio) | Five TinyML neural architectures |
| [`09_data_processing_pipeline.drawio`](../figs/drawio/09_data_processing_pipeline.drawio) | Data processing & scaling pipeline |
| [`10a_data_collection_map.drawio`](../figs/drawio/10a_data_collection_map.drawio) | Campus data-collection map |
| [`10b_campus_building_layout.drawio`](../figs/drawio/10b_campus_building_layout.drawio) | Building layout diagram |
| [`11_freertos_multitasking_architecture.drawio`](../figs/drawio/11_freertos_multitasking_architecture.drawio) | Dual-core FreeRTOS architecture |
| [`12_esp32_end_node_pinout.drawio`](../figs/drawio/12_esp32_end_node_pinout.drawio) | ESP32 end-node wiring schematic |
| [`13_gateway_cm4_pinout.drawio`](../figs/drawio/13_gateway_cm4_pinout.drawio) | CM4 3-channel gateway schematic |
| [`rf_system_topology.drawio`](../figs/drawio/rf_system_topology.drawio) | RF system topology |
| [`full_project_diagrams.drawio`](../figs/drawio/full_project_diagrams.drawio) | Master multi-page Draw.io file |
