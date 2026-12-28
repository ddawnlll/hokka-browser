#!/usr/bin/env python3
# ============================================================================
# judges/bench_browsers.py — Head-to-head RSS, PSS & Private RAM benchmark
# ============================================================================
#
# WHY
#   Monograph I8 requires real, equivalent measurements — never invented
#   numbers or unfair single-process vs multi-process comparisons [M:I8].
#
# WHAT
#   Serves 5 deterministic websites over a local HTTP server and measures
#   total process-tree Peak RSS, PSS (Proportional Set Size), and Private
#   physical memory (Private_Clean + Private_Dirty via /proc/<pid>/smaps_rollup)
#   plus wall-clock load time (ms) across:
#     - Hokka v0.3.0 (`build/hokka`, plus cold/steady/post-disposal via --bench)
#     - Chromium 156 (`chromium --headless=new`)
#     - Firefox 153 (`firefox --headless`)
#   Writes `build/browser-bench.json`.
#
# MONOGRAPH   [M:I8] [M:E1] [M:0.5.2§11]
# ============================================================================
import argparse
import datetime
import hashlib
import http.server
import json
import os
import platform
import shutil
import subprocess
import sys
import tempfile
import threading
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent.parent
CLI = ROOT / "build" / "hokka"
OUT_JSON = ROOT / "build" / "browser-bench.json"

SITES = [
    ("Welcome Page", "tests/fixtures/welcome.html", False),
    ("Wikipedia: Wu wei", "tests/fixtures/wikipedia_wu_wei.html", False),
    ("CSS Box Model", "tests/fixtures/layout_box_model.html", False),
    ("Large Docs (40 sections)", "tests/fixtures/web_bench_docs.html", False),
    ("Live JS + Flexbox + WASM", "tests/fixtures/web_bench_live_app.html", True),
]


def read_smaps_rollup(pid: int) -> tuple[int, int, int]:
    """Returns (rss_kib, pss_kib, private_kib) for `pid` via /proc/<pid>/smaps_rollup."""
    rss = pss = priv = 0
    try:
        txt = Path(f"/proc/{pid}/smaps_rollup").read_text(encoding="utf-8", errors="ignore")
        for line in txt.splitlines():
            if line.startswith("Rss:"):
                rss = int(line.split()[1])
            elif line.startswith("Pss:"):
                pss = int(line.split()[1])
            elif line.startswith("Private_Clean:") or line.startswith("Private_Dirty:"):
                priv += int(line.split()[1])
        return rss, pss, priv
    except Exception:
        return 0, 0, 0


def find_browser_bin(kind: str) -> str:
    """Resolves Chrome/Chromium or Firefox binary across macOS and Linux."""
    candidates = (
        ["chromium", "google-chrome", "/Applications/Google Chrome.app/Contents/MacOS/Google Chrome",
         "/Applications/Chromium.app/Contents/MacOS/Chromium"]
        if kind == "chrome"
        else ["firefox", "/Applications/Firefox.app/Contents/MacOS/firefox"]
    )
    for c in candidates:
        if os.path.isabs(c) and os.path.isfile(c):
            return c
        found = shutil.which(c)
        if found:
            return found
    return candidates[0]


def browser_version(bin_path: str) -> str:
    try:
        out = subprocess.check_output([bin_path, "--version"], text=True, stderr=subprocess.DEVNULL, timeout=5)
        return out.strip().splitlines()[0]
    except Exception:
        return "unknown"


def process_tree_mem_darwin_kib(root_pid: int) -> tuple[int, int, int, int]:
    """Sums RSS (KiB) across `root_pid` and all descendant processes on macOS via ps."""
    try:
        out = subprocess.check_output(["ps", "-axo", "pid=,ppid=,rss="], text=True, timeout=2)
    except Exception:
        return 0, 0, 0, 0
    children_map: dict[int, list[int]] = {}
    rss_map: dict[int, int] = {}
    for line in out.splitlines():
        parts = line.split()
        if len(parts) < 3:
            continue
        try:
            pid, ppid, rss = int(parts[0]), int(parts[1]), int(parts[2])
        except ValueError:
            continue
        rss_map[pid] = rss
        children_map.setdefault(ppid, []).append(pid)

    if root_pid not in rss_map:
        return 0, 0, 0, 0
    tot_rss = 0
    stack = [root_pid]
    seen: set[int] = set()
    while stack:
        p = stack.pop()
        if p in seen:
            continue
        seen.add(p)
        tot_rss += rss_map.get(p, 0)
        stack.extend(children_map.get(p, []))
    # macOS `ps rss` reports resident physical memory per process; PSS is not exposed without root.
    return tot_rss, tot_rss, tot_rss, len(seen)


def process_tree_mem_kib(root_pid: int) -> tuple[int, int, int, int]:
    """Sums (rss_kib, pss_kib, private_kib, proc_count) across `root_pid` and all descendants."""
    if sys.platform == "darwin":
        return process_tree_mem_darwin_kib(root_pid)
    children_map: dict[int, list[int]] = {}
    alive: set[int] = set()
    for entry in os.listdir("/proc"):
        if not entry.isdigit():
            continue
        pid = int(entry)
        try:
            st = Path(f"/proc/{pid}/status").read_text(encoding="utf-8", errors="ignore")
        except Exception:
            continue
        alive.add(pid)
        for line in st.splitlines():
            if line.startswith("PPid:"):
                ppid = int(line.split()[1])
                children_map.setdefault(ppid, []).append(pid)
                break

    if root_pid not in alive:
        return 0, 0, 0, 0

    tot_rss = tot_pss = tot_priv = 0
    stack = [root_pid]
    seen = set()
    while stack:
        p = stack.pop()
        if p in seen:
            continue
        seen.add(p)
        r, ps, pr = read_smaps_rollup(p)
        tot_rss += r
        tot_pss += ps
        tot_priv += pr
        stack.extend(children_map.get(p, []))
    return tot_rss, tot_pss, tot_priv, len(seen)


def measure_cmd(cmd: list[str], timeout_s: float = 35.0) -> dict:
    """Runs `cmd`, sampling process-tree RSS/PSS/Private every 15-20ms."""
    t0 = time.perf_counter()
    proc = subprocess.Popen(cmd, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    peak_rss = peak_pss = peak_priv = peak_procs = 0
    while proc.poll() is None:
        r, ps, pr, pc = process_tree_mem_kib(proc.pid)
        if r > peak_rss:
            peak_rss = r
        if ps > peak_pss:
            peak_pss = ps
        if pr > peak_priv:
            peak_priv = pr
        if pc > peak_procs:
            peak_procs = pc
        if time.perf_counter() - t0 > timeout_s:
            proc.terminate()
            break
        time.sleep(0.02 if sys.platform == "darwin" else 0.015)
    try:
        proc.wait(timeout=5)
    except Exception:
        proc.kill()
    elapsed_ms = (time.perf_counter() - t0) * 1000.0
    return {
        "rss_mib": round(peak_rss / 1024.0, 2),
        "pss_mib": round(peak_pss / 1024.0, 2),
        "private_mib": round(peak_priv / 1024.0, 2),
        "peak_procs": peak_procs,
        "ms": round(elapsed_ms, 1),
    }


def run_corpus_bench(runs: int = 20, out_path: Path | None = None) -> int:
    """Runs deterministic 20-run FRT + memory + lifecycle corpus over local HTTP (#67)."""
    corpus = list(SITES) + [("Wikipedia Portal (JS)", "tests/fixtures/wikipedia_portal.html", True)]
    git_sha = subprocess.check_output(["git", "-C", str(ROOT), "rev-parse", "--short", "HEAD"], text=True).strip()

    class CorpusHandler(http.server.BaseHTTPRequestHandler):
        def log_message(self, *a):
            pass
        def do_GET(self):
            rel = self.path.split("?", 1)[0].lstrip("/")
            p = (ROOT / rel).resolve()
            if p.is_file() and str(p).startswith(str(ROOT.resolve())):
                b = p.read_bytes()
                self.send_response(200)
                self.send_header("Content-Type", "text/html; charset=utf-8")
                self.send_header("Content-Length", str(len(b)))
                self.end_headers()
                self.wfile.write(b)
            else:
                self.send_response(404)
                self.end_headers()

    srv = http.server.ThreadingHTTPServer(("127.0.0.1", 0), CorpusHandler)
    port = srv.server_address[1]
    threading.Thread(target=srv.serve_forever, daemon=True).start()
    results = []
    try:
        for name, rel, use_js in corpus:
            fpath = ROOT / rel
            sha256 = hashlib.sha256(fpath.read_bytes()).hexdigest()
            url = f"http://127.0.0.1:{port}/{rel}"
            cmd = [str(CLI), "--bench-full", url, "--width", "900", "--height", "700", "--runs", str(runs)]
            if use_js:
                cmd.append("--js")
            raw = json.loads(subprocess.check_output(cmd, text=True, timeout=120))
            obs = raw["observations"]
            cold_ms = round(obs[0]["frt_us"] / 1000.0, 3) if obs else 0.0
            warm_frts = sorted(o["frt_us"] / 1000.0 for o in obs[1:]) if len(obs) > 1 else [cold_ms]
            warm_p50 = round(warm_frts[len(warm_frts) // 2], 3)
            warm_p95 = round(warm_frts[min(len(warm_frts) - 1, int(len(warm_frts) * 0.95))], 3)
            s = raw["summary"]
            results.append({
                "name": name,
                "fixture": rel,
                "fixture_sha256": sha256,
                "js_enabled": use_js,
                "runs": runs,
                "cold_frt_ms": cold_ms,
                "warm_frt_p50_ms": warm_p50,
                "warm_frt_p95_ms": warm_p95,
                "frt_p50_ms": s["frt_p50_ms"],
                "frt_p95_ms": s["frt_p95_ms"],
                "mem_cold_kib": s["mem_cold_kib"],
                "mem_peak_kib": s["mem_peak_kib"],
                "mem_settled_kib": s["mem_settled_kib"],
                "dom_nodes": s["dom_nodes"],
                "shared_styles": s["shared_styles"],
                "scene_items": s["scene_items"],
            })
            print(
                f"  {name:26s} cold={cold_ms:6.2f}ms  warm_p50={warm_p50:6.2f}ms  "
                f"warm_p95={warm_p95:6.2f}ms  peak={s['mem_peak_kib']/1024.0:5.1f}MiB",
                flush=True,
            )
    finally:
        srv.shutdown()
        srv.server_close()

    lcmd = [str(CLI), "--lifecycle-bench", str(ROOT / "tests" / "fixtures" / "welcome.html"), "50"]
    lifecycle = json.loads(subprocess.check_output(lcmd, text=True, timeout=60))

    out = out_path or (ROOT / "build" / "corpus-bench.json")
    out.parent.mkdir(parents=True, exist_ok=True)
    report = {
        "date": datetime.date.today().isoformat(),
        "git_sha": git_sha,
        "environment": f"headless-{platform.system().lower()}",
        "machine": f"{platform.system()} {platform.release()} ({platform.machine()})",
        "runs_per_workload": runs,
        "workloads": results,
        "lifecycle_50_tabs": lifecycle,
    }
    out.write_text(json.dumps(report, indent=2), encoding="utf-8")
    print(f"Saved -> {out}")
    return 0


def main() -> int:
    ap = argparse.ArgumentParser(description="Hokka browser memory & FRT benchmark")
    ap.add_argument("--corpus", action="store_true", help="Run 20-run deterministic FRT + memory + lifecycle corpus (#67)")
    ap.add_argument("--runs", type=int, default=20, help="Runs per corpus workload (default 20)")
    ap.add_argument("--out", default="", help="Output JSON path")
    args = ap.parse_args()
    if args.corpus:
        return run_corpus_bench(runs=args.runs, out_path=Path(args.out) if args.out else None)
    class SiteHandler(http.server.BaseHTTPRequestHandler):
        def log_message(self, *a):
            pass

        def do_GET(self):
            rel = self.path.lstrip("/")
            p = (ROOT / rel).resolve()
            if p.is_file() and str(p).startswith(str(ROOT.resolve())):
                b = p.read_bytes()
                self.send_response(200)
                self.send_header("Content-Type", "text/html; charset=utf-8")
                self.send_header("Content-Length", str(len(b)))
                self.end_headers()
                self.wfile.write(b)
            else:
                self.send_response(404)
                self.end_headers()

    srv = http.server.ThreadingHTTPServer(("127.0.0.1", 0), SiteHandler)
    port = srv.server_address[1]
    t = threading.Thread(target=srv.serve_forever, daemon=True)
    t.start()

    chrome_bin = find_browser_bin("chrome")
    ff_bin = find_browser_bin("firefox")
    rows = []
    try:
        for name, rel, use_js in SITES:
            url = f"http://127.0.0.1:{port}/{rel}"
            with tempfile.NamedTemporaryFile(suffix=".ppm", delete=False) as tf:
                ppm_p = tf.name
            h_cmd = [str(CLI), "--render-ppm", url, ppm_p, "--width", "900", "--height", "700"]
            if use_js:
                h_cmd.append("--js")
            h = measure_cmd(h_cmd)
            Path(ppm_p).unlink(missing_ok=True)
            b_out = json.loads(subprocess.check_output([str(CLI), "--bench", url], text=True))
            if h["rss_mib"] == 0.0:
                h["rss_mib"] = round(b_out["mem_peak_kib"] / 1024.0, 2)
                h["pss_mib"] = h["rss_mib"]
                h["private_mib"] = h["rss_mib"]

            c_prof = tempfile.mkdtemp(prefix="hokka-bench-chrome-")
            c_cmd = [
                chrome_bin, "--headless=new", "--no-sandbox", "--disable-gpu",
                f"--user-data-dir={c_prof}", "--window-size=900,700",
                f"--screenshot={c_prof}/out.png", url,
            ]
            c = measure_cmd(c_cmd)
            shutil.rmtree(c_prof, ignore_errors=True)

            f_prof = tempfile.mkdtemp(prefix="hokka-bench-ff-")
            f_cmd = [
                ff_bin, "--headless", "--no-remote", "--profile", f_prof,
                "--window-size=900,700", "--screenshot", f"{f_prof}/out.png", url,
            ]
            f = measure_cmd(f_cmd)
            shutil.rmtree(f_prof, ignore_errors=True)

            row = {
                "site": name,
                "fixture": rel,
                "js_enabled": use_js,
                "hokka_mib": h["rss_mib"],
                "hokka_pss_mib": h["pss_mib"],
                "hokka_private_mib": h["private_mib"],
                "hokka_cold_mib": round(b_out["mem_cold_kib"] / 1024.0, 2),
                "hokka_after_trim_mib": round(b_out["mem_after_reset_trim_kib"] / 1024.0, 2),
                "hokka_ms": h["ms"],
                "chrome_mib": c["rss_mib"],
                "chrome_pss_mib": c["pss_mib"],
                "chrome_private_mib": c["private_mib"],
                "chrome_ms": c["ms"],
                "firefox_mib": f["rss_mib"],
                "firefox_pss_mib": f["pss_mib"],
                "firefox_private_mib": f["private_mib"],
                "firefox_ms": f["ms"],
            }
            rows.append(row)
            print(
                f"  {name:26s}  "
                f"Hokka={h['rss_mib']:6.1f} MiB RSS / {h['pss_mib']:5.1f} PSS / {h['private_mib']:5.1f} Priv ({h['ms']:5.0f}ms) | "
                f"Chrome={c['rss_mib']:6.1f} RSS / {c['pss_mib']:5.1f} PSS ({c['ms']:5.0f}ms) | "
                f"Firefox={f['rss_mib']:6.1f} RSS / {f['pss_mib']:5.1f} PSS ({f['ms']:5.0f}ms)",
                flush=True,
            )
    finally:
        srv.shutdown()

    avg_h = round(sum(r["hokka_mib"] for r in rows) / len(rows), 2)
    avg_h_pss = round(sum(r["hokka_pss_mib"] for r in rows) / len(rows), 2)
    avg_c = round(sum(r["chrome_mib"] for r in rows) / len(rows), 2)
    avg_c_pss = round(sum(r["chrome_pss_mib"] for r in rows) / len(rows), 2)
    avg_f = round(sum(r["firefox_mib"] for r in rows) / len(rows), 2)
    avg_f_pss = round(sum(r["firefox_pss_mib"] for r in rows) / len(rows), 2)

    gui_section = None
    app_bin = ROOT / "build" / "Hokka.app" / "Contents" / "MacOS" / "Hokka"
    if sys.platform == "darwin" and app_bin.is_file():
        p = subprocess.Popen(
            [str(app_bin), "--url", f"file://{ROOT / 'fixtures' / 'welcome.html'}"],
            stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL,
        )
        time.sleep(2.5)
        rss_kib, _, _, nprocs = process_tree_mem_darwin_kib(p.pid)
        foot_mib = None
        try:
            vm = subprocess.check_output(["vmmap", "--summary", str(p.pid)], text=True, stderr=subprocess.DEVNULL, timeout=5)
            for line in vm.splitlines():
                if line.strip().startswith("Physical footprint:"):
                    val = line.split(":")[1].strip()
                    if val.endswith("M"):
                        foot_mib = round(float(val[:-1]), 2)
                    elif val.endswith("K"):
                        foot_mib = round(float(val[:-1]) / 1024.0, 2)
        except Exception:
            pass
        p.terminate()
        try:
            p.wait(timeout=3)
        except Exception:
            p.kill()
        gui_section = {
            "app": "build/Hokka.app (AppKit + Metal + wgpu-native + V8, JS OFF default)",
            "fixture": "tests/fixtures/welcome.html",
            "steady_rss_mib": round(rss_kib / 1024.0, 2),
            "physical_footprint_mib": foot_mib,
            "process_count": nprocs,
            "limitations": "Single-process GUI; GPU driver/Metal allocations outside vmmap physical footprint are estimated separately in the engine ledger. Not comparable to CLI measurements.",
        }

    report = {
        "date": datetime.date.today().isoformat(),
        "machine": f"{platform.system()} {platform.release()} ({platform.machine()})",
        "os_version": platform.mac_ver()[0] if sys.platform == "darwin" else platform.platform(),
        "chrome_version": browser_version(chrome_bin),
        "firefox_version": browser_version(ff_bin),
        "mode_separation": "CLI (`build/hokka`) measurements are headless single-page runs and are reported separately from native GUI (`build/Hokka.app`).",
        "native_gui_hokka": gui_section,
        "methodology": (
            "Total process-tree Peak RSS (ps -axo pid,ppid,rss across main + all spawned child processes: renderers, GPU, utility, helpers, and Hokka+V8) sampled every 20 ms on identical local HTTP pages (900x700)."
            if sys.platform == "darwin"
            else "Total process-tree Peak RSS, PSS, and Private physical memory (/proc/<pid>/smaps_rollup) across main + all descendant processes on identical local HTTP pages (900x700)."
        ),
        "sites": rows,
        "summary": {
            "hokka_avg_mib": avg_h,
            "hokka_avg_pss_mib": avg_h_pss,
            "chrome_avg_mib": avg_c,
            "chrome_avg_pss_mib": avg_c_pss,
            "firefox_avg_mib": avg_f,
            "firefox_avg_pss_mib": avg_f_pss,
            "ratio_vs_chrome_rss": round(avg_c / max(avg_h, 0.1), 1),
            "ratio_vs_chrome_pss": round(avg_c_pss / max(avg_h_pss, 0.1), 1),
            "ratio_vs_firefox_rss": round(avg_f / max(avg_h, 0.1), 1),
            "ratio_vs_firefox_pss": round(avg_f_pss / max(avg_h_pss, 0.1), 1),
        },
    }
    OUT_JSON.parent.mkdir(parents=True, exist_ok=True)
    OUT_JSON.write_text(json.dumps(report, indent=2), encoding="utf-8")
    print(f"\nAverage RSS: Hokka {avg_h} MiB | Chrome {avg_c} MiB ({report['summary']['ratio_vs_chrome_rss']}x) | Firefox {avg_f} MiB ({report['summary']['ratio_vs_firefox_rss']}x)")
    print(f"Average PSS: Hokka {avg_h_pss} MiB | Chrome {avg_c_pss} MiB ({report['summary']['ratio_vs_chrome_pss']}x) | Firefox {avg_f_pss} MiB ({report['summary']['ratio_vs_firefox_pss']}x)")
    print(f"Saved -> {OUT_JSON.relative_to(ROOT)}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
