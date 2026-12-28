# TinyML Hyperparameter Selection Rationale

All five architectures in [`TinyML/scripts/04_train_model.py`](../TinyML/scripts/04_train_model.py) and [`LoRa_TinyML_Pipeline.ipynb`](../TinyML/LoRa_TinyML_Pipeline.ipynb) share identical training hyperparameters for a fair comparison.

## Final Shared Configuration

| Hyperparameter | Value | Rationale |
| :--- | :--- | :--- |
| Sliding window `T` | `10` steps | At `3000 ms + 0..500 ms` jitter (~`3.25 s`/pkt), 10 steps cover ~`30-35 s` of link history, enough for rolling loss and delta trends while occupying only `360 B` SRAM. |
| Features per step `F` | `9` features | `is_loss, rssi, snr, payload_size, rolling_loss_10, consec_losses, delta_rssi, delta_snr, current_channel` (`90` floats flat). |
| Train / Val / Test split | `60% / 20% / 20%` | `11,664 / 3,888 / 3,888` samples from `19,440` total (`SEED = 1337`). |
| Optimizer & learning rate | `Adam (lr = 0.002)` | Stable convergence on standardized `10 x 9` sequences without exploding gradients in `GRU(16)`. |
| Batch size | `16` | Balances gradient stability with smooth regularization on compact models (`878-2,659` params). |
| Max epochs | `500` | Large upper bound so all architectures reach convergence naturally. |
| Early stopping | `patience = 30` | Monitors `val_loss` with `restore_best_weights = True` to prevent overfitting. |
| Regularization | `L2 = 2e-4`, `Dropout = 0.15` | Controls overfitting given `71.65%` Stay / `28.35%` Hop class ratio. |
| Model capacity | `16-32` units/filters | Keeps total parameters under `2,700` so models fit comfortably inside ESP32 Flash and static SRAM. |
| `GRU(unroll=True)` | Static unroll | Required for clean TensorFlow Lite Micro conversion without dynamic `TensorList` ops. |
| Quantization / Distillation | Skipped (`float32`) | ESP32 LX6 includes a single-precision hardware FPU; `41.03 KB` FlatBuffer leaves >62% Flash free with zero quantization accuracy drop. |

## Why `StandardScaler` Parameters Are Exported to `model.h`

Input features span very different numeric ranges (`is_loss` in `{0, 1}`, `rssi` in `[-120, -20]`, `payload_size` in `[30, 242]`). Fitting `StandardScaler` on the dataset and exporting `SCALER_MEAN[9]` and `SCALER_SCALE[9]` into `model.h` ensures identical preprocessing between Python training and ESP32 C++ inference.
