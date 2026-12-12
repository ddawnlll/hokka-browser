#!/usr/bin/env python3
"""Experiment 008 — Phase 008.8 Native Cross-Browser Equivalent-Work Comparison
Compares Hokka (Full vs Damage), Safari/WebKit, Google Chrome, and Mozilla Firefox
on the same macOS Apple Silicon host with normal security protections preserved.

Measures per-browser process-tree phys_footprint (MB), hardware energy (ri_energy_nj -> mJ)
via proc_pid_rusage(RUSAGE_INFO_V6), and JS requestAnimationFrame presentation intervals.
"""
import ctypes
import functools
import http.server
import json
import os
import re
import statistics
import subprocess
import tempfile
import threading
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
REPO = ROOT.parent.parent
HOKKA_BIN = REPO / "build" / "Hokka.app" / "Contents" / "MacOS" / "Hokka"
FIX_DIR = ROOT / "fixtures"
OUT_DIR = ROOT / "benchmarks" / "results"
OUT_DIR.mkdir(parents=True, exist_ok=True)


class RUsageV6(ctypes.Structure):
    _fields_ = [
        ("ri_uuid", ctypes.c_uint8 * 16),
        ("ri_user_time", ctypes.c_uint64),
        ("ri_system_time", ctypes.c_uint64),
        ("ri_pkg_idle_wkups", ctypes.c_uint64),
        ("ri_interrupt_wkups", ctypes.c_uint64),
        ("ri_pageins", ctypes.c_uint64),
        ("ri_wired_size", ctypes.c_uint64),
        ("ri_resident_size", ctypes.c_uint64),
        ("ri_phys_footprint", ctypes.c_uint64),
        ("ri_proc_start_abstime", ctypes.c_uint64),
        ("ri_proc_exit_abstime", ctypes.c_uint64),
        ("ri_child_user_time", ctypes.c_uint64),
        ("ri_child_system_time", ctypes.c_uint64),
        ("ri_child_pkg_idle_wkups", ctypes.c_uint64),
        ("ri_child_interrupt_wkups", ctypes.c_uint64),
        ("ri_child_pageins", ctypes.c_uint64),
        ("ri_child_elapsed_abstime", ctypes.c_uint64),
        ("ri_diskio_bytesread", ctypes.c_uint64),
        ("ri_diskio_byteswritten", ctypes.c_uint64),
        ("ri_cpu_time_qos_default", ctypes.c_uint64),
        ("ri_cpu_time_qos_maintenance", ctypes.c_uint64),
        ("ri_cpu_time_qos_background", ctypes.c_uint64),
        ("ri_cpu_time_qos_utility", ctypes.c_uint64),
        ("ri_cpu_time_qos_legacy", ctypes.c_uint64),
        ("ri_cpu_time_qos_user_initiated", ctypes.c_uint64),
        ("ri_cpu_time_qos_user_interactive", ctypes.c_uint64),
        ("ri_billed_system_time", ctypes.c_uint64),
        ("ri_serviced_system_time", ctypes.c_uint64),
        ("ri_logical_writes", ctypes.c_uint64),
        ("ri_lifetime_max_phys_footprint", ctypes.c_uint64),
        ("ri_instructions", ctypes.c_uint64),
        ("ri_cycles", ctypes.c_uint64),
        ("ri_billed_energy", ctypes.c_uint64),
        ("ri_serviced_energy", ctypes.c_uint64),
        ("ri_interval_max_phys_footprint", ctypes.c_uint64),
        ("ri_runnable_time", ctypes.c_uint64),
        ("ri_flags", ctypes.c_uint64),
        ("ri_user_ptime", ctypes.c_uint64),
        ("ri_system_ptime", ctypes.c_uint64),
        ("ri_pinstructions", ctypes.c_uint64),
        ("ri_pcycles", ctypes.c_uint64),
        ("ri_energy_nj", ctypes.c_uint64),
        ("ri_penergy_nj", ctypes.c_uint64),
        ("ri_secure_time_in_system", ctypes.c_uint64),
        ("ri_secure_ptime_in_system", ctypes.c_uint64),
        ("ri_neural_footprint", ctypes.c_uint64),
        ("ri_lifetime_max_neural_footprint", ctypes.c_uint64),
        ("ri_interval_max_neural_footprint", ctypes.c_uint64),
        ("ri_reserved", ctypes.c_uint64 * 9),
    ]


LIBSYS = ctypes.CDLL("libSystem.B.dylib")


def pid_rusage(pid: int):
    ri = RUsageV6()
    if LIBSYS.proc_pid_rusage(int(pid), 6, ctypes.byref(ri)) == 0:
        return ri.ri_phys_footprint, ri.ri_energy_nj
    return 0, 0


def find_tree_pids(pattern: str):
    try:
        out = subprocess.check_output(["pgrep", "-f", pattern], text=True, stderr=subprocess.DEVNULL)
        return [int(x) for x in out.split() if x.isdigit()]
    except Exception:
        return []


def sample_process_tree(pattern: str):
    pids = find_tree_pids(pattern)
    fp_total = 0
    en_total = 0
    for pid in pids:
        fp, en = pid_rusage(pid)
        fp_total += fp
        en_total += en
    return len(pids), fp_total, en_total


HARNESS_JS = """
<script>
(function(){
  const params = new URLSearchParams(location.search);
  const runId = params.get("run_id");
  const mode = params.get("mode") || "scroll";
  const durMs = parseInt(params.get("dur_ms") || "4000", 10);
  if (!runId) return;
  const deltas = [];
  let lastT = null, startT = null, tick = 0, dir = 1, sent = false;
  function send() {
    if (sent) return;
    sent = true;
    const s = deltas.slice().sort((a,b) => a - b);
    const pct = p => s.length ? s[Math.min(s.length - 1, Math.floor((s.length - 1) * p))] : null;
    fetch("/__telemetry", {
      method: "POST",
      headers: {"Content-Type": "application/json"},
      body: JSON.stringify({
        run_id: runId, frames: deltas.length,
        p50_ms: pct(0.50), p95_ms: pct(0.95), p99_ms: pct(0.99),
        dropped_120hz: deltas.filter(d => d > 10.5).length,
        dropped_60hz: deltas.filter(d => d > 20.0).length
      })
    }).catch(() => {});
  }
  function step(ts) {
    if (startT === null) { startT = ts; lastT = ts; }
    else { deltas.push(ts - lastT); lastT = ts; }
    tick++;
    if (mode === "mutate" && typeof window.__hokka_step === "function") {
      window.__hokka_step(tick);
    } else if (mode === "scroll") {
      const maxS = Math.max(0, document.documentElement.scrollHeight - window.innerHeight);
      if (maxS > 0) {
        let ny = window.scrollY + dir * 24;
        if (ny >= maxS) { ny = maxS; dir = -1; }
        else if (ny <= 0) { ny = 0; dir = 1; }
        window.scrollTo(0, ny);
      }
    }
    if (ts - startT >= durMs) { send(); return; }
    requestAnimationFrame(step);
  }
  window.addEventListener("load", () => setTimeout(() => requestAnimationFrame(step), 300));
})();
</script>
"""


class TelemetryServer:
    def __init__(self):
        self.telemetry = {}
        self.events = {}

    def start(self):
        outer = self

        class Handler(http.server.SimpleHTTPRequestHandler):
            def __init__(self, *args, **kwargs):
                super().__init__(*args, directory=str(FIX_DIR), **kwargs)

            def log_message(self, format, *args):
                pass

            def do_GET(self):
                path_only = self.path.split("?")[0].lstrip("/")
                fpath = FIX_DIR / path_only
                if fpath.is_file() and fpath.suffix == ".html" and "run_id=" in self.path:
                    raw = fpath.read_text(errors="replace")
                    if "</body>" in raw:
                        raw = raw.replace("</body>", HARNESS_JS + "</body>")
                    else:
                        raw += HARNESS_JS
                    data = raw.encode("utf-8")
                    self.send_response(200)
                    self.send_header("Content-Type", "text/html; charset=utf-8")
                    self.send_header("Content-Length", str(len(data)))
                    self.end_headers()
                    self.wfile.write(data)
                    return
                super().do_GET()

            def do_POST(self):
                if self.path == "/__telemetry":
                    ln = int(self.headers.get("Content-Length", "0"))
                    body = self.rfile.read(ln)
                    obj = json.loads(body.decode("utf-8"))
                    rid = obj.get("run_id")
                    outer.telemetry[rid] = obj
                    if rid in outer.events:
                        outer.events[rid].set()
                    self.send_response(200)
                    self.end_headers()
                    self.wfile.write(b"ok")
                    return
                self.send_response(404)
                self.end_headers()

        self.httpd = http.server.ThreadingHTTPServer(("127.0.0.1", 0), Handler)
        self.port = self.httpd.server_address[1]
        threading.Thread(target=self.httpd.serve_forever, daemon=True).start()

    def stop(self):
        self.httpd.shutdown()


def run_browser_trace(srv: TelemetryServer, browser: str, fname: str, mode: str, dur_ms: int = 4000):
    rid = f"{browser}_{fname}_{int(time.time()*1000)}"
    ev = threading.Event()
    srv.events[rid] = ev
    url = f"http://127.0.0.1:{srv.port}/{fname}?run_id={rid}&mode={mode}&dur_ms={dur_ms}"

    tmp_profile = tempfile.mkdtemp(prefix=f"exp008_{browser}_")
    proc = None
    pat = ""
    try:
        if browser == "chrome":
            pat = tmp_profile
            proc = subprocess.Popen([
                "/Applications/Google Chrome.app/Contents/MacOS/Google Chrome",
                f"--user-data-dir={tmp_profile}", "--no-first-run", "--no-default-browser-check",
                "--window-size=1280,800", url
            ], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        elif browser == "firefox":
            pat = tmp_profile
            proc = subprocess.Popen([
                "/Applications/Firefox.app/Contents/MacOS/firefox",
                "-no-remote", "-profile", tmp_profile, "-width", "1280", "-height", "800", url
            ], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        elif browser == "safari":
            pat = "Safari|WebKit"
            subprocess.run(["osascript", "-e", f'tell application "Safari" to open location "{url}"'],
                           stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)

        time.sleep(0.8)
        n0, fp0, en0 = sample_process_tree(pat)
        peak_fp = fp0
        max_procs = n0
        deadline = time.monotonic() + (dur_ms / 1000.0) + 8.0
        while not ev.is_set() and time.monotonic() < deadline:
            n, fp, _ = sample_process_tree(pat)
            if fp > peak_fp:
                peak_fp = fp
            if n > max_procs:
                max_procs = n
            ev.wait(0.25)
        _, fp1, en1 = sample_process_tree(pat)
        delta_en_mj = max(0, en1 - en0) / 1e6
        tel = srv.telemetry.get(rid, {})
        return {
            "browser": browser,
            "fixture": fname,
            "mode": mode,
            "telemetry_ok": bool(tel),
            "frames": tel.get("frames"),
            "p50_ms": tel.get("p50_ms"),
            "p95_ms": tel.get("p95_ms"),
            "p99_ms": tel.get("p99_ms"),
            "dropped_120hz": tel.get("dropped_120hz"),
            "dropped_60hz": tel.get("dropped_60hz"),
            "peak_fp_mb": round(peak_fp / 1048576.0, 2),
            "end_fp_mb": round(fp1 / 1048576.0, 2),
            "proc_count": max_procs,
            "energy_mj": round(delta_en_mj, 2),
        }
    finally:
        if proc:
            proc.terminate()
            try:
                proc.wait(timeout=3)
            except Exception:
                proc.kill()
        elif browser == "safari":
            subprocess.run(["osascript", "-e", 'tell application "Safari" to close front document'],
                           stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        subprocess.run(["rm", "-rf", tmp_profile], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)


def main():
    srv = TelemetryServer()
    srv.start()
    cases = [
        ("F01_wikipedia_tr.html", "scroll"),
        ("F05_chat_app.html", "mutate"),
        ("F09_sticky_nav.html", "scroll"),
        ("F10_animated_opacity.html", "mutate"),
    ]
    results = []
    try:
        for fname, mode in cases:
            for browser in ["chrome", "firefox", "safari"]:
                runs = []
                for _ in range(3):
                    r = run_browser_trace(srv, browser, fname, mode, dur_ms=4000)
                    runs.append(r)
                    time.sleep(0.5)
                ok_runs = [x for x in runs if x["telemetry_ok"]]
                med_p50 = statistics.median([x["p50_ms"] for x in ok_runs]) if ok_runs else None
                med_fp = statistics.median([x["peak_fp_mb"] for x in runs])
                med_en = statistics.median([x["energy_mj"] for x in runs])
                med_fr = statistics.median([x["frames"] for x in ok_runs]) if ok_runs else None
                entry = {
                    "browser": browser, "fixture": fname, "mode": mode,
                    "ok_runs": len(ok_runs), "total_runs": len(runs),
                    "p50_ms_med": round(med_p50, 2) if med_p50 else None,
                    "frames_med": med_fr,
                    "peak_fp_mb_med": round(med_fp, 2),
                    "energy_mj_med": round(med_en, 2),
                    "runs": runs,
                }
                results.append(entry)
                print(f"  {browser:<8} {fname:<25} ok={len(ok_runs)}/3 frames={med_fr} "
                      f"p50={entry['p50_ms_med']}ms peak_fp={entry['peak_fp_mb_med']}MB energy={entry['energy_mj_med']}mJ",
                      flush=True)
    finally:
        srv.stop()
    (OUT_DIR / "browsers_008.json").write_text(json.dumps(results, indent=2))
    print("Saved research/rendering-008/benchmarks/results/browsers_008.json")


if __name__ == "__main__":
    main()
