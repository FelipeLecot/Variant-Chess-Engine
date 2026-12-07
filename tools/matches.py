#!/usr/bin/env python3
"""Runs bin/match-<variant> in parallel workers and summarizes the games.

    tools/matches.py ab --variant all --a ENGINE --b ENGINE [--fen FEN]
        [--pairs 100] [--depth 4] [--workers 9] [--seed 1]
    tools/matches.py imbalance --variant all --fen FEN [...] [--positions FILE]

Prints the score of engine A (ab) or of White's army in FEN (imbalance), the
Elo difference and its 95% interval. Each worker plays its share of the pairs
with its own seed, so a run is reproducible for a fixed worker count.
"""
import argparse
import json
import math
import os
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def elo(score):
    score = min(max(score, 1e-4), 1 - 1e-4)
    return -400.0 * math.log10(1.0 / score - 1.0)


def summarize(scores):
    n = len(scores)
    mean = sum(scores) / n
    var = sum((s - mean) ** 2 for s in scores) / max(n - 1, 1)
    half = 1.96 * math.sqrt(var / n)
    return {
        "games": n,
        "score": mean,
        "elo": elo(mean),
        "elo_low": elo(mean - half),
        "elo_high": elo(mean + half),
        "draws": sum(1 for s in scores if s == 0.5) / n,
    }


def run(args, mode):
    match_bin = os.path.join(ROOT, "bin", f"match-{args.variant}")
    shares = [args.pairs // args.workers + (1 if i < args.pairs % args.workers else 0)
              for i in range(args.workers)]

    def worker(index):
        if shares[index] == 0:
            return []
        cmd = [match_bin, "--a", args.a, "--pairs", str(shares[index]),
               "--depth", str(args.depth), "--random", str(args.random),
               "--seed", str(args.seed * 1000 + index)]
        if mode == "ab":
            cmd += ["--b", args.b]
        if args.fen:
            cmd += ["--fen", args.fen]
        if args.positions:
            cmd += ["--positions", f"{args.positions}.{index}"]
        out = subprocess.run(cmd, capture_output=True, text=True, check=True).stdout
        return [float(line.split()[2]) for line in out.splitlines() if line.startswith("game ")]

    with ThreadPoolExecutor(max_workers=args.workers) as pool:
        scores = [s for part in pool.map(worker, range(args.workers)) for s in part]

    if args.positions:
        with open(args.positions, "a") as merged:
            for index in range(args.workers):
                part = f"{args.positions}.{index}"
                if os.path.exists(part):
                    with open(part) as f:
                        merged.write(f.read())
                    os.remove(part)
    return summarize(scores)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("mode", choices=["ab", "imbalance"])
    parser.add_argument("--variant", required=True)
    parser.add_argument("--a", required=True)
    parser.add_argument("--b")
    parser.add_argument("--fen")
    parser.add_argument("--pairs", type=int, default=100)
    parser.add_argument("--depth", type=int, default=4)
    parser.add_argument("--random", type=int, default=6)
    parser.add_argument("--workers", type=int, default=9)
    parser.add_argument("--seed", type=int, default=1)
    parser.add_argument("--positions")
    args = parser.parse_args()
    if args.mode == "ab" and not args.b:
        parser.error("ab needs --b")
    result = run(args, args.mode)
    json.dump(result, sys.stdout)
    print()


if __name__ == "__main__":
    main()
