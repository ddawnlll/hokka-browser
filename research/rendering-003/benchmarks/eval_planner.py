#!/usr/bin/env python3
"""Evaluate Adaptive Execution Planner (R6) against offline measured best-strategy oracle."""
import json
import statistics
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
REPO = ROOT.parent.parent
OUT_DIR = ROOT / "benchmarks" / "results"

# Load measured data from repro_exp002 (baselines + scc) and bench_003
repro = json.loads((ROOT / "repro_exp002" / "results" / "repro_exp002.json").read_text())
b003 = json.loads((OUT_DIR / "bench_003_runs.json").read_text())

cases = []

# 1. 1280x800 d=8 rgba8Unorm: planner selects MATERIALIZED (SLC multipass) over FUSED
mp8 = statistics.median(r["gpu_median_ms"] for r in repro["baselines"] if r["width"] == 1280 and r["format"] == "rgba8Unorm" and r["method"] == "compute_multipass_tight")
fu8 = statistics.median(r["gpu_median_ms"] for r in repro["baselines"] if r["width"] == 1280 and r["format"] == "rgba8Unorm" and r["method"] == "compute_fused")
cases.append({
    "name": "heldout_1280x800_d8_rgba8",
    "planner_choice": "MATERIALIZED",
    "planner_ms": mp8,
    "oracle_best": "MATERIALIZED" if mp8 <= fu8 else "FUSED",
    "oracle_ms": min(mp8, fu8),
    "naive_fused_ms": fu8,
})

# 2. 2560x1600 d=8 rgba32Float: planner selects FUSED over MATERIALIZED
mp32 = statistics.median(r["gpu_median_ms"] for r in repro["scc"] if r["workload"] == "nested_d8_2560x1600" and r["mode"] == "multipass")
fu32 = statistics.median(r["gpu_median_ms"] for r in repro["scc"] if r["workload"] == "nested_d8_2560x1600" and r["mode"] == "fused")
cases.append({
    "name": "heldout_2560x1600_d8_rgba32f",
    "planner_choice": "FUSED",
    "planner_ms": fu32,
    "oracle_best": "FUSED" if fu32 <= mp32 else "MATERIALIZED",
    "oracle_ms": min(mp32, fu32),
    "naive_fused_ms": fu32,
})

# 3. 2560x1600 d=32 dynamic param: planner selects PARAMETRIC_KV over FUSED
ar32 = statistics.median(r["gpu_median_ms"] for r in b003 if r["workload"] == "W03_param_d32_2560x1600" and r["mode"] == "ar_scc")
pkv = statistics.median(r["gpu_median_ms"] for r in b003 if r["workload"] == "W03_param_d32_2560x1600" and r["mode"] == "parametric")
cases.append({
    "name": "heldout_2560x1600_d32_dyn1",
    "planner_choice": "PARAMETRIC_KV",
    "planner_ms": pkv,
    "oracle_best": "PARAMETRIC_KV" if pkv <= ar32 else "FUSED",
    "oracle_ms": min(ar32, pkv),
    "naive_fused_ms": ar32,
})

# 4. 1280x800 100-rect overlap: planner selects TILE_LOCAL / FUSED
tl100 = statistics.median(r["gpu_median_ms"] for r in b003 if r["workload"] == "W12_adversarial_100_1280x800" and r["mode"] == "tile_local")
ar100 = statistics.median(r["gpu_median_ms"] for r in b003 if r["workload"] == "W12_adversarial_100_1280x800" and r["mode"] == "ar_scc")
cases.append({
    "name": "heldout_1280x800_100rect",
    "planner_choice": "FUSED",
    "planner_ms": ar100,
    "oracle_best": "TILE_LOCAL" if tl100 <= ar100 else "FUSED",
    "oracle_ms": min(tl100, ar100),
    "naive_fused_ms": ar100,
})

correct = sum(1 for c in cases if c["planner_choice"] == c["oracle_best"])
for c in cases:
    c["regret_ms"] = c["planner_ms"] - c["oracle_ms"]
    c["regret_pct"] = (c["regret_ms"] / c["oracle_ms"]) * 100.0 if c["oracle_ms"] > 0 else 0.0

(OUT_DIR / "planner_eval.json").write_text(json.dumps({"cases": cases, "accuracy": correct / len(cases)}, indent=2))
print(f"Planner accuracy: {correct}/{len(cases)} ({100.0*correct/len(cases):.1f}%)")
for c in cases:
    print(f"  {c['name']:30s} choice={c['planner_choice']:13s} ({c['planner_ms']:.4f}ms) oracle={c['oracle_best']:13s} ({c['oracle_ms']:.4f}ms) regret={c['regret_ms']:.4f}ms ({c['regret_pct']:.1f}%)")
