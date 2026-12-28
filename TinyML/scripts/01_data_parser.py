#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
01_data_parser.py
Parse and normalize Gateway log files into standardized CSV files (1-to-1 mapping).

Supported formats:
  1. Gateway text logs:
     "11:45:51.918 -> A0*152087041786616005564650518 size_of_message 30 RSSI -88 SNR 10 Frequency 433.175"
  2. Pipe-delimited Gateway console logs.
  3. Raw CSV logs (normalizes column names and types).

Usage:
  python 01_data_parser.py [input_dir] [output_dir]
"""

import os
import re
import sys
import pandas as pd

if sys.platform == "win32":
    try:
        sys.stdout.reconfigure(encoding="utf-8")
    except Exception:
        pass

# Regex patterns for log formats
# Format: "11:45:51.918 -> A0*... size_of_message 30 RSSI -88 SNR 10 Frequency 433.175"
PATTERN_TEXT_LOG = re.compile(
    r"(?P<time_slot>\d{2}:\d{2}:\d{2}[.:]\d{3})\s*->\s*"
    r"(?P<source>[A-Za-z])(?P<packet_ID>\d+)(?:[* ].*?)?"
    r"\s+size_of_message\s+(?P<size_of_message>\d+)\s+"
    r"RSSI\s+(?P<RSSI>-?\d+)\s+"
    r"SNR\s+(?P<SNR>-?\d+(?:\.\d+)?)\s+"
    r"Frequency\s+(?P<frequency>\d+(?:\.\d+)?)",
    re.IGNORECASE
)

# Fallback regex for text packets with noisy characters around packet_ID
PATTERN_TEXT_LOG_FALLBACK = re.compile(
    r"(?P<time_slot>\d{2}:\d{2}:\d{2}[.:]\d{3})\s*->\s*"
    r"(?P<source>[A-Za-z])(?P<packet_ID>\d*).*?"
    r"\s+size_of_message\s+(?P<size_of_message>\d+)\s+"
    r"RSSI\s+(?P<RSSI>-?\d+)\s+"
    r"SNR\s+(?P<SNR>-?\d+(?:\.\d+)?)\s+"
    r"Frequency\s+(?P<frequency>\d+(?:\.\d+)?)",
    re.IGNORECASE
)

# Pipe-delimited console log (main_gw.cpp format)
# " 12:00:00.123 |  433.175 |   A  |      0 |   30 |        -75 |     9.0"
PATTERN_PIPE_GW = re.compile(
    r"(?P<time_slot>\d{2}:\d{2}:\d{2}[.:]\d{3})\s*\|\s*"
    r"(?P<frequency>\d{3}\.\d{3})\s*\|\s*"
    r"(?P<source>[A-Za-z])\s*\|\s*"
    r"(?P<packet_ID>\d+)\s*\|\s*"
    r"(?P<size_of_message>\d+)\s*(?:B)?\s*\|\s*"
    r"(?P<RSSI>-?\d+)\s*\|\s*"
    r"(?P<SNR>-?\d+(?:\.\d+)?)"
)

# Alternate pipe format with trailing frequency
# " 12:00:00.123 | A    | 0      |   30 B |  -75 |   9.0 | 433.175"
PATTERN_PIPE_ALT = re.compile(
    r"(?P<time_slot>\d{2}:\d{2}:\d{2}[.:]\d{3})\s*\|\s*"
    r"(?P<source>[A-Za-z])\s*\|\s*"
    r"(?P<packet_ID>\d+)\s*\|\s*"
    r"(?P<size_of_message>\d+)\s*(?:B)?\s*\|\s*"
    r"(?P<RSSI>-?\d+)\s*\|\s*"
    r"(?P<SNR>-?\d+(?:\.\d+)?)\s*\|\s*"
    r"(?P<frequency>\d{3}\.\d{3})"
)

REQUIRED_COLUMNS = ['time_slot', 'source', 'packet_ID', 'size_of_message', 'RSSI', 'SNR', 'frequency']


def parse_single_file(input_path: str, output_path: str) -> int:
    """Parse a single .txt/.log/.csv file to CSV and return the valid packet count."""
    ext = os.path.splitext(input_path)[1].lower()

    # Normalize existing CSV input
    if ext == ".csv":
        try:
            df_csv = pd.read_csv(input_path)
            df_csv.columns = [c.strip() for c in df_csv.columns]
            needed = ['source', 'packet_ID', 'size_of_message', 'RSSI', 'SNR', 'frequency']
            if all(col in df_csv.columns for col in needed):
                df_csv['source'] = df_csv['source'].astype(str).str.strip().str.upper()
                df_csv['packet_ID'] = pd.to_numeric(df_csv['packet_ID'], errors='coerce').astype(int)
                df_csv['size_of_message'] = pd.to_numeric(df_csv['size_of_message'], errors='coerce').astype(int)
                df_csv['RSSI'] = pd.to_numeric(df_csv['RSSI'], errors='coerce').astype(int)
                df_csv['SNR'] = pd.to_numeric(df_csv['SNR'], errors='coerce').astype(float)
                df_csv['frequency'] = pd.to_numeric(df_csv['frequency'], errors='coerce').astype(float).round(3)
                if 'time_slot' not in df_csv.columns:
                    df_csv['time_slot'] = '00:00:00.000'
                df_csv = df_csv[REQUIRED_COLUMNS]
                df_csv.to_csv(output_path, index=False, float_format='%.3f')
                return len(df_csv)
        except Exception:
            pass  # Fall back to text regex parsing

    # Parse text log line-by-line
    data = []
    with open(input_path, "r", encoding="utf-8", errors="ignore") as f:
        for line in f:
            line_str = line.strip()
            # Skip separator, header, and empty lines
            if not line_str or line_str.startswith("---") or line_str.startswith("===") or "Time" in line_str:
                continue

            match = PATTERN_TEXT_LOG.search(line_str)
            if not match:
                match = PATTERN_TEXT_LOG_FALLBACK.search(line_str)
            if not match:
                match = PATTERN_PIPE_GW.search(line_str)
            if not match:
                match = PATTERN_PIPE_ALT.search(line_str)

            if match:
                d = match.groupdict()
                try:
                    d["source"] = d["source"].upper()
                    raw_pid = d.get("packet_ID", "")
                    d["packet_ID"] = int(raw_pid) if raw_pid and str(raw_pid).isdigit() else 0
                    d["size_of_message"] = int(d["size_of_message"])
                    d["RSSI"] = int(d["RSSI"])
                    d["SNR"] = float(d["SNR"])
                    d["frequency"] = round(float(d["frequency"]), 3)
                    data.append(d)
                except (ValueError, TypeError):
                    continue

    if data:
        df = pd.DataFrame(data)[REQUIRED_COLUMNS]
        df['frequency'] = df['frequency'].round(3)
        df.to_csv(output_path, index=False, float_format='%.3f')
        return len(df)

    return 0


def resolve_directories(input_arg=None, output_arg=None):
    """Resolve input and output directories from CLI args or repository layout."""
    script_dir = os.path.dirname(os.path.abspath(__file__))

    # Resolve input directory
    if input_arg:
        input_dir = os.path.abspath(input_arg)
    else:
        candidates = [
            os.path.join(script_dir, "logs"),
            os.path.join(os.getcwd(), "TinyML/data/logs"),
            os.path.join(os.getcwd(), "data/logs"),
            os.path.join(os.getcwd(), "logs"),
        ]
        input_dir = candidates[0]
        for c in candidates:
            if os.path.exists(c):
                files = [f for f in os.listdir(c) if f.lower().endswith(('.txt', '.log', '.csv'))]
                if files:
                    input_dir = c
                    break

    # Resolve output directory
    if output_arg:
        output_dir = os.path.abspath(output_arg)
    else:
        parent = os.path.dirname(input_dir)
        if os.path.basename(input_dir) == "logs" and os.path.basename(parent) == "data":
            output_dir = os.path.join(parent, "parsed")
        elif os.path.basename(input_dir) == "logs":
            output_dir = os.path.join(parent, "csv")
        else:
            output_dir = os.path.join(script_dir, "../data/formattedCSV")

    return input_dir, output_dir


def main():
    print("=" * 72)
    print(" STEP 1: PARSE AND NORMALIZE GATEWAY LOGS (1 LOG -> 1 CSV)")
    print("=" * 72)

    in_arg = sys.argv[1] if len(sys.argv) > 1 else None
    out_arg = sys.argv[2] if len(sys.argv) > 2 else None

    input_dir, output_dir = resolve_directories(in_arg, out_arg)

    print(f" [+] Input directory  (.txt/.log/.csv): {input_dir}")
    print(f" [+] Output directory (.csv)          : {output_dir}")
    print("-" * 72)

    if not os.path.exists(input_dir):
        os.makedirs(input_dir, exist_ok=True)
        print(f"[INFO] Created missing input directory: {input_dir}")
        print("[INFO] Copy Gateway log files (.txt, .log) into the directory above and re-run.")
        return

    os.makedirs(output_dir, exist_ok=True)

    files = [f for f in sorted(os.listdir(input_dir)) if f.lower().endswith((".txt", ".log", ".csv"))]

    if not files:
        print(f"[INFO] No log files (.txt, .log, .csv) found in: {input_dir}")
        print("[INFO] Copy Gateway log files into the directory above.")
        return

    total_parsed_files = 0
    total_records = 0

    for filename in files:
        in_file = os.path.join(input_dir, filename)
        stem = os.path.splitext(filename)[0]
        out_file = os.path.join(output_dir, f"{stem}.csv")

        count = parse_single_file(in_file, out_file)
        if count > 0:
            total_parsed_files += 1
            total_records += count
            print(f"  [OK] Converted: {filename} -> {os.path.basename(out_file)} ({count} packets)")
        else:
            print(f"  [WARN] Skipped file with no valid records: {filename}")

    print("-" * 72)
    print(f"[DONE] Processed: {total_parsed_files}/{len(files)} log files")
    print(f"       Total valid packets: {total_records:,}")
    print(f"       Saved CSV files to : {output_dir}")
    print("=" * 72)


if __name__ == "__main__":
    main()
