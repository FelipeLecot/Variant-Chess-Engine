#!/usr/bin/env python3
"""Draws the top of one or two search trees (tools/treedump.c output) as SVG.

    bin/treedump-<variant> FEN DEPTH [values] > tree.jsonl
    tools/treefig.py tree.jsonl --title "..." [--stack other.jsonl --stack-title "..."]
        [--plies 2] [--max 14] > tree.svg

One column per ply. Each node shows the move that led to it, its score from
the side to move at the root, and the number of nodes below it. A red edge
marks a beta cutoff, a dashed box a transposition-table answer, and a grey
box the moves that were not searched.
"""
import argparse
import json
from html import escape

FONT = "Helvetica, Arial, sans-serif"
INK = "#2b2540"
MUTED = "#8c86a0"
VIOLET = "#8b72b3"
LIGHT = "#e9e2f3"
RED = "#c43c3f"

COL_W, ROW_H, BOX_W, BOX_H = 190, 26, 170, 20


def load(path):
    nodes, summary = {}, None
    with open(path) as f:
        for line in f:
            obj = json.loads(line)
            if obj.get("summary"):
                summary = obj
            else:
                obj["children"] = []
                nodes[obj["id"]] = obj
    for node in nodes.values():
        if node["parent"] >= 0:
            nodes[node["parent"]]["children"].append(node["id"])
    sizes = {}
    for nid in sorted(nodes, reverse=True):
        sizes[nid] = 1 + sum(sizes[c] for c in nodes[nid]["children"])
    return nodes, sizes, summary


def visible_rows(nodes, plies, limit):
    rows = []

    def walk(nid, ply):
        node = nodes[nid]
        rows.append((ply, node))
        if ply >= plies:
            return
        kids = node["children"]
        # Re-searches repeat a move; keep the last search of each move.
        last = {}
        for c in kids:
            last[nodes[c]["move"]] = c
        kids = [c for c in kids if last[nodes[c]["move"]] == c]
        for c in kids[:limit]:
            walk(c, ply + 1)
        hidden = node["moves"] - min(len(kids), limit)
        if hidden > 0 and not node["q"]:
            skipped = node["moves"] - node["searched"] if node["cutoff"] else 0
            rows.append((ply + 1, {"hidden": hidden, "skipped": skipped}))

    walk(0, 0)
    return rows


def render(out, path, title, top, plies, limit, width):
    nodes, sizes, summary = load(path)
    rows = visible_rows(nodes, plies, limit)
    return render_rows(out, nodes, sizes, summary, rows, title, top, width)


def render_rows(out, nodes, sizes, summary, rows, title, top, width):
    out.append(f'<text x="{width / 2}" y="{top}" text-anchor="middle" font-size="16" '
               f'font-weight="bold" fill="{INK}">{escape(title)}</text>')
    y0 = top + 14
    pos, stack = {}, []
    for i, (ply, node) in enumerate(rows):
        x = 10 + ply * COL_W
        y = y0 + i * ROW_H
        while stack and stack[-1][0] >= ply:
            stack.pop()
        parent = stack[-1][1] if stack else None
        if "hidden" in node:
            text = f"+{node['hidden']} more"
            if node["skipped"]:
                text += f" ({node['skipped']} cut)"
            out.append(f'<rect x="{x}" y="{y}" width="{BOX_W}" height="{BOX_H}" rx="4" '
                       f'fill="#f3f3f5" stroke="#d0d0d8"/>')
            out.append(f'<text x="{x + 8}" y="{y + 14}" font-size="12" fill="{MUTED}">'
                       f'{escape(text)}</text>')
        else:
            sign = 1 if node["ply"] % 2 == 0 else -1
            score = sign * node["score"]
            label = node["move"] or "root"
            dash = ' stroke-dasharray="4 3"' if node["tt"] else ""
            fill = LIGHT if not node["q"] else "#f6f2fb"
            out.append(f'<rect x="{x}" y="{y}" width="{BOX_W}" height="{BOX_H}" rx="4" '
                       f'fill="{fill}" stroke="{VIOLET}"{dash}/>')
            out.append(f'<text x="{x + 8}" y="{y + 14}" font-size="12" font-weight="bold" '
                       f'fill="{INK}">{escape(label)}</text>')
            out.append(f'<text x="{x + 70}" y="{y + 14}" font-size="12" fill="{INK}">'
                       f'{score:+d}</text>')
            out.append(f'<text x="{x + BOX_W - 6}" y="{y + 14}" font-size="11" '
                       f'text-anchor="end" fill="{MUTED}">{sizes[node["id"]]:,}</text>')
            pos[node["id"]] = (x, y)
            stack.append((ply, node["id"]))
        if parent is not None:
            px, py = pos[parent]
            # A cutoff ends the loop, so the cutting move is the last child.
            cut = ("id" in node and nodes[parent]["cutoff"]
                   and node["id"] == nodes[parent]["children"][-1])
            color = RED if cut else "#b9b2c9"
            out.append(f'<path d="M{px + BOX_W} {py + BOX_H / 2} C{px + BOX_W + 10} '
                       f'{py + BOX_H / 2} {x - 10} {y + BOX_H / 2} {x} {y + BOX_H / 2}" '
                       f'fill="none" stroke="{color}" stroke-width="{2 if cut else 1}"/>')
    if summary:
        note = (f"best {summary['best']}  eval {summary['eval']:+d}  "
                f"depth {summary['depth']}  nodes {summary['lastIteration']:,}  "
                f"first-move cutoffs {summary['firstMoveCutoffs']:,}"
                f"/{summary['cutoffs']:,}")
        out.append(f'<text x="10" y="{y0 + len(rows) * ROW_H + 4}" font-size="12" '
                   f'fill="{MUTED}">{escape(note)}</text>')
    return y0 + len(rows) * ROW_H + 26


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("tree")
    parser.add_argument("--title", default="")
    parser.add_argument("--stack")
    parser.add_argument("--stack-title", default="")
    parser.add_argument("--plies", type=int, default=2)
    parser.add_argument("--max", type=int, default=14, help="children shown per node")
    args = parser.parse_args()

    width = COL_W * (args.plies + 1) + 20
    panels = [(args.tree, args.title)] + ([(args.stack, args.stack_title)] if args.stack else [])
    height = 30
    for path, _ in panels:
        nodes, _, _ = load(path)
        height += 14 + len(visible_rows(nodes, args.plies, args.max)) * ROW_H + 26 + 30
    out = [f'<svg xmlns="http://www.w3.org/2000/svg" width="{width}" height="{height}" '
           f'font-family="{FONT}">', '<rect width="100%" height="100%" fill="white"/>']
    top = 30
    for path, title in panels:
        top = render(out, path, title, top, args.plies, args.max, width)
    out.append("</svg>")
    print("\n".join(out))


if __name__ == "__main__":
    main()
