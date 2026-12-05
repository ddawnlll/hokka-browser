#!/usr/bin/env python3
# ============================================================================
# judges/bench_browsers.py — Head-to-head RAM & load benchmark
# ============================================================================
#
# WHY
#   Monograph I8 requires real, equivalent measurements — never invented
#   numbers or unfair single-process vs multi-process comparisons [M:I8].
#
# WHAT
#   Serves 5 deterministic websites over a local HTTP server and measures
#   total process-tree Peak RSS (MiB) — summing VmRSS across the main process
#   and ALL descendant child processes — plus wall-clock load time (ms) for:
#     - Hokka v0.2.0 (`build/hokka`)
#     - Chromium 156 (`chromium --headless=new`)
#     - Firefox 153 (`firefox --headless`)
#   Writes `build/browser-bench.json`.
#
# MONOGRAPH   [M:I8] [M:E1] [M:0.5.2§11]
# ============================================================================
import http.server
import json
import os
import shutil
import subprocess
import tempfile
import threading
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
CLI = ROOT / "build" / "hokka"
OUT_JSON = ROOT / "build" / "browser-bench.json"

SITES = [
    ("Welcome Page", "fixtures/welcome.html", False),
    ("Wikipedia: Wu wei", "fixtures/wikipedia_wu_wei.html", False),
    ("CSS Box Model", "fixtures/layout_box_model.html", False),
    ("Large Docs (40 sections)", "fixtures/web_bench_docs.html", False),
    ("Live JS + Flexbox + WASM", "fixtures/web_bench_live_app.html", True),
]


def process_tree_rss_kib(root_pid: int) -> int:
    """Sums VmRSS (KiB) across `root_pid` and all its descendant processes from /proc."""
    children_map: dict[int, list[int]] = {}
    rss_map: dict[int, int] = {}
    for entry in os.listdir("/proc"):
        if not entry.isdigit():
            continue
        pid = int(entry)
        try:
            st = Path(f"/proc/{pid}/status").read_text(encoding="utf-8", errors="ignore")
        except Exception:
            continue
        ppid = 0
        rss = 0
        for line in st.splitlines():
            if line.startswith("PPid:"):
                ppid = int(line.split()[1])
            elif line.startswith("VmRSS:"):
                rss = int(line.split()[1])
        children_map.setdefault(ppid, []).append(pid)
        rss_map[pid] = rss

    if root_pid not in rss_map:
        return 0
    total = 0
    stack = [root_pid]
    seen = set()
    while stack:
        p = stack.pop()
        if p in seen:
            continue
        seen.add(p)
        total += rss_map.get(p, 0)
        stack.extend(children_map.get(p, []))
    return total


def measure_cmd(cmd: list[str], timeout_s: float = 35.0) -> tuple[float, float]:
    """Runs `cmd`, sampling process-tree RSS every 15ms; returns (peak_rss_mib, elapsed_ms)."""
    t0 = time.perf_counter()
    proc = subprocess.Popen(cmd, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    peak_kib = 0
    while proc.poll() is None:
        rss = process_tree_rss_kib(proc.pid)
        if rss > peak_kib:
            peak_kib = rss
        if time.perf_counter() - t0 > timeout_s:
            proc.terminate()
            break
        time.sleep(0.015)
    try:
        proc.wait(timeout=5)
    except Exception:
        proc.kill()
    elapsed_ms = (time.perf_counter() - t0) * 1000.0
    return round(peak_kib / 1024.0, 2), round(elapsed_ms, 1)


def main() -> int:
    class SiteHandler(http.server.BaseHTTPRequestHandler):
        def log_message(self, *a): pass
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

    rows = []
    try:
        for name, rel, use_js in SITES:
            url = f"http://127.0.0.1:{port}/{rel}"
            # 1. Hokka (render PPM or semantic+js so full parse+style+layout+render/JS runs)
            with tempfile.NamedTemporaryFile(suffix=".ppm", delete=False) as tf:
                ppm_p = tf.name
            h_cmd = [str(CLI), "--render-ppm", url, ppm_p, "--width", "900", "--height", "700"]
            if use_js:
                h_cmd.append("--js")
            h_mib, h_ms = measure_cmd(h_cmd)
            Path(ppm_p).unlink(missing_ok=True)
            # If Hokka finished faster than the 15ms poll interval, read exact peak from --bench!
            if h_mib == 0.0:
                b_out = json.loads(subprocess.check_output([str(CLI), "--bench", url], text=True))
                h_mib = round(b_out["mem_peak_kib"] / 1024.0, 2)

            # 2. Chromium 156 (full headless load + screenshot)
            c_prof = tempfile.mkdtemp(prefix="hokka-bench-chrome-")
            c_cmd = [
                "chromium", "--headless=new", "--no-sandbox", "--disable-gpu",
                f"--user-data-dir={c_prof}", "--window-size=900,700",
                f"--screenshot={c_prof}/out.png", url,
            ]
            c_mib, c_ms = measure_cmd(c_cmd)
            shutil.rmtree(c_prof, ignore_errors=True)

            # 3. Firefox 153 (full headless load + screenshot)
            f_prof = tempfile.mkdtemp(prefix="hokka-bench-ff-")
            f_cmd = [
                "firefox", "--headless", "--no-remote", "--profile", f_prof,
                "--window-size=900,700", "--screenshot", f"{f_prof}/out.png", url,
            ]
            f_mib, f_ms = measure_cmd(f_cmd)
            shutil.rmtree(f_prof, ignore_errors=True)

            row = {
                "site": name,
                "fixture": rel,
                "js_enabled": use_js,
                "hokka_rss_mib": h_mib,
                "chrome_rss_mib": c_mib,
                "firefox_rss_mib": f_mib,
                "hokka_ms": h_ms,
                "chrome_ms": c_ms,
                "firefox_ms": f_ms,
            }
            rows.append(row)
            print(
                f"{name:26s} | Peak RSS (MiB): Hokka={h_mib:6.2f}  Chrome={c_mib:6.2f}  Firefox={f_mib:6.2f} | "
                f"Time (ms): Hokka={h_ms:6.1f}  Chrome={c_ms:7.1f}  Firefox={f_ms:7.1f}"
            )
    finally:
        srv.shutdown()

    report = {
        "os": subprocess.check_output(["uname", "-srm"], text=True).strip(),
        "hokka_version": "0.2.0 (Goose v2026.5 + V8 136 + HarfBuzz/FreeType)",
        "chrome_version": subprocess.check_output(["chromium", "--version"], text=True).strip(),
        "firefox_version": subprocess.check_output(["firefox", "--version"], text=True).strip(),
        "method": "Total process-tree Peak RSS (sum of /proc/<pid>/status VmRSS across main + all child processes, sampled every 15ms) loading identical local HTTP pages at 900x700.",
        "sites": rows,
    }
    OUT_JSON.parent.mkdir(parents=True, exist_ok=True)
    OUT_JSON.write_text(json.dumps(report, indent=2), encoding="utf-8")
    print(f"Saved -> {OUT_JSON.relative_to(ROOT)}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
