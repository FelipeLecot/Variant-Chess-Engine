#!/usr/bin/env python3
"""Bar chart of measured piece values.

    tools/valuefig.py --build all --texel docs/data/texel-all.json > values.svg

Three bars per piece: the value in v0.6 (hand-set), the self-play measurement
(crossing point when two references exist), and the Texel fit. Pieces without a
measurement are left out. Units are centipawns.
"""
import argparse
import json
import os

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DATA = os.path.join(ROOT, "docs", "data")
FONT = "Helvetica, Arial, sans-serif"
INK = "#2b2540"
MUTED = "#8c86a0"
OLD = "#c9c3d6"
SELF = "#8b72b3"
TEXEL = "#d9a54a"


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--build", default="all")
    parser.add_argument("--texel")
    parser.add_argument("--title", default="")
    parser.add_argument("--width", type=int, default=760)
    args = parser.parse_args()

    old = json.load(open(os.path.join(DATA, "values-v0.6.json")))[args.build]
    final = json.load(open(os.path.join(DATA, "final-values.json")))
    texel = {}
    if args.texel and os.path.exists(args.texel):
        for row in json.load(open(args.texel))["pieces"]:
            # Only pieces that the games actually saw are fitted.
            if row["positions"] >= 200:
                texel[row["name"]] = row["fitted"]

    # Letter -> name from the experiments, so tables can be keyed by name.
    rows = []
    for key, row in final.items():
        if row["build"] != args.build:
            continue
        name = row["name"]
        oldValue = old.get(name, {}).get("value")
        if oldValue is None:
            continue
        rows.append((name, oldValue, row["value"], texel.get(name)))
    # Every row is drawn with three slots so the bars line up; a missing
    # Texel value leaves an empty slot.
    rows.sort(key=lambda r: r[2])

    labelW, barH, gap, top = 130, 14, 5, 40 if args.title else 14
    plotW = args.width - labelW - 80
    vmax = max(max(r[1], r[2], r[3] or 0) for r in rows) * 1.05
    height = top + len(rows) * (3 * barH + 2 * gap + 8) + 40
    out = [f'<svg xmlns="http://www.w3.org/2000/svg" width="{args.width}" height="{height}" '
           f'font-family="{FONT}">', '<rect width="100%" height="100%" fill="white"/>']
    if args.title:
        out.append(f'<text x="{labelW}" y="24" font-size="16" font-weight="bold" '
                   f'fill="{INK}">{args.title}</text>')
    y = top
    for name, oldValue, selfValue, texelValue in rows:
        out.append(f'<text x="{labelW - 8}" y="{y + (3 * barH + 2 * 2) / 2 + 4}" '
                   f'text-anchor="end" font-size="12" fill="{INK}">{name}</text>')
        bars = [(oldValue, OLD), (selfValue, SELF)]
        if texelValue:
            bars.append((texelValue, TEXEL))
        for i, (value, colour) in enumerate(bars):
            w = plotW * value / vmax
            yy = y + i * (barH + 2)
            out.append(f'<rect x="{labelW}" y="{yy}" width="{w:.1f}" height="{barH}" '
                       f'fill="{colour}"/>')
            out.append(f'<text x="{labelW + w + 6}" y="{yy + barH - 3}" font-size="11" '
                       f'fill="{MUTED}">{value:.0f}</text>')
        y += 3 * barH + 2 * gap + 8

    legend = [("v0.6 hand values", OLD), ("self-play", SELF)]
    if texel:
        legend.append(("Texel fit", TEXEL))
    x = labelW
    for label, colour in legend:
        out.append(f'<rect x="{x}" y="{height - 26}" width="12" height="12" fill="{colour}"/>')
        out.append(f'<text x="{x + 18}" y="{height - 15}" font-size="12" fill="{INK}">'
                   f'{label}</text>')
        x += 34 + 7 * len(label)
    out.append("</svg>")
    print("\n".join(out))


if __name__ == "__main__":
    main()
