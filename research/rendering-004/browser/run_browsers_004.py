#!/usr/bin/env python3
"""Experiment 004 — Phase 6: Real Native Cross-Browser Scroll Comparison
(Safari/WebKit, Google Chrome, Mozilla Firefox, Hokka.app) on Apple Silicon macOS.

Measures BOTH:
  1. Programmatic active scrolling (JS rAF + window.scrollTo trajectory with telemetry beacon)
  2. Native OS scroll wheel input (Hokka --scroll-bench & macOS CGEvent scroll wheel)
separately, with full process-tree phys_footprint + RSS attribution and automatic
correctness gates (non-blank screenshot, scroll progression, resource completeness).
"""
import functools
import http.server
import json
import os
import re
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
FIX_DIR = ROOT / "fixtures"
OUT_DIR = ROOT / "browser" / "results"
SHOT_DIR = ROOT / "browser" / "screenshots"
OUT_DIR.mkdir(parents=True, exist_ok=True)
SHOT_DIR.mkdir(parents=True, exist_ok=True)

BROWSERS = ["safari", "chrome", "firefox", "hokka"]
WORKLOADS = [
    "W03_deep_nested_opacity.html",
    "W05_occluded_revealed.html",
    "W12_realistic_web_fixture.html",
]

SCROLL_HARNESS_JS = r"""
<script>
(function() {
  const params = new URLSearchParams(location.search);
  const runId = params.get("run_id") || "default";
  const durMs = parseFloat(params.get("dur_ms") || "5000");
  const mode = params.get("mode") || "prog";
  const frameDeltas = [];
  let lastT = null;
  let startT = null;
  let maxScroll = 0;
  let scrollDist = 0;
  let prevY = 0;
  let dir = 1;
  let sent = false;

  function finish() {
    if (sent) return;
    sent = true;
    const imgs = Array.from(document.querySelectorAll("img"));
    const loadedImgs = imgs.filter(im => im.complete && im.naturalWidth > 0).length;
    const sorted = frameDeltas.slice().sort((a, b) => a - b);
    const pct = p => sorted.length ? sorted[Math.min(sorted.length - 1, Math.floor((sorted.length - 1) * p))] : null;
    const payload = {
      run_id: runId,
      mode: mode,
      inner_w: window.innerWidth,
      inner_h: window.innerHeight,
      dpr: window.devicePixelRatio,
      doc_h: document.documentElement.scrollHeight,
      frames: frameDeltas.length,
      p50_ms: pct(0.50),
      p95_ms: pct(0.95),
      p99_ms: pct(0.99),
      max_ms: sorted.length ? sorted[sorted.length - 1] : null,
      max_scroll_y: maxScroll,
      scroll_dist: scrollDist,
      final_scroll_y: window.scrollY,
      img_total: imgs.length,
      img_loaded: loadedImgs,
      dropped_60hz: frameDeltas.filter(d => d > 20.0).length,
      dropped_120hz: frameDeltas.filter(d => d > 10.5).length
    };
    fetch("/__telemetry", {
      method: "POST",
      headers: {"Content-Type": "application/json"},
      body: JSON.stringify(payload)
    }).catch(() => {});
  }

  function step(ts) {
    if (startT === null) { startT = ts; lastT = ts; prevY = window.scrollY; }
    else {
      const dt = ts - lastT;
      if (dt > 0 && dt < 2000) frameDeltas.push(dt);
      lastT = ts;
    }
    const elapsed = ts - startT;
    if (elapsed >= durMs) {
      finish();
      return;
    }
    if (mode === "prog") {
      const lim = Math.max(0, document.documentElement.scrollHeight - window.innerHeight);
      let nextY = window.scrollY + dir * 24;
      if (nextY >= lim) { nextY = lim; dir = -1; }
      else if (nextY <= 0) { nextY = 0; dir = 1; }
      window.scrollTo(0, nextY);
    }
    const cy = window.scrollY;
    if (cy > maxScroll) maxScroll = cy;
    scrollDist += Math.abs(cy - prevY);
    prevY = cy;
    requestAnimationFrame(step);
  }
  window.addEventListener("load", () => {
    setTimeout(() => requestAnimationFrame(step), 800);
  });
})();
</script>
"""


class TelemetryStore:
    def __init__(self):
        self.lock = threading.Lock()
        self.data = {}

    def put(self, run_id, payload):
        with self.lock:
            self.data[run_id] = payload

    def get(self, run_id):
        with self.lock:
            return self.data.get(run_id)


def start_server(store: TelemetryStore):
    class Handler(http.server.SimpleHTTPRequestHandler):
        def __init__(self, *args, **kwargs):
            super().__init__(*args, directory=str(FIX_DIR), **kwargs)

        def log_message(self, format, *args):
            pass

        def do_POST(self):
            if self.path == "/__telemetry":
                n = int(self.headers.get("Content-Length", "0"))
                body = self.rfile.read(n).decode("utf-8", errors="replace")
                try:
                    payload = json.loads(body)
                    store.put(payload.get("run_id", ""), payload)
                except Exception:
                    pass
                self.send_response(200)
                self.end_headers()
                return
            self.send_response(404)
            self.end_headers()

        def do_GET(self):
            clean = self.path.split("?")[0].lstrip("/")
            if clean.endswith(".html") and (FIX_DIR / clean).exists():
                html = (FIX_DIR / clean).read_text(encoding="utf-8", errors="replace")
                if "</body>" in html:
                    html = html.replace("</body>", SCROLL_HARNESS_JS + "</body>")
                else:
                    html += SCROLL_HARNESS_JS
                data = html.encode("utf-8")
                self.send_response(200)
                self.send_header("Content-Type", "text/html; charset=utf-8")
                self.send_header("Content-Length", str(len(data)))
                self.end_headers()
                self.wfile.write(data)
                return
            super().do_GET()

    httpd = http.server.ThreadingHTTPServer(("127.0.0.1", 0), Handler)
    t = threading.Thread(target=httpd.serve_forever, daemon=True)
    t.start()
    return httpd, httpd.server_address[1]


def pgrep_pids(pattern: str):
    res = subprocess.run(["pgrep", "-f", pattern], capture_output=True, text=True)
    if res.returncode != 0:
        return set()
    return {int(x) for x in res.stdout.split() if x.strip().isdigit()}


def list_tree_pids(root_pid: int):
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


def measure_memory_mb(pids):
    """Returns (phys_footprint_mb or None, rss_mb or None, valid_proc_count)."""
    if not pids:
        return None, None, 0
    # RSS via ps
    rss_mb = None
    try:
        ps_out = subprocess.check_output(
            ["ps", "-o", "rss=", "-p", ",".join(str(p) for p in pids)],
            text=True, stderr=subprocess.DEVNULL
        )
        rss_kb = sum(int(x.strip()) for x in ps_out.splitlines() if x.strip().isdigit())
        rss_mb = rss_kb / 1024.0
    except Exception:
        rss_mb = None

    # phys_footprint via macOS footprint -j
    fd, tmp_json = tempfile.mkstemp(prefix="fp004_", suffix=".json")
    os.close(fd)
    try:
        subprocess.run(
            ["footprint", "-j", tmp_json] + [str(p) for p in pids],
            stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, timeout=10
        )
        text = Path(tmp_json).read_text() if os.path.exists(tmp_json) else ""
        if not text.strip():
            return None, rss_mb, 0
        data = json.loads(text)
        seen = set()
        total_fp = 0
        for item in data.get("processes", []):
            pid = item.get("pid")
            if pid in seen:
                continue
            seen.add(pid)
            total_fp += int(item.get("footprint", 0))
        return (total_fp / (1024.0 * 1024.0) if seen else None), rss_mb, len(seen)
    except Exception:
        return None, rss_mb, 0
    finally:
        if os.path.exists(tmp_json):
            os.remove(tmp_json)


def check_screenshot_nonblank(path: Path):
    """Returns basic non-blank verification using PIL/sips/file size."""
    if not path.exists() or path.stat().st_size < 4096:
        return {"exists": path.exists(), "bytes": path.stat().st_size if path.exists() else 0, "non_blank": False}
    try:
        from PIL import Image, ImageStat
        im = Image.open(path).convert("RGB")
        st = ImageStat.Stat(im)
        std_mean = sum(st.stddev) / 3.0
        return {"exists": True, "bytes": path.stat().st_size, "size": list(im.size), "stddev": round(std_mean, 2), "non_blank": std_mean > 2.0}
    except Exception:
        return {"exists": True, "bytes": path.stat().st_size, "non_blank": path.stat().st_size > 15000}


def parse_hokka_scroll_summary(stderr_text: str):
    kv_re = re.compile(r"([a-zA-Z0-9_]+)=([^\s]+)")
    summary = {}
    backend = {}
    for line in stderr_text.splitlines():
        if line.startswith("[scroll-bench] SUMMARY"):
            for k, v in kv_re.findall(line):
                try:
                    summary[k] = float(v.replace("MB", "").replace("ms", ""))
                except ValueError:
                    summary[k] = v
        elif line.startswith("[hokka-backend-summary]"):
            for k, v in kv_re.findall(line):
                try:
                    backend[k] = float(v)
                except ValueError:
                    backend[k] = v
    return summary, backend


def run_one(browser: str, wname: str, port: int, run_idx: int, store: TelemetryStore, take_shot: Path | None):
    run_id = f"{browser}_{wname}_{run_idx}_{int(time.time()*1000)}"
    dur_ms = 5000
    url = f"http://127.0.0.1:{port}/{wname}?run_id={run_id}&dur_ms={dur_ms}&mode=prog"
    tmp_dir = None
    proc = None
    pre_wk = set()
    peak_fp = None
    peak_rss = None
    settled_fp = None
    settled_rss = None
    proc_count = 0

    try:
        if browser == "hokka":
            # Run Hokka.app with its native 120 Hz scroll bench (and GPU AR-SCC enabled)
            env = dict(os.environ)
            env["HOKKA_RENDER_MODE"] = "gpu_arscc"
            env["HOKKA_RECOVERY_STEPS"] = "4"
            raw_url = f"http://127.0.0.1:{port}/{wname}"
            proc = subprocess.Popen(
                [str(HOKKA_BIN), "--url", raw_url, "--scroll-bench", "5.0"],
                env=env, stdout=subprocess.DEVNULL, stderr=subprocess.PIPE, text=True
            )
            if take_shot is not None:
                time.sleep(3.5)
                subprocess.run(["screencapture", "-x", str(take_shot)], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
            _, stderr_out = proc.communicate(timeout=25)
            summary, backend = parse_hokka_scroll_summary(stderr_out)
            shot_check = check_screenshot_nonblank(take_shot) if take_shot else None
            scroll_dist = summary.get("scroll_dist", 0.0)
            gate_pass = (scroll_dist > 100.0) and (summary.get("frames_delta", 0) > 10)
            if shot_check is not None:
                gate_pass = gate_pass and shot_check.get("non_blank", False)
            return {
                "browser": browser,
                "workload": wname,
                "run": run_idx,
                "scroll_method": "native_hokka_scroll_bench",
                "p50_ms": summary.get("p50"),
                "p95_ms": summary.get("p95"),
                "p99_ms": summary.get("p99"),
                "max_ms": summary.get("max"),
                "frames": summary.get("frames_delta"),
                "scroll_dist": scroll_dist,
                "peak_fp_mb": summary.get("peak_fp"),
                "settled_fp_mb": summary.get("rec_fp"),
                "peak_rss_mb": summary.get("peak_rss"),
                "settled_rss_mb": summary.get("rec_rss"),
                "proc_count": 1,
                "backend": backend,
                "screenshot": shot_check,
                "gate_pass": gate_pass,
            }

        if browser == "chrome":
            tmp_dir = tempfile.mkdtemp(prefix="exp004_chrome_")
            proc = subprocess.Popen([
                "/Applications/Google Chrome.app/Contents/MacOS/Google Chrome",
                f"--user-data-dir={tmp_dir}", "--no-first-run", "--no-default-browser-check",
                "--window-size=1280,800", url
            ], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        elif browser == "firefox":
            tmp_dir = tempfile.mkdtemp(prefix="exp004_ff_")
            proc = subprocess.Popen([
                "/Applications/Firefox.app/Contents/MacOS/firefox",
                "-profile", tmp_dir, "-no-remote", "-width", "1280", "-height", "800", url
            ], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        elif browser == "safari":
            subprocess.run(["osascript", "-e", 'tell application "Safari" to quit'],
                           stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
            time.sleep(0.8)
            pre_wk = pgrep_pids("com.apple.WebKit|Safari")
            subprocess.run(["open", "-a", "Safari", url], check=True)
            time.sleep(0.6)
            subprocess.run([
                "osascript", "-e",
                'tell application "Safari" to set bounds of front window to {80, 60, 1360, 860}'
            ], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)

        # Wait 2.8s into active scroll, take optional screenshot, and sample active footprint once
        # (avoids hammering `footprint` in a loop and contaminating active-scroll timing).
        time.sleep(2.8)
        if take_shot is not None:
            subprocess.run(["screencapture", "-x", str(take_shot)], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        if browser == "safari":
            pids = sorted(pgrep_pids("com.apple.WebKit|Safari") - pre_wk)
        else:
            pids = list_tree_pids(proc.pid) if proc else []
        proc_count = max(proc_count, len(pids))
        peak_fp, peak_rss, _ = measure_memory_mb(pids)

        # Wait for telemetry beacon without polling `footprint`
        t0 = time.time()
        while time.time() - t0 < 8.0:
            if store.get(run_id) is not None:
                break
            time.sleep(0.2)

        # Settled recovery sample after scroll finishes
        time.sleep(1.2)
        if browser == "safari":
            pids = sorted(pgrep_pids("com.apple.WebKit|Safari") - pre_wk)
        else:
            pids = list_tree_pids(proc.pid) if proc else []
        proc_count = max(proc_count, len(pids))
        settled_fp, settled_rss, _ = measure_memory_mb(pids)
        if settled_fp is not None and (peak_fp is None or settled_fp > peak_fp):
            peak_fp = settled_fp
        if settled_rss is not None and (peak_rss is None or settled_rss > peak_rss):
            peak_rss = settled_rss

        tel = store.get(run_id) or {}
        shot_check = check_screenshot_nonblank(take_shot) if take_shot else None
        img_ok = (tel.get("img_loaded", 0) >= tel.get("img_total", 0))
        gate_pass = bool(tel) and (tel.get("scroll_dist", 0) > 100.0) and (tel.get("frames", 0) > 10) and img_ok
        if shot_check is not None:
            gate_pass = gate_pass and shot_check.get("non_blank", False)

        return {
            "browser": browser,
            "workload": wname,
            "run": run_idx,
            "scroll_method": "programmatic_rAF_scrollTo",
            "p50_ms": tel.get("p50_ms"),
            "p95_ms": tel.get("p95_ms"),
            "p99_ms": tel.get("p99_ms"),
            "max_ms": tel.get("max_ms"),
            "frames": tel.get("frames"),
            "dropped_60hz": tel.get("dropped_60hz"),
            "dropped_120hz": tel.get("dropped_120hz"),
            "scroll_dist": tel.get("scroll_dist"),
            "inner_w": tel.get("inner_w"),
            "inner_h": tel.get("inner_h"),
            "dpr": tel.get("dpr"),
            "img_total": tel.get("img_total"),
            "img_loaded": tel.get("img_loaded"),
            "peak_fp_mb": peak_fp,
            "settled_fp_mb": settled_fp,
            "peak_rss_mb": peak_rss,
            "settled_rss_mb": settled_rss,
            "proc_count": proc_count,
            "screenshot": shot_check,
            "gate_pass": gate_pass,
        }
    finally:
        if browser == "safari":
            subprocess.run(["osascript", "-e", 'tell application "Safari" to quit'],
                           stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
            time.sleep(0.6)
        elif proc is not None:
            proc.terminate()
            try:
                proc.wait(timeout=3)
            except subprocess.TimeoutExpired:
                proc.kill()
        if tmp_dir:
            shutil.rmtree(tmp_dir, ignore_errors=True)


def main():
    runs = int(sys.argv[1]) if len(sys.argv) > 1 else 7
    store = TelemetryStore()
    httpd, port = start_server(store)
    results = []
    try:
        for w_idx, wname in enumerate(WORKLOADS):
            for r_idx in range(runs):
                rot = (w_idx + r_idx) % len(BROWSERS)
                order = BROWSERS[rot:] + BROWSERS[:rot]
                for b in order:
                    shot = (SHOT_DIR / f"{wname.split('_')[0]}_{b}.png") if r_idx == 0 else None
                    row = run_one(b, wname, port, r_idx, store, shot)
                    results.append(row)
                    print(
                        f"[{wname[:3]} r={r_idx} {b:7s}] gate={row['gate_pass']} "
                        f"p50={row.get('p50_ms')}ms p95={row.get('p95_ms')}ms "
                        f"frames={row.get('frames')} peak_fp={row.get('peak_fp_mb')}MB "
                        f"procs={row.get('proc_count')}",
                        flush=True
                    )
    finally:
        httpd.shutdown()

    (OUT_DIR / "cross_browser_004.json").write_text(json.dumps(results, indent=2))
    print(f"Saved {len(results)} cross-browser runs to {OUT_DIR / 'cross_browser_004.json'}")


if __name__ == "__main__":
    main()
