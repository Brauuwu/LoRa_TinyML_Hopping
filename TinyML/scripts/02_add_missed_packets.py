#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
02_add_missed_packets.py
Detect missing packet IDs (0..99 per source and payload size) and impute rows with RSSI=-1000, SNR=-1000.
"""

import os
import sys
import pandas as pd

if sys.platform == "win32":
    try:
        sys.stdout.reconfigure(encoding="utf-8")
    except Exception:
        pass

INPUT_DIR = os.path.join(os.path.dirname(__file__), "../data/formattedCSV")
OUTPUT_DIR = os.path.join(os.path.dirname(__file__), "../data/imputed")

os.makedirs(OUTPUT_DIR, exist_ok=True)


def process_file(input_file, output_file):
    df = pd.read_csv(input_file)
    df['packet_ID'] = pd.to_numeric(df['packet_ID'], errors='coerce')
    df = df.dropna(subset=['packet_ID'])
    df['packet_ID'] = df['packet_ID'].astype(int)

    # Filter valid payload tiers and packet ID range
    valid_sizes = [30, 74, 118, 162, 206, 242]
    df = df[(df['size_of_message'].isin(valid_sizes)) & (df['packet_ID'] >= 0) & (df['packet_ID'] < 100)]

    new_rows = []

    # Group by (source, size_of_message) to identify missing IDs
    for (source, size), subset in df.groupby(['source', 'size_of_message']):
        if subset.empty:
            continue

        freq = subset.iloc[0]['frequency']
        all_ids = set(range(0, 100))
        existing_ids = set(subset['packet_ID'])
        missing_ids = all_ids - existing_ids

        for m_id in missing_ids:
            # Reuse timestamp/frequency from a co-transmitting node when available
            match_row = df[(df['packet_ID'] == m_id) & (df['source'] != source)]

            if not match_row.empty:
                time_slot = match_row.iloc[0]['time_slot']
                frequency = match_row.iloc[0]['frequency']
            else:
                time_slot = None
                frequency = freq

            new_rows.append({
                'time_slot': time_slot,
                'source': source,
                'packet_ID': m_id,
                'size_of_message': size,
                'RSSI': -1000,
                'SNR': -1000,
                'frequency': frequency
            })

    if new_rows:
        df = pd.concat([df, pd.DataFrame(new_rows)], ignore_index=True)

    df = df.sort_values(by=['source', 'size_of_message', 'packet_ID']).reset_index(drop=True)
    df['frequency'] = df['frequency'].round(3)
    df.to_csv(output_file, index=False, float_format='%.3f')
    print(f"[OK] Imputed {len(new_rows)} missing packets -> {os.path.basename(output_file)} ({len(df)} rows)")


def main():
    print("=== STEP 2: DETECT AND IMPUTE MISSING PACKETS ===")
    if not os.path.exists(INPUT_DIR):
        print(f"[ERROR] Missing directory {INPUT_DIR}. Run 01_data_parser.py first.")
        return

    files = [f for f in os.listdir(INPUT_DIR) if f.endswith(".csv")]
    if not files:
        print("[WARN] No CSV files found in input directory.")
        return

    for filename in files:
        in_path = os.path.join(INPUT_DIR, filename)
        out_path = os.path.join(OUTPUT_DIR, filename)
        process_file(in_path, out_path)


if __name__ == "__main__":
    main()
