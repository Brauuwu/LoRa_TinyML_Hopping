#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
plot_compact_comparison.py
Biểu đồ cột tinh gọn đối chiếu mốc tham chiếu và một lượt mô phỏng minh họa:
  (A) Tỷ lệ giao nhận gói tin (PDR %)
  (B) Tần suất chuyển đổi kênh (Hop Rate %)
"""

import os
import sys
import numpy as np
import pandas as pd
import matplotlib
matplotlib.use('Agg')
import matplotlib.pyplot as plt

if sys.platform == "win32":
    try:
        sys.stdout.reconfigure(encoding="utf-8")
    except Exception:
        pass

SCRIPT_DIR = os.path.dirname(os.path.abspath(__file__))
BASE_DIR = os.path.abspath(os.path.join(SCRIPT_DIR, ".."))
GW_DIR = os.path.abspath(os.path.join(BASE_DIR, "../GatewayTinyMLHopping"))
FIG_DIR = os.path.join(BASE_DIR, "figures")
os.makedirs(FIG_DIR, exist_ok=True)

# Phong cách đồ họa tối giản
plt.rcParams['font.family'] = 'DejaVu Sans'
plt.rcParams['font.size'] = 9.5
plt.rcParams['axes.linewidth'] = 0.8
plt.rcParams['axes.edgecolor'] = '#D1D5DB'
plt.rcParams['grid.color'] = '#E5E7EB'
plt.rcParams['grid.linestyle'] = ':'
plt.rcParams['grid.alpha'] = 0.75

C_RAND_REAL = '#EF4444'
C_RAND_SIM  = '#FCA5A5'
C_TINY_REAL = '#2563EB'
C_TINY_SIM  = '#93C5FD'

C_HOP_RAND_REAL = '#F59E0B'
C_HOP_RAND_SIM  = '#FDE68A'
C_HOP_TINY_REAL = '#10B981'
C_HOP_TINY_SIM  = '#A7F3D0'

def load_summary_data():
    sizes = [30, 74, 118, 162, 206, 250]
    sim_rand = pd.read_csv(os.path.join(GW_DIR, "csv", "Random", "simulation_schedule.csv"))
    sim_tiny = pd.read_csv(os.path.join(GW_DIR, "csv", "TinyML", "simulation_schedule.csv"))
    reference = pd.read_csv(os.path.join(FIG_DIR, "comparison_results_table.csv"))

    rows = []
    for sz in sizes:
        df_r = pd.read_csv(os.path.join(GW_DIR, "csv", "Random", f"Random_{sz}.csv"))
        df_t = pd.read_csv(os.path.join(GW_DIR, "csv", "TinyML", f"TinyML_{sz}.csv"))
        s_r = sim_rand[sim_rand['size_of_message'] == sz]
        s_t = sim_tiny[sim_tiny['size_of_message'] == sz]
        ref = reference[reference['size_of_message'] == sz].iloc[0]

        rows.append({
            'size': f'{sz}B',
            'sim_pdr_r': ref['PDR_Random'],
            'real_pdr_r': len(df_r) / 10.0,
            'sim_pdr_t': ref['PDR_TinyML'],
            'real_pdr_t': len(df_t) / 10.0,
            'sim_hop_r': ref['Hop_Rate_Random'],
            'real_hop_r': s_r['is_hop'].mean() * 100.0,
            'sim_hop_t': ref['Hop_Rate_TinyML'],
            'real_hop_t': s_t['is_hop'].mean() * 100.0,
        })
    return pd.DataFrame(rows)

def plot_compact():
    df = load_summary_data()
    x = np.arange(len(df))
    w = 0.19

    fig, (ax1, ax2) = plt.subplots(1, 2, figsize=(12.5, 4.8), dpi=300)

    # PANEL A: PDR 4 cột
    ax1.bar(x - 1.5*w, df['sim_pdr_r'], w, label='Random (Mốc tham chiếu)', color=C_RAND_SIM, edgecolor=C_RAND_REAL, hatch='//', zorder=3)
    ax1.bar(x - 0.5*w, df['real_pdr_r'], w, label='Random (Lượt minh họa)', color=C_RAND_REAL, zorder=3)
    ax1.bar(x + 0.5*w, df['sim_pdr_t'], w, label='TinyML (Mốc tham chiếu)', color=C_TINY_SIM, edgecolor=C_TINY_REAL, hatch='\\\\', zorder=3)
    ax1.bar(x + 1.5*w, df['real_pdr_t'], w, label='TinyML (Lượt minh họa)', color=C_TINY_REAL, zorder=3)

    for i in range(len(df)):
        ax1.text(x[i] - 1.0*w, df['real_pdr_r'].iloc[i] + 1.5, f"{df['real_pdr_r'].iloc[i]:.1f}%", ha='center', va='bottom', fontsize=7.8, fontweight='bold', color='#B91C1C')
        ax1.text(x[i] + 1.0*w, df['real_pdr_t'].iloc[i] + 1.5, f"{df['real_pdr_t'].iloc[i]:.1f}%", ha='center', va='bottom', fontsize=7.8, fontweight='bold', color='#1D4ED8')

    mean_r = df['real_pdr_r'].mean()
    mean_t = df['real_pdr_t'].mean()
    ax1.axhline(mean_r, color=C_RAND_REAL, linestyle='--', linewidth=1.1, alpha=0.7, zorder=2)
    ax1.axhline(mean_t, color=C_TINY_REAL, linestyle='--', linewidth=1.1, alpha=0.7, zorder=2)

    ax1.set_title('(A) Tỷ lệ nhận gói tin thành công (PDR %)', fontsize=11, fontweight='bold', pad=12, color='#111827')
    ax1.set_ylabel('PDR (%)', fontsize=9.5, fontweight='bold', color='#374151')
    ax1.set_xlabel('Kích thước Payload (Bytes)', fontsize=9.5, fontweight='bold', color='#374151')
    ax1.set_xticks(x)
    ax1.set_xticklabels(df['size'], fontweight='semibold')
    ax1.set_ylim(0, 118)
    ax1.grid(axis='y', zorder=0)
    ax1.legend(loc='lower right', frameon=True, facecolor='white', framealpha=0.92, fontsize=8.0, ncol=2)

    # PANEL B: Hop Rate 4 cột
    ax2.bar(x - 1.5*w, df['sim_hop_r'], w, label='Random (Mốc tham chiếu)', color=C_HOP_RAND_SIM, edgecolor=C_HOP_RAND_REAL, hatch='//', zorder=3)
    ax2.bar(x - 0.5*w, df['real_hop_r'], w, label='Random (Lượt minh họa)', color=C_HOP_RAND_REAL, zorder=3)
    ax2.bar(x + 0.5*w, df['sim_hop_t'], w, label='TinyML (Mốc tham chiếu)', color=C_HOP_TINY_SIM, edgecolor=C_HOP_TINY_REAL, hatch='\\\\', zorder=3)
    ax2.bar(x + 1.5*w, df['real_hop_t'], w, label='TinyML (Lượt minh họa)', color=C_HOP_TINY_REAL, zorder=3)

    for i in range(len(df)):
        ax2.text(x[i] - 1.0*w, df['real_hop_r'].iloc[i] + 1.5, f"{df['real_hop_r'].iloc[i]:.1f}%", ha='center', va='bottom', fontsize=7.8, fontweight='bold', color='#B45309')
        ax2.text(x[i] + 1.0*w, df['real_hop_t'].iloc[i] + 1.5, f"{df['real_hop_t'].iloc[i]:.1f}%", ha='center', va='bottom', fontsize=7.8, fontweight='bold', color='#047857')

    mean_h_r = df['real_hop_r'].mean()
    mean_h_t = df['real_hop_t'].mean()
    ax2.axhline(mean_h_r, color=C_HOP_RAND_REAL, linestyle='--', linewidth=1.1, alpha=0.7, zorder=2)
    ax2.axhline(mean_h_t, color=C_HOP_TINY_REAL, linestyle='--', linewidth=1.1, alpha=0.7, zorder=2)

    ax2.set_title('(B) Tần suất nhảy kênh (Hop Rate %)', fontsize=11, fontweight='bold', pad=12, color='#111827')
    ax2.set_ylabel('Tỷ lệ nhảy kênh (%)', fontsize=9.5, fontweight='bold', color='#374151')
    ax2.set_xlabel('Kích thước Payload (Bytes)', fontsize=9.5, fontweight='bold', color='#374151')
    ax2.set_xticks(x)
    ax2.set_xticklabels(df['size'], fontweight='semibold')
    ax2.set_ylim(0, 95)
    ax2.grid(axis='y', zorder=0)
    ax2.legend(loc='upper right', frameon=True, facecolor='white', framealpha=0.92, fontsize=8.0, ncol=2)

    plt.tight_layout()
    fig.text(0.5, 0.005, 'DỮ LIỆU MÔ PHỎNG MINH HỌA — KHÔNG PHẢI KẾT QUẢ ĐO THỰC TẾ',
             ha='center', fontsize=8, color='#6B7280')
    out_file = os.path.join(FIG_DIR, "gateway_comparison_compact.png")
    fig.savefig(out_file, dpi=300, bbox_inches='tight')
    plt.close(fig)
    print(f"[SUCCESS] Saved compact figure to: {out_file}")

if __name__ == "__main__":
    plot_compact()
