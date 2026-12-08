#!/usr/bin/env python3
"""Experiment 004 — Phase 3 (CPU Overhead A/B/C/D+CG), Phase 4 (Scroll Matrix),
and Phase 8 (Memory-vs-Latency Pareto Sweep) on live Hokka.app."""
import http.server
import functools
import json
import os
import re
import statistics
import subprocess
import sys
import threading
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
REPO = ROOT.parent.parent
HOKKA_BIN = REPO / "build" / "Hokka.app" / "Contents" / "MacOS" / "Hokka"
FIX_DIR = ROOT / "fixtures"
OUT_DIR = ROOT / "benchmarks" / "results"
OUT_DIR.mkdir(parents=True, exist_ok=True)


def start_server():
    class QuietHandler(http.server.SimpleHTTPRequestHandler):
        def log_message(self, format, *args):
            pass
    handler = functools.partial(QuietHandler, directory=str(FIX_DIR))
    httpd = http.server.ThreadingHTTPServer(("127.0.0.1", 0), handler)
    t = threading.Thread(target=httpd.serve_forever, daemon=True)
    t.start()
    return httpd, httpd.server_address[1]


def capture_env_manifest():
    def cmd_out(args):
        try:
            return subprocess.check_output(args, text=True, stderr=subprocess.DEVNULL).strip()
        except Exception:
            return None

    refresh_hz = cmd_out([
        "python3", "-c",
        "import AppKit; s=AppKit.NSScreen.mainScreen(); print(s.maximumFramesPerSecond(), s.backingScaleFactor())"
    ])
    manifest = {
        "timestamp_utc": time.strftime("%Y-%m-%dT%H:%M:%SZ", time.gmtime()),
        "git_sha": cmd_out(["git", "rev-parse", "HEAD"]),
        "git_branch": cmd_out(["git", "rev-parse", "--abbrev-ref", "HEAD"]),
        "macos_version": cmd_out(["sw_vers", "-productVersion"]),
        "macos_build": cmd_out(["sw_vers", "-buildVersion"]),
        "cpu_brand": cmd_out(["sysctl", "-n", "machdep.cpu.brand_string"]),
        "mem_bytes": cmd_out(["sysctl", "-n", "hw.memsize"]),
        "power_source": cmd_out(["pmset", "-g", "batt"]),
        "low_power_mode": cmd_out(["pmset", "-g"]),
        "display_refresh_and_scale": refresh_hz,
        "clang_version": cmd_out(["clang", "--version"]),
        "safari_version": cmd_out(["defaults", "read", "/Applications/Safari.app/Contents/Info", "CFBundleShortVersionString"]),
        "chrome_version": cmd_out(["/Applications/Google Chrome.app/Contents/MacOS/Google Chrome", "--version"]),
        "firefox_version": cmd_out(["/Applications/Firefox.app/Contents/MacOS/firefox", "--version"]),
    }
    (OUT_DIR / "env_manifest.json").write_text(json.dumps(manifest, indent=2))
    return manifest


def parse_hokka_stderr(stderr_text: str):
    traces = []
    summary = {}
    backend = {}
    scroll_samples = []

    kv_re = re.compile(r"([a-zA-Z0-9_]+)=([^\s]+)")
    for line in stderr_text.splitlines():
        if line.startswith("[hokka-trace]"):
            d = {}
            for k, v in kv_re.findall(line):
                try:
                    d[k] = float(v)
                except ValueError:
                    d[k] = v
            traces.append(d)
        elif line.startswith("[scroll-bench] SUMMARY"):
            for k, v in kv_re.findall(line):
                v_clean = v.replace("MB", "").replace("ms", "")
                try:
                    summary[k] = float(v_clean)
                except ValueError:
                    summary[k] = v
        elif line.startswith("[scroll-bench] SCROLL"):
            d = {}
            for k, v in kv_re.findall(line):
                v_clean = v.replace("MB", "").replace("s", "")
                try:
                    d[k] = float(v_clean)
                except ValueError:
                    d[k] = v
            scroll_samples.append(d)
        elif line.startswith("[hokka-backend-summary]"):
            for k, v in kv_re.findall(line):
                try:
                    backend[k] = float(v)
                except ValueError:
                    backend[k] = v

    def med(key):
        vals = [t[key] for t in traces if key in t and isinstance(t[key], (int, float))]
        return statistics.median(vals) if vals else None

    def p95(key):
        vals = sorted(t[key] for t in traces if key in t and isinstance(t[key], (int, float)))
        return vals[int((len(vals) - 1) * 0.95)] if vals else None

    agg = {
        "trace_count": len(traces),
        "med_in_ops": med("in_ops"),
        "med_out_ops": med("out_ops"),
        "med_pruned": med("pruned"),
        "med_occ": med("occ"),
        "med_flat": med("flat"),
        "med_fold": med("fold"),
        "med_compile_wall_us": med("compile_wall_us"),
        "med_compile_cpu_us": med("compile_cpu_us"),
        "med_idx_us": med("idx_us"),
        "med_lk_us": med("lk_us"),
        "med_upload_us": med("upload_us"),
        "med_acquire_us": med("acquire_us"),
        "med_encode_us": med("encode_us"),
        "med_submit_us": med("submit_us"),
        "med_present_us": med("present_us"),
        "med_gpu_exec_us": med("gpu_exec_us"),
        "med_cg_raster_us": med("cg_raster_us"),
        "med_wall_us": med("wall_us"),
        "p95_wall_us": p95("wall_us"),
        "med_cpu_us": med("cpu_us"),
        "p95_cpu_us": p95("cpu_us"),
        "med_cache_b": med("cache_b"),
        "sum_recomp": sum(t.get("recomp", 0) for t in traces if isinstance(t.get("recomp", 0), (int, float))),
        "sum_new_px": sum(t.get("new_px", 0) for t in traces if isinstance(t.get("new_px", 0), (int, float))),
    }
    return {"summary": summary, "backend": backend, "trace_agg": agg, "scroll_samples": scroll_samples}


def run_hokka(url: str, mode: str, duration_s: float, extra_env=None):
    env = dict(os.environ)
    env["HOKKA_RENDER_MODE"] = mode
    env["HOKKA_TRACE_RENDER"] = "1"
    env["HOKKA_RECOVERY_STEPS"] = "10" if duration_s >= 30.0 else "2"
    if extra_env:
        env.update(extra_env)
    proc = subprocess.run(
        [str(HOKKA_BIN), "--url", url, "--scroll-bench", f"{duration_s:.1f}"],
        env=env, capture_output=True, text=True, timeout=int(duration_s) + 35
    )
    parsed = parse_hokka_stderr(proc.stderr)
    parsed["returncode"] = proc.returncode
    parsed["mode"] = mode
    parsed["duration_s"] = duration_s
    return parsed


def run_phase3(port: int, runs: int = 7):
    """Phase 3: 5 controlled configurations (A/B/C/D + CG) x N=7 rotated launches."""
    modes = ["cg", "gpu_raw", "gpu_scc", "gpu_arscc", "gpu_arscc_cached"]
    workloads = [
        "W03_deep_nested_opacity.html",
        "W05_occluded_revealed.html",
        "W06_fast_alternating.html",
        "W10_adversarial_cache_thrash.html",
        "W11_flat_non_reducible.html",
    ]
    rows = []
    print(f"\n=== Phase 3: Controlled A/B/C/D + CG (N={runs} rotated launches) ===", flush=True)
    for w_idx, wname in enumerate(workloads):
        url = f"http://127.0.0.1:{port}/{wname}"
        for r_idx in range(runs):
            rot = (w_idx + r_idx) % len(modes)
            order = modes[rot:] + modes[:rot]
            for m in order:
                extra = {"HOKKA_SCROLL_PATTERN": "alternating"} if "W06" in wname else {}
                res = run_hokka(url, m, 3.0, extra)
                res["workload"] = wname
                res["run"] = r_idx
                # Drop verbose scroll_samples from bulk array to keep JSON compact
                res.pop("scroll_samples", None)
                rows.append(res)
                s = res["summary"]
                ta = res["trace_agg"]
                bk = res["backend"]
                print(
                    f"  [{wname[:3]} r={r_idx} {m:16s}] p50={s.get('p50',0):.2f}ms p95={s.get('p95',0):.2f}ms "
                    f"cpu={ta.get('med_cpu_us') or 0:.0f}us cmp={ta.get('med_compile_cpu_us') or 0:.1f}us "
                    f"ops={ta.get('med_out_ops') or 0:.0f} gpu_fr={bk.get('gpu_ar_scc_frames',0):.0f} "
                    f"peak_fp={s.get('peak_fp',0):.1f}MB",
                    flush=True
                )
    (OUT_DIR / "phase3_cpu_overhead.json").write_text(json.dumps(rows, indent=2))
    return rows


def run_instrumentation_overhead(port: int):
    """Measure HOKKA_TRACE_RENDER=0 vs 1 overhead separately."""
    print("\n=== Instrumentation Overhead Check ===", flush=True)
    rows = []
    for wname in ["W03_deep_nested_opacity.html", "W05_occluded_revealed.html"]:
        url = f"http://127.0.0.1:{port}/{wname}"
        for trace in ["0", "1"]:
            for r in range(3):
                res = run_hokka(url, "gpu_arscc", 3.0, {"HOKKA_TRACE_RENDER": trace})
                res["workload"] = wname
                res["trace_enabled"] = int(trace)
                res["run"] = r
                res.pop("scroll_samples", None)
                rows.append(res)
                s = res["summary"]
                print(f"  [{wname[:3]} trace={trace} r={r}] p50={s.get('p50',0):.2f}ms p95={s.get('p95',0):.2f}ms frames={s.get('frames_delta',0):.0f}", flush=True)
    (OUT_DIR / "instrumentation_overhead.json").write_text(json.dumps(rows, indent=2))
    return rows


def run_phase4_matrix(port: int):
    """Phase 4: Full W01–W13 scroll workload matrix + speeds/patterns + 60s stability."""
    print("\n=== Phase 4: W01–W13 Scroll Matrix (CG vs AR-SCC vs Cached) ===", flush=True)
    matrix_specs = [
        ("W01_long_static_text.html",        "24",    "continuous",  {}),
        ("W02_image_heavy_lazy.html",        "24",    "continuous",  {}),
        ("W03_deep_nested_opacity.html",     "4",     "continuous",  {}),
        ("W03_deep_nested_opacity.html",     "24",    "continuous",  {}),
        ("W03_deep_nested_opacity.html",     "72",    "continuous",  {}),
        ("W04_sticky_fixed_overlays.html",   "24",    "continuous",  {}),
        ("W05_occluded_revealed.html",       "24",    "continuous",  {}),
        ("W06_fast_alternating.html",        "72",    "alternating", {}),
        ("W07_subpixel_transformed.html",    "13.37", "continuous",  {}),
        ("W08_scroll_dynamic_opacity.html",  "24",    "continuous",  {"HOKKA_JS": "1"}),
        ("W09_scroll_dom_mutations.html",    "24",    "continuous",  {"HOKKA_JS": "1"}),
        ("W10_adversarial_cache_thrash.html","48",    "alternating", {}),
        ("W11_flat_non_reducible.html",      "24",    "continuous",  {}),
        ("W12_realistic_web_fixture.html",   "24",    "continuous",  {}),
        ("W13_real_snapshot_wikipedia.html", "24",    "continuous",  {}),
    ]
    rows = []
    for wname, delta, pat, base_env in matrix_specs:
        url = f"http://127.0.0.1:{port}/{wname}"
        for m in ["cg", "gpu_arscc", "gpu_arscc_cached"]:
            extra = dict(base_env)
            extra["HOKKA_SCROLL_DELTA"] = delta
            extra["HOKKA_SCROLL_PATTERN"] = pat
            res = run_hokka(url, m, 3.0, extra)
            res["workload"] = wname
            res["delta"] = delta
            res["pattern"] = pat
            res.pop("scroll_samples", None)
            rows.append(res)
            s = res["summary"]
            bk = res["backend"]
            print(
                f"  [{wname[:3]} d={delta:5s} {pat[:4]} {m:16s}] p50={s.get('p50',0):.2f}ms p95={s.get('p95',0):.2f}ms "
                f"gpu={bk.get('gpu_ar_scc_frames',0):.0f} cg={bk.get('cg_frames',0):.0f} "
                f"peak_fp={s.get('peak_fp',0):.1f}MB",
                flush=True
            )
    (OUT_DIR / "phase4_scroll_matrix.json").write_text(json.dumps(rows, indent=2))

    # 60-second active scroll + recovery stability runs (keep full time-series samples!)
    print("\n=== Phase 4: 60-Second Active Scroll & Memory Stability ===", flush=True)
    stability = []
    for wname, m in [
        ("W03_deep_nested_opacity.html", "gpu_arscc"),
        ("W05_occluded_revealed.html", "gpu_arscc_cached"),
        ("W12_realistic_web_fixture.html", "cg"),
    ]:
        url = f"http://127.0.0.1:{port}/{wname}"
        res = run_hokka(url, m, 60.0, {"HOKKA_TRACE_RENDER": "0"})
        res["workload"] = wname
        stability.append(res)
        s = res["summary"]
        print(
            f"  [60s {wname[:3]} {m:16s}] frames={s.get('frames_delta',0):.0f} "
            f"p50={s.get('p50',0):.2f}ms p95={s.get('p95',0):.2f}ms p99={s.get('p99',0):.2f}ms "
            f"base_fp={s.get('base_fp',0):.1f} peak_fp={s.get('peak_fp',0):.1f} rec_fp={s.get('rec_fp',0):.1f}MB",
            flush=True
        )
    (OUT_DIR / "phase4_60s_stability.json").write_text(json.dumps(stability, indent=2))
    return rows, stability


def run_phase8_pareto(port: int):
    """Phase 8: Memory-vs-Latency Pareto sweep over bounded cache budgets."""
    print("\n=== Phase 8: Memory-vs-Latency Pareto Sweep ===", flush=True)
    budgets_kb = [0, 4, 16, 64, 256, 512]
    workloads = ["W03_deep_nested_opacity.html", "W05_occluded_revealed.html", "W10_adversarial_cache_thrash.html"]
    rows = []
    for wname in workloads:
        url = f"http://127.0.0.1:{port}/{wname}"
        for bkb in budgets_kb:
            mode = "gpu_arscc" if bkb == 0 else "gpu_arscc_cached"
            for r in range(3):
                res = run_hokka(url, mode, 3.0, {"HOKKA_AR_SCC_CACHE_KB": str(bkb)})
                res["workload"] = wname
                res["budget_kb"] = bkb
                res["run"] = r
                res.pop("scroll_samples", None)
                rows.append(res)
                s = res["summary"]
                bk = res["backend"]
                ta = res["trace_agg"]
                print(
                    f"  [{wname[:3]} budget={bkb:3d}KB r={r}] p50={s.get('p50',0):.2f}ms p95={s.get('p95',0):.2f}ms "
                    f"cpu={ta.get('med_cpu_us') or 0:.0f}us hits={bk.get('cache_hits',0):.0f} "
                    f"miss={bk.get('cache_misses',0):.0f} evict={bk.get('cache_evictions',0):.0f} "
                    f"cache_b={bk.get('cache_bytes',0):.0f} peak_fp={s.get('peak_fp',0):.1f}MB",
                    flush=True
                )
    (OUT_DIR / "phase8_pareto.json").write_text(json.dumps(rows, indent=2))
    return rows


def main():
    stage = sys.argv[1] if len(sys.argv) > 1 else "all"
    capture_env_manifest()
    httpd, port = start_server()
    try:
        if stage in ("all", "overhead"):
            run_instrumentation_overhead(port)
        if stage in ("all", "phase3"):
            run_phase3(port, runs=7)
        if stage in ("all", "phase4"):
            run_phase4_matrix(port)
        if stage in ("all", "phase8"):
            run_phase8_pareto(port)
    finally:
        httpd.shutdown()


if __name__ == "__main__":
    main()
