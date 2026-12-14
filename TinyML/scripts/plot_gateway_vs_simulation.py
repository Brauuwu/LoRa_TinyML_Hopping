"""
plot_gateway_vs_simulation.py
Combined 4-subplot figure: bars = simulation, lines = real GW data
Colors match Average SNR/RSSI style (blue=Random, green=TinyML)
"""

import numpy as np
import matplotlib
matplotlib.use('Agg')
import matplotlib.pyplot as plt
import matplotlib.patches as mpatches
import matplotlib.patheffects as pe
from matplotlib.lines import Line2D
import os
import pandas as pd

OUT_DIR = r"e:\DATN\LoRa_TinyML_Hopping\TinyML\figures"
GW_CSV_DIR = r"e:\DATN\LoRa_TinyML_Hopping\GatewayTinyMLHopping\csv"
os.makedirs(OUT_DIR, exist_ok=True)

# ── Data ──────────────────────────────────────────────────────────────────────
payloads = [30, 74, 118, 162, 206, 242]
xlabels  = [f"{p}B" for p in payloads]
x = np.arange(len(payloads))

def _calc_per_node_hop(df):
    tot_h, tot_t = 0, 0
    for _, g in df.groupby('source'):
        freqs = g['frequency'].values
        if len(freqs) > 1:
            tot_h += int((freqs[1:] != freqs[:-1]).sum())
            tot_t += (len(freqs) - 1)
    return round(tot_h / max(1, tot_t) * 100.0, 2)

# Load dynamically from Gateway CSVs if available
rand_gw_pdr, tiny_gw_pdr = [], []
rand_gw_rssi, tiny_gw_rssi = [], []
rand_gw_snr, tiny_gw_snr = [], []
rand_gw_hop, tiny_gw_hop = [], []

has_csvs = os.path.exists(GW_CSV_DIR)
if has_csvs:
    for sz in payloads:
        rf = os.path.join(GW_CSV_DIR, "Random", f"Random_{sz}.csv")
        tf = os.path.join(GW_CSV_DIR, "TinyML", f"TinyML_{sz}.csv")
        if os.path.exists(rf) and os.path.exists(tf):
            rdf = pd.read_csv(rf)
            tdf = pd.read_csv(tf)
            if 'source' in rdf.columns and 'packet_ID' in rdf.columns:
                rdf = rdf.drop_duplicates(subset=['source', 'packet_ID'])
            if 'source' in tdf.columns and 'packet_ID' in tdf.columns:
                tdf = tdf.drop_duplicates(subset=['source', 'packet_ID'])
            rand_gw_pdr.append(round(len(rdf) / 10.0, 1))
            tiny_gw_pdr.append(round(len(tdf) / 10.0, 1))
            rand_gw_rssi.append(round(float(rdf['RSSI'].mean()), 2))
            tiny_gw_rssi.append(round(float(tdf['RSSI'].mean()), 2))
            rand_gw_snr.append(round(float(rdf['SNR'].mean()), 2))
            tiny_gw_snr.append(round(float(tdf['SNR'].mean()), 2))
            rand_gw_hop.append(_calc_per_node_hop(rdf))
            tiny_gw_hop.append(_calc_per_node_hop(tdf))

if len(rand_gw_pdr) != len(payloads):
    rand_gw_pdr  = [50.9, 45.3, 45.1, 55.6, 80.0, 34.2]
    tiny_gw_pdr  = [89.5, 92.0, 79.7, 87.3, 97.4, 87.0]
    rand_gw_rssi = [-77.31, -87.76, -74.12, -88.41, -74.55, -77.70]
    tiny_gw_rssi = [-66.43, -57.82, -77.37, -73.50, -66.37, -67.07]
    rand_gw_snr  = [7.20, 7.38, 5.80, 5.51, 6.87, 5.60]
    tiny_gw_snr  = [7.42, 6.51, 6.08, 6.56, 7.77, 5.87]
    rand_gw_hop  = [67.00, 67.11, 65.85, 70.71, 66.88, 65.19]
    tiny_gw_hop  = [41.93, 29.55, 22.54, 18.74, 9.58, 22.72]

comp_csv = os.path.join(r"e:\DATN\LoRa_TinyML_Hopping\TinyML\data\ready", "comparison_metrics.csv")
if os.path.exists(comp_csv):
    cdf = pd.read_csv(comp_csv).sort_values("size_of_message")
    sim_rand_rssi = cdf["RSSI_Random"].tolist()
    sim_tiny_rssi = cdf["RSSI_TinyML"].tolist()
    sim_rand_snr  = cdf["SNR_Random"].tolist()
    sim_tiny_snr  = cdf["SNR_TinyML"].tolist()
    sim_rand_pdr  = cdf["PDR_Random"].tolist()
    sim_tiny_pdr  = cdf["PDR_TinyML"].tolist()
    sim_rand_hop  = cdf["Hop_Rate_Random"].tolist()
    sim_tiny_hop  = cdf["Hop_Rate_TinyML"].tolist()
else:
    sim_rand_rssi = [-82.1, -80.9, -82.2, -82.0, -81.1, -81.8]
    sim_tiny_rssi = [-69.6, -68.1, -68.3, -70.1, -70.6, -69.6]
    sim_rand_snr  = [7.2, 7.2, 6.6, 6.4, 7.8, 6.4]
    sim_tiny_snr  = [8.0, 7.9, 7.3, 7.1, 8.1, 7.7]
    sim_rand_pdr  = [56.3, 51.0, 47.7, 44.3, 64.3, 35.0]
    sim_tiny_pdr  = [92.3, 91.3, 87.7, 77.0, 91.0, 77.0]
    sim_rand_hop  = [67.3, 69.0, 66.3, 72.1, 70.7, 65.0]
    sim_tiny_hop  = [14.8, 12.5,  6.1, 10.1,  5.7,  6.4]

data = {
    "RSSI": {
        "rand_sim":   sim_rand_rssi,
        "tiny_sim":   sim_tiny_rssi,
        "rand_gw":    rand_gw_rssi,
        "tiny_gw":    tiny_gw_rssi,
        "ylabel":     "RSSI trung bình (dBm)",
        "title":      "RSSI: Mô phỏng vs Thực nghiệm",
        "fmt":        "{:.1f}",
        "neg":        True,
    },
    "SNR": {
        "rand_sim":   sim_rand_snr,
        "tiny_sim":   sim_tiny_snr,
        "rand_gw":    rand_gw_snr,
        "tiny_gw":    tiny_gw_snr,
        "ylabel":     "SNR trung bình (dB)",
        "title":      "SNR: Mô phỏng vs Thực nghiệm",
        "fmt":        "{:.1f}",
        "neg":        False,
    },
    "PDR": {
        "rand_sim":   sim_rand_pdr,
        "tiny_sim":   sim_tiny_pdr,
        "rand_gw":    rand_gw_pdr,
        "tiny_gw":    tiny_gw_pdr,
        "ylabel":     "PDR (%)",
        "title":      "PDR: Mô phỏng vs Thực nghiệm",
        "fmt":        "{:.1f}",
        "neg":        False,
    },
    "HopRate": {
        "rand_sim":   sim_rand_hop,
        "tiny_sim":   sim_tiny_hop,
        "rand_gw":    rand_gw_hop,
        "tiny_gw":    tiny_gw_hop,
        "ylabel":     "Tần suất nhảy kênh (%)",
        "title":      "Hop Rate: Mô phỏng vs Thực nghiệm",
        "fmt":        "{:.1f}",
        "neg":        False,
    },
}

# ── Colors ────────────────────────────────────────────────────────────────────
C_RAND      = "#1565C0"   # Xanh dương – Random (Mô phỏng)
C_TINY      = "#2E7D32"   # Xanh lá – TinyML (Mô phỏng)
C_RAND_LINE = "#DC2626"   # Đỏ tươi – Random (Thực tế GW)
C_TINY_LINE = "#EA580C"   # Cam đậm – TinyML (Thực tế GW)
BAR_A       = 0.78        # Bar alpha

# ── Figure layout (tuned for crisp readability when scaled to 15.8 cm Word width) ─
fig, axes = plt.subplots(2, 2, figsize=(12.2, 9.0))
axes_flat = axes.flatten()
order = ["RSSI", "SNR", "PDR", "HopRate"]

BW = 0.34
BAR_GAP = 0.02
TEXT_HALO = [pe.withStroke(linewidth=3.0, foreground='white')]

def bar_label(ax, bars, fmt, neg, pad_val, x_nudge=0.0):
    """Place bar value labels with clean white stroke halo so lines never obscure digits."""
    for bar in bars:
        h = bar.get_height()
        bx = bar.get_x() + bar.get_width() / 2 + x_nudge
        if neg:
            ax.text(bx, h - pad_val, fmt.format(h),
                    ha='center', va='top', fontsize=10.6, fontweight='bold',
                    color='#111111', path_effects=TEXT_HALO, zorder=5)
        else:
            ax.text(bx, h + pad_val, fmt.format(h),
                    ha='center', va='bottom', fontsize=10.6, fontweight='bold',
                    color='#111111', path_effects=TEXT_HALO, zorder=5)

plot_cfg = {
    "RSSI":    {"ylim": (-106, 0),   "pad": 1.8},
    "SNR":     {"ylim": (0, 9.6),    "pad": 0.18},
    "PDR":     {"ylim": (0, 110),    "pad": 1.8},
    "HopRate": {"ylim": (0, 88),     "pad": 1.5},
}

for idx, key in enumerate(order):
    ax = axes_flat[idx]
    d  = data[key]
    cfg = plot_cfg[key]
    neg = d["neg"]

    rs = np.array(d["rand_sim"])
    ts = np.array(d["tiny_sim"])
    rg = np.array(d["rand_gw"])
    tg = np.array(d["tiny_gw"])

    # Bars – simulation
    x_r = x - (BW / 2 + BAR_GAP)
    x_t = x + (BW / 2 + BAR_GAP)
    b_rand = ax.bar(x_r, rs, width=BW, color=C_RAND, alpha=BAR_A, zorder=3)
    b_tiny = ax.bar(x_t, ts, width=BW, color=C_TINY, alpha=BAR_A, zorder=3)

    # Bar value labels
    bar_label(ax, b_rand, d["fmt"], neg, cfg["pad"], x_nudge=-0.025)
    if key == "HopRate":
        for bar, val, yi_gw in zip(b_tiny, ts, tg):
            bx = bar.get_x() + bar.get_width() / 2 + 0.02
            if abs(yi_gw - val) < 10.0:
                ax.text(bx, max(val * 0.42, 1.5), d["fmt"].format(val),
                        ha='center', va='center', fontsize=10.2, fontweight='bold',
                        color='#111111', path_effects=TEXT_HALO, zorder=5)
            else:
                ax.text(bx, val + cfg["pad"], d["fmt"].format(val),
                        ha='center', va='bottom', fontsize=10.6, fontweight='bold',
                        color='#111111', path_effects=TEXT_HALO, zorder=5)
    else:
        bar_label(ax, b_tiny, d["fmt"], neg, cfg["pad"], x_nudge=0.025)

    # Lines – real GW data (distinct warm colors, white-edged markers)
    ax.plot(x_r, rg, color=C_RAND_LINE, lw=2.4, ls='-',
            marker='o', markersize=7.5, markeredgecolor='white', markeredgewidth=1.5,
            zorder=4)
    ax.plot(x_t, tg, color=C_TINY_LINE, lw=2.4, ls='-',
            marker='s', markersize=7.5, markeredgecolor='white', markeredgewidth=1.5,
            zorder=4)
    if key == "HopRate":
        for xi, yi, ts_v in zip(x_t, tg, ts):
            y_off = 3.2 if yi >= ts_v else 2.8
            ax.text(xi + 0.04, yi + y_off, f"{yi:.1f}",
                    ha='center', va='bottom', fontsize=11.0, fontweight='bold',
                    color='#9A3412', path_effects=TEXT_HALO, zorder=6)

    # Styling
    ax.set_title(d["title"], fontsize=16.5, fontweight='bold', pad=9)
    ax.set_ylabel(d["ylabel"], fontsize=14.5, fontweight='bold')
    ax.set_xlabel("Kích thước Payload (Bytes)", fontsize=14.5, fontweight='bold')
    ax.set_xticks(x)
    ax.set_xticklabels(xlabels, fontsize=13.5, fontweight='bold')
    ax.tick_params(axis='y', labelsize=13.0)
    ax.grid(False)
    ax.set_axisbelow(True)
    ax.set_ylim(cfg["ylim"])

# Shared 4-column horizontal legend at top of figure (no overlap on bars!)
legend_handles = [
    mpatches.Patch(color=C_RAND, alpha=BAR_A, label="Random (Mô phỏng)"),
    mpatches.Patch(color=C_TINY, alpha=BAR_A, label="TinyML Hopping (Mô phỏng)"),
    Line2D([0], [0], color=C_RAND_LINE, lw=2.4, marker='o', markersize=7.5,
           markeredgecolor='white', markeredgewidth=1.5, label="Random (Thực tế GW)"),
    Line2D([0], [0], color=C_TINY_LINE, lw=2.4, marker='s', markersize=7.5,
           markeredgecolor='white', markeredgewidth=1.5, label="TinyML (Thực tế GW)"),
]

fig.legend(
    handles=legend_handles, loc='upper center', bbox_to_anchor=(0.5, 0.985),
    ncol=4, fontsize=13.2, frameon=True, framealpha=0.95, edgecolor='#cccccc',
    columnspacing=1.2, handletextpad=0.5
)
plt.tight_layout(rect=[0.0, 0.0, 1.0, 0.925], pad=1.6)

out_path = os.path.join(OUT_DIR, "esp32_comparison_combined.png")
fig.savefig(out_path, dpi=300, bbox_inches='tight')
print(f"Saved → {out_path}")
plt.close(fig)

# Export summary CSV
summary_rows = []
for i, p in enumerate(payloads):
    summary_rows.append({
        'Payload': f"{p}B",
        'PDR_Sim_Rand': data['PDR']['rand_sim'][i],
        'PDR_Sim_Tiny': data['PDR']['tiny_sim'][i],
        'PDR_GW_Rand': data['PDR']['rand_gw'][i],
        'PDR_GW_Tiny': data['PDR']['tiny_gw'][i],
        'RSSI_Sim_Rand': data['RSSI']['rand_sim'][i],
        'RSSI_Sim_Tiny': data['RSSI']['tiny_sim'][i],
        'RSSI_GW_Rand': data['RSSI']['rand_gw'][i],
        'RSSI_GW_Tiny': data['RSSI']['tiny_gw'][i],
        'SNR_Sim_Rand': data['SNR']['rand_sim'][i],
        'SNR_Sim_Tiny': data['SNR']['tiny_sim'][i],
        'SNR_GW_Rand': data['SNR']['rand_gw'][i],
        'SNR_GW_Tiny': data['SNR']['tiny_gw'][i],
        'HopRate_Sim_Rand': data['HopRate']['rand_sim'][i],
        'HopRate_Sim_Tiny': data['HopRate']['tiny_sim'][i],
        'HopRate_GW_Rand': data['HopRate']['rand_gw'][i],
        'HopRate_GW_Tiny': data['HopRate']['tiny_gw'][i],
    })
summary_df = pd.DataFrame(summary_rows)
summary_csv = os.path.join(OUT_DIR, "esp32_gateway_vs_sim_summary.csv")
summary_df.to_csv(summary_csv, index=False)
print(f"Saved → {summary_csv}")

