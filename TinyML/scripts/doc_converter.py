#!/usr/bin/env python3
"""doc_converter.py - Convert documents (PDF, DOCX, PPTX) to Markdown/JSON/HTML via Docling."""

import sys
import subprocess
from pathlib import Path

def convert_document(input_file: str, output_dir: str = None, to_format: str = "md"):
    inp = Path(input_file).resolve()
    if not inp.exists():
        print(f"Error: File not found: {inp}")
        sys.exit(1)
        
    out = Path(output_dir).resolve() if output_dir else inp.parent
    out.mkdir(parents=True, exist_ok=True)
    
    cmd = [
        r"C:\Users\HieuVi\.local\bin\uv.exe", "tool", "run", "docling",
        "convert", str(inp),
        "--to", to_format,
        "--output", str(out),
        "--device", "cpu"
    ]
    
    print(f"[*] Converting {inp.name} -> {to_format} into {out}...")
    res = subprocess.run(cmd, capture_output=True, text=True)
    if res.returncode == 0:
        print(f"[+] Done! Output saved in: {out}")
    else:
        print(f"[-] Failed: {res.stderr}")

if __name__ == "__main__":
    if len(sys.argv) < 2:
        print("Usage: python doc_converter.py <document_path> [output_dir] [format: md|json|html]")
        print("Example: python doc_converter.py docs/problem_statement.docx docs/ md")
        sys.exit(1)
        
    in_file = sys.argv[1]
    out_dir = sys.argv[2] if len(sys.argv) > 2 else None
    fmt = sys.argv[3] if len(sys.argv) > 3 else "md"
    convert_document(in_file, out_dir, fmt)
