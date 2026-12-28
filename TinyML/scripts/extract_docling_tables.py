import json
import sys
from pathlib import Path

repo_root = Path(__file__).resolve().parents[2]
json_path = Path(sys.argv[1]) if len(sys.argv) > 1 else repo_root / "docs" / "paper.json"
out_dir = Path(sys.argv[2]) if len(sys.argv) > 2 else repo_root / "docs" / "tables"
out_dir.mkdir(parents=True, exist_ok=True)

if not json_path.exists():
    print(f"[ERROR] Input Docling JSON not found: {json_path}")
    print("Usage: python extract_docling_tables.py <docling_json_path> [output_dir]")
    sys.exit(1)

with open(json_path, "r", encoding="utf-8") as f:
    data = json.load(f)

tables = data.get("tables", [])
print(f"Total tables detected: {len(tables)}")

for idx, tbl in enumerate(tables):
    grid = tbl.get("data", {}).get("grid", [])
    if not grid:
        continue

    md_lines = []
    headers = [cell.get("text", "").replace("\n", " ").strip() for cell in grid[0]]
    md_lines.append("| " + " | ".join(headers) + " |")
    md_lines.append("| " + " | ".join(["---"] * len(headers)) + " |")

    for row in grid[1:]:
        row_cells = [cell.get("text", "").replace("\n", " ").strip() for cell in row]
        if len(row_cells) < len(headers):
            row_cells += [""] * (len(headers) - len(row_cells))
        elif len(row_cells) > len(headers):
            row_cells = row_cells[:len(headers)]
        md_lines.append("| " + " | ".join(row_cells) + " |")

    captions = tbl.get("captions", [])
    caption_text = " - ".join(str(c) for c in captions) if captions else f"Table {idx + 1}"

    out_file = out_dir / f"table_{idx + 1}.md"
    with open(out_file, "w", encoding="utf-8") as out_f:
        out_f.write(f"### {caption_text}\n\n" + "\n".join(md_lines) + "\n")

    print(f"Exported: {out_file.name} ({len(grid)} rows, {len(headers)} cols)")
