#!/usr/bin/env python3
"""Randomized differential tests + pinned WPT-style CSS opacity/clipping reftests."""
import json
import random
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
RUNNER = ROOT / "hokka_scc" / "scc_runner"
METAL = ROOT / "hokka_scc" / "scc_exec.metal"
OUT = ROOT / "correctness" / "results"
WPT_DIR = ROOT / "fixtures" / "wpt"
DIFF_DIR = ROOT / "fixtures" / "diff"
OUT.mkdir(parents=True, exist_ok=True)
WPT_DIR.mkdir(parents=True, exist_ok=True)
DIFF_DIR.mkdir(parents=True, exist_ok=True)


def run_scc(html_path: Path, mode: str, w: int, h: int, ppm_path: Path):
    res = subprocess.run(
        [str(RUNNER), str(METAL), str(html_path), mode, str(w), str(h), "3", str(ppm_path)],
        capture_output=True, text=True
    )
    if res.returncode != 0:
        return None, res.stderr
    return json.loads(res.stdout), ""


def compare_ppm(p1: Path, p2: Path):
    b1 = p1.read_bytes()
    b2 = p2.read_bytes()
    # Skip P6 header (3 lines)
    def body(b):
        nl = 0
        for i, byte in enumerate(b):
            if byte == 10:
                nl += 1
                if nl == 3:
                    return b[i+1:]
        return b
    d1, d2 = body(b1), body(b2)
    assert len(d1) == len(d2), f"size mismatch {len(d1)} vs {len(d2)}"
    max_diff = 0
    mismatches = 0
    for a, b in zip(d1, d2):
        diff = abs(a - b)
        if diff > max_diff:
            max_diff = diff
        if diff > 1:
            mismatches += 1
    return max_diff, mismatches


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
    tests = []
    # 1. Group opacity != individual child opacity (WPT css-color/opacity-001 style)
    tests.append((
        "wpt_opacity_group_isolation",
        """<!doctype html><style>body{margin:0;background:#fff}.g{position:relative;width:200px;height:200px;opacity:0.5}.a{position:absolute;left:0;top:0;width:150px;height:150px;background:#ff0000}.b{position:absolute;left:50px;top:50px;width:150px;height:150px;background:#0000ff}</style><div class="g"><div class="a"></div><div class="b"></div></div>""",
        None,  # checked against CPU scalar oracle + fused==multipass
    ))
    # 2. opacity: 0 hides entire subtree
    tests.append((
        "wpt_opacity_zero",
        """<!doctype html><style>body{margin:0;background:#fff}.g{width:200px;height:200px;opacity:0;background:#ff0000}</style><div class="g"><div style="width:100px;height:100px;background:#00ff00"></div></div>""",
        """<!doctype html><style>body{margin:0;background:#fff}</style>""",
    ))
    # 3. opacity: 1 is identity (no group needed)
    tests.append((
        "wpt_opacity_one",
        """<!doctype html><style>body{margin:0;background:#fff}.g{width:200px;height:200px;opacity:1;background:#ff0000}</style><div class="g"></div>""",
        """<!doctype html><style>body{margin:0;background:#fff}.g{width:200px;height:200px;background:#ff0000}</style><div class="g"></div>""",
    ))
    # 4. Disjoint children inside opacity group (legal flattening)
    tests.append((
        "wpt_opacity_disjoint_flatten",
        """<!doctype html><style>body{margin:0;background:#fff}.g{position:relative;width:400px;height:200px;opacity:0.5}.a{position:absolute;left:0;top:0;width:100px;height:100px;background:#ff0000}.b{position:absolute;left:200px;top:0;width:100px;height:100px;background:#0000ff}</style><div class="g"><div class="a"></div><div class="b"></div></div>""",
        None,
    ))
    # 5. Overflow:hidden clip inside opacity group
    tests.append((
        "wpt_opacity_overflow_clip",
        """<!doctype html><style>body{margin:0;background:#fff}.g{position:relative;width:200px;height:200px;opacity:0.6;overflow:hidden}.a{position:absolute;left:50px;top:50px;width:300px;height:300px;background:#008000}</style><div class="g"><div class="a"></div></div>""",
        None,
    ))
    # 6. Rounded corners inside opacity group
    tests.append((
        "wpt_opacity_rounded_rect",
        """<!doctype html><style>body{margin:0;background:#fff}.g{position:relative;width:240px;height:240px;opacity:0.5}.a{position:absolute;left:20px;top:20px;width:180px;height:180px;border-radius:24px;background:#cc3300}.b{position:absolute;left:80px;top:80px;width:140px;height:140px;border-radius:16px;background:#0033cc}</style><div class="g"><div class="a"></div><div class="b"></div></div>""",
        None,
    ))
    # 7. Nested opacity groups (depth 4)
    tests.append((
        "wpt_opacity_nested_d4",
        gen_random_html(42, 4),
        None,
    ))
    # 8. Text inside opacity group (unsupported by pixel-local rect kernel -> fallback)
    tests.append((
        "wpt_opacity_text_fallback",
        """<!doctype html><style>body{margin:0;background:#fff}.g{width:300px;height:100px;opacity:0.5;background:#eeeeee;color:#111111;font-size:20px}</style><div class="g">Hello opacity</div>""",
        None,
    ))
    return tests


def main():
    report = {"wpt": [], "differential": []}
    all_ok = True

    # 1. WPT-style reftests
    for name, html_src, ref_src in create_wpt_reftests():
        t_path = WPT_DIR / f"{name}.html"
        t_path.write_text(html_src)
        f_ppm = OUT / f"{name}_fused.ppm"
        m_ppm = OUT / f"{name}_mp.ppm"
        f_res, f_err = run_scc(t_path, "fused", 640, 480, f_ppm)
        m_res, m_err = run_scc(t_path, "multipass", 640, 480, m_ppm)
        if not f_res or not m_res:
            all_ok = False
            report["wpt"].append({"name": name, "pass": False, "err": f_err or m_err})
            continue
        max_diff, mismatches = compare_ppm(f_ppm, m_ppm)
        ref_diff, ref_mis = (0, 0)
        if ref_src is not None:
            r_path = WPT_DIR / f"{name}_ref.html"
            r_path.write_text(ref_src)
            r_ppm = OUT / f"{name}_ref.ppm"
            r_res, _ = run_scc(r_path, "multipass", 640, 480, r_ppm)
            ref_diff, ref_mis = compare_ppm(f_ppm, r_ppm)
        ok = (mismatches == 0 and ref_mis == 0)
        if not ok:
            all_ok = False
        report["wpt"].append({
            "name": name, "pass": ok, "execMode_fused": f_res["execMode"],
            "groupCount": f_res["groupCount"], "flattenedCount": f_res["flattenedCount"],
            "maxCpuErr": max(f_res["maxCpuError"], m_res["maxCpuError"]),
            "fused_vs_mp_max_u8_diff": max_diff, "ref_max_u8_diff": ref_diff,
        })

    # 2. Seeded randomized differential tests (20 seeds, depths 1..16)
    for i in range(20):
        seed = 1000 + i
        depth = [1, 2, 3, 4, 6, 8, 12, 16][i % 8]
        p = DIFF_DIR / f"diff_{seed}_d{depth}.html"
        p.write_text(gen_random_html(seed, depth))
        f_ppm = OUT / f"diff_{seed}_fused.ppm"
        m_ppm = OUT / f"diff_{seed}_mp.ppm"
        f_res, f_err = run_scc(p, "fused", 1024, 768, f_ppm)
        m_res, m_err = run_scc(p, "multipass", 1024, 768, m_ppm)
        if not f_res or not m_res:
            all_ok = False
            report["differential"].append({"seed": seed, "depth": depth, "pass": False, "err": f_err or m_err})
            continue
        max_diff, mismatches = compare_ppm(f_ppm, m_ppm)
        ok = mismatches == 0
        if not ok:
            all_ok = False
        report["differential"].append({
            "seed": seed, "depth": depth, "pass": ok,
            "execMode_fused": f_res["execMode"],
            "maxCpuErr": max(f_res["maxCpuError"], m_res["maxCpuError"]),
            "fused_vs_mp_max_u8_diff": max_diff,
        })

    (OUT / "correctness_report.json").write_text(json.dumps(report, indent=2))
    print(f"WPT tests: {sum(1 for r in report['wpt'] if r['pass'])}/{len(report['wpt'])} PASS")
    print(f"Differential tests: {sum(1 for r in report['differential'] if r['pass'])}/{len(report['differential'])} PASS")
    for r in report["wpt"]:
        print(f"  WPT {r['name']:32s} pass={r['pass']} execMode={r.get('execMode_fused')} groups={r.get('groupCount')} flat={r.get('flattenedCount')} cpuErr={r.get('maxCpuErr', -1):.7f} diff={r.get('fused_vs_mp_max_u8_diff')}")
    sys.exit(0 if all_ok else 1)


if __name__ == "__main__":
    main()
