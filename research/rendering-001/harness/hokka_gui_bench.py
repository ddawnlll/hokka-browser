#!/usr/bin/env python3
"""Runs native Hokka.app GUI benchmarks (R01, R02, R04, R05, R06, R10) with HOKKA_PROFILE_RENDER and footprint -j."""
import functools
import http.server
import json
import os
import re
import socketserver
import subprocess
import threading
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
HOKKA_BIN = ROOT / "build" / "Hokka.app" / "Contents" / "MacOS" / "Hokka"
FIX_DIR = ROOT / "research" / "rendering-001" / "fixtures"
RAW_DIR = ROOT / "docs" / "research" / "rendering-001" / "raw"
TRACES_DIR = ROOT / "docs" / "research" / "rendering-001" / "traces"
RAW_DIR.mkdir(parents=True, exist_ok=True)
TRACES_DIR.mkdir(parents=True, exist_ok=True)


class QuietHandler(http.server.SimpleHTTPRequestHandler):
    def log_message(self, format, *args):
        pass


def start_server():
    handler = functools.partial(QuietHandler, directory=str(FIX_DIR))
    httpd = socketserver.TCPServer(("127.0.0.1", 0), handler)
    port = httpd.server_address[1]
    t = threading.Thread(target=httpd.serve_forever, daemon=True)
    t.start()
    return httpd, port


def run_footprint(pid: int, out_json: Path) -> dict:
    try:
        subprocess.run(["footprint", "-j", str(out_json), "-p", str(pid)], check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, timeout=10)
        return json.loads(out_json.read_text())
    except Exception as e:
        return {"error": str(e)}


def extract_footprint_summary(fp_data: dict) -> dict:
    procs = fp_data.get("processes", [])
    if not procs:
        return {}
    p = procs[0]
    cats = {}
    for name, val in (p.get("categories") or {}).items():
        if isinstance(val, dict):
            cats[name] = {
                "dirty": val.get("dirty", 0),
                "clean": val.get("clean", 0),
                "swapped": val.get("swapped", 0),
                "reclaimable": val.get("reclaimable", 0),
            }
    return {
        "pid": p.get("pid"),
        "name": p.get("name"),
        "footprint_bytes": p.get("footprint", 0),
        "categories": cats,
    }


def run_scroll_case(case_id: str, fname: str, port: int, duration_s: float, js_on: bool = False) -> dict:
    url = f"http://127.0.0.1:{port}/{fname}"
    env = os.environ.copy()
    env["HOKKA_PROFILE_RENDER"] = "1"
    if js_on:
        env["HOKKA_JS"] = "1"
    else:
        env.pop("HOKKA_JS", None)

    proc = subprocess.Popen(
        [str(HOKKA_BIN), "--url", url, "--scroll-bench", str(duration_s)],
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
        text=True,
        env=env,
    )

    fp_samples = []
    t0 = time.time()
    # Sample footprint at ~1.5s (settled baseline before 2s scroll start), mid-scroll, and recovery
    sample_times = [1.5, 2.0 + duration_s * 0.5, 2.0 + duration_s + 2.5]
    idx = 0
    while proc.poll() is None:
        elapsed = time.time() - t0
        if idx < len(sample_times) and elapsed >= sample_times[idx]:
            fp_path = TRACES_DIR / f"fp_{case_id}_{idx}.json"
            fp_raw = run_footprint(proc.pid, fp_path)
            fp_samples.append({"phase": ["baseline", "mid_scroll", "recovery"][idx], "t": round(elapsed, 2), **extract_footprint_summary(fp_raw)})
            idx += 1
        if elapsed > duration_s + 15.0:
            proc.kill()
            break
        time.sleep(0.1)

    out, err = proc.communicate(timeout=5)
    (TRACES_DIR / f"hokka_{case_id}.log").write_text(err)

    render_frames = []
    for m in re.finditer(r"\[hokka-render\] frame=(\d+) (\d+)x(\d+)@([\d.]+)x raster=([\d.]+)ms upload\+present=([\d.]+)ms total=([\d.]+)ms", err):
        render_frames.append({
            "frame": int(m.group(1)),
            "w": int(m.group(2)),
            "h": int(m.group(3)),
            "scale": float(m.group(4)),
            "raster_ms": float(m.group(5)),
            "present_ms": float(m.group(6)),
            "total_ms": float(m.group(7)),
        })

    summary_m = re.search(
        r"\[scroll-bench\] SUMMARY base_fp=([\d.]+)MB peak_fp=([\d.]+)MB rec_fp=([\d.]+)MB "
        r"base_rss=([\d.]+)MB peak_rss=([\d.]+)MB rec_rss=([\d.]+)MB frames_delta=(\d+) "
        r"p50=([\d.]+)ms p95=([\d.]+)ms max=([\d.]+)ms",
        err,
    )
    summary = {}
    if summary_m:
        keys = ["base_fp_mb", "peak_fp_mb", "rec_fp_mb", "base_rss_mb", "peak_rss_mb", "rec_rss_mb", "frames_delta", "p50_ms", "p95_ms", "max_ms"]
        for k, v in zip(keys, summary_m.groups()):
            summary[k] = int(v) if k == "frames_delta" else float(v)

    return {
        "case_id": case_id,
        "fixture": fname,
        "duration_s": duration_s,
        "js_on": js_on,
        "scroll_summary": summary,
        "render_frame_count": len(render_frames),
        "raster_ms_p50": round(sorted(f["raster_ms"] for f in render_frames)[len(render_frames)//2], 3) if render_frames else 0.0,
        "present_ms_p50": round(sorted(f["present_ms"] for f in render_frames)[len(render_frames)//2], 3) if render_frames else 0.0,
        "footprint_samples": fp_samples,
    }


def main() -> None:
    httpd, port = start_server()
    cases = [
        ("R01_empty", "r01_empty.html", 2.0, False),
        ("R02_typo_10k", "r02_typo_10k.html", 5.0, False),
        ("R04_geom_10k", "r04_geom_10k.html", 5.0, False),
        ("R05_text_8s", "r05_scroll_text.html", 8.0, False),
        ("R05_mixed_8s", "r05_scroll_mixed.html", 8.0, False),
        ("R05_text_60s", "r05_scroll_text.html", 60.0, False),
        ("R06_small_inv", "r06_small_invalidation.html", 5.0, True),
        ("R10_images", "r10_images.html", 5.0, False),
    ]
    all_res = []
    try:
        for cid, fname, dur, js_on in cases:
            res = run_scroll_case(cid, fname, port, dur, js_on)
            all_res.append(res)
            s = res["scroll_summary"]
            print(f"{cid:15s} base_fp={s.get('base_fp_mb',0):.2f}MB peak_fp={s.get('peak_fp_mb',0):.2f}MB rec_fp={s.get('rec_fp_mb',0):.2f}MB frames={s.get('frames_delta',0)} raster_p50={res['raster_ms_p50']:.2f}ms present_p50={res['present_ms_p50']:.2f}ms")
    finally:
        httpd.shutdown()
    (RAW_DIR / "hokka_gui_bench.json").write_text(json.dumps(all_res, indent=2) + "\n")


if __name__ == "__main__":
    main()
