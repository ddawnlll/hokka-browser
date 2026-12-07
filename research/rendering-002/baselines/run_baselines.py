#!/usr/bin/env python3
"""Run >=7 independent process starts per configuration in rotated order."""
import json
import math
import statistics
import subprocess
import sys
from pathlib import Path

BASE_DIR = Path(__file__).resolve().parent
BIN = BASE_DIR / "baseline_bench"
METAL = BASE_DIR / "baselines.metal"
OUT_DIR = BASE_DIR / "results"
OUT_DIR.mkdir(parents=True, exist_ok=True)

METHODS = [
    "compute_multipass_tight",
    "renderpass_multipass_opt",
    "compute_fused",
    "tile_local_renderpass",
]

# (width, height, depth, format, storage)
CONFIGS = [
    (640, 400, 8, "rgba32Float", "private"),     # small viewport (fusion loses)
    (1280, 800, 1, "rgba32Float", "private"),    # depth=1 negative control
    (1280, 800, 8, "rgba8Unorm", "private"),     # RGBA8 precision sensitivity
    (1280, 800, 8, "rgba16Float", "private"),    # RGBA16F precision sensitivity
    (1280, 800, 8, "rgba32Float", "private"),    # RGBA32F private
    (1280, 800, 8, "rgba32Float", "shared"),     # RGBA32F shared sensitivity
    (1280, 800, 32, "rgba32Float", "private"),   # deep nesting
    (2560, 1600, 8, "rgba16Float", "private"),   # 2K RGBA16F
    (2560, 1600, 8, "rgba32Float", "private"),   # 2K RGBA32F
    (2560, 1600, 32, "rgba32Float", "private"),  # 2K deep nesting
]

RUNS = 7
TRIALS_PER_RUN = 30


def iqr(vals):
    if len(vals) < 2:
        return 0.0
    q = statistics.quantiles(sorted(vals), n=4, method="inclusive")
    return q[2] - q[0]


def main():
    all_runs = []
    for c_idx, (w, h, d, fmt, stor) in enumerate(CONFIGS):
        for run_idx in range(RUNS):
            # Rotate method order on every run and config
            rot = (c_idx + run_idx) % len(METHODS)
            ordered = METHODS[rot:] + METHODS[:rot]
            for m in ordered:
                res = subprocess.run(
                    [str(BIN), str(METAL), m, fmt, stor, str(w), str(h), str(d), str(TRIALS_PER_RUN)],
                    capture_output=True,
                    text=True,
                )
                if res.returncode != 0:
                    print(f"FAIL {m} {w}x{h} d={d} {fmt} {stor} run={run_idx}: {res.stderr}", file=sys.stderr)
                    sys.exit(1)
                rows = json.loads(res.stdout)
                gpu_vals = [r["gpuMs"] for r in rows]
                wall_vals = [r["wallMs"] for r in rows]
                all_runs.append({
                    "run": run_idx,
                    "method": m,
                    "format": fmt,
                    "storage": stor,
                    "width": w,
                    "height": h,
                    "depth": d,
                    "trials": len(rows),
                    "gpu_median_ms": statistics.median(gpu_vals),
                    "gpu_iqr_ms": iqr(gpu_vals),
                    "gpu_p95_ms": sorted(gpu_vals)[math.ceil(0.95 * len(gpu_vals)) - 1],
                    "wall_median_ms": statistics.median(wall_vals),
                    "logical_scratch_bytes": rows[0]["logicalScratchBytes"],
                    "allocated_scratch_bytes": rows[0]["allocatedScratchBytes"],
                    "fp_before_bytes": rows[0]["physFootprintBeforeBytes"],
                    "fp_after_bytes": rows[-1]["physFootprintAfterBytes"],
                    "fp_delta_bytes": rows[-1]["physFootprintAfterBytes"] - rows[0]["physFootprintBeforeBytes"],
                    "max_cpu_error": rows[0]["maxCpuError"],
                    "raw_rows": rows,
                })
        print(f"Done config {c_idx+1}/{len(CONFIGS)}: {w}x{h} d={d} {fmt} {stor}", flush=True)

    (OUT_DIR / "baseline_runs.json").write_text(json.dumps(all_runs, indent=2))

    # Summarize at run level (N=7 independent runs per cell)
    summary_lines = []
    for (w, h, d, fmt, stor) in CONFIGS:
        summary_lines.append(f"\n=== {w}x{h} d={d} {fmt} {stor} (N={RUNS} independent runs x {TRIALS_PER_RUN} frames) ===")
        for m in METHODS:
            subset = [r for r in all_runs if (r["width"], r["height"], r["depth"], r["format"], r["storage"], r["method"]) == (w, h, d, fmt, stor, m)]
            meds = [r["gpu_median_ms"] for r in subset]
            walls = [r["wall_median_ms"] for r in subset]
            fps = [r["fp_delta_bytes"] / (1024 * 1024) for r in subset]
            alloc_mb = subset[0]["allocated_scratch_bytes"] / (1024 * 1024)
            max_err = max(r["max_cpu_error"] for r in subset)
            summary_lines.append(
                f"  {m:25s}: gpu_med={statistics.median(meds):.4f}ms (IQR={iqr(meds):.4f}) "
                f"wall_med={statistics.median(walls):.4f}ms alloc={alloc_mb:.2f}MiB "
                f"fp_delta={statistics.median(fps):.1f}MiB err={max_err:.6f}"
            )
    summary_text = "\n".join(summary_lines) + "\n"
    (OUT_DIR / "baseline_summary.txt").write_text(summary_text)
    print(summary_text)


if __name__ == "__main__":
    main()
