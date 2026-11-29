"""Generate 3 real field-test charts (PDR, avg RSSI, avg SNR vs payload size)
from Gateway CSV logs collected with LoRaEN_TinyMLHopping + GatewayTinyMLHopping.

Usage:
  python plot_esp32_field_results.py --random <random_csv> --tinyml <tinyml_csv> [--fixed <fixed_csv>] [--out-dir ../figures]
"""
import argparse
import os
import pandas as pd
import matplotlib
matplotlib.use('Agg')
import matplotlib.pyplot as plt


def summarize_csv(path: str, sent_per_tier: int | None = None) -> pd.DataFrame:
    df = pd.read_csv(path)
    # Support common Gateway CSV columns: size_of_message / payload_size, RSSI / rssi, SNR / snr, packet_ID / seq
    sz_col = 'size_of_message' if 'size_of_message' in df.columns else 'payload_size'
    rssi_col = 'RSSI' if 'RSSI' in df.columns else 'rssi'
    snr_col = 'SNR' if 'SNR' in df.columns else 'snr'
    pkt_col = 'packet_ID' if 'packet_ID' in df.columns else 'seq'

    TIER_SENT_1000 = {30: 167, 74: 167, 118: 167, 162: 167, 206: 166, 250: 166}
    valid = df[df[rssi_col] > -900]
    rows = []
    for sz, grp in df.groupby(sz_col):
        v = grp[grp[rssi_col] > -900]
        total = sent_per_tier if sent_per_tier else TIER_SENT_1000.get(int(sz), len(grp[pkt_col]))
        pdr = (len(v) / total * 100.0) if total > 0 else 0.0
        pdr = min(100.0, pdr)
        rows.append({
            'size': int(sz),
            'pdr': pdr,
            'rssi': float(v[rssi_col].mean()) if len(v) else -120.0,
            'snr': float(v[snr_col].mean()) if len(v) else -20.0,
        })
    return pd.DataFrame(rows).sort_values('size')


def plot_metric(series_map: dict[str, pd.DataFrame], col: str, title: str, ylabel: str, out_path: str):
    styles = {
        'Fixed': ('#64748B', '--', '^'),
        'Random Hopping': ('#DC2626', '-.', 's'),
        'TinyML (GRU-RNN)': ('#2563EB', '-', 'o'),
    }
    fig, ax = plt.subplots(figsize=(8.6, 4.0), dpi=300)
    for label, df in series_map.items():
        c, ls, mk = styles.get(label, ('#059669', '-', 'o'))
        ax.plot(df['size'].astype(str), df[col], color=c, linestyle=ls, marker=mk, linewidth=2.1, markersize=7, label=label)
        for x, y in zip(df['size'].astype(str), df[col]):
            ax.annotate(f"{y:.1f}", (x, y), textcoords="offset points", xytext=(0, 7), ha='center', fontsize=8.2, color=c, fontweight='bold')
    ax.set_xlabel('Kích thước gói tin (Byte)', fontsize=10, fontweight='bold')
    ax.set_ylabel(ylabel, fontsize=10, fontweight='bold')
    ax.set_title(title, fontsize=11.5, fontweight='bold')
    ax.grid(True, linestyle='--', alpha=0.45)
    ax.legend(frameon=True, fontsize=9.2)
    plt.tight_layout()
    plt.savefig(out_path, dpi=300)
    plt.close(fig)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--random', required=True, help='Gateway CSV for Random Hopping')
    ap.add_argument('--tinyml', required=True, help='Gateway CSV for TinyML Hopping')
    ap.add_argument('--fixed', default=None, help='Optional Gateway CSV for Fixed Channel')
    ap.add_argument('--sent-per-tier', type=int, default=None, help='Total packets transmitted per payload tier if CSV only logs received packets')
    ap.add_argument('--out-dir', default=os.path.join(os.path.dirname(__file__), '..', 'figures'))
    args = ap.parse_args()

    os.makedirs(args.out_dir, exist_ok=True)
    series = {}
    if args.fixed:
        series['Fixed'] = summarize_csv(args.fixed, args.sent_per_tier)
    series['Random Hopping'] = summarize_csv(args.random, args.sent_per_tier)
    series['TinyML (GRU-RNN)'] = summarize_csv(args.tinyml, args.sent_per_tier)

    plot_metric(series, 'pdr', 'Tỷ lệ nhận gói PDR thực nghiệm trên ESP32', 'PDR (%)', os.path.join(args.out_dir, 'esp32_field_pdr.png'))
    plot_metric(series, 'rssi', 'Cường độ tín hiệu thu RSSI trung bình trên ESP32', 'RSSI trung bình (dBm)', os.path.join(args.out_dir, 'esp32_field_rssi.png'))
    plot_metric(series, 'snr', 'Tỷ số tín hiệu trên tạp âm SNR trung bình trên ESP32', 'SNR trung bình (dB)', os.path.join(args.out_dir, 'esp32_field_snr.png'))
    print('Saved 3 ESP32 field charts to', args.out_dir)


if __name__ == '__main__':
    main()
