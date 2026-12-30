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
        fig, (ax1, ax2) = plt.subplots(1, 2, figsize=(10, 4))

        # Left panel: zoomed 0-30 ms with 0.5 ms bins (shows 10 ms target + 19-20 ms stall)
        ax1.hist(intervals, bins=[i * 0.5 for i in range(61)], edgecolor="white", linewidth=0.3)
        ax1.axvline(10.0, color="tab:green", linestyle="--", linewidth=1.2, label="10 ms target")
        ax1.axvline(gap_thresh_ms, color="tab:red", linestyle="--", linewidth=1.2, label=f"{gap_thresh_ms:.0f} ms gap thresh")
        ax1.set_xlim(0, 30)
        ax1.set_xlabel("Sample interval (ms)")
        ax1.set_ylabel("Sample count")
        ax1.set_title("Zoomed (0–30 ms, 0.5 ms bins)")
        ax1.legend(fontsize=8)
        ax1.grid(axis="y", alpha=0.3)

        # Right panel: full range with log Y-axis (reveals rare 30-179 ms SD stalls)
        ax2.hist(intervals, bins=60, edgecolor="white", linewidth=0.3)
        ax2.set_yscale("log")
        ax2.set_xlabel("Sample interval (ms)")
        ax2.set_ylabel("Sample count (log scale)")
        ax2.set_title(f"Full Range (max {mx:.1f} ms, log scale)")
        ax2.grid(axis="y", which="both", alpha=0.3)

        fig.suptitle(f"Timing Histogram ({os.path.basename(path)})")
        fig.tight_layout()
        fig.savefig(plot_out, dpi=150)
        plt.close(fig)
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
