#!/usr/bin/env python3
"""Reproduce Experiment 002 key results on current AC Power (lowpowermode=0)."""
import json
import math
import statistics
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
REPO = ROOT.parent.parent
EXP2 = REPO / "research" / "rendering-002"
OUT = ROOT / "repro_exp002" / "results"
OUT.mkdir(parents=True, exist_ok=True)

RUNS = 7
TRIALS = 30


def iqr(vals):
    q = statistics.quantiles(sorted(vals), n=4, method="inclusive")
    return q[2] - q[0]


def main():
    # 1. Compile baseline_bench and scc_runner
    bb_bin = OUT / "baseline_bench"
    scc_bin = OUT / "scc_runner"
    subprocess.run([
        "swiftc", "-O", str(EXP2 / "baselines" / "baseline_bench.swift"), "-o", str(bb_bin)
    ], check=True)
    subprocess.run([
        "cc", "-O2", "-Wall", "-Wextra", "-fobjc-arc",
        f"-I{REPO / 'build'}", f"-I{REPO / 'host'}",
        str(EXP2 / "hokka_scc" / "scc_runner.m"),
        str(REPO / "host" / "scc_compiler.c"),
        str(REPO / "build" / "libhokka_core.a"),
        "-framework", "Foundation", "-framework", "Metal",
        "-framework", "CoreText", "-framework", "CoreGraphics",
        "-framework", "CoreFoundation", "-framework", "ImageIO",
        "-framework", "AppKit", "-lz", "-lm", "-o", str(scc_bin)
    ], check=True)

    # 2. Reproduce Baselines (1280x800 d=8 rgba8Unorm, 2560x1600 d=8 rgba32Float)
    b_configs = [
        (1280, 800, 8, "rgba8Unorm", "private"),
        (2560, 1600, 8, "rgba32Float", "private"),
    ]
    methods = ["compute_multipass_tight", "renderpass_multipass_opt", "compute_fused", "tile_local_renderpass"]
    b_runs = []
    for c_idx, (w, h, d, fmt, stor) in enumerate(b_configs):
        for r_idx in range(RUNS):
            rot = (c_idx + r_idx) % len(methods)
            for m in methods[rot:] + methods[:rot]:
                res = subprocess.run(
                    [str(bb_bin), str(EXP2 / "baselines" / "baselines.metal"), m, fmt, stor, str(w), str(h), str(d), str(TRIALS)],
                    capture_output=True, text=True, check=True
                )
                rows = json.loads(res.stdout)
                b_runs.append({
                    "run": r_idx, "method": m, "format": fmt, "width": w, "height": h, "depth": d,
                    "gpu_median_ms": statistics.median(r["gpuMs"] for r in rows),
                    "alloc_bytes": rows[0]["allocatedScratchBytes"],
                })

    # 3. Reproduce Hokka SCC (2560x1600 d=8, d=16; 640x400 d=8)
    s_workloads = [
        ("nested_d8_2560x1600", 2560, 1600),
        ("nested_d16_2560x1600", 2560, 1600),
        ("nested_d8_640x400", 640, 400),
    ]
    s_runs = []
    for w_idx, (name, w, h) in enumerate(s_workloads):
        hp = EXP2 / "fixtures" / "bench" / f"{name}.html"
        for r_idx in range(RUNS):
            order = ["fused", "multipass"] if (w_idx + r_idx) % 2 == 0 else ["multipass", "fused"]
            for m in order:
                res = subprocess.run(
                    [str(scc_bin), str(EXP2 / "hokka_scc" / "scc_exec.metal"), str(hp), m, str(w), str(h), str(TRIALS)],
                    capture_output=True, text=True, check=True
                )
                d = json.loads(res.stdout)
                s_runs.append({
                    "workload": name, "run": r_idx, "mode": m,
                    "gpu_median_ms": statistics.median(d["gpuMs"]),
                    "alloc_bytes": d["allocatedScratchBytes"],
                    "fp_delta": d["physFootprintDelta"],
                })

    (OUT / "repro_exp002.json").write_text(json.dumps({"baselines": b_runs, "scc": s_runs}, indent=2))

    lines = ["=== Experiment 002 Reproduction on AC Power (lowpowermode=0, N=7x30) ==="]
    for (w, h, d, fmt, _) in b_configs:
        lines.append(f"\nBaseline {w}x{h} d={d} {fmt}:")
        for m in methods:
            sub = [r["gpu_median_ms"] for r in b_runs if (r["width"], r["depth"], r["format"], r["method"]) == (w, d, fmt, m)]
            lines.append(f"  {m:25s}: {statistics.median(sub):.4f} ms (IQR={iqr(sub):.4f})")
    for name, w, h in s_workloads:
        lines.append(f"\nSCC {name} ({w}x{h}):")
        for m in ("multipass", "fused"):
            sub = [r for r in s_runs if r["workload"] == name and r["mode"] == m]
            meds = [r["gpu_median_ms"] for r in sub]
            alloc_mb = sub[0]["alloc_bytes"] / (1024 * 1024)
            fp_mb = statistics.median(r["fp_delta"] / (1024 * 1024) for r in sub)
            lines.append(f"  {m:10s}: {statistics.median(meds):.4f} ms (IQR={iqr(meds):.4f}) alloc={alloc_mb:.2f} MiB fp_delta={fp_mb:.1f} MiB")

    txt = "\n".join(lines) + "\n"
    (OUT / "repro_summary.txt").write_text(txt)
    print(txt)


if __name__ == "__main__":
    main()
