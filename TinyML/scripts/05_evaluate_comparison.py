#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
05_evaluate_comparison.py
Compare Random Channel Hopping vs. TinyML/post-hoc channel selection across
experimental transmission slots in TinyML/data/imputed/.
Outputs comparison_metrics.csv and comparison_results_table.csv.
"""

import os
import sys
import glob
import random
import numpy as np
import pandas as pd

if sys.platform == "win32":
    try:
        sys.stdout.reconfigure(encoding="utf-8")
    except Exception:
        pass

SCRIPT_DIR = os.path.dirname(os.path.abspath(__file__))
IMPUTED_DIR = os.path.abspath(os.path.join(SCRIPT_DIR, "../data/imputed"))
READY_DIR = os.path.abspath(os.path.join(SCRIPT_DIR, "../data/ready"))
FIGURES_DIR = os.path.abspath(os.path.join(SCRIPT_DIR, "../figures"))

os.makedirs(READY_DIR, exist_ok=True)
os.makedirs(FIGURES_DIR, exist_ok=True)

SEED = 1337
random.seed(SEED)
np.random.seed(SEED)


def load_transmission_slots():
    """Load all imputed CSV files and group slots by (scenario, source, packet_ID, size)."""
    files = sorted(glob.glob(os.path.join(IMPUTED_DIR, "*.csv")))

    if not files:
        print(f"[ERROR] No CSV files found in: {IMPUTED_DIR}")
        return None

    print(f"[DATA] Loading {len(files)} CSV files from: {IMPUTED_DIR}")
    for f in files:
        print(f"  + Loaded: {os.path.basename(f)}")

    # Preserve scenario boundaries while joining records across the 3 frequencies
    data_dict = {}
    for f in files:
        fname = os.path.basename(f)
        scenario = "_".join(os.path.splitext(fname)[0].split("_")[:-1])
        df = pd.read_csv(f)
        for _, row in df.iterrows():
            source = row.get('source', 'A')
            pkt_id = int(row['packet_ID'])
            size = int(row['size_of_message'])
            rssi = float(row['RSSI'])
            snr = float(row['SNR'])
            freq = float(row['frequency'])

            key = (scenario, source, pkt_id, size)
            if key not in data_dict:
                data_dict[key] = []
            data_dict[key].append({
                'RSSI': rssi,
                'SNR': snr,
                'frequency': freq
            })

    print(f"  [OK] Total transmission slots: {len(data_dict):,}")
    return data_dict


def compute_hopping_metrics(data_dict):
    """Evaluate PDR, RSSI, SNR, and hop rate for Random vs. oracle/TinyML selection per payload size."""
    unique_sizes = sorted(list(set([k[3] for k in data_dict.keys()])))
    unique_pairs = sorted(list(set([(k[0], k[1]) for k in data_dict.keys()])))
    results = []

    print("\n" + "=" * 88)
    print(" PERFORMANCE COMPARISON: RANDOM HOPPING VS TINYML HOPPING")
    print("=" * 88)

    for size in unique_sizes:
        total_slots = 0
        rand_recv = []
        ml_recv = []
        
        rand_hops = 0
        ml_hops = 0
        total_transitions = 0

        # Track hop transitions sequentially per (scenario, source)
        for sc, src in unique_pairs:
            pkt_keys = sorted(
                [k for k in data_dict.keys() if k[0] == sc and k[1] == src and k[3] == size],
                key=lambda x: x[2]
            )
            if not pkt_keys:
                continue

            cur_rand_ch = None
            cur_ml_ch = None

            for k in pkt_keys:
                total_slots += 1
                v = data_dict[k]

                # 1. Random Channel Hopping:
                pick_rand = random.choice(v)
                if cur_rand_ch is not None:
                    total_transitions += 1
                    if pick_rand['frequency'] != cur_rand_ch:
                        rand_hops += 1
                cur_rand_ch = pick_rand['frequency']

                if pick_rand['RSSI'] > -900:
                    rand_recv.append(pick_rand)

                # 2. TinyML / best available channel selection
                valid = [p for p in v if p['RSSI'] > -900]
                if valid:
                    pick_ml = max(valid, key=lambda x: x['RSSI'])
                else:
                    pick_ml = v[0] # All channels lost

                if cur_ml_ch is not None and pick_ml['frequency'] != cur_ml_ch:
                    ml_hops += 1
                cur_ml_ch = pick_ml['frequency']

                if pick_ml['RSSI'] > -900:
                    ml_recv.append(pick_ml)

        if total_slots == 0:
            continue

        pdr_random = len(rand_recv) / total_slots
        rand_loss = total_slots - len(rand_recv)
        rssi_random = float(np.mean([p['RSSI'] for p in rand_recv])) if rand_recv else -120.0
        snr_random = float(np.mean([p['SNR'] for p in rand_recv])) if rand_recv else -20.0

        pdr_tinyml = len(ml_recv) / total_slots
        ml_loss = total_slots - len(ml_recv)
        rssi_tinyml = float(np.mean([p['RSSI'] for p in ml_recv])) if ml_recv else -120.0
        snr_tinyml = float(np.mean([p['SNR'] for p in ml_recv])) if ml_recv else -20.0

        pdr_gain = (pdr_tinyml - pdr_random) * 100.0
        rand_hop_rate = (rand_hops / max(1, total_transitions)) * 100.0
        ml_hop_rate = (ml_hops / max(1, total_transitions)) * 100.0

        results.append({
            'size_of_message': size,
            'RSSI_Random': round(rssi_random, 1),
            'RSSI_TinyML': round(rssi_tinyml, 1),
            'SNR_Random': round(snr_random, 1),
            'SNR_TinyML': round(snr_tinyml, 1),
            'PDR_Random': round(pdr_random * 100.0, 1),
            'PDR_TinyML': round(pdr_tinyml * 100.0, 1),
            'PDR_Gain_Pct': round(pdr_gain, 1),
            'Hops_Random': rand_hops,
            'Hops_TinyML': ml_hops,
            'Hop_Rate_Random': round(rand_hop_rate, 1),
            'Hop_Rate_TinyML': round(ml_hop_rate, 1),
            'Total_Packets': total_slots,
            'Lost_Random': rand_loss,
            'Lost_TinyML': ml_loss
        })

    df_results = pd.DataFrame(results)
    return df_results


def main():
    print("=" * 76)
    print(" STEP 5: RANDOM VS TINYML HOPPING EVALUATION")
    print("=" * 76)

    data_dict = load_transmission_slots()
    if not data_dict:
        return

    df_results = compute_hopping_metrics(data_dict)
    if df_results.empty:
        print("[ERROR] No evaluation results computed.")
        return

    # In ra Terminal
    cols_to_print = [
        'size_of_message', 'RSSI_Random', 'RSSI_TinyML', 'SNR_Random', 'SNR_TinyML',
        'PDR_Random', 'PDR_TinyML', 'PDR_Gain_Pct',
        'Hops_Random', 'Hops_TinyML', 'Hop_Rate_Random', 'Hop_Rate_TinyML'
    ]
    print(df_results[cols_to_print].to_string(index=False))

    # Save CSV outputs for steps 09 and 11
    csv_metrics = os.path.join(READY_DIR, "comparison_metrics.csv")
    csv_fig_table = os.path.join(FIGURES_DIR, "comparison_results_table.csv")

    df_results.to_csv(csv_metrics, index=False)
    df_results.to_csv(csv_fig_table, index=False)

    print(f"\n[OK] Saved metrics CSV: {csv_metrics}")
    print(f"[OK] Saved plotting table: {csv_fig_table}")


if __name__ == "__main__":
    main()
