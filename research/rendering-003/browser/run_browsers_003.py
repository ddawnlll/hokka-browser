#!/usr/bin/env python3
"""Controlled 4-browser comparison (Hokka.app, Safari, Chrome, Firefox) on macOS."""
import functools
import http.server
import json
import os
import shutil
import statistics
import subprocess
import sys
import tempfile
import threading
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
REPO = ROOT.parent.parent
HOKKA_BIN = REPO / "build" / "Hokka.app" / "Contents" / "MacOS" / "Hokka"
FIX_DIR = ROOT / "fixtures" / "browser"
OUT_DIR = ROOT / "browser" / "results"
SHOT_DIR = ROOT / "browser" / "screenshots"
OUT_DIR.mkdir(parents=True, exist_ok=True)
SHOT_DIR.mkdir(parents=True, exist_ok=True)

BROWSERS = ["hokka", "safari", "chrome", "firefox"]
RUNS = 7


def start_server():
    handler = functools.partial(http.server.SimpleHTTPRequestHandler, directory=str(FIX_DIR))
    httpd = http.server.ThreadingHTTPServer(("127.0.0.1", 0), handler)
    port = httpd.server_address[1]
    t = threading.Thread(target=httpd.serve_forever, daemon=True)
    t.start()
    return httpd, port


def pgrep_pids(pattern):
    res = subprocess.run(["pgrep", "-f", pattern], capture_output=True, text=True)
    if res.returncode != 0:
        return set()
    return {int(x) for x in res.stdout.split() if x.strip().isdigit()}


def list_tree_pids(root_pid):
    res = subprocess.run(["ps", "-axo", "pid=,ppid="], capture_output=True, text=True)
    children = {}
    for line in res.stdout.splitlines():
        parts = line.split()
        if len(parts) == 2 and parts[0].isdigit() and parts[1].isdigit():
            p, pp = int(parts[0]), int(parts[1])
            children.setdefault(pp, []).append(p)
    seen = set()
    stack = [root_pid]
    while stack:
        cur = stack.pop()
        if cur in seen:
            continue
        seen.add(cur)
        stack.extend(children.get(cur, []))
    return sorted(seen)


def measure_footprint_mb(pids):
    if not pids:
        return 0.0, 0
    fd, tmp_json = tempfile.mkstemp(prefix="fp_", suffix=".json")
    os.close(fd)
    try:
        cmd = ["footprint", "-j", tmp_json] + [str(p) for p in pids]
        subprocess.run(cmd, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        text = Path(tmp_json).read_text() if os.path.exists(tmp_json) else ""
        if not text.strip():
            return 0.0, 0
        data = json.loads(text)
        seen_pids = set()
        total_fp = 0
        for item in data.get("processes", []):
            pid = item.get("pid")
            if pid in seen_pids:
                continue
            seen_pids.add(pid)
            total_fp += int(item.get("footprint", 0))
        return total_fp / (1024 * 1024), len(seen_pids)
    except Exception:
        return 0.0, 0
    finally:
        if os.path.exists(tmp_json):
            os.remove(tmp_json)


def run_one(browser: str, url: str, take_shot: Path | None):
    tmp_dir = None
    proc = None
    pre_wk = set()
    try:
        if browser == "hokka":
            env = dict(os.environ)
            env["HOKKA_JS"] = "1"; env["HOKKA_AR_SCC"] = "1"
            proc = subprocess.Popen([str(HOKKA_BIN), url], env=env,
                                    stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
            time.sleep(2.5)
            pids = list_tree_pids(proc.pid)
        elif browser == "chrome":
            tmp_dir = tempfile.mkdtemp(prefix="exp002_chrome_")
            proc = subprocess.Popen([
                "/Applications/Google Chrome.app/Contents/MacOS/Google Chrome",
                f"--user-data-dir={tmp_dir}", "--no-first-run", "--no-default-browser-check",
                "--window-size=1280,800", url
            ], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
            time.sleep(3.0)
            pids = list_tree_pids(proc.pid)
        elif browser == "firefox":
            tmp_dir = tempfile.mkdtemp(prefix="exp002_ff_")
            proc = subprocess.Popen([
                "/Applications/Firefox.app/Contents/MacOS/firefox",
                "-profile", tmp_dir, "-no-remote", "-width", "1280", "-height", "800", url
            ], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
            time.sleep(3.5)
            pids = list_tree_pids(proc.pid)
        elif browser == "safari":
            subprocess.run(["osascript", "-e", 'tell application "Safari" to quit'],
                           stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
            time.sleep(1.0)
            pre_wk = pgrep_pids("com.apple.WebKit|Safari")
            subprocess.run(["open", "-a", "Safari", url], check=True)
            time.sleep(3.0)
            post_wk = pgrep_pids("com.apple.WebKit|Safari")
            pids = sorted(post_wk - pre_wk)
        else:
            raise ValueError(browser)

        fp_mb, proc_cnt = measure_footprint_mb(pids)

        if take_shot is not None:
            # Capture frontmost window via screencapture
            subprocess.run(["screencapture", "-x", str(take_shot)],
                           stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)

        return {"browser": browser, "fp_mb": fp_mb, "proc_count": len(pids), "fp_valid": proc_cnt}
    finally:
        if browser == "safari":
            subprocess.run(["osascript", "-e", 'tell application "Safari" to quit'],
                           stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
            time.sleep(0.8)
        elif proc is not None:
            proc.terminate()
            try:
                proc.wait(timeout=3)
            except subprocess.TimeoutExpired:
                proc.kill()
        if tmp_dir:
            shutil.rmtree(tmp_dir, ignore_errors=True)


def iqr(vals):
    if len(vals) < 2:
        return 0.0
    q = statistics.quantiles(sorted(vals), n=4, method="inclusive")
    return q[2] - q[0]


def main():
    httpd, port = start_server()
    results = []
    workloads = ["c1_nested_opacity.html", "c2_scroll_opacity.html"]
    try:
        for w_idx, wname in enumerate(workloads):
            url = f"http://127.0.0.1:{port}/{wname}"
            for r_idx in range(RUNS):
                rot = (w_idx + r_idx) % len(BROWSERS)
                order = BROWSERS[rot:] + BROWSERS[:rot]
                for b in order:
                    shot = (SHOT_DIR / f"{wname.split('.')[0]}_{b}.png") if r_idx == 0 else None
                    row = run_one(b, url, shot)
                    row["workload"] = wname
                    row["run"] = r_idx
                    results.append(row)
                    print(f"[{wname} r={r_idx}] {b:8s}: fp={row['fp_mb']:.2f} MiB (procs={row['proc_count']})", flush=True)
    finally:
        httpd.shutdown()

    (OUT_DIR / "browser_runs.json").write_text(json.dumps(results, indent=2))
    lines = []
    for wname in workloads:
        lines.append(f"\n=== {wname} (N={RUNS} rotated launches, HOKKA_JS=1) ===")
        for b in BROWSERS:
            sub = [r for r in results if r["workload"] == wname and r["browser"] == b]
            fps = [r["fp_mb"] for r in sub]
            procs = statistics.median(r["proc_count"] for r in sub)
            lines.append(f"  {b:8s}: fp_med={statistics.median(fps):.2f} MiB (IQR={iqr(fps):.2f}) procs_med={procs:.0f}")
    summary = "\n".join(lines) + "\n"
    (OUT_DIR / "browser_summary.txt").write_text(summary)
    print(summary)


if __name__ == "__main__":
    main()
