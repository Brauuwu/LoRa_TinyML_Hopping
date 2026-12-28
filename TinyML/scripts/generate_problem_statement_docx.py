#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
generate_problem_statement_docx.py
Generate a formatted Word document (.docx) summarizing the mathematical problem
formulation for LoRa TinyML Channel Hopping using final thesis parameters.
"""

import os
import docx
from docx.shared import Inches, Pt, Cm, RGBColor
from docx.enum.text import WD_ALIGN_PARAGRAPH
from docx.enum.table import WD_TABLE_ALIGNMENT, WD_ALIGN_VERTICAL
from docx.oxml import OxmlElement, parse_xml
from docx.oxml.ns import qn, nsdecls


def set_cell_background(cell, fill_hex):
    tcPr = cell._tc.get_or_add_tcPr()
    shd = parse_xml(f'<w:shd {nsdecls("w")} w:fill="{fill_hex}"/>')
    tcPr.append(shd)


def set_cell_margins(cell, top=100, bottom=100, left=140, right=140):
    tcPr = cell._tc.get_or_add_tcPr()
    tcMar = OxmlElement('w:tcMar')
    for m, val in [('top', top), ('bottom', bottom), ('left', left), ('right', right)]:
        node = OxmlElement(f'w:{m}')
        node.set(qn('w:w'), str(val))
        node.set(qn('w:type'), 'dxa')
        tcMar.append(node)
    tcPr.append(tcMar)


def set_table_borders(table, color="D3D3D3", sz="4", val="single"):
    tblPr = table._tbl.tblPr
    borders = parse_xml(
        f'<w:tblBorders {nsdecls("w")}>'
        f'  <w:top w:val="{val}" w:sz="{sz}" w:space="0" w:color="{color}"/>'
        f'  <w:bottom w:val="{val}" w:sz="{sz}" w:space="0" w:color="{color}"/>'
        f'  <w:left w:val="none"/>'
        f'  <w:right w:val="none"/>'
        f'  <w:insideH w:val="{val}" w:sz="{sz}" w:space="0" w:color="{color}"/>'
        f'  <w:insideV w:val="{val}" w:sz="{sz}" w:space="0" w:color="{color}"/>'
        f'</w:tblBorders>'
    )
    tblPr.append(borders)


def add_callout(doc, text, title="NOTE", border_color="1E3A8A", bg_color="F0F4F8"):
    tbl = doc.add_table(rows=1, cols=1)
    tbl.alignment = WD_TABLE_ALIGNMENT.CENTER
    tbl.autofit = False
    tbl.columns[0].width = Cm(16.5)
    cell = tbl.cell(0, 0)
    cell.width = Cm(16.5)
    set_cell_background(cell, bg_color)
    set_cell_margins(cell, top=120, bottom=120, left=200, right=180)
    tcPr = cell._tc.get_or_add_tcPr()
    borders = parse_xml(
        f'<w:tcBorders {nsdecls("w")}>'
        f'  <w:left w:val="single" w:sz="36" w:space="0" w:color="{border_color}"/>'
        f'  <w:top w:val="none"/><w:right w:val="none"/><w:bottom w:val="none"/>'
        f'</w:tcBorders>'
    )
    tcPr.append(borders)
    p = cell.paragraphs[0]
    p.paragraph_format.space_before = Pt(0)
    p.paragraph_format.space_after = Pt(2)
    r_title = p.add_run(title + "\n")
    r_title.bold = True
    r_title.font.name = "Segoe UI"
    r_title.font.size = Pt(10.5)
    r_title.font.color.rgb = RGBColor(0x1E, 0x3A, 0x8A)
    r_text = p.add_run(text)
    r_text.font.name = "Segoe UI"
    r_text.font.size = Pt(10)
    r_text.font.color.rgb = RGBColor(0x2D, 0x37, 0x48)
    doc.add_paragraph().paragraph_format.space_after = Pt(6)


def generate_docx(output_docx_path):
    doc = docx.Document()
    for section in doc.sections:
        section.top_margin = Cm(2.0)
        section.bottom_margin = Cm(2.0)
        section.left_margin = Cm(2.5)
        section.right_margin = Cm(2.0)
        hp = section.header.paragraphs[0]
        hp.alignment = WD_ALIGN_PARAGRAPH.RIGHT
        hrun = hp.add_run("Problem Statement — LoRa TinyML Channel Hopping")
        hrun.font.name = "Segoe UI"
        hrun.font.size = Pt(8.5)
        hrun.font.color.rgb = RGBColor(0x71, 0x80, 0x96)
        fp = section.footer.paragraphs[0]
        fp.alignment = WD_ALIGN_PARAGRAPH.CENTER
        frun = fp.add_run("Page ")
        frun.font.name = "Segoe UI"
        frun.font.size = Pt(9)
        fldSimple = OxmlElement('w:fldSimple')
        fldSimple.set(qn('w:instr'), 'PAGE')
        fp._p.append(fldSimple)

    style_normal = doc.styles['Normal']
    style_normal.font.name = 'Segoe UI'
    style_normal.font.size = Pt(10.5)
    style_normal.font.color.rgb = RGBColor(0x1A, 0x20, 0x2C)

    def add_heading(text, level=1):
        p = doc.add_paragraph()
        p.paragraph_format.space_before = Pt(14 if level == 1 else 10)
        p.paragraph_format.space_after = Pt(6 if level == 1 else 4)
        p.paragraph_format.keep_with_next = True
        run = p.add_run(text)
        run.bold = True
        run.font.name = "Segoe UI"
        run.font.size = Pt(13.5 if level == 1 else 11.5)
        run.font.color.rgb = RGBColor(0x1E, 0x3A, 0x8A) if level == 1 else RGBColor(0x2B, 0x6C, 0xB0)
        return p

    def add_p(text):
        p = doc.add_paragraph(text)
        p.paragraph_format.space_after = Pt(5)
        p.alignment = WD_ALIGN_PARAGRAPH.JUSTIFY
        return p

    def add_math(text):
        p = doc.add_paragraph()
        p.alignment = WD_ALIGN_PARAGRAPH.CENTER
        p.paragraph_format.space_before = Pt(4)
        p.paragraph_format.space_after = Pt(4)
        r = p.add_run(text)
        r.font.name = "Cambria Math"
        r.font.size = Pt(10.5)
        r.font.color.rgb = RGBColor(0x0F, 0x17, 0x2A)
        return p

    p_title = doc.add_paragraph()
    p_title.alignment = WD_ALIGN_PARAGRAPH.CENTER
    r_title = p_title.add_run("PROBLEM STATEMENT & SYSTEM MODELING\nLoRa TinyML Adaptive Channel Hopping")
    r_title.bold = True
    r_title.font.size = Pt(16)
    r_title.font.color.rgb = RGBColor(0x1E, 0x3A, 0x8A)

    add_callout(
        doc,
        "Formal problem statement for distributed autonomous LoRa 433 MHz channel selection "
        "on ESP32 end-nodes using TensorFlow Lite Micro (GRU-RNN, float32 FlatBuffer).",
        "OBJECTIVE",
    )

    add_heading("1. Context and Motivation", 1)
    add_p("LoRaWAN Class A relies on Pure ALOHA without Listen-Before-Talk. As payload size grows from 30 B to 242 B (maximum LoRaWAN 1.0.x application payload within a 255 B SX1278 PHY frame with 13 B overhead), Time-on-Air increases significantly, expanding the vulnerable collision window (2 * ToA).")
    add_p("Fixed-channel nodes suffer persistent collisions and fading, while random channel hopping is blind to link quality and incurs high unnecessary hop overhead.")

    add_heading("2. Radio System Model", 1)
    add_math("Nodes: N = {A, B, C}   |   Channels: F = {433.175, 433.375, 433.575} MHz")
    add_p("RF configuration: SF7, BW = 125 kHz, CR = 4/5, preamble = 8 symbols, TX power = +17 dBm (PA_BOOST), sync word 0x12. Node distances: A = 10 m, B = 40 m, C = 60 m (NLOS). Nominal interval: 3000 ms + 0..500 ms random jitter. Closed-loop ACK timeout: 1500 ms.")

    add_heading("3. Feature Representation and Labeling", 1)
    add_p("Each end-node maintains a 10-step sliding window of 9 features (90 floats): is_loss, rssi (-120 dBm on loss), snr (-20 dB on loss), payload_size, rolling_loss_10, consecutive_losses, delta_rssi, delta_snr, and current_channel. Features are standardized with Z-score parameters embedded directly into model.h.")
    add_math("y(t+1) = c_cur if received, else argmax_{c != c_cur} (RSSI_c + SNR_c)  [penalty -1000 on loss]")

    add_heading("4. Multi-Objective Formulation and Edge Constraints", 1)
    add_math("O1: minimize collisions / packet loss    |    O2: minimize unnecessary channel hops")
    add_p("ESP32 deployment constraints (measured firmware build):")
    tbl = doc.add_table(rows=6, cols=2)
    tbl.alignment = WD_TABLE_ALIGNMENT.CENTER
    set_table_borders(tbl)
    rows = [
        ("Selected Model", "GRU-RNN (1,619 params, unroll=True, float32)"),
        ("Test Accuracy / Loss / MAE", "88.99% / 0.3097 / 0.1081"),
        ("TFLite FlatBuffer Size", "42,016 bytes (~41.03 KB)"),
        ("Tensor Arena (SRAM)", "48 KB static allocation"),
        ("Total ESP32 Flash / SRAM", "37.6% Flash (493,221 B) / 22.7% SRAM (74,500 B)"),
        ("Dataset Split (19,440 samples)", "60% Train / 20% Val / 20% Test (11,664 / 3,888 / 3,888)"),
    ]
    for i, (k, v) in enumerate(rows):
        tbl.cell(i, 0).text = k
        tbl.cell(i, 1).text = v
        set_cell_background(tbl.cell(i, 0), "EDF2F7")
        set_cell_margins(tbl.cell(i, 0), 80, 80, 120, 120)
        set_cell_margins(tbl.cell(i, 1), 80, 80, 120, 120)

    os.makedirs(os.path.dirname(output_docx_path), exist_ok=True)
    doc.save(output_docx_path)
    print(f"[OK] Generated Word document: {output_docx_path}")


if __name__ == "__main__":
    out_path = os.path.abspath(os.path.join(os.path.dirname(__file__), "../../docs/PROBLEM_STATEMENT.docx"))
    generate_docx(out_path)
