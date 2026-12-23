import csv
import math
import sys
import matplotlib.pyplot as plt

def analyse(path, gap_thresh_ms=15.0, plot_out="docs/jitter_hist.png", show_plot=True):
    ts_ms = []
    skipped = 0
    with open(path, newline="") as f:
        for row in csv.DictReader(f):
            try:
                # Skip any truncated final row from abrupt power cut or missing columns
                if not row.get("flags"):
                    skipped += 1
                    continue
                t = float(row["ms"])
                if ts_ms and t < ts_ms[-1]:
                    continue  # Ignore timestamp reset between separate power-on sessions
                ts_ms.append(t)
            except (ValueError, TypeError):
                skipped += 1

    intervals = [ts_ms[i] - ts_ms[i - 1] for i in range(1, len(ts_ms))]
    gaps = [dt for dt in intervals if dt > gap_thresh_ms]
    mean = sum(intervals) / len(intervals)
    std = math.sqrt(sum((x - mean) ** 2 for x in intervals) / len(intervals))
    mx = max(intervals)

    print(f"File: {path}")
    print(f"Valid samples: {len(ts_ms)} (skipped partial/header: {skipped}) | Intervals: {len(intervals)}")
    print(f"Achieved rate: {1000.0 / mean:.2f} Hz")
    print(f"Mean: {mean:.3f} ms | Std: {std:.3f} ms | Max: {mx:.3f} ms")
    print(f"Gaps > {gap_thresh_ms} ms: {len(gaps)} {gaps[:10]}")

    if show_plot:
        plt.figure(figsize=(8, 4))
        plt.hist(intervals, bins=60, edgecolor="black")
        plt.xlabel("Sample interval (ms)")
        plt.ylabel("Count")
        plt.title(f"FDR Timing Histogram (mean={mean:.3f} ms, std={std:.3f} ms, max={mx:.3f} ms)")
        plt.tight_layout()
        plt.savefig(plot_out)
        print(f"Saved histogram -> {plot_out}")

def make_synthetic(path="tests/synth.csv"):
    with open(path, "w", newline="") as f:
        w = csv.writer(f)
        w.writerow(["ms", "ax", "flags"])
        t = 0
        for i in range(100):
            t += 30 if i in (20, 50, 80) else 10
            w.writerow([t, 0, 0])

if __name__ == "__main__":
    if len(sys.argv) == 2 and sys.argv[1] == "--synth":
        make_synthetic()
        analyse("tests/synth.csv", show_plot=False)
    else:
        analyse(sys.argv[1])
