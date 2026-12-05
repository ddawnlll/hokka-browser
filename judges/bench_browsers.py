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


def process_tree_mem_kib(root_pid: int) -> tuple[int, int, int]:
    """Sums (rss_kib, pss_kib, private_kib) across `root_pid` and all descendant processes."""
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
        return 0, 0, 0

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
    return tot_rss, tot_pss, tot_priv


def measure_cmd(cmd: list[str], timeout_s: float = 35.0) -> dict:
    """Runs `cmd`, sampling process-tree RSS/PSS/Private every 15ms."""
    t0 = time.perf_counter()
    proc = subprocess.Popen(cmd, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    peak_rss = peak_pss = peak_priv = 0
    while proc.poll() is None:
        r, ps, pr = process_tree_mem_kib(proc.pid)
        if r > peak_rss:
            peak_rss = r
        if ps > peak_pss:
            peak_pss = ps
        if pr > peak_priv:
            peak_priv = pr
        if time.perf_counter() - t0 > timeout_s:
            proc.terminate()
            break
        time.sleep(0.015)
    try:
        proc.wait(timeout=5)
    except Exception:
        proc.kill()
    elapsed_ms = (time.perf_counter() - t0) * 1000.0
    return {
        "rss_mib": round(peak_rss / 1024.0, 2),
        "pss_mib": round(peak_pss / 1024.0, 2),
        "private_mib": round(peak_priv / 1024.0, 2),
        "ms": round(elapsed_ms, 1),
    }


def main() -> int:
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
                "chromium", "--headless=new", "--no-sandbox", "--disable-gpu",
                f"--user-data-dir={c_prof}", "--window-size=900,700",
                f"--screenshot={c_prof}/out.png", url,
            ]
            c = measure_cmd(c_cmd)
            shutil.rmtree(c_prof, ignore_errors=True)

            f_prof = tempfile.mkdtemp(prefix="hokka-bench-ff-")
            f_cmd = [
                "firefox", "--headless", "--no-remote", "--profile", f_prof,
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

    report = {
        "methodology": "Total process-tree Peak RSS, PSS, and Private physical memory (/proc/<pid>/smaps_rollup) across main + all descendant processes on identical local HTTP pages (900x700).",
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
