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
    "A": "Node A (10m)",
    "B": "Node B (40m)",
    "C": "Node C (60m)",
}
palette = {
    "Node A (10m)": "#0072B2",
    "Node B (40m)": "#009E73",
    "Node C (60m)": "#D55E00",
}
df["Node"] = df["source"].map(node_labels)
hue_order = ["Node A (10m)", "Node B (40m)", "Node C (60m)"]

sns.set_theme(style="whitegrid", context="notebook")
plt.rcParams["font.family"] = "DejaVu Sans"

def plot_density(col, xlabel, title, out_name, bw_adjust=1.2):
    fig, ax = plt.subplots(figsize=(9.5, 5.2), dpi=300)

    # Overall density (filled subtle gray)
    sns.kdeplot(
        data=df,
        x=col,
        ax=ax,
        color="#333333",
        fill=True,
        alpha=0.10,
        linewidth=1.8,
        linestyle="--",
        bw_adjust=bw_adjust,
        label="Overall Dataset",
        common_norm=False,
    )

    # Per-node density
    sns.kdeplot(
        data=df,
        x=col,
        hue="Node",
        hue_order=hue_order,
        palette=palette,
        ax=ax,
        fill=True,
        alpha=0.22,
        linewidth=2.2,
        bw_adjust=bw_adjust,
        common_norm=False,
    )

    min_val = df[col].min()
    mean_val = df[col].mean()
    max_val = df[col].max()

    ax.axvline(mean_val, color="#222222", linestyle=":", linewidth=1.4, alpha=0.85)
    ax.text(
        mean_val,
        ax.get_ylim()[1] * 0.94,
        f" Mean: {mean_val:.1f}",
        color="#222222",
        fontsize=9.5,
        fontweight="bold",
        va="top",
    )

    ax.set_title(title, fontsize=13.5, fontweight="bold", pad=12)
    ax.set_xlabel(xlabel, fontsize=11.5, fontweight="bold")
    ax.set_ylabel("Density", fontsize=11.5, fontweight="bold")
    ax.grid(True, linestyle="--", alpha=0.45)

    # Stats box
    stats_text = (
        f"Samples: {len(df):,}\n"
        f"Min: {min_val:.1f}\n"
        f"Mean: {mean_val:.2f}\n"
        f"Max: {max_val:.1f}"
    )
    ax.text(
        0.02,
        0.96,
        stats_text,
        transform=ax.transAxes,
        fontsize=9.5,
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
    xlabel="RSSI (dBm)",
    title="RSSI Probability Density Distribution Across Nodes",
    out_name="rssi_density_chart.png",
    bw_adjust=1.3,
)

plot_density(
    col="SNR",
    xlabel="SNR (dB)",
    title="SNR Probability Density Distribution Across Nodes",
    out_name="snr_density_chart.png",
    bw_adjust=1.3,
)
