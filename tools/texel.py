#!/usr/bin/env python3
"""Fits piece values to game results (Texel tuning).

    tools/texel.py features.csv [--fixed pawn=100] [--min-count 200]

The model is the engine's evaluation without search:

    eval = pst + sum(value[t] * (white count[t] - black count[t]))
    P(White wins) = 1 / (1 + 10^(-K * eval / 400))

K is fitted first with the engine's own values, then the values are fitted by
gradient descent on the mean squared error, with K fixed. The pawn stays at
100 so the scale does not drift. Types that differ between the sides in fewer
than --min-count positions are not fitted (there is no signal for them).
"""
import argparse
import csv
import math


def load(path):
    with open(path) as f:
        rows = list(csv.reader(f))
    names = rows[0][2:]
    values = [float(v) for v in rows[1][2:]]
    # Counts are stored sparse: most types have equal counts on both sides.
    data = []
    for r in rows[2:]:
        counts = [(i, int(x)) for i, x in enumerate(r[2:]) if x != "0"]
        data.append((float(r[0]), float(r[1]), counts))
    return names, values, data


def predict(k, values, pst, counts):
    e = pst + sum(values[i] * c for i, c in counts)
    return 1.0 / (1.0 + 10.0 ** (-k * e / 400.0))


def mse(k, values, data):
    return sum((r - predict(k, values, p, c)) ** 2 for r, p, c in data) / len(data)


def fit_k(values, data):
    lo, hi = 0.05, 3.0
    for _ in range(40):
        a, b = lo + (hi - lo) / 3, hi - (hi - lo) / 3
        if mse(a, values, data) < mse(b, values, data):
            hi = b
        else:
            lo = a
    return (lo + hi) / 2


def fit_values(k, values, data, free, steps=400, rate=4000.0):
    values = list(values)
    free = set(free)
    n = len(data)
    scale = k * math.log(10) / 400.0
    for _ in range(steps):
        grad = [0.0] * len(values)
        for r, p, counts in data:
            s = predict(k, values, p, counts)
            g = -2.0 * (r - s) * s * (1.0 - s) * scale
            for i, c in counts:
                grad[i] += g * c
        for i in free:
            values[i] -= rate * grad[i] / n
    return values


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("features")
    parser.add_argument("--fixed", default="pawn")
    parser.add_argument("--min-count", type=int, default=200)
    args = parser.parse_args()

    names, start, data = load(args.features)
    fixed = set(args.fixed.split(","))
    seen = [0] * len(names)
    for _, _, counts in data:
        for i, _ in counts:
            seen[i] += 1
    free = [i for i, name in enumerate(names)
            if name not in fixed and seen[i] >= args.min_count]

    k = fit_k(start, data)
    before = mse(k, start, data)
    fitted = fit_values(k, start, data, free)
    after = mse(k, fitted, data)

    print(f"positions {len(data)}  K {k:.3f}  mse {before:.5f} -> {after:.5f}")
    print(f"{'piece':15s} {'engine':>7s} {'fitted':>7s} {'positions':>9s}")
    for i, name in enumerate(names):
        mark = "" if i in free else "  (fixed)" if name in fixed else "  (too few)"
        print(f"{name:15s} {start[i]:7.0f} {fitted[i]:7.0f} {seen[i]:9d}{mark}")


if __name__ == "__main__":
    main()
