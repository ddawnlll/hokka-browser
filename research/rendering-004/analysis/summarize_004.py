#!/usr/bin/env python3
"""Compute exact medians, IQRs, and 95% bootstrap CIs from Experiment 004 raw JSONs."""
import json
import random
import statistics
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
BENCH = ROOT / "benchmarks" / "results"
BROW = ROOT / "browser" / "results"


def iqr(vals):
    if len(vals) < 2:
        return 0.0
    q = statistics.quantiles(sorted(vals), n=4, method="inclusive")
    return q[2] - q[0]


def boot_ci(vals, n_boot=2000, seed=42):
    if not vals:
        return (None, None)
    if len(vals) == 1:
        return (vals[0], vals[0])
    rng = random.Random(seed)
    n = len(vals)
    meds = sorted(statistics.median(rng.choices(vals, k=n)) for _ in range(n_boot))
    return (round(meds[int(0.025 * n_boot)], 3), round(meds[int(0.975 * n_boot)], 3))


def summarize():
    out = {}

    # 1. Instrumentation overhead
    oh = json.loads((BENCH / "instrumentation_overhead.json").read_text())
    out["overhead"] = {}
    for wl in sorted({r["workload"] for r in oh}):
        out["overhead"][wl] = {}
        for tr in [0, 1]:
            sub = [r for r in oh if r["workload"] == wl and r["trace_enabled"] == tr]
            p95s = [r["summary"]["p95"] for r in sub]
            frs = [r["summary"]["frames_delta"] for r in sub]
            out["overhead"][wl][f"trace_{tr}"] = {
                "p95_med": round(statistics.median(p95s), 3),
                "frames_med": round(statistics.median(frs), 1),
            }

    # 2. Phase 3 (A/B/C/D + CG)
    p3 = json.loads((BENCH / "phase3_cpu_overhead.json").read_text())
    out["phase3"] = {}
    for wl in sorted({r["workload"] for r in p3}):
        out["phase3"][wl] = {}
        for m in ["cg", "gpu_raw", "gpu_scc", "gpu_arscc", "gpu_arscc_cached"]:
            sub = [r for r in p3 if r["workload"] == wl and r["mode"] == m]
            p50s = [r["summary"]["p50"] for r in sub]
            p95s = [r["summary"]["p95"] for r in sub]
            p99s = [r["summary"]["p99"] for r in sub]
            frs  = [r["summary"]["frames_delta"] for r in sub]
            fps  = [r["summary"]["peak_fp"] for r in sub]
            cpus = [r["trace_agg"]["med_cpu_us"] for r in sub if r["trace_agg"]["med_cpu_us"] is not None]
            cmps = [r["trace_agg"]["med_compile_cpu_us"] for r in sub if r["trace_agg"]["med_compile_cpu_us"] is not None]
            ops  = [r["trace_agg"]["med_out_ops"] for r in sub if r["trace_agg"]["med_out_ops"] is not None]
            gpu  = [r["trace_agg"]["med_gpu_exec_us"] for r in sub if r["trace_agg"]["med_gpu_exec_us"] is not None]
            up   = [r["trace_agg"]["med_upload_us"] for r in sub if r["trace_agg"]["med_upload_us"] is not None]
            enc  = [r["trace_agg"]["med_encode_us"] for r in sub if r["trace_agg"]["med_encode_us"] is not None]
            out["phase3"][wl][m] = {
                "n": len(sub),
                "p50_med": round(statistics.median(p50s), 2),
                "p95_med": round(statistics.median(p95s), 2),
                "p95_iqr": round(iqr(p95s), 2),
                "p95_ci95": boot_ci(p95s),
                "p99_med": round(statistics.median(p99s), 2),
                "frames_med": round(statistics.median(frs), 1),
                "fps_eff": round(statistics.median(frs) / 3.0, 1),
                "peak_fp_med": round(statistics.median(fps), 1),
                "cpu_us_med": round(statistics.median(cpus), 1) if cpus else None,
                "compile_cpu_us_med": round(statistics.median(cmps), 1) if cmps else 0.0,
                "out_ops_med": round(statistics.median(ops), 1) if ops else 0.0,
                "upload_us_med": round(statistics.median(up), 1) if up else None,
                "encode_us_med": round(statistics.median(enc), 1) if enc else None,
                "gpu_exec_ms_med": round(statistics.median(gpu) / 1000.0, 2) if gpu else None,
            }

    # 3. Cross-browser (N=7)
    cb = json.loads((BROW / "cross_browser_004.json").read_text())
    out["cross_browser"] = {}
    for wl in sorted({r["workload"] for r in cb}):
        out["cross_browser"][wl] = {}
        for b in ["safari", "chrome", "firefox", "hokka"]:
            sub = [r for r in cb if r["workload"] == wl and r["browser"] == b and r.get("gate_pass")]
            p50s = [r["p50_ms"] for r in sub if r.get("p50_ms") is not None]
            p95s = [r["p95_ms"] for r in sub if r.get("p95_ms") is not None]
            frs  = [r["frames"] for r in sub if r.get("frames") is not None]
            fps  = [r["peak_fp_mb"] for r in sub if r.get("peak_fp_mb") is not None]
            sfps = [r["settled_fp_mb"] for r in sub if r.get("settled_fp_mb") is not None]
            rss  = [r["peak_rss_mb"] for r in sub if r.get("peak_rss_mb") is not None]
            prcs = [r["proc_count"] for r in sub]
            out["cross_browser"][wl][b] = {
                "n_pass": len(sub),
                "p50_med": round(statistics.median(p50s), 2),
                "p95_med": round(statistics.median(p95s), 2),
                "p95_iqr": round(iqr(p95s), 2),
                "p95_ci95": boot_ci(p95s),
                "frames_med": round(statistics.median(frs), 1),
                "peak_fp_med": round(statistics.median(fps), 1),
                "peak_fp_iqr": round(iqr(fps), 1),
                "peak_fp_ci95": boot_ci(fps),
                "settled_fp_med": round(statistics.median(sfps), 1) if sfps else None,
                "peak_rss_med": round(statistics.median(rss), 1) if rss else None,
                "procs_med": round(statistics.median(prcs), 0),
            }

    (BENCH / "summary_stats_004.json").write_text(json.dumps(out, indent=2))
    print(json.dumps(out, indent=2))


if __name__ == "__main__":
    summarize()
