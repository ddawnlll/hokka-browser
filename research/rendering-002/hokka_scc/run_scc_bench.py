#!/usr/bin/env python3
"""Run >=7 independent process starts of Hokka SCC (Fusion ON vs OFF + SoA ablation)."""
import json
import math
import random
import statistics
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
RUNNER = ROOT / "hokka_scc" / "scc_runner"
METAL = ROOT / "hokka_scc" / "scc_exec.metal"
FIX_DIR = ROOT / "fixtures" / "bench"
OUT_DIR = ROOT / "hokka_scc" / "results"
FIX_DIR.mkdir(parents=True, exist_ok=True)
OUT_DIR.mkdir(parents=True, exist_ok=True)


def gen_nested(depth: int, w: int, h: int) -> str:
    css = ["body { margin: 0; background: #fff; }"]
    body = []
    for l in range(depth):
        k = l * 17
        lx = (k % 13) * w // 40
        ly = ((k * 3) % 11) * h // 40
        rw = max(60, w * 7 // 8 - l * 10)
        rh = max(60, h * 7 // 8 - l * 10)
        op = 0.55 + 0.1 * (l % 4)
        css.append(f".g{l} {{ position: absolute; left: {lx//4}px; top: {ly//4}px; width: {rw}px; height: {rh}px; opacity: {op:.2f}; }}")
        css.append(f".b{l} {{ position: absolute; left: 0px; top: 0px; width: {rw*3//4}px; height: {rh*3//4}px; background: rgb({(k*13)%200+30}, {(k*29)%200+30}, {(k*43)%200+30}); }}")
        css.append(f".t{l} {{ position: absolute; left: {rw//5}px; top: {rh//5}px; width: {rw*3//5}px; height: {rh*3//5}px; background: rgb({(k*37)%200+30}, {(k*19)%200+30}, {(k*53)%200+30}); }}")
        body.append(f'<div class="g{l}"><div class="b{l}"></div>')
    for l in reversed(range(depth)):
        body.append(f'<div class="t{l}"></div></div>')
    return "<!doctype html><html><head><style>\n" + "\n".join(css) + "\n</style></head><body>\n" + "\n".join(body) + "\n</body></html>\n"


def gen_wide_overlap(n: int, w: int, h: int) -> str:
    rng = random.Random(77)
    css = [f"body {{ margin: 0; background: #fff; }} .g {{ position: relative; width: {w}px; height: {h}px; opacity: 0.7; }}"]
    divs = ['<div class="g">']
    for i in range(n):
        x = rng.randint(0, w // 3)
        y = rng.randint(0, h // 3)
        rw = rng.randint(w // 3, w * 2 // 3)
        rh = rng.randint(h // 3, h * 2 // 3)
        css.append(f".r{i} {{ position: absolute; left: {x}px; top: {y}px; width: {rw}px; height: {rh}px; background: rgb({rng.randint(20,220)}, {rng.randint(20,220)}, {rng.randint(20,220)}); }}")
        divs.append(f'<div class="r{i}"></div>')
    divs.append("</div>")
    return "<!doctype html><html><head><style>\n" + "\n".join(css) + "\n</style></head><body>\n" + "\n".join(divs) + "\n</body></html>\n"


def gen_disjoint(n: int) -> str:
    css = ["body { margin: 0; background: #fff; } .g { position: relative; width: 1200px; height: 700px; opacity: 0.6; }"]
    divs = ['<div class="g">']
    for i in range(n):
        x = (i % 10) * 110 + 10
        y = (i // 10) * 110 + 10
        css.append(f".d{i} {{ position: absolute; left: {x}px; top: {y}px; width: 90px; height: 90px; background: rgb({(i*37)%220+20}, 80, 160); }}")
        divs.append(f'<div class="d{i}"></div>')
    divs.append("</div>")
    return "<!doctype html><html><head><style>\n" + "\n".join(css) + "\n</style></head><body>\n" + "\n".join(divs) + "\n</body></html>\n"


def iqr(vals):
    q = statistics.quantiles(sorted(vals), n=4, method="inclusive")
    return q[2] - q[0]


def main():
    workloads = [
        ("nested_d4_1280x800", gen_nested(4, 1280, 800), 1280, 800),
        ("nested_d8_640x400", gen_nested(8, 640, 400), 640, 400),
        ("nested_d8_2560x1600", gen_nested(8, 2560, 1600), 2560, 1600),
        ("nested_d16_2560x1600", gen_nested(16, 2560, 1600), 2560, 1600),
        ("disjoint_flatten_1280x800", gen_disjoint(40), 1280, 800),
        ("wide_overlap_100_1280x800", gen_wide_overlap(100, 1280, 800), 1280, 800),
    ]
    RUNS = 7
    TRIALS = 30
    all_runs = []

    for w_idx, (name, html, w, h) in enumerate(workloads):
        hp = FIX_DIR / f"{name}.html"
        hp.write_text(html)
        for r_idx in range(RUNS):
            order = ["fused", "multipass"] if (w_idx + r_idx) % 2 == 0 else ["multipass", "fused"]
            for m in order:
                res = subprocess.run([str(RUNNER), str(METAL), str(hp), m, str(w), str(h), str(TRIALS)],
                                     capture_output=True, text=True)
                if res.returncode != 0:
                    print(f"FAIL {name} {m}: {res.stderr}", file=sys.stderr)
                    sys.exit(1)
                d = json.loads(res.stdout)
                d["workload"] = name
                d["run"] = r_idx
                d["gpu_median_ms"] = statistics.median(d["gpuMs"])
                d["gpu_p95_ms"] = sorted(d["gpuMs"])[math.ceil(0.95 * len(d["gpuMs"])) - 1]
                all_runs.append(d)
        print(f"Done {name}", flush=True)

    (OUT_DIR / "scc_runs.json").write_text(json.dumps(all_runs, indent=2))
    lines = []
    for name, _, w, h in workloads:
        lines.append(f"\n=== {name} ({w}x{h}, N={RUNS} launches x {TRIALS} frames) ===")
        for m in ("multipass", "fused"):
            sub = [r for r in all_runs if r["workload"] == name and r["mode"] == m]
            meds = [r["gpu_median_ms"] for r in sub]
            p95s = [r["gpu_p95_ms"] for r in sub]
            aos_us = statistics.median(r["compileUs"] for r in sub)
            soa_us = statistics.median(r["soaCompileUs"] for r in sub)
            alloc_mb = sub[0]["allocatedScratchBytes"] / (1024 * 1024)
            fp_mb = statistics.median(r["physFootprintDelta"] / (1024 * 1024) for r in sub)
            lines.append(
                f"  {m:10s} (execMode={sub[0]['execMode']} groups={sub[0]['groupCount']} flat={sub[0]['flattenedCount']}): "
                f"gpu_med={statistics.median(meds):.4f}ms (IQR={iqr(meds):.4f}) p95={statistics.median(p95s):.4f}ms "
                f"alloc={alloc_mb:.2f}MiB fp_delta={fp_mb:.1f}MiB compile_aos={aos_us:.1f}us soa={soa_us:.1f}us"
            )
    summary = "\n".join(lines) + "\n"
    (OUT_DIR / "scc_summary.txt").write_text(summary)
    print(summary)


if __name__ == "__main__":
    main()
