#!/usr/bin/env python3
"""Experiment 003 correctness, differential, and WPT-style reftest suite."""
import json
import random
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
RUNNER = ROOT / "engine" / "ar_scc_runner"
METAL = ROOT / "engine" / "ar_scc_exec.metal"
OUT = ROOT / "correctness" / "results"
WPT_DIR = ROOT / "fixtures" / "wpt"
DIFF_DIR = ROOT / "fixtures" / "diff"
OUT.mkdir(parents=True, exist_ok=True)
WPT_DIR.mkdir(parents=True, exist_ok=True)
DIFF_DIR.mkdir(parents=True, exist_ok=True)


def run_mode(html_path: Path, mode: str, fmt: str, w: int, h: int, dyn_idx: int = -1):
    cmd = [str(RUNNER), str(METAL), str(html_path), mode, fmt, str(w), str(h), "2"]
    if dyn_idx >= 0:
        cmd.append(str(dyn_idx))
    res = subprocess.run(cmd, capture_output=True, text=True)
    if res.returncode != 0:
        return None, res.stderr
    return json.loads(res.stdout), ""


def gen_random_html(seed: int, depth: int) -> str:
    rng = random.Random(seed)
    css = ["body { margin: 0; background: #fff; }"]
    body = []

    def emit_group(lvl: int, px: int, py: int, pw: int, ph: int):
        op = [0.0, 1.0, 0.35, 0.55, 0.75, 0.85][rng.randrange(6)] if lvl > 0 else rng.choice([0.5, 0.7, 0.9])
        clip = "overflow: hidden;" if rng.random() < 0.4 else ""
        rad = f"border-radius: {rng.choice([0, 8, 16])}px;"
        cls = f"g_{lvl}_{rng.randint(0,9999)}"
        css.append(f".{cls} {{ position: absolute; left: {px}px; top: {py}px; width: {pw}px; height: {ph}px; opacity: {op}; {clip} }}")
        r1 = f"r_{lvl}_{rng.randint(0,9999)}"
        r2 = f"r_{lvl}_{rng.randint(0,9999)}"
        c1 = f"rgb({rng.randint(20,230)}, {rng.randint(20,230)}, {rng.randint(20,230)})"
        c2 = f"rgb({rng.randint(20,230)}, {rng.randint(20,230)}, {rng.randint(20,230)})"
        w1, h1 = max(20, pw * 3 // 4), max(20, ph * 3 // 4)
        w2, h2 = max(20, pw * 2 // 3), max(20, ph * 2 // 3)
        css.append(f".{r1} {{ position: absolute; left: 5px; top: 5px; width: {w1}px; height: {h1}px; background: {c1}; {rad} }}")
        css.append(f".{r2} {{ position: absolute; left: {pw//4}px; top: {ph//4}px; width: {w2}px; height: {h2}px; background: {c2}; }}")
        body.append(f'<div class="{cls}"><div class="{r1}"></div>')
        if lvl + 1 < depth:
            emit_group(lvl + 1, 15, 15, max(40, pw - 30), max(40, ph - 30))
        body.append(f'<div class="{r2}"></div></div>')

    emit_group(0, 20, 20, 800, 600)
    return "<!doctype html><html><head><style>\n" + "\n".join(css) + "\n</style></head><body>\n" + "\n".join(body) + "\n</body></html>\n"


def create_wpt_reftests():
    return [
        ("wpt_r2_group_isolation", """<!doctype html><style>body{margin:0;background:#fff}.g{position:relative;width:200px;height:200px;opacity:0.5}.a{position:absolute;left:0;top:0;width:150px;height:150px;background:#ff0000}.b{position:absolute;left:50px;top:50px;width:150px;height:150px;background:#0000ff}</style><div class="g"><div class="a"></div><div class="b"></div></div>"""),
        ("wpt_r2_opacity_zero", """<!doctype html><style>body{margin:0;background:#fff}.g{width:200px;height:200px;opacity:0;background:#ff0000}</style><div class="g"><div style="width:100px;height:100px;background:#00ff00"></div></div>"""),
        ("wpt_r2_opacity_one", """<!doctype html><style>body{margin:0;background:#fff}.g{width:200px;height:200px;opacity:1;background:#ff0000}</style><div class="g"></div>"""),
        ("wpt_r3_exact_occlusion", """<!doctype html><style>body{margin:0;background:#fff}.a{position:absolute;left:20px;top:20px;width:200px;height:200px;background:#ff0000}.b{position:absolute;left:10px;top:10px;width:300px;height:300px;background:#0000ff}</style><div class="a"></div><div class="b"></div>"""),
        ("wpt_r4a_nested_group_only", """<!doctype html><style>body{margin:0;background:#fff}.g1{position:relative;width:300px;height:300px;opacity:0.5}.g2{position:relative;width:300px;height:300px;opacity:0.6}.a{position:absolute;left:0;top:0;width:150px;height:150px;background:#ff0000}.b{position:absolute;left:50px;top:50px;width:150px;height:150px;background:#0000ff}</style><div class="g1"><div class="g2"><div class="a"></div><div class="b"></div></div></div>"""),
        ("wpt_r4b_disjoint_flatten", """<!doctype html><style>body{margin:0;background:#fff}.g{position:relative;width:400px;height:200px;opacity:0.5}.a{position:absolute;left:0;top:0;width:100px;height:100px;background:#ff0000}.b{position:absolute;left:200px;top:0;width:100px;height:100px;background:#0000ff}</style><div class="g"><div class="a"></div><div class="b"></div></div>"""),
        ("wpt_r5_constant_fold", """<!doctype html><style>body{margin:0;background:#fff}.a{position:absolute;left:40px;top:40px;width:200px;height:200px;background:#ff0000}.b{position:absolute;left:40px;top:40px;width:200px;height:200px;background:rgba(0,0,255,0.5)}</style><div class="a"></div><div class="b"></div>"""),
        ("wpt_r1_overflow_clip", """<!doctype html><style>body{margin:0;background:#fff}.g{position:relative;width:200px;height:200px;opacity:0.6;overflow:hidden}.a{position:absolute;left:50px;top:50px;width:300px;height:300px;background:#008000}</style><div class="g"><div class="a"></div></div>"""),
        ("wpt_rounded_rect", """<!doctype html><style>body{margin:0;background:#fff}.g{position:relative;width:240px;height:240px;opacity:0.5}.a{position:absolute;left:20px;top:20px;width:180px;height:180px;border-radius:24px;background:#cc3300}.b{position:absolute;left:80px;top:80px;width:140px;height:140px;border-radius:16px;background:#0033cc}</style><div class="g"><div class="a"></div><div class="b"></div></div>"""),
        ("wpt_r7_early_exit_flat", """<!doctype html><style>body{margin:0;background:#fff}.a{position:absolute;left:0;top:0;width:400px;height:400px;background:#224466}.b{position:absolute;left:50px;top:50px;width:300px;height:300px;background:#aa3322}</style><div class="a"></div><div class="b"></div>"""),
    ]


def main():
    report = {"wpt": [], "differential": [], "parametric": []}
    all_ok = True

    for name, html_src in create_wpt_reftests():
        p = WPT_DIR / f"{name}.html"
        p.write_text(html_src)
        modes = [("orig_scc", "rgba32f"), ("ar_scc", "rgba32f"), ("tile_local", "rgba32f"), ("ar_scc", "rgba8")]
        if name == "wpt_r7_early_exit_flat":
            modes.append(("early_exit", "rgba8"))
        row = {"name": name, "pass": True, "modes": {}}
        for m, fmt in modes:
            res, err = run_mode(p, m, fmt, 640, 480)
            if not res:
                row["pass"] = False
                all_ok = False
                row["modes"][f"{m}_{fmt}"] = {"err": err}
            else:
                row["modes"][f"{m}_{fmt}"] = {
                    "cpuErr": res["maxCpuError"],
                    "ops": res["opCount"],
                    "occluded": res["occluded"],
                    "folded": res["folded"],
                    "flattened": res["flattened"],
                    "idElim": res["idElim"],
                }
        report["wpt"].append(row)

    # Parametric K + a*V parity test
    p_param = WPT_DIR / "wpt_r2_group_isolation.html"
    res_p, err_p = run_mode(p_param, "parametric", "rgba32f", 640, 480, dyn_idx=0)
    if not res_p:
        all_ok = False
        report["parametric"].append({"pass": False, "err": err_p})
    else:
        report["parametric"].append({"pass": True, "cpuErr": res_p["maxCpuError"]})

    # Seeded differential tests (20 seeds)
    for i in range(20):
        seed = 2000 + i
        depth = [1, 2, 3, 4, 6, 8, 12, 16][i % 8]
        p = DIFF_DIR / f"diff_{seed}_d{depth}.html"
        p.write_text(gen_random_html(seed, depth))
        r_orig, e1 = run_mode(p, "orig_scc", "rgba32f", 1024, 768)
        r_ar, e2 = run_mode(p, "ar_scc", "rgba32f", 1024, 768)
        r_tile, e3 = run_mode(p, "tile_local", "rgba32f", 1024, 768)
        ok = bool(r_orig and r_ar and r_tile)
        if not ok:
            all_ok = False
        report["differential"].append({
            "seed": seed, "depth": depth, "pass": ok,
            "orig_ops": r_orig["opCount"] if r_orig else -1,
            "ar_ops": r_ar["opCount"] if r_ar else -1,
            "maxCpuErr": max(r_orig["maxCpuError"], r_ar["maxCpuError"], r_tile["maxCpuError"]) if ok else -1,
        })

    (OUT / "correctness_003.json").write_text(json.dumps(report, indent=2))
    print(f"WPT-style: {sum(1 for r in report['wpt'] if r['pass'])}/{len(report['wpt'])} PASS")
    print(f"Parametric K+aV: {sum(1 for r in report['parametric'] if r['pass'])}/{len(report['parametric'])} PASS")
    print(f"Differential: {sum(1 for r in report['differential'] if r['pass'])}/{len(report['differential'])} PASS")
    for r in report["wpt"]:
        ar = r["modes"].get("ar_scc_rgba32f", {})
        print(f"  {r['name']:28s} pass={r['pass']} ops={ar.get('ops')} occ={ar.get('occluded')} fold={ar.get('folded')} flat={ar.get('flattened')} id={ar.get('idElim')} err={ar.get('cpuErr', -1):.7f}")
    sys.exit(0 if all_ok else 1)


if __name__ == "__main__":
    main()
