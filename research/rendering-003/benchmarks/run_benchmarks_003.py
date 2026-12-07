#!/usr/bin/env python3
"""Experiment 003 Track A & B Benchmark Suite (N=7 rotated launches x 30 frames, AC power)."""
import json
import math
import random
import statistics
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
REPO = ROOT.parent.parent
RUNNER = ROOT / "engine" / "ar_scc_runner"
METAL = ROOT / "engine" / "ar_scc_exec.metal"
FIX_DIR = ROOT / "fixtures" / "bench"
OUT_DIR = ROOT / "benchmarks" / "results"
FIX_DIR.mkdir(parents=True, exist_ok=True)
OUT_DIR.mkdir(parents=True, exist_ok=True)

RUNS = 7
TRIALS = 30


def iqr(vals):
    q = statistics.quantiles(sorted(vals), n=4, method="inclusive")
    return q[2] - q[0]


def gen_nested_chain(depth: int, w: int, h: int, redundant_nested: bool = False) -> str:
    css = ["body { margin: 0; background: #fff; }"]
    body = []
    for l in range(depth):
        k = l * 17
        lx = (k % 13) * w // 40
        ly = ((k * 3) % 11) * h // 40
        rw = max(60, w * 7 // 8 - l * 4)
        rh = max(60, h * 7 // 8 - l * 4)
        op = 0.55 + 0.1 * (l % 4)
        css.append(f".g{l} {{ position: absolute; left: {lx//4}px; top: {ly//4}px; width: {rw}px; height: {rh}px; opacity: {op:.2f}; }}")
        if redundant_nested:
            # Wrap with an extra identity/nested group that R2/R4a can reduce!
            css.append(f".gw{l} {{ position: absolute; left: 0px; top: 0px; width: {rw}px; height: {rh}px; opacity: 0.90; }}")
        css.append(f".b{l} {{ position: absolute; left: 0px; top: 0px; width: {rw*3//4}px; height: {rh*3//4}px; background: rgb({(k*13)%200+30}, {(k*29)%200+30}, {(k*43)%200+30}); }}")
        css.append(f".t{l} {{ position: absolute; left: {rw//5}px; top: {rh//5}px; width: {rw*3//5}px; height: {rh*3//5}px; background: rgb({(k*37)%200+30}, {(k*19)%200+30}, {(k*53)%200+30}); }}")
        if redundant_nested:
            body.append(f'<div class="g{l}"><div class="gw{l}"><div class="b{l}"></div>')
        else:
            body.append(f'<div class="g{l}"><div class="b{l}"></div>')
    for l in reversed(range(depth)):
        if redundant_nested:
            body.append(f'<div class="t{l}"></div></div></div>')
        else:
            body.append(f'<div class="t{l}"></div></div>')
    return "<!doctype html><html><head><style>\n" + "\n".join(css) + "\n</style></head><body>\n" + "\n".join(body) + "\n</body></html>\n"


def gen_occluded(n_hidden: int, w: int, h: int) -> str:
    css = ["body { margin: 0; background: #fff; }"]
    divs = []
    for i in range(n_hidden):
        css.append(f".h{i} {{ position: absolute; left: 40px; top: 40px; width: 900px; height: 600px; background: rgb({(i*31)%200+20}, 80, 140); }}")
        divs.append(f'<div class="h{i}"></div>')
    css.append(".fg { position: absolute; left: 20px; top: 20px; width: 1000px; height: 680px; background: #1e3a5f; }")
    divs.append('<div class="fg"></div>')
    return "<!doctype html><html><head><style>\n" + "\n".join(css) + "\n</style></head><body>\n" + "\n".join(divs) + "\n</body></html>\n"


def gen_adversarial_overlap(n: int, w: int, h: int) -> str:
    rng = random.Random(99)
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


def run_bench_case(name: str, html_path: Path, modes: list[tuple[str, str]], w: int, h: int, dyn_idx: int = -1):
    rows = []
    for r_idx in range(RUNS):
        rot = r_idx % len(modes)
        for m, fmt in modes[rot:] + modes[:rot]:
            cmd = [str(RUNNER), str(METAL), str(html_path), m, fmt, str(w), str(h), str(TRIALS)]
            if m == "parametric" and dyn_idx >= 0:
                cmd.append(str(dyn_idx))
            res = subprocess.run(cmd, capture_output=True, text=True, check=True)
            d = json.loads(res.stdout)
            rows.append({
                "workload": name, "run": r_idx, "mode": m, "format": fmt,
                "width": w, "height": h,
                "gpu_median_ms": statistics.median(d["gpuMs"]),
                "gpu_p95_ms": sorted(d["gpuMs"])[math.ceil(0.95 * len(d["gpuMs"])) - 1],
                "compile_us": d["compileUs"],
                "prepass_ms": d["prepassGpuMs"],
                "coeff_alloc_bytes": d["coeffAllocBytes"],
                "fp_delta": d["physFootprintDelta"],
                "input_items": d["inputItems"],
                "op_count": d["opCount"],
                "occluded": d["occluded"],
                "flattened": d["flattened"],
            })
    return rows


def main():
    cases = [
        ("W02_deep_d8_2560x1600", gen_nested_chain(8, 2560, 1600, True), 2560, 1600,
         [("orig_scc", "rgba32f"), ("ar_scc", "rgba32f"), ("tile_local", "rgba32f")], -1),
        ("W02_deep_d16_2560x1600", gen_nested_chain(16, 2560, 1600, True), 2560, 1600,
         [("orig_scc", "rgba32f"), ("ar_scc", "rgba32f"), ("tile_local", "rgba32f")], -1),
        ("W02_deep_d32_2560x1600", gen_nested_chain(32, 2560, 1600, False), 2560, 1600,
         [("orig_scc", "rgba32f"), ("ar_scc", "rgba32f"), ("tile_local", "rgba32f")], -1),
        ("W03_param_d32_2560x1600", gen_nested_chain(32, 2560, 1600, False), 2560, 1600,
         [("ar_scc", "rgba32f"), ("parametric", "rgba32f")], 0),
        ("W07_occlusion_100_1280x800", gen_occluded(100, 1280, 800), 1280, 800,
         [("orig_scc", "rgba32f"), ("ar_scc", "rgba32f")], -1),
        ("W12_adversarial_100_1280x800", gen_adversarial_overlap(100, 1280, 800), 1280, 800,
         [("orig_scc", "rgba32f"), ("ar_scc", "rgba32f"), ("tile_local", "rgba32f")], -1),
    ]

    all_rows = []
    for name, html, w, h, modes, dyn in cases:
        hp = FIX_DIR / f"{name}.html"
        hp.write_text(html)
        all_rows.extend(run_bench_case(name, hp, modes, w, h, dyn))
        print(f"Done {name}", flush=True)

    (OUT_DIR / "bench_003_runs.json").write_text(json.dumps(all_rows, indent=2))
    lines = ["=== Experiment 003 Track A/B Benchmark Summary (AC Power, N=7x30) ==="]
    for name, _, w, h, modes, _ in cases:
        lines.append(f"\n{name} ({w}x{h}):")
        for m, fmt in modes:
            sub = [r for r in all_rows if r["workload"] == name and r["mode"] == m and r["format"] == fmt]
            meds = [r["gpu_median_ms"] for r in sub]
            p95s = [r["gpu_p95_ms"] for r in sub]
            comp = statistics.median(r["compile_us"] for r in sub)
            pre = statistics.median(r["prepass_ms"] for r in sub)
            coeff_mb = sub[0]["coeff_alloc_bytes"] / (1024 * 1024)
            fp_mb = statistics.median(r["fp_delta"] / (1024 * 1024) for r in sub)
            lines.append(
                f"  {m:12s} ({fmt}): gpu={statistics.median(meds):.4f}ms (IQR={iqr(meds):.4f}) p95={statistics.median(p95s):.4f}ms "
                f"ops={sub[0]['input_items']}->{sub[0]['op_count']} occ={sub[0]['occluded']} flat={sub[0]['flattened']} "
                f"compile={comp:.1f}us prepass={pre:.3f}ms coeff={coeff_mb:.1f}MiB fp_delta={fp_mb:.1f}MiB"
            )
    summary = "\n".join(lines) + "\n"
    (OUT_DIR / "bench_003_summary.txt").write_text(summary)
    print(summary)


if __name__ == "__main__":
    main()
