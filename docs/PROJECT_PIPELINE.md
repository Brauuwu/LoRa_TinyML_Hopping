# Project Pipeline (End-to-End Execution)

This guide traces the six-stage pipeline from hardware bring-up to closed-loop deployment.

## Stage 1: RF Link Verification
- Flash `MCUCode/LoRaEN_CommTest` onto an ESP32 end-node.
- Run `make test && sudo ./test_comm` on the Raspberry Pi CM4 gateway (`GatewayCode/`).
- Confirm packets decode cleanly across `433.175`, `433.375`, and `433.575 MHz` with valid LoRaWAN MIC and expected RSSI/SNR.

## Stage 2: Multi-Scenario Data Collection
- Flash `MCUCode/LoRaEN_DataCollection` onto Nodes `A`, `B`, and `C` (setting `NODE_ID` in `include/config.h`).
- Start `sudo ./lora_gw_3ch` in `GatewayCode/` (optional Nginx proxy via `sudo ./setup_webserver.sh`).
- Run all 21 scenarios (`7` node combinations x `3` channels, `600` packets/node per session across `30, 74, 118, 162, 206, 242 B`).
- Raw logs land in `GatewayCode/csv/` and `GatewayCode/logs/`.

## Stage 3: Dataset Preprocessing (`TinyML/scripts/`)
```bash
cd TinyML
python scripts/01_data_parser.py
python scripts/02_add_missed_packets.py
python scripts/03_generate_dataset.py
```
Outputs:
- `data/parsed/` (1-to-1 CSV normalization, `15,672` valid packets)
- `data/imputed/` (missing `packet_ID` filled with `-1000` penalty)
- `data/MLData/{A,B,C}/`, `data/MLdataready/{A,B,C,ABC}/`
- `data/ready/dataset_ready.csv` (`19,440` samples x `90` features)

## Stage 4: Model Training & C Header Export
```bash
python scripts/04_train_model.py
```
- Trains `FCNN`, `1D-CNN`, `Separable 1D-CNN`, `ResNet-1D`, and `GRU-RNN` (`Adam lr=0.002`, `batch=16`, `max 500 epochs`, `EarlyStopping patience=30`, `L2=2e-4`, `Dropout=0.15`).
- Exports `.keras`, `.h5`, `.weights.h5`, and `float32` `.tflite` FlatBuffers to `TinyML/models/`.
- Emits `TinyML/models/model.h` (`GRU-RNN`, `42,016 B` binary, `SCALER_MEAN/SCALE[9]`) and syncs it to `MCUCode/LoRaEN_TinyMLHopping/src/model.h`.

## Stage 5: Evaluation, Charts & LaTeX Tables
```bash
python scripts/05_evaluate_comparison.py
python scripts/06_benchmark_models.py
python scripts/07_evaluate_best_model.py
python scripts/08_pdr_calculation.py
python scripts/09_plot_hopping_comparison.py
python scripts/10_plot_model_sizes.py
python scripts/11_export_latex_tables.py
```
Optional supplementary scripts: `analyze_collected_data.py`, `plot_rssi_snr_density.py`, `plot_gateway_vs_simulation.py`, `plot_compact_comparison.py`, `plot_esp32_field_results.py`, `generate_drawio_diagrams.py`.

## Stage 6: Closed-Loop Deployment
- Configure `NODE_ID` and `DEFAULT_HOPPING_MODE` (`2` = TinyML, `1` = Random, `0` = Fixed) in `MCUCode/LoRaEN_TinyMLHopping/include/config.h` and flash via PlatformIO.
- Build and run `GatewayTinyMLHopping`:
  ```bash
  cd GatewayTinyMLHopping
  make clean && make
  sudo ./lora_gw_tinyml
  ```
- Control sessions, payload sizes, and hopping modes from `http://<CM4_IP>/`.
