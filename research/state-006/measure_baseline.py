#!/usr/bin/env python3
"""Experiment 006 baseline memory measurement (logical ledger vs OS physical).

Runs the existing CLI modes (--bench, --ledger, --lifecycle-bench) over pinned
fixtures, 5 runs each, median reported. Ledger bytes are Goose logical
accounting; *_kib fields and /usr/bin/time -l are OS physical observations.
The lifecycle bench registers N ledger tabs over ONE loaded document
(single-Engine architecture) - its per-tab GPU bytes are simulated
(register(4 MiB)), so tab-count curves from it are NOT multi-document memory.
"""
import json, statistics, subprocess, sys, time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
CLI = ROOT / "build" / "hokka"
OUT = Path(__file__).resolve().parent / "raw" / "baseline.json"
RUNS = 5


def heavy_fixture(with_js: bool) -> Path:
    p = ROOT / "research/state-006/raw" / ("heavy_js.html" if with_js else "heavy_nojs.html")
    paras = "".join(f"<p>Paragraph {i} with <b>bold</b> and text to lay out.</p>\n" for i in range(3000))
    script = ""
    if with_js:
        script = ("<script>window.__heap=[];"
                  "for(let i=0;i<200000;i++)window.__heap.push({i:i,s:'xxxxxxxx'+i,a:[i,i+1]});"
                  "window.__ab=new ArrayBuffer(32*1024*1024);</script>")
    p.write_text(f"<!doctype html><html><head><title>heavy</title></head><body>{paras}{script}</body></html>")
    return p


def run(args, use_time=False):
    cmd = (["/usr/bin/time", "-l", str(CLI)] if use_time else [str(CLI)]) + [str(a) for a in args]
    r = subprocess.run(cmd, capture_output=True, text=True, timeout=300)
    peak = None
    if use_time:
        for line in r.stderr.splitlines():
            if "maximum resident set size" in line:
                nums = [t for t in line.replace(":", " ").split() if t.lstrip('-').isdigit()]
                peak = int(nums[0]) if nums else None
    return r, peak


def median_runs(fn):
    vals = [fn() for _ in range(RUNS)]
    return statistics.median(vals), vals


def main():
    sha = subprocess.run(["git", "rev-parse", "HEAD"], cwd=ROOT, capture_output=True, text=True).stdout.strip()
    fixtures = ["fixtures/welcome.html", "fixtures/web_bench_docs.html",
                "fixtures/wikipedia_portal.html", "fixtures/wikipedia_wu_wei.html"]
    heavy_js, heavy_nojs = heavy_fixture(True), heavy_fixture(False)
    res = {"sha": sha, "cli": str(CLI), "runs": RUNS, "fixtures": {}, "heavy_peak_bytes": {}, "lifecycle_bench": {}}

    for fx in fixtures:
        path = ROOT / fx
        rows = []
        for _ in range(RUNS):
            r, _ = run(["--bench", path]); rows.append(json.loads(r.stdout))
            r2, _ = run(["--ledger", path]); rows[-1]["ledger_mode"] = json.loads(r2.stdout)
        med = {k: statistics.median([row[k] for row in rows]) if isinstance(rows[0].get(k), (int, float)) else rows[0].get(k)
               for k in rows[0] if k != "ledger_mode"}
        led = {k: statistics.median([row["ledger_mode"][k] for row in rows]) for k in
               ("active_accounted_bytes", "frozen_accounted_bytes", "discarded_accounted_bytes",
                "rss_active_kib", "rss_discarded_kib", "scene_items_after_freeze")}
        res["fixtures"][fx] = {"bench_median": med, "ledger_median": led}
        print(fx, json.dumps(med), json.dumps(led))

    for name, path, extra in [("heavy_with_32MiB_ArrayBuffer+200k_objects", heavy_js, ["--js"]),
                              ("heavy_same_DOM_no_script", heavy_nojs, [])]:
        peaks = []
        for _ in range(RUNS):
            _, peak = run(["--bench", path] + extra, use_time=True)
            peaks.append(peak)
        res["heavy_peak_bytes"][name] = {"median": statistics.median(peaks), "runs": peaks}
        print(name, peaks)

    for n in (1, 5, 10, 20, 50):
        vals = []
        for _ in range(RUNS):
            r, _ = run(["--lifecycle-bench", ROOT / "fixtures/wikipedia_portal.html", str(n)])
            vals.append(json.loads(r.stdout))
        med = {k: statistics.median([v[k] for v in vals]) for k in vals[0]}
        res["lifecycle_bench"][str(n)] = med
        print(f"lifecycle-bench n={n}", json.dumps(med))

    OUT.write_text(json.dumps(res, indent=2))
    print("wrote", OUT)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
