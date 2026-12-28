#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
generate_drawio_diagrams.py
Generate 13 academic architecture, topology, hardware, and pipeline diagrams
in Draw.io XML format (.drawio) saved to figs/drawio/.
"""

import os
import re
import sys
import xml.etree.ElementTree as ET

SCRIPT_DIR = os.path.dirname(os.path.abspath(__file__))
if SCRIPT_DIR not in sys.path:
    sys.path.insert(0, SCRIPT_DIR)

from drawio_icons import ICONS

DOCS_FIGS_DIR = os.path.abspath("E:/DATN/LoRa_TinyML_Hopping/figs/drawio")
ROOT_FIGS_DIR = os.path.abspath("E:/DATN/LoRa_TinyML_Hopping/figs/drawio")
os.makedirs(DOCS_FIGS_DIR, exist_ok=True)
os.makedirs(ROOT_FIGS_DIR, exist_ok=True)


def icon_uri(key):
    """Convert data URI to semicolon-free format for Draw.io XML parser compatibility."""
    return ICONS[key].replace(";base64,", ",")


def esc(text):
    return (
        text.replace("&", "&amp;")
        .replace("<", "&lt;")
        .replace(">", "&gt;")
        .replace('"', "&quot;")
        .replace("\n", "&#xa;")
    )


# Thesis diagram style definitions
FONT = "Helvetica"
SCALE = 1.65


def _sc(val):
    return int(round(val * SCALE))


def _scale_style(style_str):
    def _rep_sw(m):
        return f"strokeWidth={round(float(m.group(1)) * SCALE, 1)}"

    def _rep_st(m):
        return f"spacingTop={_sc(float(m.group(1)))}"

    s = re.sub(r"strokeWidth=([0-9.]+)", _rep_sw, style_str)
    s = re.sub(r"spacingTop=([0-9.]+)", _rep_st, s)
    return s


ST_SWIM_GREEN = f"rounded=1;whiteSpace=wrap;html=1;fillColor=#f0fdf4;strokeColor=#22c55e;strokeWidth=1.8;verticalAlign=top;spacingTop=8;fontStyle=1;fontSize=26;fontColor=#15803d;arcSize=6;fontFamily={FONT};"
ST_SWIM_BLUE  = f"rounded=1;whiteSpace=wrap;html=1;fillColor=#f0f9ff;strokeColor=#0ea5e9;strokeWidth=1.8;verticalAlign=top;spacingTop=8;fontStyle=1;fontSize=26;fontColor=#0369a1;arcSize=6;fontFamily={FONT};"
ST_SWIM_PURP  = f"rounded=1;whiteSpace=wrap;html=1;fillColor=#faf5ff;strokeColor=#a855f7;strokeWidth=1.8;verticalAlign=top;spacingTop=8;fontStyle=1;fontSize=26;fontColor=#6b21a8;arcSize=6;fontFamily={FONT};"
ST_SWIM_AMBER = f"rounded=1;whiteSpace=wrap;html=1;fillColor=#fffbeb;strokeColor=#f59e0b;strokeWidth=1.8;verticalAlign=top;spacingTop=8;fontStyle=1;fontSize=26;fontColor=#92400e;arcSize=6;fontFamily={FONT};"
ST_SWIM_SLATE = f"rounded=1;whiteSpace=wrap;html=1;fillColor=#f8fafc;strokeColor=#94a3b8;strokeWidth=1.6;verticalAlign=top;spacingTop=8;fontStyle=1;fontSize=25;fontColor=#334155;arcSize=6;fontFamily={FONT};"

ST_CARD_GREEN = f"rounded=1;whiteSpace=wrap;html=1;fillColor=#ffffff;strokeColor=#16a34a;strokeWidth=1.8;fontColor=#14532d;fontSize=25;fontStyle=1;arcSize=10;fontFamily={FONT};"
ST_CARD_BLUE  = f"rounded=1;whiteSpace=wrap;html=1;fillColor=#ffffff;strokeColor=#0284c7;strokeWidth=1.8;fontColor=#0c4a6e;fontSize=25;fontStyle=1;arcSize=10;fontFamily={FONT};"
ST_CARD_PURP  = f"rounded=1;whiteSpace=wrap;html=1;fillColor=#ffffff;strokeColor=#7c3aed;strokeWidth=1.8;fontColor=#4c1d95;fontSize=25;fontStyle=1;arcSize=10;fontFamily={FONT};"
ST_CARD_AMBER = f"rounded=1;whiteSpace=wrap;html=1;fillColor=#ffffff;strokeColor=#d97706;strokeWidth=1.8;fontColor=#78350f;fontSize=25;fontStyle=1;arcSize=10;fontFamily={FONT};"
ST_CARD_ROSE  = f"rounded=1;whiteSpace=wrap;html=1;fillColor=#ffffff;strokeColor=#e11d48;strokeWidth=1.8;fontColor=#881337;fontSize=25;fontStyle=1;arcSize=10;fontFamily={FONT};"
ST_CARD_SLATE = f"rounded=1;whiteSpace=wrap;html=1;fillColor=#f8fafc;strokeColor=#475569;strokeWidth=1.8;fontColor=#0f172a;fontSize=25;fontStyle=1;arcSize=10;fontFamily={FONT};"

ST_FILL_GREEN = f"rounded=1;whiteSpace=wrap;html=1;fillColor=#dcfce7;strokeColor=#16a34a;strokeWidth=1.8;fontColor=#14532d;fontSize=24;fontStyle=1;arcSize=10;fontFamily={FONT};"
ST_FILL_BLUE  = f"rounded=1;whiteSpace=wrap;html=1;fillColor=#e0f2fe;strokeColor=#0284c7;strokeWidth=1.8;fontColor=#0c4a6e;fontSize=24;fontStyle=1;arcSize=10;fontFamily={FONT};"
ST_FILL_PURP  = f"rounded=1;whiteSpace=wrap;html=1;fillColor=#f3e8ff;strokeColor=#7c3aed;strokeWidth=1.8;fontColor=#4c1d95;fontSize=24;fontStyle=1;arcSize=10;fontFamily={FONT};"
ST_FILL_AMBER = f"rounded=1;whiteSpace=wrap;html=1;fillColor=#fef3c7;strokeColor=#d97706;strokeWidth=1.8;fontColor=#78350f;fontSize=24;fontStyle=1;arcSize=10;fontFamily={FONT};"
ST_FILL_ROSE  = f"rounded=1;whiteSpace=wrap;html=1;fillColor=#ffe4e6;strokeColor=#e11d48;strokeWidth=1.8;fontColor=#881337;fontSize=24;fontStyle=1;arcSize=10;fontFamily={FONT};"

ST_HDR_BLUE  = f"rounded=1;whiteSpace=wrap;html=1;fillColor=#0284c7;strokeColor=none;fontColor=#ffffff;fontStyle=1;fontSize=26;arcSize=10;fontFamily={FONT};"
ST_HDR_PURP  = f"rounded=1;whiteSpace=wrap;html=1;fillColor=#7c3aed;strokeColor=none;fontColor=#ffffff;fontStyle=1;fontSize=26;arcSize=10;fontFamily={FONT};"
ST_HDR_AMBER = f"rounded=1;whiteSpace=wrap;html=1;fillColor=#d97706;strokeColor=none;fontColor=#ffffff;fontStyle=1;fontSize=26;arcSize=10;fontFamily={FONT};"
ST_HDR_GREEN = f"rounded=1;whiteSpace=wrap;html=1;fillColor=#16a34a;strokeColor=none;fontColor=#ffffff;fontStyle=1;fontSize=26;arcSize=10;fontFamily={FONT};"
ST_HDR_ROSE  = f"rounded=1;whiteSpace=wrap;html=1;fillColor=#e11d48;strokeColor=none;fontColor=#ffffff;fontStyle=1;fontSize=26;arcSize=10;fontFamily={FONT};"

EDGE_DARK  = f"edgeStyle=orthogonalEdgeStyle;rounded=1;orthogonalLoop=1;jettySize=auto;html=1;strokeColor=#334155;strokeWidth=2;endArrow=block;endFill=1;fontColor=#0f172a;fontSize=24;fontStyle=1;fontFamily={FONT};labelBackgroundColor=#ffffff;labelBorderColor=none;"
EDGE_BLUE  = f"edgeStyle=orthogonalEdgeStyle;rounded=1;orthogonalLoop=1;jettySize=auto;html=1;strokeColor=#0284c7;strokeWidth=2;endArrow=block;endFill=1;fontColor=#0369a1;fontSize=24;fontStyle=1;fontFamily={FONT};labelBackgroundColor=#ffffff;labelBorderColor=none;"
EDGE_GREEN = f"edgeStyle=orthogonalEdgeStyle;rounded=1;orthogonalLoop=1;jettySize=auto;html=1;strokeColor=#16a34a;strokeWidth=2;endArrow=block;endFill=1;fontColor=#15803d;fontSize=24;fontStyle=1;fontFamily={FONT};labelBackgroundColor=#ffffff;labelBorderColor=none;"
EDGE_RED   = f"edgeStyle=orthogonalEdgeStyle;rounded=1;orthogonalLoop=1;jettySize=auto;html=1;strokeColor=#e11d48;strokeWidth=2;endArrow=block;endFill=1;fontColor=#be123c;fontSize=24;fontStyle=1;fontFamily={FONT};labelBackgroundColor=#ffffff;labelBorderColor=none;"
EDGE_PURP  = f"edgeStyle=orthogonalEdgeStyle;rounded=1;orthogonalLoop=1;jettySize=auto;html=1;strokeColor=#7c3aed;strokeWidth=2;endArrow=block;endFill=1;fontColor=#6b21a8;fontSize=24;fontStyle=1;fontFamily={FONT};labelBackgroundColor=#ffffff;labelBorderColor=none;"
EDGE_DASH  = f"edgeStyle=orthogonalEdgeStyle;rounded=1;orthogonalLoop=1;jettySize=auto;html=1;strokeColor=#dc2626;strokeWidth=2;dashed=1;dashPattern=8 4;endArrow=block;endFill=1;fontColor=#b91c1c;fontSize=24;fontStyle=1;fontFamily={FONT};labelBackgroundColor=#ffffff;labelBorderColor=none;"


class DrawioBuilder:
    def __init__(self, title="Diagram", width=1300, height=620):
        self.title = title
        self.raw_width = width
        self.width = _sc(width)
        self.height = _sc(height)
        self.cells = ['<mxCell id="0" />', '<mxCell id="1" parent="0" />']
        self.cell_id = 2
        self.boxes = {}  # id -> (x, y, w, h, is_container)
        self.edges = []

    def add_box(self, label, x, y, w, h, style=ST_CARD_SLATE, is_container=False):
        cid = str(self.cell_id)
        self.cell_id += 1
        sx, sy, sw, sh = _sc(x), _sc(y), _sc(w), _sc(h)
        cell = (
            f'<mxCell id="{cid}" value="{esc(label)}" style="{_scale_style(style)}" vertex="1" parent="1">\n'
            f'  <mxGeometry x="{sx}" y="{sy}" width="{sw}" height="{sh}" as="geometry" />\n'
            f'</mxCell>'
        )
        self.cells.append(cell)
        self.boxes[cid] = (sx, sy, sw, sh, is_container)
        return cid

    def add_icon(self, icon_key, label, x, y, w=56, h=56, font_size=24, font_color="#0f172a", label_pos="bottom", bg_label="#ffffff"):
        cid = str(self.cell_id)
        self.cell_id += 1
        sx, sy, sw, sh = _sc(x), _sc(y), _sc(w), _sc(h)
        fs = max(24, min(30, font_size))
        if label_pos == "none" or not label:
            val = ""
            style = f"shape=image;html=1;imageAspect=0;aspect=fixed;image={icon_uri(icon_key)};"
        else:
            val = esc(label)
            style = (
                f"shape=image;html=1;verticalAlign=top;verticalLabelPosition=bottom;"
                f"labelBackgroundColor={bg_label};imageAspect=0;aspect=fixed;"
                f"fontSize={fs};fontStyle=1;fontColor={font_color};fontFamily={FONT};"
                f"spacingTop={_sc(4)};image={icon_uri(icon_key)};"
            )
        cell = (
            f'<mxCell id="{cid}" value="{val}" style="{style}" vertex="1" parent="1">\n'
            f'  <mxGeometry x="{sx}" y="{sy}" width="{sw}" height="{sh}" as="geometry" />\n'
            f'</mxCell>'
        )
        self.cells.append(cell)
        self.boxes[cid] = (sx, sy, sw, sh, label_pos == "none")
        return cid

    def add_icon_card(self, icon_key, title, subtitle, x, y, w, h, card_style=ST_CARD_BLUE, icon_size=48, accent="#0369a1"):
        card_id = self.add_box("", x, y, w, h, card_style, is_container=False)
        ix = x + 14
        iy = y + (h - icon_size) // 2
        self.add_icon(icon_key, "", ix, iy, icon_size, icon_size, label_pos="none")
        tx = ix + icon_size + 12
        tw = w - (icon_size + 32)
        txt = title if not subtitle else f"{title}\n{subtitle}"
        txt_style = (
            f"text;html=1;strokeColor=none;fillColor=none;align=left;verticalAlign=middle;"
            f"whiteSpace=wrap;fontSize=24;fontStyle=1;fontColor={accent};fontFamily={FONT};"
        )
        tid = str(self.cell_id)
        self.cell_id += 1
        self.cells.append(
            f'<mxCell id="{tid}" value="{esc(txt)}" style="{txt_style}" vertex="1" parent="1">\n'
            f'  <mxGeometry x="{_sc(tx)}" y="{_sc(y + 3)}" width="{_sc(tw)}" height="{_sc(h - 6)}" as="geometry" />\n'
            f'</mxCell>'
        )
        return card_id

    def add_top_icon_card(self, icon_key, label, x, y, w, h, card_style=ST_CARD_GREEN, icon_size=54, font_color="#14532d"):
        card_id = self.add_box("", x, y, w, h, card_style, is_container=False)
        ix = x + (w - icon_size) // 2
        iy = y + 10
        self.add_icon(icon_key, "", ix, iy, icon_size, icon_size, label_pos="none")
        txt_style = (
            f"text;html=1;strokeColor=none;fillColor=none;align=center;verticalAlign=middle;"
            f"whiteSpace=wrap;fontSize=24;fontStyle=1;fontColor={font_color};fontFamily={FONT};"
        )
        tid = str(self.cell_id)
        self.cell_id += 1
        ty = iy + icon_size + 4
        th = max(24, y + h - ty - 6)
        self.cells.append(
            f'<mxCell id="{tid}" value="{esc(label)}" style="{txt_style}" vertex="1" parent="1">\n'
            f'  <mxGeometry x="{_sc(x + 6)}" y="{_sc(ty)}" width="{_sc(w - 12)}" height="{_sc(th)}" as="geometry" />\n'
            f'</mxCell>'
        )
        return card_id

    def add_edge(self, src, tgt, label="", style=EDGE_DARK, exit_port=None, entry_port=None, waypoints=None, label_offset=(0, -12), label_pos=0):
        cid = str(self.cell_id)
        self.cell_id += 1
        s = _scale_style(style)
        if exit_port is not None:
            s += f"exitX={exit_port[0]};exitY={exit_port[1]};exitDx=0;exitDy=0;"
        if entry_port is not None:
            s += f"entryX={entry_port[0]};entryY={entry_port[1]};entryDx=0;entryDy=0;"
        geo = ""
        swp = [(_sc(p[0]), _sc(p[1])) for p in waypoints] if waypoints else []
        if swp:
            pts = "\n".join(f'      <mxPoint x="{p[0]}" y="{p[1]}" />' for p in swp)
            geo += f'    <Array as="points">\n{pts}\n    </Array>\n'
        ox, oy = _sc(label_offset[0]), _sc(label_offset[1])
        if ox != 0 or oy != 0:
            geo += f'    <mxPoint as="offset" x="{ox}" y="{oy}" />\n'
        x_attr = f' x="{label_pos}"' if label_pos != 0 else ""
        if geo:
            cell = (
                f'<mxCell id="{cid}" value="{esc(label)}" style="{s}" edge="1" parent="1" source="{src}" target="{tgt}">\n'
                f'  <mxGeometry{x_attr} relative="1" as="geometry">\n{geo}  </mxGeometry>\n'
                f'</mxCell>'
            )
        else:
            cell = (
                f'<mxCell id="{cid}" value="{esc(label)}" style="{s}" edge="1" parent="1" source="{src}" target="{tgt}">\n'
                f'  <mxGeometry{x_attr} relative="1" as="geometry" />\n'
                f'</mxCell>'
            )
        self.cells.append(cell)
        self.edges.append((src, tgt, swp))
        return cid

    def add_line_pts(self, x1, y1, x2, y2, style, label="", pts=None):
        cid = str(self.cell_id)
        self.cell_id += 1
        arr = ""
        if pts:
            ps = "\n".join(f'      <mxPoint x="{_sc(p[0])}" y="{_sc(p[1])}" />' for p in pts)
            arr = f'    <Array as="points">\n{ps}\n    </Array>\n'
        s = _scale_style(style)
        if "fontSize=" not in s and label:
            s += f"fontSize=24;fontStyle=1;fontFamily={FONT};"
        cell = (
            f'<mxCell id="{cid}" value="{esc(label)}" style="{s}" edge="1" parent="1">\n'
            f'  <mxGeometry relative="1" as="geometry">\n'
            f'    <mxPoint x="{_sc(x1)}" y="{_sc(y1)}" as="sourcePoint" />\n'
            f'    <mxPoint x="{_sc(x2)}" y="{_sc(y2)}" as="targetPoint" />\n'
            f'{arr}  </mxGeometry>\n'
            f'</mxCell>'
        )
        self.cells.append(cell)
        return cid

    def to_diagram_xml(self, diagram_id="page_1", diagram_name=None):
        name = diagram_name or self.title
        cells_xml = "\n        ".join(self.cells)
        return (
            f'  <diagram id="{diagram_id}" name="{name}">\n'
            f'    <mxGraphModel dx="{self.width}" dy="{self.height}" grid="1" gridSize="10" guides="1" tooltips="1" connect="1" arrows="1" fold="1" page="1" pageScale="1" pageWidth="{self.width}" pageHeight="{self.height}" background="#ffffff" math="0" shadow="0">\n'
            f'      <root>\n'
            f'        {cells_xml}\n'
            f'      </root>\n'
            f'    </mxGraphModel>\n'
            f'  </diagram>'
        )

    def to_xml(self):
        return (
            f'<mxfile host="app.diagrams.net" agent="Antigravity" version="21.0.0" type="device">\n'
            f'{self.to_diagram_xml("diagram_page", self.title)}\n'
            f'</mxfile>'
        )

    def check_overlaps(self):
        items = [(cid, b) for cid, b in self.boxes.items() if not b[4]]
        issues = []
        for i in range(len(items)):
            id1, (x1, y1, w1, h1, _) = items[i]
            for j in range(i + 1, len(items)):
                id2, (x2, y2, w2, h2, _) = items[j]
                if x1 < x2 + w2 and x1 + w1 > x2 and y1 < y2 + h2 and y1 + h1 > y2:
                    issues.append(f"Box overlap: {id1}({x1},{y1},{w1},{h1}) vs {id2}({x2},{y2},{w2},{h2})")
        return issues

    def save(self, filename):
        issues = self.check_overlaps()
        if issues:
            print(f"  [WARN] {filename}: {len(issues)} overlaps: {issues[:2]}")
        xml_str = self.to_xml()
        for out_dir in (DOCS_FIGS_DIR, ROOT_FIGS_DIR):
            with open(os.path.join(out_dir, filename), "w", encoding="utf-8") as f:
                f.write(xml_str)
        print(f"  [OK] {filename}")


# ══════════════════════════════════════════════════════════════════════════
# 1. 4-layer IoT architecture
# ══════════════════════════════════════════════════════════════════════════
def build_fig01():
    d = DrawioBuilder("01_kien_truc_iot_4_lop", 1220, 675)

    layers = [
        ("LAYER 1: PERCEPTION", 20, ST_SWIM_GREEN, "#15803d", [
            ("sensor_node", "Sensors", "Data acquisition", ST_CARD_GREEN),
            ("esp32_board", "ESP32", "Compute & TinyML", ST_CARD_GREEN),
            ("lora_module", "SX1278 (Ra-02)", "LoRa 433 MHz", ST_CARD_GREEN),
        ]),
        ("LAYER 2: NETWORK", 188, ST_SWIM_BLUE, "#0369a1", [
            ("tower", "433 MHz RF", "3 channels (BW 125 kHz)", ST_CARD_BLUE),
            ("rpi_board", "CM4 Gateway", "3-channel parallel RX", ST_CARD_BLUE),
            ("cloud", "IP Network", "Ethernet / Wi-Fi", ST_CARD_BLUE),
        ]),
        ("LAYER 3: MIDDLEWARE", 356, ST_SWIM_PURP, "#6b21a8", [
            ("server", "Network Server", "Frame orchestration", ST_CARD_PURP),
            ("router", "Message Broker", "MQTT / TCP Socket", ST_CARD_PURP),
            ("database", "Time-Series DB", "RSSI, SNR, PDR logs", ST_CARD_PURP),
        ]),
        ("LAYER 4: APPLICATION", 524, ST_SWIM_AMBER, "#92400e", [
            ("monitor", "Node Monitor", "Live telemetry", ST_CARD_AMBER),
            ("dashboard", "Web Dashboard", "PDR visualization", ST_CARD_AMBER),
            ("battery", "Power Mgmt", "Energy efficiency", ST_CARD_AMBER),
        ]),
    ]

    c_ids = []
    for title, cy, sw_style, accent, items in layers:
        cid = d.add_box(title, 25, cy, 1170, 128, sw_style, is_container=True)
        c_ids.append(cid)
        xs = [50, 445, 840]
        prev_card = None
        for idx, (ico, t_txt, sub_txt, card_st) in enumerate(items):
            card = d.add_icon_card(ico, t_txt, sub_txt, xs[idx], cy + 40, 330, 74, card_st, icon_size=48, accent=accent)
            if prev_card is not None and cy < 500:
                d.add_edge(prev_card, card, "", EDGE_DARK, (1, 0.5), (0, 0.5), label_offset=(0, 0))
            prev_card = card

    d.add_edge(c_ids[0], c_ids[1], "LoRa RF 433 MHz", EDGE_GREEN, (0.5, 1), (0.5, 0), label_offset=(88, 0))
    d.add_edge(c_ids[1], c_ids[2], "TCP/IP Socket", EDGE_BLUE, (0.5, 1), (0.5, 0), label_offset=(78, 0))
    d.add_edge(c_ids[2], c_ids[3], "HTTP / WebSocket", EDGE_PURP, (0.5, 1), (0.5, 0), label_offset=(88, 0))

    d.save("01_kien_truc_iot_4_lop.drawio")
    return d


# ══════════════════════════════════════════════════════════════════════════
# 2. LoRa CSS modulation
# ══════════════════════════════════════════════════════════════════════════
def build_fig02():
    d = DrawioBuilder("02_nguyen_ly_dieu_che_lora_css", 1280, 560)

    b1 = d.add_box("Binary\nBitstream", 25, 22, 180, 68, ST_CARD_SLATE)
    b2 = d.add_box("Symbol Mapping\nk ∈ [0, 2^SF - 1]", 275, 22, 220, 68, ST_CARD_BLUE)
    b3 = d.add_box("CSS Chirp Gen\nLinear freq sweep", 565, 22, 230, 68, ST_CARD_GREEN)
    b4 = d.add_box("PA Boost\n(+17 dBm)", 865, 22, 175, 68, ST_CARD_AMBER)
    b5 = d.add_icon_card("tower", "Anten", "433 MHz", 1105, 22, 150, 68, ST_CARD_ROSE, icon_size=42, accent="#881337")

    d.add_edge(b1, b2, "SF bits", EDGE_DARK, (1, 0.5), (0, 0.5), label_offset=(0, -12))
    d.add_edge(b2, b3, "k", EDGE_DARK, (1, 0.5), (0, 0.5), label_offset=(0, -12))
    d.add_edge(b3, b4, "Chirp", EDGE_DARK, (1, 0.5), (0, 0.5), label_offset=(0, -12))
    d.add_edge(b4, b5, "RF", EDGE_RED, (1, 0.5), (0, 0.5), label_offset=(0, -12))

    # Plot 1: Base up-chirp
    d.add_box("1. BASE UP-CHIRP (PREAMBLE)", 25, 125, 600, 410, ST_SWIM_GREEN, is_container=True)
    ox1, oy1 = 155, 465
    top_y, bot_y, mid_y = 205, 440, 322
    axis_st = "endArrow=block;endFill=1;strokeColor=#334155;strokeWidth=2;html=1;"
    dash_st = "endArrow=none;dashed=1;dashPattern=6 4;strokeColor=#94a3b8;strokeWidth=1.4;html=1;"
    d.add_line_pts(ox1, oy1, ox1, 175, axis_st)
    d.add_line_pts(ox1, oy1, 595, oy1, axis_st)
    d.add_line_pts(ox1, top_y, 575, top_y, dash_st)
    d.add_line_pts(ox1, bot_y, 575, bot_y, dash_st)

    lbl_st = f"text;html=1;strokeColor=none;fillColor=none;align=right;verticalAlign=middle;fontSize=24;fontStyle=1;fontColor=#334155;fontFamily={FONT};"
    d.add_box("f_max", 45, top_y - 16, 100, 32, lbl_st, is_container=True)
    d.add_box("f_0", 45, mid_y - 16, 100, 32, lbl_st, is_container=True)
    d.add_box("f_min", 45, bot_y - 16, 100, 32, lbl_st, is_container=True)
    d.add_box("f", 122, 160, 28, 26, f"text;html=1;strokeColor=none;fillColor=none;fontSize=24;fontStyle=1;fontColor=#15803d;fontFamily={FONT};", is_container=True)
    d.add_box("Time t (T_s = 2^SF / BW)", 240, 478, 280, 30, f"text;html=1;strokeColor=none;fillColor=none;align=center;fontSize=24;fontStyle=1;fontColor=#334155;fontFamily={FONT};", is_container=True)

    chirp_green = "endArrow=none;strokeColor=#16a34a;strokeWidth=3.5;html=1;"
    d.add_line_pts(175, bot_y, 360, top_y, chirp_green)
    d.add_line_pts(360, top_y, 360, bot_y, dash_st)
    d.add_line_pts(360, bot_y, 545, top_y, chirp_green)

    # Plot 2: Modulated chirp for symbol k
    d.add_box("2. MODULATED CHIRP (SYMBOL k)", 655, 125, 600, 410, ST_SWIM_BLUE, is_container=True)
    ox2, oy2 = 785, 465
    d.add_line_pts(ox2, oy2, ox2, 175, axis_st)
    d.add_line_pts(ox2, oy2, 1225, oy2, axis_st)
    d.add_line_pts(ox2, top_y, 1205, top_y, dash_st)
    d.add_line_pts(ox2, bot_y, 1205, bot_y, dash_st)

    d.add_box("f_max", 675, top_y - 16, 100, 32, lbl_st, is_container=True)
    d.add_box("f_k", 675, 308, 100, 32, f"text;html=1;strokeColor=none;fillColor=none;align=right;verticalAlign=middle;fontSize=24;fontStyle=1;fontColor=#e11d48;fontFamily={FONT};", is_container=True)
    d.add_box("f_min", 675, bot_y - 16, 100, 32, lbl_st, is_container=True)
    d.add_box("f", 752, 160, 28, 26, f"text;html=1;strokeColor=none;fillColor=none;fontSize=24;fontStyle=1;fontColor=#0369a1;fontFamily={FONT};", is_container=True)
    d.add_box("Time t (BW = 125 kHz, SF = 7)", 855, 478, 300, 30, f"text;html=1;strokeColor=none;fillColor=none;align=center;fontSize=24;fontStyle=1;fontColor=#334155;fontFamily={FONT};", is_container=True)

    chirp_blue = "endArrow=none;strokeColor=#0284c7;strokeWidth=3.5;html=1;"
    wrap_dash = "endArrow=none;dashed=1;dashPattern=5 4;strokeColor=#e11d48;strokeWidth=2.2;html=1;"
    d.add_line_pts(805, 324, 995, top_y, chirp_blue)
    d.add_line_pts(995, top_y, 995, bot_y, wrap_dash)
    d.add_line_pts(995, bot_y, 1195, 324, chirp_blue)

    d.save("02_nguyen_ly_dieu_che_lora_css.drawio")
    return d


# ══════════════════════════════════════════════════════════════════════════
# 3. Multi-channel LoRaWAN star topology
# ══════════════════════════════════════════════════════════════════════════
def build_fig03():
    d = DrawioBuilder("03_kien_truc_mang_lorawan_star", 1320, 440)

    d.add_box("END-NODES (ESP32 + SX1278)", 25, 20, 310, 400, ST_SWIM_GREEN, is_container=True)
    d.add_box("MULTI-CHANNEL GATEWAY", 435, 20, 460, 400, ST_SWIM_BLUE, is_container=True)
    d.add_box("SERVER & APPLICATION", 995, 20, 300, 400, ST_SWIM_PURP, is_container=True)

    ys = [80, 195, 310]
    nodes = [
        ("Node A (10 m)", "433.175 MHz"),
        ("Node B (40 m)", "433.375 MHz"),
        ("Node C (60 m)", "433.575 MHz"),
    ]
    ch_ids = []
    for i, (nm, freq) in enumerate(nodes):
        y = ys[i]
        nid = d.add_icon_card("esp32_board", nm, freq, 45, y, 270, 82, ST_CARD_GREEN, icon_size=46, accent="#14532d")
        cid = d.add_box(f"Ra-02 #{i+1}\n{freq}", 460, y + 6, 165, 70, ST_FILL_BLUE)
        ch_ids.append(cid)
        d.add_edge(nid, cid, f"CH{i+1}", EDGE_GREEN, (1, 0.5), (0, 0.5), label_offset=(0, -12))

    gw_hub = d.add_top_icon_card("rpi_board", "Raspberry Pi CM4\nSPI0 • 3-ch RX", 685, 130, 185, 210, ST_CARD_BLUE, icon_size=58, font_color="#0c4a6e")
    d.add_edge(ch_ids[0], gw_hub, "", EDGE_BLUE, (1, 0.5), (0, 0.25), waypoints=[(655, ys[0] + 41), (655, 182)])
    d.add_edge(ch_ids[1], gw_hub, "", EDGE_BLUE, (1, 0.5), (0, 0.5))
    d.add_edge(ch_ids[2], gw_hub, "", EDGE_BLUE, (1, 0.5), (0, 0.75), waypoints=[(655, ys[2] + 41), (655, 288)])

    ns = d.add_icon_card("server", "Network Server", "Filtering & Dispatch", 1018, 95, 254, 92, ST_CARD_PURP, icon_size=48, accent="#4c1d95")
    app = d.add_icon_card("dashboard", "Web Dashboard", "Monitor & CSV Logs", 1018, 275, 254, 92, ST_CARD_AMBER, icon_size=48, accent="#78350f")

    d.add_edge(gw_hub, ns, "TCP/IP", EDGE_BLUE, (1, 0.35), (0, 0.5), waypoints=[(945, 204), (945, 141)], label_offset=(0, -12))
    d.add_edge(ns, app, "JSON / MQTT", EDGE_PURP, (0.5, 1), (0.5, 0), label_offset=(54, 0))

    d.save("03_kien_truc_mang_lorawan_star.drawio")
    return d


# ══════════════════════════════════════════════════════════════════════════
# 4. Cloud AI vs Edge TinyML
# ══════════════════════════════════════════════════════════════════════════
def build_fig04():
    d = DrawioBuilder("04_so_sanh_cloud_ai_vs_edge_tinyml", 1280, 490)

    # Zone 1: Cloud AI
    d.add_box("1. CENTRALIZED CLOUD AI (DOWNLINK-DEPENDENT)", 25, 20, 1230, 230, ST_SWIM_AMBER, is_container=True)
    c1 = d.add_icon_card("sensor_node", "End-Node", "Sensors & RF", 50, 72, 220, 82, ST_CARD_SLATE, icon_size=44, accent="#0f172a")
    c2 = d.add_icon_card("wireless_router", "Gateway", "Packet Forwarder", 355, 72, 220, 82, ST_CARD_BLUE, icon_size=44, accent="#0369a1")
    c3 = d.add_icon_card("cloud", "Cloud AI", "Channel Prediction", 660, 72, 220, 82, ST_CARD_AMBER, icon_size=44, accent="#92400e")
    c4 = d.add_icon_card("tower", "Downlink RF", "Channel Command", 965, 72, 260, 82, ST_CARD_ROSE, icon_size=44, accent="#9f1239")

    d.add_edge(c1, c2, "Uplink", EDGE_DARK, (1, 0.5), (0, 0.5), label_offset=(0, -12))
    d.add_edge(c2, c3, "Internet", EDGE_DARK, (1, 0.5), (0, 0.5), label_offset=(0, -12))
    d.add_edge(c3, c4, "Cmd", EDGE_DARK, (1, 0.5), (0, 0.5), label_offset=(0, -12))
    d.add_edge(c4, c1, "Downlink hop command (high latency & airtime)", EDGE_DASH, (0.5, 1), (0.5, 1), waypoints=[(1095, 212), (160, 212)], label_offset=(0, -12))

    # Zone 2: Edge TinyML
    d.add_box("2. AUTONOMOUS EDGE TINYML ON END-NODE", 25, 275, 1230, 190, ST_SWIM_GREEN, is_container=True)
    e1 = d.add_box("Local FIFO\nBuffer 10×9", 50, 338, 210, 84, ST_FILL_GREEN)
    e2 = d.add_icon_card("tensorflow", "TinyML (ESP32)", "GRU-RNN TFLM", 345, 338, 250, 84, ST_CARD_GREEN, icon_size=44, accent="#14532d")
    e3 = d.add_icon_card("brain", "ArgMax", "Local Selection", 680, 338, 240, 84, ST_CARD_GREEN, icon_size=44, accent="#14532d")
    e4 = d.add_icon_card("lora_module", "SX1278 TX", "Autonomous Hop", 1005, 338, 225, 84, ST_CARD_BLUE, icon_size=44, accent="#0369a1")

    d.add_edge(e1, e2, "Features", EDGE_GREEN, (1, 0.5), (0, 0.5), label_offset=(0, -12))
    d.add_edge(e2, e3, "Softmax", EDGE_GREEN, (1, 0.5), (0, 0.5), label_offset=(0, -12))
    d.add_edge(e3, e4, "Ch k*", EDGE_GREEN, (1, 0.5), (0, 0.5), label_offset=(0, -12))

    d.save("04_so_sanh_cloud_ai_vs_edge_tinyml.drawio")
    return d


# ══════════════════════════════════════════════════════════════════════════
# 5. TinyML channel selection framework
# ══════════════════════════════════════════════════════════════════════════
def build_fig05():
    d = DrawioBuilder("05_bai_toan_lua_chon_kenh_tinyml", 1320, 680)

    # Tier 1: Offline training server
    d.add_box("TIER 1: OFFLINE TRAINING SERVER", 25, 20, 1170, 165, ST_SWIM_PURP, is_container=True)
    s_data   = d.add_icon_card("database", "RF Channel Logs", "10×9 Window", 55, 72, 290, 86, ST_CARD_PURP, icon_size=46, accent="#4c1d95")
    s_train  = d.add_icon_card("python", "TinyML Training", "5 Keras Models", 465, 72, 290, 86, ST_CARD_PURP, icon_size=46, accent="#4c1d95")
    s_export = d.add_icon_card("tensorflow", "TFLite Exporter", "Export model.h", 875, 72, 290, 86, ST_CARD_ROSE, icon_size=46, accent="#881337")

    d.add_edge(s_data, s_train, "CSV", EDGE_DARK, (1, 0.5), (0, 0.5), label_offset=(0, -12))
    d.add_edge(s_train, s_export, "Weights", EDGE_RED, (1, 0.5), (0, 0.5), label_offset=(0, -12))

    # Tier 2: CM4 gateway
    d.add_box("TIER 2: MULTI-CHANNEL GATEWAY (CM4)", 25, 240, 1170, 165, ST_SWIM_BLUE, is_container=True)
    gw_log = d.add_icon_card("dashboard", "CSV Log & Web UI", "Stream RSSI, SNR", 55, 292, 290, 86, ST_CARD_PURP, icon_size=46, accent="#4c1d95")
    gw_cm4 = d.add_icon_card("rpi_board", "CM4 Daemon", "Decode & DIO0 IRQ", 465, 292, 290, 86, ST_CARD_BLUE, icon_size=46, accent="#0c4a6e")
    gw_rx  = d.add_icon_card("lora_module", "3× SX1278 RX", "433.175 / 375 / 575", 875, 292, 290, 86, ST_CARD_BLUE, icon_size=46, accent="#0c4a6e")

    d.add_edge(gw_rx, gw_cm4, "SPI0 / DIO0", EDGE_DARK, (0, 0.5), (1, 0.5), label_offset=(0, -12))
    d.add_edge(gw_cm4, gw_log, "CSI", EDGE_DARK, (0, 0.5), (1, 0.5), label_offset=(0, -12))

    # Tier 3: ESP32 end-node
    d.add_box("TIER 3: AUTONOMOUS END-NODE (ESP32)", 25, 460, 1170, 165, ST_SWIM_GREEN, is_container=True)
    n_fifo = d.add_box("FIFO Window 10×9\n& Z-Score", 55, 512, 290, 86, ST_FILL_GREEN)
    n_ml   = d.add_icon_card("esp32_board", "TFLM Engine", "ArgMax Policy", 465, 512, 290, 86, ST_CARD_GREEN, icon_size=46, accent="#14532d")
    n_tx   = d.add_icon_card("lora_module", "SX1278 TX", "Tune & Transmit", 875, 512, 290, 86, ST_CARD_BLUE, icon_size=46, accent="#0c4a6e")

    d.add_edge(n_fifo, n_ml, "90 features", EDGE_GREEN, (1, 0.5), (0, 0.5), label_offset=(0, -12))
    d.add_edge(n_ml, n_tx, "Ch k*", EDGE_GREEN, (1, 0.5), (0, 0.5), label_offset=(0, -12))

    # Inter-tier links
    d.add_edge(gw_log, s_data, "TCP/IP", EDGE_DARK, (0.5, 0), (0.5, 1), label_offset=(45, 0))
    d.add_edge(n_tx, gw_rx, "LoRa RF 433 MHz", EDGE_DARK, (0.5, 0), (0.5, 1), label_offset=(-85, 0))
    d.add_edge(
        s_export, n_ml, "Flash model.h to ESP32", EDGE_RED,
        exit_port=(1, 0.5), entry_port=(0.5, 1),
        waypoints=[(1265, 115), (1265, 650), (610, 650)],
        label_offset=(0, -12), label_pos=0.45
    )

    d.save("05_bai_toan_lua_chon_kenh_tinyml.drawio")
    return d


# ══════════════════════════════════════════════════════════════════════════
# 6. Experimental system block diagram
# ══════════════════════════════════════════════════════════════════════════
def build_fig06():
    d = DrawioBuilder("06_so_do_khoi_toan_he_thong", 1360, 520)

    d.add_box("END-NODES (TX)", 25, 20, 320, 480, ST_SWIM_GREEN, is_container=True)
    d.add_box("433 MHz RF CHANNELS", 435, 20, 320, 480, ST_SWIM_AMBER, is_container=True)
    d.add_box("MULTI-CHANNEL GATEWAY (CM4)", 845, 20, 490, 480, ST_SWIM_BLUE, is_container=True)

    ys = [82, 205, 328]
    nodes = [("Node A (10 m)", "Short range • ESP32"), ("Node B (40 m)", "Mid range • ESP32"), ("Node C (60 m)", "NLOS • ESP32")]
    chs = ["CH1: 433.175 MHz\n(BW 125 kHz)", "CH2: 433.375 MHz\n(BW 125 kHz)", "CH3: 433.575 MHz\n(BW 125 kHz)"]
    rx_lbls = ["Ra-02 #1 (CE0)", "Ra-02 #2 (CE1)", "Ra-02 #3 (CS2)"]

    rx_ids = []
    for i in range(3):
        y = ys[i]
        nid = d.add_icon_card("esp32_board", nodes[i][0], nodes[i][1], 45, y, 280, 82, ST_CARD_GREEN, icon_size=44, accent="#14532d")
        cid = d.add_box(chs[i], 460, y, 270, 82, ST_FILL_AMBER)
        rid = d.add_icon_card("lora_module", rx_lbls[i], f"433.{175 + i*200} MHz", 870, y, 210, 82, ST_CARD_BLUE, icon_size=38, accent="#0c4a6e")
        rx_ids.append(rid)

        d.add_edge(nid, cid, "RF", EDGE_GREEN, (1, 0.5), (0, 0.5), label_offset=(0, -12))
        d.add_edge(cid, rid, f"CH{i+1}", EDGE_BLUE, (1, 0.5), (0, 0.5), label_offset=(0, -12))

    d.add_box("Δf = 200 kHz | SF7", 460, 434, 270, 46, ST_CARD_SLATE)

    cm4 = d.add_top_icon_card("rpi_board", "Raspberry Pi CM4\n3 RX Threads", 1135, 82, 175, 132, ST_CARD_BLUE, icon_size=48, font_color="#0c4a6e")
    csv = d.add_icon_card("database", "Log CSV", "RSSI, SNR", 1135, 250, 175, 82, ST_CARD_PURP, icon_size=38, accent="#4c1d95")
    ui  = d.add_icon_card("dashboard", "Web UI", "Monitor", 1135, 378, 175, 82, ST_CARD_AMBER, icon_size=38, accent="#78350f")

    d.add_edge(rx_ids[0], cm4, "", EDGE_DARK, (1, 0.5), (0, 0.25), waypoints=[(1108, ys[0] + 41), (1108, 115)])
    d.add_edge(rx_ids[1], cm4, "", EDGE_DARK, (1, 0.5), (0, 0.5), waypoints=[(1108, ys[1] + 41), (1108, 148)])
    d.add_edge(rx_ids[2], cm4, "", EDGE_DARK, (1, 0.5), (0, 0.75), waypoints=[(1108, ys[2] + 41), (1108, 181)])
    d.add_edge(cm4, csv, "Ghi", EDGE_PURP, (0.5, 1), (0.5, 0), label_offset=(26, 0))
    d.add_edge(csv, ui, "Display", EDGE_DARK, (0.5, 1), (0.5, 0), label_offset=(42, 0))

    d.save("06_so_do_khoi_toan_he_thong.drawio")
    return d


# ══════════════════════════════════════════════════════════════════════════
# 7. LoRa packet frame structure
# ══════════════════════════════════════════════════════════════════════════
def build_fig07():
    d = DrawioBuilder("07_dinh_dang_khung_truyen_goi_tin", 1320, 195)

    cell_b = "whiteSpace=wrap;html=1;strokeWidth=1.8;fontSize=24;fontStyle=1;fontFamily=" + FONT + ";"
    d.add_box("DATA COLLECTION PAYLOAD (ASCII STREAM, N ∈ {30, 74, 118, 162, 206, 242} BYTES)", 25, 20, 1270, 155, ST_SWIM_BLUE, is_container=True)
    d.add_box("PHY Header\n(Explicit SX1278)", 50, 70, 195, 84, cell_b + "fillColor=#f1f5f9;strokeColor=#475569;fontColor=#0f172a;")
    d.add_box("NODE_ID\n1 Byte ('A'/'B'/'C')", 245, 70, 210, 84, cell_b + "fillColor=#e0f2fe;strokeColor=#0284c7;fontColor=#0c4a6e;")
    d.add_box("packetCount + '*'\nASCII \"%u*\"", 455, 70, 225, 84, cell_b + "fillColor=#f3e8ff;strokeColor=#7c3aed;fontColor=#4c1d95;")
    d.add_box("Padding Digits ('0'..'9')\nPad to target N bytes", 680, 70, 410, 84, cell_b + "fillColor=#fef3c7;strokeColor=#d97706;fontColor=#78350f;")
    d.add_box("CRC-16\n(2 B hardware)", 1090, 70, 180, 84, cell_b + "fillColor=#ffe4e6;strokeColor=#e11d48;fontColor=#881337;")

    d.save("07_dinh_dang_khung_truyen_goi_tin.drawio")
    return d


# ══════════════════════════════════════════════════════════════════════════
# 8. Five TinyML architectures
# ══════════════════════════════════════════════════════════════════════════
def build_fig08():
    d = DrawioBuilder("08_5_kien_truc_tinyml", 1420, 620)

    cols = [
        ("1. BASELINE FCNN", ST_HDR_BLUE, ST_FILL_BLUE, ST_CARD_BLUE, [
            "Input Vector (90)", "Dense (16, ReLU)", "Dropout (0.15)", "Dense (12, ReLU)", "Dense (3, Softmax)"
        ], "1,699 params | 8.84 KB\nAcc: 90.41%"),
        ("2. 1D-CNN", ST_HDR_PURP, ST_FILL_PURP, ST_CARD_PURP, [
            "Input Tensor (10×9)", "Conv1D (16, k=3) + BN", "MaxPooling1D (2)", "Conv1D (32, k=3) + GAP", "Dense (16) → Dense (3)"
        ], "2,659 params | 16.34 KB\nAcc: 90.30%"),
        ("3. GRU RNN", ST_HDR_AMBER, ST_FILL_AMBER, ST_CARD_AMBER, [
            "Input Tensor (10×9)", "GRU (16, unroll)", "Dropout (0.15)", "Dense (16, ReLU)", "Dense (3, Softmax)"
        ], "1,619 params | 42.32 KB\nAcc: 90.12%"),
        ("4. SEPARABLE CNN ★", ST_HDR_GREEN, ST_FILL_GREEN, ST_CARD_GREEN, [
            "Input Tensor (10×9)", "SepConv1D (16, k=3)", "SepConv1D (32, k=3)", "GlobalAvgPool1D", "Dropout → Dense (3)"
        ], "878 params | 9.00 KB\nAcc: 88.81%"),
        ("5. RESNET-1D", ST_HDR_ROSE, ST_FILL_ROSE, ST_CARD_ROSE, [
            "Input Tensor (10×9)", "Conv1D (16, k=3)", "ResBlock (2× Conv1D)", "Residual Add (+x)", "GAP1D → Dense (3)"
        ], "2,339 params | 14.73 KB\nAcc: 90.30%"),
    ]

    w_col = 246
    gap = 34
    x0 = 25
    for c_idx, (title, hdr_st, layer_st, ftr_st, stack, footer) in enumerate(cols):
        cx = x0 + c_idx * (w_col + gap)
        d.add_box(title, cx, 20, w_col, 44, hdr_st)
        prev_lid = None
        for l_idx, l_txt in enumerate(stack):
            ly = 86 + l_idx * 80
            cur_st = ST_CARD_SLATE if l_idx == 0 else layer_st
            lid = d.add_box(l_txt, cx + 6, ly, w_col - 12, 50, cur_st)
            if prev_lid is not None:
                d.add_edge(prev_lid, lid, "", EDGE_DARK, (0.5, 1), (0.5, 0))
            prev_lid = lid

        if c_idx == 4:
            d.add_line_pts(
                cx + w_col - 6, 191, cx + w_col - 6, 351,
                "edgeStyle=orthogonalEdgeStyle;rounded=1;strokeColor=#e11d48;strokeWidth=2.2;endArrow=block;endFill=1;html=1;",
                label="+x", pts=[(cx + w_col + 14, 191), (cx + w_col + 14, 351)]
            )

        d.add_icon_card(
            "tensorflow" if c_idx == 3 else "brain",
            footer.split("\n")[0], footer.split("\n")[1],
            cx, 512, w_col, 82, ftr_st, icon_size=36,
            accent="#14532d" if c_idx == 3 else "#0f172a"
        )

    d.save("08_5_kien_truc_tinyml.drawio")
    return d


# ══════════════════════════════════════════════════════════════════════════
# 9. Data processing pipeline
# ══════════════════════════════════════════════════════════════════════════
def build_fig09():
    d = DrawioBuilder("09_pipeline_xu_ly_du_lieu", 1320, 440)

    steps = [
        ("database", "1. Parse Logs", "3 nodes & 3 ch", ST_CARD_BLUE, "#0369a1"),
        ("lora_module", "2. Impute Loss", "Missing ID -> -1000", ST_CARD_PURP, "#6b21a8"),
        ("router", "3. Window 10×9", "9 RF features", ST_CARD_AMBER, "#92400e"),
        ("python", "4. Z-Score Scale", "z = (x - μ)/σ", ST_CARD_GREEN, "#15803d"),
    ]
    s_ids = []
    for i, (ico, t, sub, st, ac) in enumerate(steps):
        sx = 25 + i * 330
        sid = d.add_icon_card(ico, t, sub, sx, 25, 275, 92, st, icon_size=46, accent=ac)
        s_ids.append(sid)
        if i > 0:
            d.add_edge(s_ids[i - 1], sid, "", EDGE_DARK, (1, 0.5), (0, 0.5))

    d.add_box("NORMALIZED DATASET OUTPUTS", 25, 215, 1270, 200, ST_SWIM_GREEN, is_container=True)
    o1 = d.add_icon_card("database", "dataset_ready.csv", "19,440 samples × 90 dims", 60, 285, 340, 96, ST_CARD_GREEN, icon_size=48, accent="#14532d")
    o2 = d.add_icon_card("dashboard", "Split 60/20/20", "Train: 11,664 | Val/Test: 3,888", 490, 285, 340, 96, ST_CARD_BLUE, icon_size=48, accent="#0c4a6e")
    o3 = d.add_icon_card("esp32_board", "model.h Constants", "SCALER_MEAN & SCALE[9]", 920, 285, 340, 96, ST_CARD_AMBER, icon_size=48, accent="#78350f")

    d.add_edge(s_ids[2], o1, "Export CSV", EDGE_DARK, (0.5, 1), (0.5, 0), waypoints=[(822, 155), (230, 155)], label_offset=(0, -12), label_pos=-0.2)
    d.add_edge(s_ids[3], o2, "Split", EDGE_BLUE, (0.25, 1), (0.5, 0), waypoints=[(1084, 180), (660, 180)], label_offset=(0, -12), label_pos=0.1)
    d.add_edge(s_ids[3], o3, "Export .h", EDGE_GREEN, (0.65, 1), (0.5, 0), waypoints=[(1194, 180), (1090, 180)], label_offset=(62, 0), label_pos=0.35)

    d.save("09_pipeline_xu_ly_du_lieu.drawio")
    return d


# ══════════════════════════════════════════════════════════════════════════
# 10. Campus spatial testbed map
# ══════════════════════════════════════════════════════════════════════════
def build_fig10():
    import base64
    d = DrawioBuilder("10_bo_tri_thuc_dia_toa_nha", 820, 820)

    map_path = os.path.join(SCRIPT_DIR, "assets", "campus_map.jpg")
    with open(map_path, "rb") as f:
        map_b64 = base64.b64encode(f.read()).decode("ascii")
    map_uri = f"data:image/jpeg,{map_b64}"

    # Campus map background
    bg_style = f"shape=image;html=1;imageAspect=0;aspect=fixed;image={map_uri};"
    d.cells.append(
        f'<mxCell id="{d.cell_id}" value="" style="{bg_style}" vertex="1" parent="1">\n'
        f'  <mxGeometry x="{_sc(10)}" y="{_sc(10)}" width="{_sc(800)}" height="{_sc(800)}" as="geometry" />\n'
        f'</mxCell>'
    )
    d.boxes[str(d.cell_id)] = (_sc(10), _sc(10), _sc(800), _sc(800), True)
    d.cell_id += 1

    # Anchor at Gateway marker
    gw_pin = d.add_box("", 398, 200, 24, 24, "strokeColor=none;fillColor=none;", is_container=True)
    gw_lbl = d.add_icon_card("rpi_board", "Gateway CM4", "3× SX1278", 295, 76, 230, 60, ST_CARD_BLUE, icon_size=40, accent="#0c4a6e")
    d.add_edge(gw_lbl, gw_pin, "", EDGE_BLUE, (0.5, 1), (0.5, 0), label_offset=(0, 0))

    # Node positions
    na = d.add_icon_card("esp32_board", "Node A (10 m)", "Short range • ESP32", 140, 178, 195, 62, ST_CARD_GREEN, icon_size=38, accent="#14532d")
    nb = d.add_icon_card("esp32_board", "Node B (40 m)", "Mid range • ESP32", 495, 315, 200, 62, ST_CARD_AMBER, icon_size=38, accent="#92400e")
    nc = d.add_icon_card("sensor_node", "Node C (35 m)", "Khu xa • ESP32", 130, 465, 205, 62, ST_CARD_ROSE, icon_size=38, accent="#881337")

    rf_base = f"edgeStyle=none;html=1;dashed=1;dashPattern=8 4;strokeWidth=2.5;endArrow=block;endFill=1;fontSize=24;fontStyle=1;fontFamily={FONT};labelBackgroundColor=#ffffff;labelBorderColor=none;"
    d.add_edge(na, gw_pin, "5 m", rf_base + "strokeColor=#16a34a;fontColor=#15803d;", (1, 0.5), (0, 0.5), label_offset=(0, -14))
    d.add_edge(nb, gw_pin, "15 m", rf_base + "strokeColor=#d97706;fontColor=#92400e;", (0, 0.35), (1, 0.7), label_offset=(16, -12))
    d.add_edge(nc, gw_pin, "35 m", rf_base + "strokeColor=#e11d48;fontColor=#be123c;", (0.65, 0), (0.35, 1), label_offset=(-24, 0))

    d.save("10_bo_tri_thuc_dia_toa_nha.drawio")
    return d


# ══════════════════════════════════════════════════════════════════════════
# 11. FreeRTOS SMP firmware architecture
# ══════════════════════════════════════════════════════════════════════════
def build_fig11():
    d = DrawioBuilder("11_kien_truc_freertos_da_nhiem", 1320, 520)

    d.add_box("CORE 0 (PRO_CPU): RADIO", 25, 20, 380, 480, ST_SWIM_BLUE, is_container=True)
    d.add_box("INTER-TASK SYNC (IPC)", 495, 20, 310, 480, ST_SWIM_SLATE, is_container=True)
    d.add_box("CORE 1 (APP_CPU): TINYML & UI", 895, 20, 400, 480, ST_SWIM_GREEN, is_container=True)

    t_radio = d.add_icon_card("lora_module", "vTaskLoRaRadio (Prio 3)", "SPI SX1278 • DIO0 IRQ", 50, 120, 330, 115, ST_CARD_BLUE, icon_size=50, accent="#0c4a6e")
    hw_rf   = d.add_icon_card("tower", "433 MHz RF", "Hop to channel k*", 50, 340, 330, 100, ST_CARD_SLATE, icon_size=46, accent="#334155")
    d.add_edge(t_radio, hw_rf, "SPI0", EDGE_BLUE, (0.5, 1), (0.5, 0), label_offset=(28, 0))

    q_tx   = d.add_box("xTxQueue\nTX job queue", 520, 82, 260, 82, ST_FILL_BLUE)
    m_hist = d.add_box("xHistoryMutex\n10×9 history buffer", 520, 224, 260, 82, ST_FILL_AMBER)
    q_hop  = d.add_box("xHopDecisionQueue\nNext channel k*", 520, 366, 260, 82, ST_FILL_PURP)

    t_app = d.add_icon_card("sensor_node", "vTaskSensorApp (P1)", "Read & frame payload", 920, 78, 350, 90, ST_CARD_GREEN, icon_size=44, accent="#14532d")
    t_ml  = d.add_icon_card("tensorflow", "vTaskTinyML (P2)", "Z-Score & inference", 920, 220, 350, 90, ST_CARD_GREEN, icon_size=44, accent="#14532d")
    t_ui  = d.add_icon_card("oled", "vTaskDisplayUI (P0)", "OLED I2C (5 Hz)", 920, 375, 350, 90, ST_CARD_PURP, icon_size=44, accent="#4c1d95")

    d.add_edge(t_app, q_tx, "Push", EDGE_BLUE, (0, 0.5), (1, 0.5), label_offset=(0, -12))
    d.add_edge(q_tx, t_radio, "Pop", EDGE_BLUE, (0, 0.5), (1, 0.25), waypoints=[(445, 123), (445, 149)], label_offset=(0, -12), label_pos=-0.2)

    d.add_edge(t_radio, m_hist, "CSI", EDGE_DARK, (1, 0.75), (0, 0.5), waypoints=[(445, 206), (445, 265)], label_offset=(0, -12), label_pos=0.2)
    d.add_edge(m_hist, t_ml, "Read 10×9", EDGE_GREEN, (1, 0.5), (0, 0.5), label_offset=(0, -12))

    d.add_edge(t_ml, q_hop, "k*", EDGE_PURP, (0, 0.8), (1, 0.5), waypoints=[(845, 292), (845, 407)], label_offset=(0, -12), label_pos=-0.2)
    d.add_edge(q_hop, t_radio, "Hop ch", EDGE_RED, (0, 0.5), (0.85, 1), waypoints=[(445, 407), (445, 295), (330, 295)], label_offset=(0, -12), label_pos=-0.15)
    d.add_edge(t_ml, t_ui, "Update", EDGE_PURP, (0.5, 1), (0.5, 0), label_offset=(36, 0))

    d.save("11_kien_truc_freertos_da_nhiem.drawio")
    return d


# ══════════════════════════════════════════════════════════════════════════
# 12. ESP32 end-node wiring
# ══════════════════════════════════════════════════════════════════════════
def build_fig12():
    d = DrawioBuilder("12_so_do_noi_chan_end_node_esp32", 1320, 585)

    d.add_box("LORA SX1278 (RA-02)", 25, 20, 300, 425, ST_SWIM_GREEN, is_container=True)
    d.add_icon("lora_module", "Ra-02 (433 MHz)", 135, 56, 72, 72, font_size=24, font_color="#14532d")

    d.add_box("ESP32 DEVKIT V1", 480, 20, 350, 425, ST_SWIM_BLUE, is_container=True)
    d.add_icon("esp32_board", "Xtensa LX6 @ 240 MHz", 618, 56, 72, 72, font_size=24, font_color="#0c4a6e")

    d.add_box("OLED SSD1306", 990, 75, 305, 330, ST_SWIM_PURP, is_container=True)
    d.add_icon("oled", "I2C 0.96\" (0x3C)", 1092, 112, 100, 76, font_size=24, font_color="#4c1d95")

    spi_pins = [
        ("MOSI", "GPIO 27", EDGE_GREEN),
        ("MISO", "GPIO 19", EDGE_BLUE),
        ("SCK",  "GPIO 18", EDGE_DARK),
        ("NSS",  "GPIO 5",  EDGE_PURP),
        ("RST",  "GPIO 14", EDGE_RED),
        ("DIO0", "GPIO 26", EDGE_RED),
    ]
    for i, (sig, gpio, estyle) in enumerate(spi_pins):
        py = 175 + i * 35
        p_l = d.add_box(sig, 225, py, 82, 27, ST_FILL_GREEN)
        p_r = d.add_box(gpio, 498, py, 98, 27, ST_FILL_BLUE)
        d.add_edge(p_l, p_r, sig, estyle, (1, 0.5), (0, 0.5), label_offset=(0, -10))

    i2c_pins = [("GPIO 21", "SDA"), ("GPIO 22", "SCL")]
    for i, (gpio, sig) in enumerate(i2c_pins):
        py = 232 + i * 52
        p_l = d.add_box(gpio, 714, py, 98, 28, ST_FILL_BLUE)
        p_r = d.add_box(sig, 1008, py, 88, 28, ST_FILL_PURP)
        d.add_edge(p_l, p_r, f"I2C {sig}", EDGE_PURP, (1, 0.5), (0, 0.5), label_offset=(0, -11))

    pwr = d.add_icon_card("battery", "3.3V DC Rail", "100 µF // 100 nF bypass", 460, 485, 390, 78, ST_CARD_AMBER, icon_size=46, accent="#92400e")
    d.add_edge(pwr, d.add_box("VCC/GND", 125, 398, 92, 28, ST_FILL_AMBER), "3.3V", EDGE_RED, (0, 0.5), (0.5, 1), waypoints=[(171, 524)], label_offset=(0, -11), label_pos=-0.2)
    d.add_edge(pwr, d.add_box("3V3/GND", 609, 398, 92, 28, ST_FILL_AMBER), "3.3V", EDGE_RED, (0.5, 0), (0.5, 1), label_offset=(26, 0))
    d.add_edge(pwr, d.add_box("VCC/GND", 1096, 360, 92, 28, ST_FILL_AMBER), "3.3V", EDGE_RED, (1, 0.5), (0.5, 1), waypoints=[(1142, 524)], label_offset=(0, -11), label_pos=-0.2)

    d.save("12_so_do_noi_chan_end_node_esp32.drawio")
    return d


# ══════════════════════════════════════════════════════════════════════════
# 13. Multi-receiver CM4 gateway wiring
# ══════════════════════════════════════════════════════════════════════════
def build_fig13():
    d = DrawioBuilder("13_so_do_noi_chan_gateway_cm4", 1360, 540)

    mods = [
        ("Ra-02 #1 (433.175 MHz)", "NSS: 8 (CE0) | RST: 27 | DIO0: 22", "CE0 / DIO0: 22", ST_CARD_BLUE, EDGE_BLUE),
        ("Ra-02 #2 (433.375 MHz)", "NSS: 7 (CE1) | RST: 17 | DIO0: 18", "CE1 / DIO0: 18", ST_CARD_GREEN, EDGE_GREEN),
        ("Ra-02 #3 (433.575 MHz)", "NSS: 25 | RST: 24 | DIO0: 23",     "CS2 / DIO0: 23", ST_CARD_AMBER, EDGE_RED),
    ]
    m_ids = []
    for i, (t, sub, _, st, _) in enumerate(mods):
        my = 22 + i * 136
        mid = d.add_icon_card("lora_module", t, sub, 25, my, 385, 102, st, icon_size=48, accent="#0f172a")
        m_ids.append(mid)
    spi_bus = d.add_box("Bus SPI0 Chung (40-Pin)\nMOSI: 19 • MISO: 21 • SCLK: 23", 25, 442, 385, 72, ST_CARD_SLATE)

    cm4_box = d.add_box("RASPBERRY PI CM4 (40-PIN GPIO)", 615, 22, 325, 492, ST_SWIM_BLUE, is_container=True)
    d.add_icon("rpi_board", "", 668, 72, 74, 74, label_pos="none")
    d.add_icon("rpi_logo", "", 805, 72, 70, 70, label_pos="none")
    d.add_box("BCM2711 @ 1.5 GHz\nLinux OS • spidev0", 635, 160, 285, 58, ST_CARD_BLUE)

    p_spi = d.add_box("SPI0 Interface (2 MHz)", 635, 442, 285, 72, ST_FILL_BLUE)
    d.add_edge(spi_bus, p_spi, "MOSI / MISO / SCLK", EDGE_DARK, (1, 0.5), (0, 0.5), label_offset=(0, -12))

    p_cs = d.add_box("Dedicated CS & DIO0\nCE0 (8) • CE1 (7) • CS2 (25)", 635, 250, 285, 155, ST_FILL_BLUE)
    for i, (_, _, edge_lbl, _, estyle) in enumerate(mods):
        entry_y = [0.22, 0.5, 0.78][i]
        wp_x = [535, 565, 595][i]
        l_pos = [-0.62, -0.58, -0.54][i]
        d.add_edge(
            m_ids[i], p_cs, edge_lbl, estyle,
            (1, 0.5), (0, entry_y),
            waypoints=[(wp_x, 73 + i * 136), (wp_x, 250 + int(155 * entry_y))],
            label_offset=(0, -12), label_pos=l_pos
        )

    d.add_box("GATEWAY SOFTWARE", 1040, 22, 295, 492, ST_SWIM_PURP, is_container=True)
    sw1 = d.add_icon_card("microchip", "C++ Threads", "3 DIO0 RX threads", 1060, 82, 255, 92, ST_CARD_PURP, icon_size=42, accent="#4c1d95")
    sw2 = d.add_icon_card("database", "Log CSV", "RSSI, SNR, Seq", 1060, 232, 255, 92, ST_CARD_BLUE, icon_size=42, accent="#0c4a6e")
    sw3 = d.add_icon_card("dashboard", "Web Dashboard", "Multi-channel UI", 1060, 382, 255, 92, ST_CARD_AMBER, icon_size=42, accent="#78350f")

    d.add_edge(cm4_box, sw1, "Threads", EDGE_PURP, (1, 0.21), (0, 0.5), label_offset=(0, -12))
    d.add_edge(sw1, sw2, "Ghi log", EDGE_BLUE, (0.5, 1), (0.5, 0), label_offset=(36, 0))
    d.add_edge(sw2, sw3, "HTTP", EDGE_DARK, (0.5, 1), (0.5, 0), label_offset=(28, 0))

    d.save("13_so_do_noi_chan_gateway_cm4.drawio")
    return d


def build_sx2pluto():
    """433 MHz Nodes A, B, C connected to the CM4 gateway with web data-collection dashboard."""
    d = DrawioBuilder("SX2Pluto", 1420, 540)

    d.add_box("END-NODES (433 MHz)", 25, 20, 320, 500, ST_SWIM_GREEN, is_container=True)
    d.add_box("433 MHz ISM RF CHANNELS", 425, 20, 310, 500, ST_SWIM_AMBER, is_container=True)
    d.add_box("MULTI-CHANNEL GATEWAY & WEB UI", 815, 20, 580, 500, ST_SWIM_BLUE, is_container=True)

    ys = [85, 210, 335]
    nodes = [
        ("Node A (5 m)", "ESP32 + Ra-02 • 433.175 MHz"),
        ("Node B (15 m)", "ESP32 + Ra-02 • 433.375 MHz"),
        ("Node C (35 m)", "ESP32 + Ra-02 • 433.575 MHz"),
    ]
    chs = [
        "CH0: 433.175 MHz\n(BW 125 kHz • SF7)",
        "CH1: 433.375 MHz\n(BW 125 kHz • SF7)",
        "CH2: 433.575 MHz\n(BW 125 kHz • SF7)",
    ]
    rxs = [
        ("Ra-02 #1", "433.175 MHz"),
        ("Ra-02 #2", "433.375 MHz"),
        ("Ra-02 #3", "433.575 MHz"),
    ]

    rx_ids = []
    for i in range(3):
        y = ys[i]
        nid = d.add_icon_card("esp32_board", nodes[i][0], nodes[i][1], 45, y, 280, 84, ST_CARD_GREEN, icon_size=44, accent="#14532d")
        cid = d.add_box(chs[i], 448, y, 264, 84, ST_FILL_AMBER)
        rid = d.add_icon_card("lora_module", rxs[i][0], rxs[i][1], 840, y, 205, 84, ST_CARD_BLUE, icon_size=38, accent="#0c4a6e")
        rx_ids.append(rid)

        d.add_edge(nid, cid, "TX", EDGE_GREEN, (1, 0.5), (0, 0.5), label_offset=(0, -14))
        d.add_edge(cid, rid, "RX", EDGE_BLUE, (1, 0.5), (0, 0.5), label_offset=(0, -14))

    d.add_box("Δf = 200 kHz | CR 4/5 | +17 dBm", 448, 444, 264, 48, ST_CARD_SLATE)

    cm4 = d.add_top_icon_card("rpi_board", "Raspberry Pi CM4 Gateway\n3-ch parallel RX (SPI0)", 1105, 85, 265, 134, ST_CARD_BLUE, icon_size=48, font_color="#0c4a6e")
    web = d.add_icon_card("dashboard", "Web Dashboard", "Control & Monitor", 1105, 265, 265, 92, ST_CARD_AMBER, icon_size=42, accent="#78350f")
    csv = d.add_icon_card("database", "CSV Logger", "RSSI, SNR, Packet_ID", 1105, 398, 265, 92, ST_CARD_PURP, icon_size=40, accent="#4c1d95")

    d.add_edge(rx_ids[0], cm4, "", EDGE_DARK, (1, 0.5), (0, 0.25), waypoints=[(1074, ys[0] + 42), (1074, 118)])
    d.add_edge(rx_ids[1], cm4, "", EDGE_DARK, (1, 0.5), (0, 0.5), waypoints=[(1074, ys[1] + 42), (1074, 152)])
    d.add_edge(rx_ids[2], cm4, "", EDGE_DARK, (1, 0.5), (0, 0.75), waypoints=[(1074, ys[2] + 42), (1074, 185)])

    d.add_edge(cm4, web, "Realtime", EDGE_BLUE, (0.5, 1), (0.5, 0), label_offset=(48, 0))
    d.add_edge(web, csv, "Export CSV", EDGE_PURP, (0.5, 1), (0.5, 0), label_offset=(48, 0))

    d.save("SX2Pluto.drawio")
    return d


def build_full_project_diagram(builders):
    diag_xmls = [b.to_diagram_xml(f"page_{b.title}", b.title) for b in builders]
    full_xml = "<mxfile host=\"app.diagrams.net\" agent=\"Antigravity\" version=\"21.0.0\" type=\"device\">\n" + "\n".join(diag_xmls) + "\n</mxfile>"
    for out_dir in (DOCS_FIGS_DIR, ROOT_FIGS_DIR):
        with open(os.path.join(out_dir, "full_project_diagrams.drawio"), "w", encoding="utf-8") as f:
            f.write(full_xml)
    print("  [OK] Saved: full_project_diagrams.drawio (13 pages)")


def validate_all_diagrams():
    print("\n[*] Validating generated XML...")
    all_valid = True
    for fname in sorted(os.listdir(ROOT_FIGS_DIR)):
        if fname.endswith(".drawio"):
            fpath = os.path.join(ROOT_FIGS_DIR, fname)
            try:
                tree = ET.parse(fpath)
                root = tree.getroot()
                if root.tag != "mxfile":
                    print(f"  [ERROR] {fname}: Root tag is not mxfile!")
                    all_valid = False
                else:
                    pages = root.findall("diagram")
                    print(f"  [OK] {fname}: valid ({len(pages)} pages)")
            except Exception as e:
                print(f"  [ERROR] {fname}: XML error: {e}")
                all_valid = False
    return all_valid


def main():
    print("=" * 72)
    print(" GENERATE 13 .DRAWIO ARCHITECTURE DIAGRAMS")
    print("=" * 72)
    builders = [
        build_fig01(), build_fig02(), build_fig03(), build_fig04(), build_fig05(),
        build_fig06(), build_fig07(), build_fig08(), build_fig09(), build_fig10(),
        build_fig11(), build_fig12(), build_fig13(),
    ]
    build_full_project_diagram(builders)
    build_sx2pluto()
    if validate_all_diagrams():
        print("\n[DONE] Generated all 13 .drawio diagrams and master file.")


if __name__ == "__main__":
    main()
