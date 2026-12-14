import glob
import os
import pandas as pd
import numpy as np
import matplotlib.pyplot as plt
import seaborn as sns

BASE_DIR = r"e:\DATN\LoRa_TinyML_Hopping\TinyML"
PARSED_DIR = os.path.join(BASE_DIR, "data", "parsed")
FIG_DIR = os.path.join(BASE_DIR, "figures")
os.makedirs(FIG_DIR, exist_ok=True)

files = sorted(glob.glob(os.path.join(PARSED_DIR, "*.csv")))
df = pd.concat([pd.read_csv(f) for f in files], ignore_index=True)

# Keep only single-node or valid A/B/C rows (source in A, B, C)
df = df[df["source"].isin(["A", "B", "C"])].copy()

node_labels = {
    "A": "Nút A (10 m)",
    "B": "Nút B (40 m)",
    "C": "Nút C (60 m)",
}
palette = {
    "Nút A (10 m)": "#0072B2",
    "Nút B (40 m)": "#009E73",
    "Nút C (60 m)": "#D55E00",
}
df["Nút"] = df["source"].map(node_labels)
hue_order = ["Nút A (10 m)", "Nút B (40 m)", "Nút C (60 m)"]

sns.set_theme(style="whitegrid", context="notebook")
plt.rcParams["font.family"] = "DejaVu Sans"

def plot_density(col, xlabel, title, out_name, bw_adjust=1.2):
    fig, ax = plt.subplots(figsize=(9.5, 5.2), dpi=300)

    # Per-node density only (overall dashed curve removed per report feedback)
    sns.kdeplot(
        data=df,
        x=col,
        hue="Nút",
        hue_order=hue_order,
        palette=palette,
        ax=ax,
        fill=True,
        alpha=0.24,
        linewidth=2.2,
        bw_adjust=bw_adjust,
        common_norm=False,
    )

    min_val = df[col].min()
    mean_val = df[col].mean()
    max_val = df[col].max()

    ax.set_title(title, fontsize=15.0, fontweight="bold", pad=12)
    ax.set_xlabel(xlabel, fontsize=13.0, fontweight="bold")
    ax.set_ylabel("Mật độ xác suất", fontsize=13.0, fontweight="bold")
    ax.tick_params(axis="both", labelsize=11.5)
    leg = ax.get_legend()
    if leg is not None:
        leg.set_title("Nút", prop={"size": 11.5, "weight": "bold"})
        for txt in leg.get_texts():
            txt.set_fontsize(11.5)
    ax.grid(False)

    def _vn(v, dec):
        s = f"{v:.{dec}f}".replace("-", "−").replace(".", ",")
        return s

    n_samples = f"{len(df):,}".replace(",", ".")
    stats_text = (
        f"Số mẫu: {n_samples}\n"
        f"Cực tiểu: {_vn(min_val, 1)}\n"
        f"Trung bình: {_vn(mean_val, 2)}\n"
        f"Cực đại: {_vn(max_val, 1)}"
    )
    ax.text(
        0.02,
        0.96,
        stats_text,
        transform=ax.transAxes,
        fontsize=11.5,
        va="top",
        bbox=dict(boxstyle="round,pad=0.45", facecolor="white", edgecolor="#CCCCCC", alpha=0.92),
    )

    fig.tight_layout()
    out_path = os.path.join(FIG_DIR, out_name)
    fig.savefig(out_path, dpi=300, bbox_inches="tight")
    plt.close(fig)
    print(f"Saved: {out_path}")

plot_density(
    col="RSSI",
    xlabel="Chỉ số RSSI (dBm)",
    title="Phân bố mật độ xác suất RSSI theo các nút",
    out_name="rssi_density_chart.png",
    bw_adjust=1.3,
)

plot_density(
    col="SNR",
    xlabel="Tỷ số SNR (dB)",
    title="Phân bố mật độ xác suất SNR theo các nút",
    out_name="snr_density_chart.png",
    bw_adjust=1.3,
)
