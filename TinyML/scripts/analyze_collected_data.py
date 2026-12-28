#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
analyze_collected_data.py
Summarize Gateway CSV logs across nodes, frequencies, payload tiers, and contention scenarios.
"""

import os
import glob
import sys
import pandas as pd
import numpy as np

if sys.platform == "win32":
    try:
        sys.stdout.reconfigure(encoding="utf-8")
    except Exception:
        pass

BASE_DIR = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
CSV_DIR = os.path.join(os.path.dirname(BASE_DIR), "GatewayCode", "csv")
LOG_DIR = os.path.join(os.path.dirname(BASE_DIR), "GatewayCode", "logs")

def analyze():
    csv_files = sorted(glob.glob(os.path.join(CSV_DIR, "*.csv")))
    if not csv_files:
        print(f"[ERROR] No CSV files found in {CSV_DIR}")
        return

    all_dfs = []
    file_summaries = []

    for fpath in csv_files:
        fname = os.path.basename(fpath)
        name_no_ext = os.path.splitext(fname)[0]
        parts = name_no_ext.split("_")
        freq_str = parts[-1]
        freq = float(freq_str[:3] + "." + freq_str[3:]) if len(freq_str) == 6 else float(freq_str)
        scenario = "_".join(parts[:-1])

        try:
            df = pd.read_csv(fpath)
        except Exception as e:
            print(f"[WARN] Failed to read {fname}: {e}")
            continue

        df["file"] = fname
        df["scenario"] = scenario
        all_dfs.append(df)

        # Standard scenario expectation: 6 payload sizes x 100 packets = 600 packets per node
        scenario_nodes = scenario.split("_")
        for src, grp in df.groupby("source"):
            if src not in scenario_nodes:
                continue  # Skip stray packets outside scenario
            # Keep valid payload sizes and IDs
            valid_grp = grp[(grp["size_of_message"].isin([30, 74, 118, 162, 206, 242])) & (grp["packet_ID"] < 100)]
            received = len(valid_grp)
            expected = 600  # 6 sizes * 100 packets
            lost = max(0, expected - received)
            pdr = (received / expected * 100.0)

            file_summaries.append({
                "file": fname,
                "scenario": scenario,
                "frequency": freq,
                "source": src,
                "expected": expected,
                "received": received,
                "lost": lost,
                "pdr": pdr,
                "rssi_mean": valid_grp["RSSI"].mean(),
                "rssi_min": valid_grp["RSSI"].min(),
                "rssi_max": valid_grp["RSSI"].max(),
                "rssi_std": valid_grp["RSSI"].std() if len(valid_grp) > 1 else 0.0,
                "snr_mean": valid_grp["SNR"].mean(),
                "snr_min": valid_grp["SNR"].min(),
                "snr_max": valid_grp["SNR"].max(),
                "snr_std": valid_grp["SNR"].std() if len(valid_grp) > 1 else 0.0,
            })

    full_df = pd.concat(all_dfs, ignore_index=True)
    sum_df = pd.DataFrame(file_summaries)

    print("=" * 80)
    print("                COLLECTED GATEWAY DATASET ANALYSIS REPORT                       ")
    print("=" * 80)

    # 1. Overview
    print("\n[1] DATASET OVERVIEW")
    print(f"  - Scenario CSV files : {len(csv_files)}")
    print(f"  - Valid packets RX   : {len(full_df):,}")
    print(f"  - Channels (MHz)     : {sorted(full_df['frequency'].unique())}")
    print(f"  - Participating nodes: {sorted(full_df['source'].unique())}")
    print("  - Payload size distribution:")
    for sz, count in full_df["size_of_message"].value_counts().items():
        print(f"      + {sz} bytes: {count:,} pkts ({count/len(full_df)*100:.1f}%)")

    # 2. Per-node breakdown
    print("\n[2] PER-NODE BREAKDOWN")
    print(f"{'Node':<6} | {'Packets RX':<12} | {'Share':<8} | {'Mean RSSI':<16} | {'Mean SNR':<16}")
    print("-" * 68)
    for src in sorted(full_df["source"].unique()):
        sub = full_df[full_df["source"] == src]
        cnt = len(sub)
        pct = cnt / len(full_df) * 100
        r_mean = sub["RSSI"].mean()
        r_std = sub["RSSI"].std()
        s_mean = sub["SNR"].mean()
        s_std = sub["SNR"].std()
        print(f"Node {src:<2} | {cnt:<12,} | {pct:<7.1f}% | {r_mean:6.2f} ± {r_std:4.2f} dBm  | {s_mean:5.2f} ± {s_std:4.2f} dB")

    # 3. Per-frequency breakdown
    print("\n[3] PER-FREQUENCY BREAKDOWN")
    print(f"{'Freq (MHz)':<14} | {'Packets RX':<12} | {'Share':<8} | {'Mean RSSI':<16} | {'Mean SNR':<16}")
    print("-" * 72)
    for fq in sorted(full_df["frequency"].unique()):
        sub = full_df[full_df["frequency"] == fq]
        cnt = len(sub)
        pct = cnt / len(full_df) * 100
        r_mean = sub["RSSI"].mean()
        r_std = sub["RSSI"].std()
        s_mean = sub["SNR"].mean()
        s_std = sub["SNR"].std()
        print(f"{fq:<14.3f} | {cnt:<12,} | {pct:<7.1f}% | {r_mean:6.2f} ± {r_std:4.2f} dBm  | {s_mean:5.2f} ± {s_std:4.2f} dB")

    # 4. Contention and packet loss by scenario
    print("\n[4] CONTENTION & PDR BY SCENARIO TYPE")
    def get_group_type(sc):
        nodes = sc.split("_")
        if len(nodes) == 1:
            return "1_Single_Node (No contention)"
        elif len(nodes) == 2:
            return "2_Two_Nodes (2-way contention)"
        elif len(nodes) == 3:
            return "3_Three_Nodes (3-way contention)"
        return "Other"

    sum_df["group_type"] = sum_df["scenario"].apply(get_group_type)

    for gtype, grp in sum_df.groupby("group_type"):
        total_exp = grp["expected"].sum()
        total_rec = grp["received"].sum()
        total_lost = grp["lost"].sum()
        avg_pdr = (total_rec / total_exp * 100) if total_exp > 0 else 0
        print(f"\n  > Scenario: {gtype}")
        print(f"      - Expected packets : {total_exp:,}")
        print(f"      - Received packets : {total_rec:,}")
        print(f"      - Lost packets     : {total_lost:,}")
        print(f"      - Average PDR      : {avg_pdr:.2f}% (Loss: {100 - avg_pdr:.2f}%)")

    # 5. Per-file summary
    print("\n[5] PER-FILE SUMMARY (21 FILES)")
    print(f"{'File':<18} | {'Node':<4} | {'Expected':<15} | {'Received':<16} | {'Lost':<6} | {'PDR (%)':<8} | {'RSSI (dBm)':<11} | {'SNR (dB)':<9}")
    print("-" * 98)
    for _, row in sum_df.sort_values(by=["scenario", "frequency", "source"]).iterrows():
        print(f"{row['file']:<18} | {row['source']:<4} | {row['expected']:<15} | {row['received']:<16} | {row['lost']:<6} | {row['pdr']:<7.1f}% | {row['rssi_mean']:<11.1f} | {row['snr_mean']:<9.1f}")

    print("\n" + "=" * 80)

if __name__ == "__main__":
    analyze()
