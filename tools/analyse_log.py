"""Analyse STM32 Flight Data Recorder CSV logs for rate, jitter, and gaps.

Usage:
    python3 tools/analyse_log.py data/LOG001.CSV
    python3 tools/analyse_log.py --synth        # Run self-test on tests/synth.csv

Requires: matplotlib
Default gap threshold: 15.0 ms (for 100 Hz / 10 ms target rate)
Plot output: docs/jitter_hist.png (overwritten on each run)
"""
import csv
import math
import os
import sys

try:
    import matplotlib.pyplot as plt
except ImportError:
    plt = None


def analyse(path, gap_thresh_ms=15.0, plot_out="docs/jitter_hist.png"):
    ts_ms = []
    skipped_partial = 0
    skipped_resets = 0
    with open(path, newline="") as f:
        for row in csv.DictReader(f):
            try:
                # Skip any truncated final row from abrupt power cut or missing columns
                if not row.get("flags"):
                    skipped_partial += 1
                    continue
                t = float(row["ms"])
                if ts_ms and t < ts_ms[-1]:
                    # Reset between separate power-on sessions or TIM5 wrap (~71.6 min)
                    skipped_resets += 1
                    continue
                ts_ms.append(t)
            except (ValueError, TypeError):
                skipped_partial += 1

    if len(ts_ms) < 2:
        print(f"Not enough valid samples in {path} (got {len(ts_ms)})")
        return

    intervals = [ts_ms[i] - ts_ms[i - 1] for i in range(1, len(ts_ms))]
    gaps = [dt for dt in intervals if dt > gap_thresh_ms]
    mean = sum(intervals) / len(intervals)
    std = math.sqrt(sum((dt - mean) ** 2 for dt in intervals) / len(intervals))
    mx = max(intervals)
    duration_s = (ts_ms[-1] - ts_ms[0]) / 1000.0
    rate = (len(ts_ms) - 1) / duration_s if duration_s > 0 else 0.0

    print(f"File: {path}")
    print(f"Valid samples: {len(ts_ms)} (skipped partial/header: {skipped_partial}, backwards/resets: {skipped_resets}) | Intervals: {len(intervals)}")
    print(f"Achieved rate: {rate:.2f} Hz")
    print(f"Mean: {mean:.3f} ms | Std: {std:.3f} ms | Max: {mx:.3f} ms")
    print(f"Gaps > {gap_thresh_ms} ms: {len(gaps)} {gaps[:10]}")

    if plt is not None and plot_out:
        os.makedirs(os.path.dirname(plot_out) or ".", exist_ok=True)
        plt.figure(figsize=(8, 4))
        plt.hist(intervals, bins=50)
        plt.xlabel("Sample interval (ms)")
        plt.ylabel("Count")
        plt.title(f"Timing Histogram ({os.path.basename(path)})")
        plt.tight_layout()
        plt.savefig(plot_out)
        print(f"Saved histogram -> {plot_out}")


def make_synthetic(path="tests/synth.csv"):
    os.makedirs(os.path.dirname(path) or ".", exist_ok=True)
    t = 0.0
    with open(path, "w", newline="") as f:
        w = csv.writer(f)
        w.writerow(["ms", "ax", "ay", "az", "gx", "gy", "gz", "pressure", "temperature", "altitude", "flags"])
        for i in range(100):
            if i in (20, 50, 80):
                t += 30.0
            else:
                t += 10.0
            w.writerow([f"{t:.3f}", 0, 0, 1000, 0, 0, 0, 101325, 2500, 0, 0])
    return path


if __name__ == "__main__":
    if len(sys.argv) < 2:
        print("Usage: python3 tools/analyse_log.py <csv_path> | --synth")
        sys.exit(1)
    if sys.argv[1] == "--synth":
        p = make_synthetic()
        analyse(p, plot_out=None)
    else:
        analyse(sys.argv[1])
