#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
03_generate_dataset.py
Build ML datasets from imputed CSV logs:
  1. data/MLData/{A,B,C}/          - Per-node, per-channel files with CH1/CH2/CH3 availability flags.
  2. data/MLdataready/{A,B,C,ABC}/ - Aggregated per-channel datasets.
  3. data/ready/dataset_ready.csv  - Cross-channel sliding-window dataset (10 steps x 9 features = 90 inputs).
"""

import os
import sys
import numpy as np
import pandas as pd

if sys.platform == "win32":
    try:
        sys.stdout.reconfigure(encoding="utf-8")
    except Exception:
        pass

SCRIPT_DIR = os.path.dirname(os.path.abspath(__file__))
INPUT_DIR = os.path.join(SCRIPT_DIR, "../data/imputed")
FORMATTED_DIR = os.path.join(SCRIPT_DIR, "../data/formattedCSV")
MLDATA_DIR = os.path.join(SCRIPT_DIR, "../data/MLData")
MLDATAREADY_DIR = os.path.join(SCRIPT_DIR, "../data/MLdataready")
READY_DIR = os.path.join(SCRIPT_DIR, "../data/ready")

# Create output directories
for d in [MLDATA_DIR, MLDATAREADY_DIR, READY_DIR]:
    os.makedirs(d, exist_ok=True)

for node in ['A', 'B', 'C']:
    os.makedirs(os.path.join(MLDATA_DIR, node), exist_ok=True)
    os.makedirs(os.path.join(MLDATAREADY_DIR, node), exist_ok=True)
os.makedirs(os.path.join(MLDATAREADY_DIR, "ABC"), exist_ok=True)

# 3-channel 433 MHz frequency configuration
CHANNELS_433 = [("433_175", 433.175), ("433_375", 433.375), ("433_575", 433.575)]

WINDOW_SIZE = 10


def detect_channel_config(df):
    return CHANNELS_433


def assign_channel_flags(df, channels_cfg):
    """Assign CH1, CH2, CH3 occupancy flags (0 = OK, 1 = occupied/lost)."""
    f1, f2, f3 = channels_cfg[0][1], channels_cfg[1][1], channels_cfg[2][1]

    def _get_flags(row):
        f = row['frequency']
        is_loss = (row['RSSI'] <= -900)
        c1 = 0 if (abs(f - f1) < 0.1 and not is_loss) else 1
        c2 = 0 if (abs(f - f2) < 0.1 and not is_loss) else 1
        c3 = 0 if (abs(f - f3) < 0.1 and not is_loss) else 1
        return pd.Series([c1, c2, c3], index=['CH1', 'CH2', 'CH3'])

    flags = df.apply(_get_flags, axis=1)
    return pd.concat([df, flags], axis=1)


def generate_mldata_and_ready(files, channels_cfg):
    """Generate MLData/{A,B,C}/ and MLdataready/{A,B,C,ABC}/."""
    headers = ['packet_ID', 'source', 'CH1', 'CH2', 'CH3', 'size_of_message', 'RSSI', 'SNR', 'frequency']
    all_rows = []

    # Step 1: Split per node into MLData
    print(" [1/3] Splitting per-node records into data/MLData/{A, B, C}...")
    for filename in files:
        in_path = os.path.join(INPUT_DIR, filename)
        stem = os.path.splitext(filename)[0]

        try:
            df = pd.read_csv(in_path)
            df['packet_ID'] = pd.to_numeric(df['packet_ID'], errors='coerce').astype(int)
            df['size_of_message'] = pd.to_numeric(df['size_of_message'], errors='coerce').astype(int)
            df['RSSI'] = pd.to_numeric(df['RSSI'], errors='coerce').astype(int)
            df['SNR'] = pd.to_numeric(df['SNR'], errors='coerce').astype(float)
            df['frequency'] = pd.to_numeric(df['frequency'], errors='coerce').astype(float).round(3)
        except Exception:
            continue

        df_flagged = assign_channel_flags(df, channels_cfg)
        all_rows.append(df_flagged)

        # Split by node and frequency channel
        for node in ['A', 'B', 'C']:
            node_sub = df_flagged[df_flagged['source'] == node]
            if node_sub.empty:
                continue
            for ch_name, ch_freq in channels_cfg:
                node_ch_sub = node_sub[abs(node_sub['frequency'] - ch_freq) < 0.1]
                if not node_ch_sub.empty:
                    fname_out = f"{stem}_{node}.csv" if ch_name in stem else f"{stem}_{ch_name}_{node}.csv"
                    out_mldata = os.path.join(MLDATA_DIR, node, fname_out)
                    node_ch_sub[headers].to_csv(out_mldata, index=False)

    if not all_rows:
        return None

    combined_df = pd.concat(all_rows, ignore_index=True)

    # Step 2: Aggregate by frequency channel into MLdataready
    print(" [2/3] Aggregating by channel into data/MLdataready/{A, B, C, ABC}...")
    ready_headers = ['packet_ID', 'CH1', 'CH2', 'CH3', 'size_of_message', 'RSSI', 'SNR', 'frequency']
    for ch_name, ch_freq in channels_cfg:
        # Select rows on this channel
        ch_mask = (abs(combined_df['frequency'] - ch_freq) < 0.1)
        ch_df = combined_df[ch_mask]

        # Export per node
        for node in ['A', 'B', 'C']:
            node_ch = ch_df[ch_df['source'] == node]
            out_node_ch = os.path.join(MLDATAREADY_DIR, node, f"{ch_name}.csv")
            if not node_ch.empty:
                node_ch[ready_headers].to_csv(out_node_ch, index=False)
            else:
                pd.DataFrame(columns=ready_headers).to_csv(out_node_ch, index=False)

        # Export combined ABC view
        out_abc = os.path.join(MLDATAREADY_DIR, "ABC", f"{ch_name}.csv")
        if not ch_df.empty:
            ch_df[ready_headers].to_csv(out_abc, index=False)
            print(f"       + Channel {ch_name} ({ch_freq} MHz): {len(ch_df)} rows -> MLdataready/ABC/{ch_name}.csv")

    return combined_df


def build_sliding_window_dataset(files, target_dir, channels_cfg):
    """
    Build cross-channel sliding-window dataset (10 steps x 9 features = 90 inputs).
    Features per step: is_loss, rssi (-120 on loss), snr (-20 on loss), payload_size,
      rolling_loss_10, consecutive_losses, delta_rssi, delta_snr, current_channel.
    Target label at t+1: stay on cur_ch if received, else argmax_{c != cur_ch} (RSSI_c + SNR_c),
      using -1000 score penalty for lost packets.
    """
    print(" [3/3] Building cross-channel sliding-window dataset...")
    
    # Extract scenario names from file prefixes
    scenarios_set = set()
    for f in files:
        parts = os.path.splitext(f)[0].split('_')
        sc_name = "_".join(parts[:-1]) if len(parts) > 1 else parts[0]
        scenarios_set.add(sc_name)
    scenarios = sorted(list(scenarios_set))

    freq_tags = [c[0].replace("_", "") for c in channels_cfg]
    samples = []

    for sc in scenarios:
        f_paths = [os.path.join(target_dir, f"{sc}_{ft}.csv") for ft in freq_tags]
        if not all(os.path.exists(p) for p in f_paths):
            continue

        dfs = [pd.read_csv(p) for p in f_paths]
        df0 = dfs[0]

        for (src, sz), grp0 in df0.groupby(['source', 'size_of_message']):
            grp0 = grp0.sort_values('packet_ID').set_index('packet_ID')
            grp1 = dfs[1][(dfs[1]['source'] == src) & (dfs[1]['size_of_message'] == sz)].sort_values('packet_ID').set_index('packet_ID')
            grp2 = dfs[2][(dfs[2]['source'] == src) & (dfs[2]['size_of_message'] == sz)].sort_values('packet_ID').set_index('packet_ID')

            common_pids = sorted(list(grp0.index.intersection(grp1.index).intersection(grp2.index)))
            if len(common_pids) <= WINDOW_SIZE:
                continue

            dfs_ch = [grp0.loc[common_pids], grp1.loc[common_pids], grp2.loc[common_pids]]

            for cur_ch in range(3):
                cur_df = dfs_ch[cur_ch]
                is_loss_arr = (cur_df['RSSI'] <= -900).astype(float).values
                rssi_arr = np.where(cur_df['RSSI'] <= -900, -120.0, cur_df['RSSI'].astype(float).values)
                snr_arr = np.where(cur_df['SNR'] <= -900, -20.0, cur_df['SNR'].astype(float).values)
                sz_arr = cur_df['size_of_message'].astype(float).values

                rolling_loss = pd.Series(is_loss_arr).rolling(window=WINDOW_SIZE, min_periods=1).mean().values
                consec_losses = np.zeros(len(common_pids))
                count = 0
                for idx, l in enumerate(is_loss_arr):
                    count = count + 1 if l == 1.0 else 0
                    consec_losses[idx] = count

                delta_rssi = np.diff(rssi_arr, prepend=rssi_arr[0])
                delta_snr = np.diff(snr_arr, prepend=snr_arr[0])

                for i in range(len(common_pids) - WINDOW_SIZE):
                    features = []
                    for k in range(i, i + WINDOW_SIZE):
                        features.extend([
                            is_loss_arr[k],
                            rssi_arr[k],
                            snr_arr[k],
                            sz_arr[k],
                            rolling_loss[k],
                            consec_losses[k],
                            delta_rssi[k],
                            delta_snr[k],
                            float(cur_ch)
                        ])

                    target_pid = common_pids[i + WINDOW_SIZE]
                    cur_loss = (dfs_ch[cur_ch].loc[target_pid, 'RSSI'] <= -900)

                    if not cur_loss:
                        target = cur_ch
                    else:
                        alt_channels = [c for c in range(3) if c != cur_ch]
                        scores = []
                        for c in alt_channels:
                            r_c = dfs_ch[c].loc[target_pid, 'RSSI']
                            s_c = dfs_ch[c].loc[target_pid, 'SNR']
                            score = -1000.0 if r_c <= -900 else (r_c + s_c)
                            scores.append(score)

                        best_alt_idx = int(np.argmax(scores))
                        target = alt_channels[best_alt_idx]

                    s_dict = {f"feat_{idx}": val for idx, val in enumerate(features)}
                    s_dict['target_channel'] = target
                    s_dict['current_channel'] = cur_ch
                    s_dict['source'] = src
                    s_dict['size_of_message'] = sz
                    samples.append(s_dict)

    dataset_df = pd.DataFrame(samples)
    out_file = os.path.join(READY_DIR, "dataset_ready.csv")
    dataset_df.to_csv(out_file, index=False)
    print(f"       + Saved dataset_ready.csv: {len(dataset_df)} samples ({WINDOW_SIZE * 9} features: 10x9)")
    print(f"       + Target distribution: CH0={sum(dataset_df['target_channel']==0)}, CH1={sum(dataset_df['target_channel']==1)}, CH2={sum(dataset_df['target_channel']==2)}")
    stay_pct = (dataset_df['target_channel'] == dataset_df['current_channel']).mean() * 100
    print(f"       + Stay ratio: {stay_pct:.1f}% | Hop ratio: {100 - stay_pct:.1f}%")
    return dataset_df


def main():
    print("=" * 74)
    print(" STEP 3: BUILD ML DATASETS (MLData, MLdataready, dataset_ready.csv)")
    print("=" * 74)

    target_dir = INPUT_DIR if (os.path.exists(INPUT_DIR) and os.listdir(INPUT_DIR)) else FORMATTED_DIR
    if not os.path.exists(target_dir):
        print(f"[ERROR] Source directory {target_dir} does not exist.")
        return

    files = [f for f in sorted(os.listdir(target_dir)) if f.endswith(".csv")]
    if not files:
        print(f"[INFO] No CSV files found in: {target_dir}")
        print("       Run 01_data_parser.py and 02_add_missed_packets.py first.")
        return

    # Detect channel config
    sample_p = os.path.join(target_dir, files[0])
    sample_df = pd.read_csv(sample_p)
    channels_cfg = detect_channel_config(sample_df)

    print(f" [+] Source directory (imputed) : {target_dir} ({len(files)} files)")
    print(f" [+] Channels                   : {[c[0] for c in channels_cfg]}")
    print(f" [+] Per-node directory         : {MLDATA_DIR}")
    print(f" [+] Per-channel directory      : {MLDATAREADY_DIR}")
    print(f" [+] Training-ready directory   : {READY_DIR}")
    print("-" * 74)

    combined_df = generate_mldata_and_ready(files, channels_cfg)
    if files:
        build_sliding_window_dataset(files, target_dir, channels_cfg)

    print("-" * 74)
    print("[DONE] Generated MLData, MLdataready, and dataset_ready.csv.")
    print("=" * 74)


if __name__ == "__main__":
    main()
