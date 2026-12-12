#!/usr/bin/env python3
"""Experiment 008 — Live Hokka.app Benchmark Runner
Covers:
  - Phase 008.7: 2x2 AR-SCC x Damage Ablation (7 runs each on identical WebGPU Metal backend)
  - Phase 008.8: 14-workload Real-Web & Interactive Suite (7 runs each, Full vs Damage)
  - Phase 008.8: 60-second Active-Scroll Endurance + Recovery Cycles
Preserves all raw per-run JSON/CSV under research/rendering-008/benchmarks/results/.
"""
import argparse
import csv
import functools
import http.server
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
    manifest = {
        "timestamp_utc": time.strftime("%Y-%m-%dT%H:%M:%SZ", time.gmtime()),
        "git_sha": cmd_out(["git", "rev-parse", "HEAD"]),
        "git_branch": cmd_out(["git", "rev-parse", "--abbrev-ref", "HEAD"]),
        "macos_version": cmd_out(["sw_vers", "-productVersion"]),
        "macos_build": cmd_out(["sw_vers", "-buildVersion"]),
        "cpu_brand": cmd_out(["sysctl", "-n", "machdep.cpu.brand_string"]),
        "mem_bytes": cmd_out(["sysctl", "-n", "hw.memsize"]),
        "power_source": cmd_out(["pmset", "-g", "batt"]),
        "clang_version": cmd_out(["clang", "--version"]),
        "safari_version": cmd_out(["defaults", "read", "/Applications/Safari.app/Contents/Info", "CFBundleShortVersionString"]),
        "chrome_version": cmd_out(["/Applications/Google Chrome.app/Contents/MacOS/Google Chrome", "--version"]),
        "firefox_version": cmd_out(["/Applications/Firefox.app/Contents/MacOS/firefox", "--version"]),
    }
    (OUT_DIR / "env_manifest.json").write_text(json.dumps(manifest, indent=2))
    return manifest


KV_RE = re.compile(r"([a-zA-Z0-9_]+)=([^\s]+)")


def parse_hokka_stderr(stderr_text: str):
    traces = []
    summary = {}
    backend = {}
    recovery = []
    scroll_samples = []

    for line in stderr_text.splitlines():
        if line.startswith("[hokka-trace]"):
            d = {}
            for k, v in KV_RE.findall(line):
                try:
                    d[k] = float(v)
                except ValueError:
                    d[k] = v
            traces.append(d)
        elif line.startswith("[scroll-bench] SUMMARY"):
            for k, v in KV_RE.findall(line):
                vc = v.replace("MB", "").replace("ms", "")
                try:
                    summary[k] = float(vc)
                except ValueError:
                    summary[k] = v
        elif line.startswith("[scroll-bench] RECOVERY"):
            d = {}
            for k, v in KV_RE.findall(line):
                vc = v.replace("MB", "").replace("s", "")
                try:
                    d[k] = float(vc)
                except ValueError:
                    d[k] = v
            recovery.append(d)
        elif line.startswith("[scroll-bench] SCROLL"):
            d = {}
            for k, v in KV_RE.findall(line):
                vc = v.replace("MB", "").replace("s", "")
                try:
                    d[k] = float(vc)
                except ValueError:
                    d[k] = v
            scroll_samples.append(d)
        elif line.startswith("[hokka-backend-summary]"):
            for k, v in KV_RE.findall(line):
                try:
                    backend[k] = float(v)
                except ValueError:
                    backend[k] = v
    return traces, summary, backend, recovery, scroll_samples


def pct(vals, p):
    if not vals:
        return None
    s = sorted(vals)
    idx = min(len(s) - 1, int((len(s) - 1) * p))
    return s[idx]


def run_once(url: str, duration_s: float, mode: str, damage: int, scroll_delta: float,
             recovery_steps: int = 3, trace: int = 1, extra_env=None):
    env = os.environ.copy()
    env["HOKKA_RENDER_MODE"] = mode
    env["HOKKA_DAMAGE"] = str(damage)
    env["HOKKA_TRACE_RENDER"] = str(trace)
    env["HOKKA_SCROLL_DELTA"] = str(scroll_delta)
    env["HOKKA_BENCH_STEP_JS"] = "1" if scroll_delta == 0.0 else "0"
    if scroll_delta == 0.0:
        env["HOKKA_JS"] = "1"
    env["HOKKA_RECOVERY_STEPS"] = str(recovery_steps)
    if extra_env:
        env.update(extra_env)

    cmd = [str(HOKKA_BIN), "--url", url, "--scroll-bench", f"{duration_s:.2f}"]
    t0 = time.monotonic()
    proc = subprocess.run(cmd, env=env, capture_output=True, text=True, timeout=max(30, duration_s + 30))
    wall_s = time.monotonic() - t0
    traces, summary, backend, recovery, scroll_samples = parse_hokka_stderr(proc.stderr)

    wall_us_vals = [t["wall_us"] for t in traces if "wall_us" in t]
    cpu_us_vals = [t["cpu_us"] for t in traces if "cpu_us" in t]
    dmg_us_vals = [t["dmg_us"] for t in traces if "dmg_us" in t and t.get("dmg_en", 0) == 1]
    dmg_q_vals = [t["dmg_q"] for t in traces if "dmg_q" in t and t.get("dmg_en", 0) == 1]
    gpu_us_vals = [t["gpu_exec_us"] for t in traces if "gpu_exec_us" in t and t["gpu_exec_us"] > 0]
    raster_us_vals = [t["cg_raster_us"] for t in traces if "cg_raster_us" in t]
    compile_us_vals = [t["compile_wall_us"] for t in traces if "compile_wall_us" in t]

    idle_frames = 0
    if len(recovery) >= 2:
        idle_frames = int(recovery[-1].get("frames", 0) - recovery[0].get("frames", 0))

    return {
        "returncode": proc.returncode,
        "wall_s": round(wall_s, 3),
        "frames_delta": int(summary.get("frames_delta", 0)),
        "p50_ms": summary.get("p50"),
        "p95_ms": summary.get("p95"),
        "p99_ms": summary.get("p99"),
        "max_ms": summary.get("max"),
        "trace_count": len(traces),
        "trace_wall_p50_us": pct(wall_us_vals, 0.50),
        "trace_wall_p95_us": pct(wall_us_vals, 0.95),
        "trace_wall_p99_us": pct(wall_us_vals, 0.99),
        "trace_cpu_p50_us": pct(cpu_us_vals, 0.50),
        "trace_raster_p50_us": pct(raster_us_vals, 0.50),
        "trace_compile_p50_us": pct(compile_us_vals, 0.50),
        "trace_gpu_p50_us": pct(gpu_us_vals, 0.50),
        "dmg_us_p50": pct(dmg_us_vals, 0.50),
        "dmg_us_p95": pct(dmg_us_vals, 0.95),
        "dmg_q_mean": (statistics.mean(dmg_q_vals) if dmg_q_vals else None),
        "dmg_partial_frames": int(backend.get("dmg_partial", 0)),
        "dmg_full_frames": int(backend.get("dmg_full", 0)),
        "dmg_noop_frames": int(backend.get("dmg_noop", 0)),
        "dmg_meta_b": int(backend.get("dmg_meta_b", 0)),
        "gpu_ar_scc_frames": int(backend.get("gpu_ar_scc_frames", 0)),
        "cg_frames": int(backend.get("cg_frames", 0)),
        "total_raster_px": int(backend.get("total_raster_px", 0)),
        "total_upload_b": int(backend.get("total_upload_b", 0)),
        "base_fp_mb": summary.get("base_fp"),
        "peak_fp_mb": summary.get("peak_fp"),
        "rec_fp_mb": summary.get("rec_fp"),
        "energy_mj": summary.get("energy_mj"),
        "cpu_ms": summary.get("cpu_ms"),
        "instr": int(summary.get("instr", 0)),
        "scroll_dist": summary.get("scroll_dist", 0.0),
        "idle_frames": idle_frames,
        "dropped_120hz": sum(1 for v in wall_us_vals if v > 8333.0),
        "dropped_60hz": sum(1 for v in wall_us_vals if v > 16667.0),
    }


def agg_runs(runs):
    keys = [
        "frames_delta", "p50_ms", "p95_ms", "p99_ms",
        "trace_wall_p50_us", "trace_wall_p95_us", "trace_cpu_p50_us",
        "trace_raster_p50_us", "trace_compile_p50_us", "trace_gpu_p50_us",
        "dmg_us_p50", "dmg_us_p95", "dmg_q_mean",
        "dmg_partial_frames", "dmg_full_frames", "dmg_noop_frames",
        "gpu_ar_scc_frames", "cg_frames", "total_raster_px", "total_upload_b",
        "peak_fp_mb", "rec_fp_mb", "energy_mj", "cpu_ms", "idle_frames",
        "dropped_120hz", "dropped_60hz"
    ]
    out = {"n_runs": len(runs)}
    for k in keys:
        vals = [r[k] for r in runs if r.get(k) is not None]
        if vals:
            out[k + "_med"] = round(statistics.median(vals), 4)
            out[k + "_min"] = round(min(vals), 4)
            out[k + "_max"] = round(max(vals), 4)
    return out


def run_ablation(port: int, n_runs: int):
    print(f"=== Phase 008.7: 2x2 AR-SCC x Damage Ablation ({n_runs} runs/config) ===", flush=True)
    ablation_cases = [
        ("F10_animated_opacity.html", "low_damage_arscc", 0.0, 2.5),
        ("F15_arscc_full_anim.html", "full_damage_arscc", 0.0, 2.5),
        ("F05_chat_app.html", "text_web_cg_fallback", 0.0, 2.5),
    ]
    configs = [
        ("A_full_no_arscc", "gpu_raw", 0),
        ("B_full_arscc",    "gpu_arscc", 0),
        ("C_dmg_no_arscc",  "gpu_raw", 1),
        ("D_dmg_arscc",     "gpu_arscc", 1),
        ("CG_full",         "cg", 0),
        ("CG_dmg",          "cg", 1),
    ]
    results = {}
    for fname, label, sdelta, dur in ablation_cases:
        url = f"http://127.0.0.1:{port}/{fname}"
        results[label] = {"fixture": fname, "configs": {}}
        for cname, mode, dmg in configs:
            if label == "text_web_cg_fallback" and not cname.startswith("CG_"):
                continue
            runs = []
            for r in range(n_runs):
                res = run_once(url, dur, mode, dmg, sdelta, recovery_steps=2, trace=1)
                runs.append(res)
            summary = agg_runs(runs)
            results[label]["configs"][cname] = {"summary": summary, "runs": runs}
            print(f"  {label:<22} {cname:<16} wall_p50={summary.get('trace_wall_p50_us_med')}us "
                  f"gpu_p50={summary.get('trace_gpu_p50_us_med')}us "
                  f"energy={summary.get('energy_mj_med')}mJ q={summary.get('dmg_q_mean_med')} "
                  f"part={summary.get('dmg_partial_frames_med')} full={summary.get('dmg_full_frames_med')}",
                  flush=True)
    (OUT_DIR / "ablation_008.json").write_text(json.dumps(results, indent=2))
    return results


def run_real_web_suite(port: int, n_runs: int):
    print(f"=== Phase 008.8: 14-Workload Real-Web & Interactive Suite ({n_runs} runs/config) ===", flush=True)
    workloads = [
        # Real-world pinned web pages (kept separate from synthetic via category)
        ("F01_wikipedia_tr.html",   "real_web",    24.0, 1.5),
        ("F02_docs_page.html",      "real_web",    24.0, 1.5),
        ("F03_github_ui.html",      "real_web",     0.0, 1.5),
        ("F04_news_images.html",    "real_web",    24.0, 1.5),
        # Independently authored interactive & synthetic workloads
        ("F05_chat_app.html",       "interactive",  0.0, 1.5),
        ("F06_long_scroll_doc.html","interactive", 24.0, 1.5),
        ("F07_text_editor.html",    "interactive",  0.0, 1.5),
        ("F08_hover_grid.html",     "interactive",  0.0, 1.5),
        ("F09_sticky_nav.html",     "interactive", 24.0, 1.5),
        ("F10_animated_opacity.html","synthetic",   0.0, 1.5),
        ("F11_shadows_filters.html","synthetic",    0.0, 1.5),
        ("F12_rapid_layout_mut.html","synthetic",   0.0, 1.5),
        ("F13_fullscreen_anim.html","synthetic",    0.0, 1.5),
        ("F14_adversarial_frag.html","synthetic",   0.0, 1.5),
    ]
    results = []
    csv_rows = []
    for fname, category, sdelta, dur in workloads:
        url = f"http://127.0.0.1:{port}/{fname}"
        entry = {"fixture": fname, "category": category, "scroll_delta": sdelta}
        for tag, dmg in [("full", 0), ("damage", 1)]:
            runs = []
            for r in range(n_runs):
                res = run_once(url, dur, "cg", dmg, sdelta, recovery_steps=2, trace=1)
                runs.append(res)
                csv_rows.append({"fixture": fname, "category": category, "config": tag, "run": r + 1, **res})
            entry[tag] = {"summary": agg_runs(runs), "runs": runs}
        f_w = entry["full"]["summary"].get("trace_wall_p50_us_med") or 1.0
        d_w = entry["damage"]["summary"].get("trace_wall_p50_us_med") or 1.0
        f_e = entry["full"]["summary"].get("energy_mj_med") or 1.0
        d_e = entry["damage"]["summary"].get("energy_mj_med") or 1.0
        entry["wall_delta_pct"] = round(100.0 * (d_w - f_w) / f_w, 2)
        entry["energy_delta_pct"] = round(100.0 * (d_e - f_e) / f_e, 2)
        results.append(entry)
        print(f"  {fname:<26} [{category:<11}] full_w={f_w:7.1f}us dmg_w={d_w:7.1f}us ({entry['wall_delta_pct']:+6.1f}%) "
              f"full_e={f_e:6.1f}mJ dmg_e={d_e:6.1f}mJ ({entry['energy_delta_pct']:+6.1f}%) "
              f"q={entry['damage']['summary'].get('dmg_q_mean_med')} "
              f"dmg_us_p95={entry['damage']['summary'].get('dmg_us_p95_med')}",
              flush=True)

    (OUT_DIR / "real_web_008.json").write_text(json.dumps(results, indent=2))
    if csv_rows:
        with open(OUT_DIR / "real_web_008.csv", "w", newline="") as f:
            w = csv.DictWriter(f, fieldnames=list(csv_rows[0].keys()))
            w.writeheader()
            w.writerows(csv_rows)
    return results


def run_endurance_60s(port: int):
    print("=== Phase 008.8: 60s Active-Scroll Endurance + Recovery Cycles ===", flush=True)
    out = {}
    for fname in ["F06_long_scroll_doc.html", "F01_wikipedia_tr.html"]:
        url = f"http://127.0.0.1:{port}/{fname}"
        out[fname] = {}
        for tag, dmg in [("full", 0), ("damage", 1)]:
            res = run_once(url, 60.0, "cg", dmg, 24.0, recovery_steps=10, trace=0)
            out[fname][tag] = res
            print(f"  60s {fname:<25} {tag:<6} frames={res['frames_delta']} p50={res['p50_ms']}ms "
                  f"p95={res['p95_ms']}ms peak_fp={res['peak_fp_mb']}MB rec_fp={res['rec_fp_mb']}MB "
                  f"energy={res['energy_mj']}mJ idle_frames={res['idle_frames']}", flush=True)
    # 3 repeated scroll+recovery cycles (10s scroll + 5s recovery x 3)
    cycles = []
    url = f"http://127.0.0.1:{port}/F06_long_scroll_doc.html"
    for c in range(3):
        r = run_once(url, 10.0, "cg", 1, 24.0, recovery_steps=10, trace=0)
        cycles.append({"cycle": c + 1, "base_fp_mb": r["base_fp_mb"], "peak_fp_mb": r["peak_fp_mb"],
                       "rec_fp_mb": r["rec_fp_mb"], "energy_mj": r["energy_mj"], "idle_frames": r["idle_frames"]})
    out["recovery_cycles"] = cycles
    (OUT_DIR / "endurance_60s_008.json").write_text(json.dumps(out, indent=2))
    return out


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--runs", type=int, default=7)
    ap.add_argument("--only", choices=["all", "ablation", "suite", "endurance"], default="all")
    args = ap.parse_args()

    capture_env_manifest()
    httpd, port = start_server()
    try:
        if args.only in ("all", "ablation"):
            run_ablation(port, args.runs)
        if args.only in ("all", "suite"):
            run_real_web_suite(port, args.runs)
        if args.only in ("all", "endurance"):
            run_endurance_60s(port)
    finally:
        httpd.shutdown()


if __name__ == "__main__":
    main()
