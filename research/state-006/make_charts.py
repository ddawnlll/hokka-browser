#!/usr/bin/env python3
"""Experiment 006 charts (dependency-free SVG) from raw/ measurements."""
import json
from pathlib import Path

HERE = Path(__file__).resolve().parent
RAW = HERE / "raw"
OUT = HERE / "charts"


def svg(w, h, title, body):
    return (f'<svg xmlns="http://www.w3.org/2000/svg" width="{w}" height="{h}" '
            f'style="background:#fff;font-family:sans-serif">'
            f'<text x="10" y="22" font-size="15" font-weight="bold">{title}</text>{body}</svg>')


def bars(title, items, unit, fname, colors=("#3366cc", "#cc3333", "#33aa33", "#999999")):
    w, gap, bw, x0, ybase = 720, 130, 84, 30, 250
    mx = max(v for _, v in items) * 1.15 or 1
    parts = []
    for i, (label, val) in enumerate(items):
        bh = max(1.0, (val / mx) * 200)
        x = x0 + i * gap
        parts.append(f'<rect x="{x}" y="{ybase-bh:.0f}" width="{bw}" height="{bh:.0f}" fill="{colors[i % len(colors)]}"/>')
        parts.append(f'<text x="{x-14}" y="{ybase-bh-6:.0f}" font-size="12">{val:,.0f} {unit}</text>')
        parts.append(f'<text x="{x-14}" y="{ybase+18}" font-size="11">{label}</text>')
    parts.append(f'<line x1="10" y1="{ybase}" x2="{w-10}" y2="{ybase}" stroke="#333"/>')
    p = OUT / fname
    p.write_text(svg(w, 290, title, "".join(parts)))
    print("wrote", p)


def main():
    OUT.mkdir(exist_ok=True)
    base = json.loads((RAW / "baseline.json").read_text())
    pol = json.loads((RAW / "policy_summary.json").read_text())["summary"]

    lb = base["lifecycle_bench"]
    bars("Lifecycle bench (1 document, N simulated ledger tabs): logical vs physical",
         [(f"n={n} logical", lb[n]["active_ledger_bytes"] / 1048576) for n in ("1", "10", "50")] +
         [(f"n={n} physical", lb[n]["phys_active_kib"] / 1024) for n in ("1", "10", "50")],
         "MiB", "tabs_memory.svg")

    hp = base["heavy_peak_bytes"]
    bars("Peak physical footprint (/usr/bin/time -l, median of 5): same DOM, +/- JS heap",
         [("with 32MiB ArrayBuffer", hp["heavy_with_32MiB_ArrayBuffer+200k_objects"]["median"] / 1048576),
          ("no script", hp["heavy_same_DOM_no_script"]["median"] / 1048576)],
         "MiB", "js_heap_dominance.svg")

    bars("Policy regret vs exact offline optimum (synthetic, mean abs KiB-eq)",
         [(k, v["mean_abs_regret_kib"] or 0) for k, v in pol.items()],
         "KiB-eq", "policy_regret.svg")

    portal = base["fixtures"]["fixtures/wikipedia_portal.html"]["bench_median"]
    cats = [("DOM nodes x56", portal["dom_nodes"] * 56), ("Scene x76", portal["scene_items"] * 76),
            ("Semantic x32", portal["semantic_nodes"] * 32), ("Styles x88", portal["shared_styles"] * 88)]
    bars("Wikipedia portal fixture: Goose logical categories (bytes)", cats, "B",
         "portal_categories.svg")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
