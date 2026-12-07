#!/usr/bin/env python3
"""Measures piece values with self-play imbalance matches.

    tools/piecevalues.py run [--pairs 200] [--depth 4] [--only all,shako]
    tools/piecevalues.py report
    tools/piecevalues.py mobility
    tools/piecevalues.py final

Each experiment starts from a variant's start position with one White piece
of known value replaced by the piece under test. Castling is removed so both
sides are equal apart from the swap. The engine plays itself (see
tools/match.c: every pair also plays the colour-mirrored position).

Two calibration runs per build remove one and two Black pawns. Their Elo,
divided by the pawns removed, gives Elo per pawn for that board and search
depth. An experiment's Elo divided by it is the difference in pawns:

    value(piece) = value(replaced piece) + 100 * Elo / (Elo per pawn)

The replaced pieces keep the engine's values (N 320, B 330, R 500, Q 900).
Results go to docs/data/piece-values.json; positions for tools/texel.py go to
docs/data/positions-<build>.txt (not committed; see .gitignore).
"""
import argparse
import json
import os
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DATA = os.path.join(ROOT, "docs", "data")
RESULTS = os.path.join(DATA, "piece-values.json")

# build: (base FEN, [(name, piece, replaced, reference value, FEN), ...])
# Calibration FENs are marked with piece "+1" / "+2".
EXPERIMENTS = {
    "all": ("rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w - - 0 1", [
        ("pawn +1", "+1", None, 0, "rnbqkbnr/1ppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w - - 0 1"),
        ("pawn +2", "+2", None, 0, "rnbqkbnr/2pppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w - - 0 1"),
        ("chancellor", "L", "queen", 900, "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBLKBNR w - - 0 1"),
        ("archbishop", "A", "queen", 900, "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBAKBNR w - - 0 1"),
        ("amazon", "Z", "queen", 900, "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBZKBNR w - - 0 1"),
        ("falcon", "F", "rook", 500, "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/FNBQKBNR w - - 0 1"),
        ("hunter", "H", "rook", 500, "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/HNBQKBNR w - - 0 1"),
        ("nightrider", "I", "rook", 500, "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/INBQKBNR w - - 0 1"),
        ("cannon (xiangqi)", "C", "rook", 500, "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/CNBQKBNR w - - 0 1"),
        ("leopard", "S", "rook", 500, "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/SNBQKBNR w - - 0 1"),
        ("unicorn", "U", "rook", 500, "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/UNBQKBNR w - - 0 1"),
        ("hawk", "V", "rook", 500, "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/VNBQKBNR w - - 0 1"),
        ("fortress", "Y", "rook", 500, "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/YNBQKBNR w - - 0 1"),
        ("spider", "T", "rook", 500, "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/TNBQKBNR w - - 0 1"),
        ("camel", "M", "knight", 320, "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RMBQKBNR w - - 0 1"),
        ("zebra", "J", "knight", 320, "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RJBQKBNR w - - 0 1"),
        ("wazir", "W", "knight", 320, "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RWBQKBNR w - - 0 1"),
        ("ferz", "X", "knight", 320, "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RXBQKBNR w - - 0 1"),
        ("commoner", "O", "knight", 320, "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/ROBQKBNR w - - 0 1"),
        ("grasshopper", "G", "knight", 320, "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RGBQKBNR w - - 0 1"),
        ("elephant (ferz+alfil)", "E", "knight", 320, "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/REBQKBNR w - - 0 1"),
        # Weak pieces are measured against a pawn: a knight-sized gap is too
        # large for a linear Elo conversion.
        ("wazir (vs pawn)", "W", "pawn", 100, "rnbqkbnr/pppppppp/8/8/8/8/PWPPPPPP/RNBQKBNR w - - 0 1"),
        ("ferz (vs pawn)", "X", "pawn", 100, "rnbqkbnr/pppppppp/8/8/8/8/PXPPPPPP/RNBQKBNR w - - 0 1"),
        ("grasshopper (vs pawn)", "G", "pawn", 100, "rnbqkbnr/pppppppp/8/8/8/8/PGPPPPPP/RNBQKBNR w - - 0 1"),
        ("elephant (vs pawn)", "E", "pawn", 100, "rnbqkbnr/pppppppp/8/8/8/8/PEPPPPPP/RNBQKBNR w - - 0 1"),
        ("camel (vs pawn)", "M", "pawn", 100, "rnbqkbnr/pppppppp/8/8/8/8/PMPPPPPP/RNBQKBNR w - - 0 1"),
        ("zebra (vs pawn)", "J", "pawn", 100, "rnbqkbnr/pppppppp/8/8/8/8/PJPPPPPP/RNBQKBNR w - - 0 1"),
    ]),
    "musketeer": ("rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w - - 0 1", [
        ("pawn +1", "+1", None, 0, "rnbqkbnr/1ppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w - - 0 1"),
        ("pawn +2", "+2", None, 0, "rnbqkbnr/2pppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w - - 0 1"),
        ("cannon (musketeer)", "C", "rook", 500, "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/CNBQKBNR w - - 0 1"),
        ("elephant (musketeer)", "E", "rook", 500, "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/ENBQKBNR w - - 0 1"),
    ]),
    "six": ("rnqknr/pppppp/6/6/PPPPPP/RNQKNR w - - 0 1", [
        ("pawn +1", "+1", None, 0, "rnqknr/1ppppp/6/6/PPPPPP/RNQKNR w - - 0 1"),
        ("pawn +2", "+2", None, 0, "rnqknr/2pppp/6/6/PPPPPP/RNQKNR w - - 0 1"),
        ("rook (for knight)", "R", "knight", 320, "rnqknr/pppppp/6/6/PPPPPP/RRQKNR w - - 0 1"),
        ("queen (for rook)", "Q", "rook", 500, "rnqknr/pppppp/6/6/PPPPPP/QNQKNR w - - 0 1"),
    ]),
    "modern": ("rnbqkabnr/ppppppppp/9/9/9/9/9/PPPPPPPPP/RNBAKQBNR w - - 0 1", [
        ("pawn +1", "+1", None, 0, "rnbqkabnr/1pppppppp/9/9/9/9/9/PPPPPPPPP/RNBAKQBNR w - - 0 1"),
        ("pawn +2", "+2", None, 0, "rnbqkabnr/2ppppppp/9/9/9/9/9/PPPPPPPPP/RNBAKQBNR w - - 0 1"),
        ("prime minister (B+N)", "A", "queen", 900, "rnbqkabnr/ppppppppp/9/9/9/9/9/PPPPPPPPP/RNBAKABNR w - - 0 1"),
    ]),
    "embassy": ("rnbqkcabnr/pppppppppp/10/10/10/10/PPPPPPPPPP/RNBQKCABNR w - - 0 1", [
        ("pawn +1", "+1", None, 0, "rnbqkcabnr/1ppppppppp/10/10/10/10/PPPPPPPPPP/RNBQKCABNR w - - 0 1"),
        ("pawn +2", "+2", None, 0, "rnbqkcabnr/2pppppppp/10/10/10/10/PPPPPPPPPP/RNBQKCABNR w - - 0 1"),
        ("chancellor", "C", "queen", 900, "rnbqkcabnr/pppppppppp/10/10/10/10/PPPPPPPPPP/RNBCKCABNR w - - 0 1"),
        ("archbishop", "A", "queen", 900, "rnbqkcabnr/pppppppppp/10/10/10/10/PPPPPPPPPP/RNBAKCABNR w - - 0 1"),
    ]),
    "shako": ("c8c/ernbqknbre/pppppppppp/10/10/10/10/PPPPPPPPPP/ERNBQKBNRE/C8C w - - 0 1", [
        ("pawn +1", "+1", None, 0, "c8c/ernbqknbre/1ppppppppp/10/10/10/10/PPPPPPPPPP/ERNBQKBNRE/C8C w - - 0 1"),
        ("pawn +2", "+2", None, 0, "c8c/ernbqknbre/2pppppppp/10/10/10/10/PPPPPPPPPP/ERNBQKBNRE/C8C w - - 0 1"),
        ("cannon (xiangqi)", "C", "rook", 500, "c8c/ernbqknbre/pppppppppp/10/10/10/10/PPPPPPPPPP/ECNBQKBNRE/C8C w - - 0 1"),
        ("elephant (ferz+alfil)", "E", "knight", 320, "c8c/ernbqknbre/pppppppppp/10/10/10/10/PPPPPPPPPP/EREBQKBNRE/C8C w - - 0 1"),
    ]),
    "grand": ("r8r/1nbqkmcbn1/pppppppppp/10/10/10/10/PPPPPPPPPP/1NBQKMCBN1/R8R w - - 0 1", [
        ("pawn +1", "+1", None, 0, "r8r/1nbqkmcbn1/1ppppppppp/10/10/10/10/PPPPPPPPPP/1NBQKMCBN1/R8R w - - 0 1"),
        ("pawn +2", "+2", None, 0, "r8r/1nbqkmcbn1/2pppppppp/10/10/10/10/PPPPPPPPPP/1NBQKMCBN1/R8R w - - 0 1"),
        ("marshal (R+N)", "M", "queen", 900, "r8r/1nbqkmcbn1/pppppppppp/10/10/10/10/PPPPPPPPPP/1NBMKMCBN1/R8R w - - 0 1"),
        ("cardinal (B+N)", "C", "queen", 900, "r8r/1nbqkmcbn1/pppppppppp/10/10/10/10/PPPPPPPPPP/1NBCKMCBN1/R8R w - - 0 1"),
    ]),
    "bear": ("rnbzqkzbnr/pppppppppp/10/10/10/10/10/10/PPPPPPPPPP/RNBZQKZBNR w - - 0 1", [
        ("pawn +1", "+1", None, 0, "rnbzqkzbnr/1ppppppppp/10/10/10/10/10/10/PPPPPPPPPP/RNBZQKZBNR w - - 0 1"),
        ("pawn +2", "+2", None, 0, "rnbzqkzbnr/2pppppppp/10/10/10/10/10/10/PPPPPPPPPP/RNBZQKZBNR w - - 0 1"),
        ("bear", "Z", "knight", 320, "rnbzqkzbnr/pppppppppp/10/10/10/10/10/10/PPPPPPPPPP/RZBZQKZBNR w - - 0 1"),
    ]),
    "wildebeest": ("rnmmwkqbbnr/ppppppppppp/11/11/11/11/11/11/PPPPPPPPPPP/RNMMWKQBBNR w - - 0 1", [
        ("pawn +1", "+1", None, 0, "rnmmwkqbbnr/1pppppppppp/11/11/11/11/11/11/PPPPPPPPPPP/RNMMWKQBBNR w - - 0 1"),
        ("pawn +2", "+2", None, 0, "rnmmwkqbbnr/2ppppppppp/11/11/11/11/11/11/PPPPPPPPPPP/RNMMWKQBBNR w - - 0 1"),
        ("camel", "M", "knight", 320, "rnmmwkqbbnr/ppppppppppp/11/11/11/11/11/11/PPPPPPPPPPP/RMMMWKQBBNR w - - 0 1"),
        ("wildebeest (N+camel)", "W", "rook", 500, "rnmmwkqbbnr/ppppppppppp/11/11/11/11/11/11/PPPPPPPPPPP/WNMMWKQBBNR w - - 0 1"),
    ]),
    "wolf": ("qwfrbbik/pssppssp/1pp2pp1/8/8/8/8/1PP2PP1/PSSPPSSP/KIBBRFWQ w - - 0 1", [
        ("pawn +1", "+1", None, 0, "qwfrbbik/pssppssp/2p2pp1/8/8/8/8/1PP2PP1/PSSPPSSP/KIBBRFWQ w - - 0 1"),
        ("pawn +2", "+2", None, 0, "qwfrbbik/pssppssp/5pp1/8/8/8/8/1PP2PP1/PSSPPSSP/KIBBRFWQ w - - 0 1"),
        ("wolf (R+N)", "W", "queen", 900, "qwfrbbik/pssppssp/1pp2pp1/8/8/8/8/1PP2PP1/PSSPPSSP/KIBBRFWW w - - 0 1"),
        ("fox (B+N)", "F", "queen", 900, "qwfrbbik/pssppssp/1pp2pp1/8/8/8/8/1PP2PP1/PSSPPSSP/KIBBRFWF w - - 0 1"),
        ("elephant (Q+nightrider)", "E", "queen", 900, "qwfrbbik/pssppssp/1pp2pp1/8/8/8/8/1PP2PP1/PSSPPSSP/KIBBRFWE w - - 0 1"),
        ("nightrider", "I", "rook", 500, "qwfrbbik/pssppssp/1pp2pp1/8/8/8/8/1PP2PP1/PSSPPSSP/KIBBIFWQ w - - 0 1"),
    ]),
}


# Self-play cost grows with the board. Large boards use fewer pairs at a
# shallower depth; the confidence interval in the report shows the cost.
BUILD_SETTINGS = {
    "shako": (100, 3),
    "grand": (100, 3),
    "bear": (100, 3),
    "wildebeest": (100, 3),
    "wolf": (100, 3),
}


def settings_for(build, pairs, depth):
    if pairs or depth:
        return pairs or 200, depth or 4
    return BUILD_SETTINGS.get(build, (200, 4))


def run_one(build, fen, pairs, depth, positions):
    cmd = [sys.executable, os.path.join(ROOT, "tools", "matches.py"), "imbalance",
           "--variant", build, "--a", os.path.join(ROOT, "bin", f"engine-{build}"),
           "--fen", fen, "--pairs", str(pairs), "--depth", str(depth),
           "--positions", positions]
    out = subprocess.run(cmd, capture_output=True, text=True, check=True).stdout
    return json.loads(out)


def cmd_run(args):
    os.makedirs(DATA, exist_ok=True)
    results = {}
    if os.path.exists(RESULTS):
        with open(RESULTS) as f:
            results = json.load(f)
    builds = args.only.split(",") if args.only else list(EXPERIMENTS)
    for build in builds:
        _, experiments = EXPERIMENTS[build]
        positions = os.path.join(DATA, f"positions-{build}.txt")
        pairs, depth = settings_for(build, args.pairs, args.depth)
        for name, piece, replaced, ref, fen in experiments:
            key = f"{build}/{name}"
            if key in results and results[key].get("pairs") == pairs and not args.redo:
                print(f"{key:40s} cached", flush=True)
                continue
            r = run_one(build, fen, pairs, depth, positions)
            r.update({"build": build, "name": name, "piece": piece, "replaced": replaced,
                      "reference": ref, "fen": fen, "depth": depth, "pairs": pairs})
            results[key] = r
            print(f"{key:40s} score {r['score']:.3f}  elo {r['elo']:+7.1f}"
                  f"  [{r['elo_low']:+.0f}, {r['elo_high']:+.0f}]", flush=True)
            with open(RESULTS, "w") as f:
                json.dump(results, f, indent=1)


def elo_per_pawn(results, build):
    points = [(1, results.get(f"{build}/pawn +1")), (2, results.get(f"{build}/pawn +2"))]
    points = [(n, r) for n, r in points if r]
    # Least squares through the origin: Elo = slope * pawns.
    return sum(n * r["elo"] for n, r in points) / sum(n * n for n, _ in points)


def cmd_report(args):
    with open(RESULTS) as f:
        results = json.load(f)
    print(f"{'build':11s} {'piece':24s} {'vs':7s} {'score':>6s} {'elo':>7s} {'pawns':>6s}"
          f" {'value':>6s} {'95% range':>13s}")
    for build, (_, experiments) in EXPERIMENTS.items():
        if f"{build}/pawn +1" not in results:
            continue
        slope = elo_per_pawn(results, build)
        print(f"{build:11s} {'(Elo per pawn)':24s} {'':7s} {'':6s} {slope:7.1f}")
        for name, piece, replaced, ref, _ in experiments:
            r = results.get(f"{build}/{name}")
            if not r or replaced is None:
                continue
            pawns = r["elo"] / slope
            low = ref + 100 * r["elo_low"] / slope
            high = ref + 100 * r["elo_high"] / slope
            print(f"{build:11s} {name:24s} {replaced:7s} {r['score']:6.3f} {r['elo']:+7.1f}"
                  f" {pawns:+6.2f} {ref + 100 * pawns:6.0f} {low:6.0f}..{high:<6.0f}")


MOBILITY_BUILDS = ["all", "musketeer", "six", "modern", "embassy", "wolf", "shako", "grand",
                   "bear", "wildebeest", "stratomic", "doublechess"]
ANCHORS = {"knight": 320, "bishop": 330, "rook": 500, "queen": 900}


def mobility_table(build, density):
    exe = os.path.join(ROOT, "bin", f"pieceval-{build}")
    out = subprocess.run([exe, str(density)], capture_output=True, text=True,
                         check=True).stdout.splitlines()
    table = {}
    for line in out[2:]:
        parts = line.split()
        # Names may contain one space ("prime minister").
        name = " ".join(parts[:-5])
        table[name] = {"value": int(parts[-5]), "empty": float(parts[-4]),
                       "density": float(parts[-3]), "bound": parts[-1] == "yes"}
    return table


def slope_for(results, build):
    points = [(1, results.get(f"{build}/pawn +1")), (2, results.get(f"{build}/pawn +2"))]
    points = [(n, r) for n, r in points if r]
    if not points:
        return None
    return sum(n * r["elo"] for n, r in points) / sum(n * n for n, _ in points)


def cmd_final(args):
    """One value per (build, piece).

    With one reference the value is ref + 100 * Elo / (Elo per pawn). With
    two references of different value, the two points (reference value, Elo)
    are fitted with a line and the value is where the line crosses zero: the
    reference value at which the piece stops winning or losing. That does not
    extrapolate from one large imbalance."""
    with open(RESULTS) as f:
        results = json.load(f)

    points = {}
    for build, (_, experiments) in EXPERIMENTS.items():
        slope = slope_for(results, build)
        if not slope:
            continue
        for name, piece, replaced, ref, _ in experiments:
            r = results.get(f"{build}/{name}")
            if not r or replaced is None:
                continue
            points.setdefault((build, piece), []).append(
                {"name": name.replace(" (vs pawn)", ""), "ref": ref,
                 "elo": r["elo"], "low": r["elo_low"], "high": r["elo_high"],
                 "games": r["games"], "slope": slope})

    table = {}
    for (build, piece), pts in points.items():
        slope = pts[0]["slope"]
        refs = {p["ref"] for p in pts}
        if len(refs) >= 2:
            n = len(pts)
            sx = sum(p["ref"] for p in pts)
            sy = sum(p["elo"] for p in pts)
            sxx = sum(p["ref"] ** 2 for p in pts)
            sxy = sum(p["ref"] * p["elo"] for p in pts)
            a = (n * sxy - sx * sy) / (n * sxx - sx * sx)
            b = (sy - a * sx) / n
            value = -b / a if a else pts[0]["ref"]
            method = "crossing"
            # Range from the confidence bounds of the two ends.
            ends = sorted(pts, key=lambda p: p["ref"])
            lo = ends[0]["ref"] + 100 * ends[0]["low"] / slope if len(ends) == 1 else None
            low = min(p["ref"] + 100 * p["low"] / slope for p in pts)
            high = max(p["ref"] + 100 * p["high"] / slope for p in pts)
        else:
            p = min(pts, key=lambda p: abs(p["ref"] - (p["ref"] + 100 * p["elo"] / slope)))
            p = pts[0]
            value = p["ref"] + 100 * p["elo"] / slope
            low = p["ref"] + 100 * p["low"] / slope
            high = p["ref"] + 100 * p["high"] / slope
            method = "single"
        table[f"{build}/{piece}"] = {
            "build": build, "piece": piece, "name": pts[0]["name"],
            "value": round(value, 1), "low": round(low, 1), "high": round(high, 1),
            "method": method, "slope": round(slope, 1),
            "references": [{"piece": p["ref"], "elo": round(p["elo"], 1)} for p in pts],
        }

    os.makedirs(DATA, exist_ok=True)
    out = os.path.join(DATA, "final-values.json")
    with open(out, "w") as f:
        json.dump(table, f, indent=1)
    print(f"{'build':11s} {'piece':24s} {'value':>7s} {'95% range':>15s} {'method':>9s}")
    for row in sorted(table.values(), key=lambda r: (r["build"], r["value"])):
        print(f"{row['build']:11s} {row['name']:24s} {row['value']:7.0f}"
              f" {row['low']:7.0f}..{row['high']:<7.0f} {row['method']:>9s}")
    print(f"\nwrote {out}")


def cmd_mobility(args):
    """Fits value = c * expected mobility at density rho to N, B, R, Q on 8x8
    (rho and c together), then predicts every piece on every board."""
    best = None
    for step in range(0, 61):
        rho = step / 100
        t = mobility_table("all", rho)
        xs = [t[n]["density"] for n in ANCHORS]
        ys = list(ANCHORS.values())
        c = sum(x * y for x, y in zip(xs, ys)) / sum(x * x for x in xs)
        err = sum(((c * x - y) / y) ** 2 for x, y in zip(xs, ys))
        if best is None or err < best[0]:
            best = (err, rho, c)
    err, rho, c = best
    print(f"fit on 8x8 N,B,R,Q: density {rho:.2f}  {c:.1f} cp per expected move"
          f"  rms relative error {100 * (err / 4) ** 0.5:.1f}%")
    rows = {}
    for build in MOBILITY_BUILDS:
        t = mobility_table(build, rho)
        for name, row in t.items():
            if name in ("pawn", "king", "maharajah", "man") or row["value"] >= 20000:
                continue
            rows[f"{build}/{name}"] = {"build": build, "piece": name,
                                       "engine": row["value"], "mobility": row["density"],
                                       "empty": row["empty"], "bound": row["bound"],
                                       "model": round(c * row["density"])}
            print(f"{build:11s} {name:16s} engine {row['value']:5d}  moves {row['density']:6.2f}"
                  f"  model {c * row['density']:6.0f}{'  colour-bound' if row['bound'] else ''}")
    os.makedirs(DATA, exist_ok=True)
    with open(os.path.join(DATA, "mobility-model.json"), "w") as f:
        json.dump({"density": rho, "cpPerMove": c, "pieces": rows}, f, indent=1)


def main():
    parser = argparse.ArgumentParser()
    sub = parser.add_subparsers(dest="cmd", required=True)
    run = sub.add_parser("run")
    run.add_argument("--pairs", type=int, default=0)
    run.add_argument("--depth", type=int, default=0)
    run.add_argument("--only")
    run.add_argument("--redo", action="store_true", help="re-run steps that are cached")
    sub.add_parser("report")
    sub.add_parser("mobility")
    sub.add_parser("final")
    args = parser.parse_args()
    {"run": cmd_run, "report": cmd_report, "mobility": cmd_mobility,
     "final": cmd_final}[args.cmd](args)


if __name__ == "__main__":
    main()
