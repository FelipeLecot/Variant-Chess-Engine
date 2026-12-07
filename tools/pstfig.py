#!/usr/bin/env python3
"""Draws generated piece-square tables as heatmaps (SVG).

    tools/pstfig.py VARIANT:PIECE[:COLOR] ... [--title "..."] > pst.svg

Reads `bin/pieceval-<variant> --tables`. Each panel is one table, rank 1 at
the bottom; COLOR=black shows Black's table, for pieces that move
differently per colour. Violet is a bonus, grey a penalty.
"""
import argparse
import os
import subprocess
from html import escape

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
FONT = "Helvetica, Arial, sans-serif"
INK = "#2b2540"
MUTED = "#8c86a0"


def tables(variant):
    exe = os.path.join(ROOT, "bin", f"pieceval-{variant}")
    out = subprocess.run([exe, "0.35", "--tables"], capture_output=True, text=True,
                         check=True).stdout.splitlines()
    result, key, rows = {}, None, []
    for line in out:
        if line.endswith("(white)") or line.endswith("(black)"):
            if key:
                result[key] = rows
            name, colour = line.rsplit(" (", 1)
            key, rows = (name, colour[:-1]), []
        elif key and line.strip() and not line.startswith(("board", "piece")):
            if all(part.lstrip("-").isdigit() for part in line.split()):
                rows.append([int(x) for x in line.split()])
    if key:
        result[key] = rows
    return result


def color(v, vmax):
    t = max(-1.0, min(1.0, v / vmax)) if vmax else 0.0
    if t >= 0:
        a, b = (255, 255, 255), (139, 114, 179)
    else:
        a, b, t = (255, 255, 255), (150, 150, 160), -t
    return "#%02x%02x%02x" % tuple(int(a[i] + (b[i] - a[i]) * t) for i in range(3))


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("panels", nargs="+")
    parser.add_argument("--title", default="")
    parser.add_argument("--cell", type=int, default=26)
    parser.add_argument("--columns", type=int, default=3)
    args = parser.parse_args()

    cache, panels = {}, []
    for spec in args.panels:
        parts = spec.split(":")
        variant, piece = parts[0], parts[1]
        black = len(parts) > 2 and parts[2] == "black"
        if variant not in cache:
            cache[variant] = tables(variant)
        rows = cache[variant][(piece, "black" if black else "white")]
        panels.append((f"{piece} ({variant}{', black' if black else ''})", rows))

    cell = args.cell
    pad, label_h = 28, 34
    widths = [len(r[0]) * cell for _, r in panels]
    heights = [len(r) * cell for _, r in panels]
    col_w = max(widths) + 2 * pad
    row_h = max(heights) + label_h + pad
    cols = min(args.columns, len(panels))
    nrows = (len(panels) + cols - 1) // cols
    top = 50 if args.title else 10
    width, height = cols * col_w, top + nrows * row_h
    out = [f'<svg xmlns="http://www.w3.org/2000/svg" width="{width}" height="{height}" '
           f'font-family="{FONT}">', '<rect width="100%" height="100%" fill="white"/>']
    if args.title:
        out.append(f'<text x="{width / 2}" y="32" text-anchor="middle" font-size="18" '
                   f'font-weight="bold" fill="{INK}">{escape(args.title)}</text>')
    for i, (title, rows) in enumerate(panels):
        ox = (i % cols) * col_w + (col_w - len(rows[0]) * cell) / 2
        oy = top + (i // cols) * row_h
        vmax = max(abs(v) for r in rows for v in r) or 1
        out.append(f'<text x="{ox + len(rows[0]) * cell / 2}" y="{oy + 20}" '
                   f'text-anchor="middle" font-size="14" font-weight="bold" fill="{INK}">'
                   f'{escape(title)}</text>')
        for r, row in enumerate(rows):
            for c, v in enumerate(row):
                x, y = ox + c * cell, oy + label_h + r * cell
                out.append(f'<rect x="{x}" y="{y}" width="{cell}" height="{cell}" '
                           f'fill="{color(v, vmax)}" stroke="#ffffff" stroke-width="1"/>')
                if cell >= 22:
                    out.append(f'<text x="{x + cell / 2}" y="{y + cell / 2 + 4}" '
                               f'text-anchor="middle" font-size="{cell * 0.36:.0f}" '
                               f'fill="{INK}">{v}</text>')
        out.append(f'<text x="{ox + len(rows[0]) * cell / 2}" '
                   f'y="{oy + label_h + len(rows) * cell + 16}" text-anchor="middle" '
                   f'font-size="11" fill="{MUTED}">range {min(min(r) for r in rows)} '
                   f'to {max(max(r) for r in rows)} cp</text>')
    out.append("</svg>")
    print("\n".join(out))


if __name__ == "__main__":
    main()
