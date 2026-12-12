#!/usr/bin/env python3
"""Zero-dependency pure-SVG chart generator for Experiment 008 from raw JSON results.
Generates all 7 required evidence-backed charts into docs/research/rendering-008/charts/.
"""
import html
import json
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
REPO = ROOT.parent.parent
RES = ROOT / "benchmarks" / "results"
OUT = REPO / "docs" / "research" / "rendering-008" / "charts"
OUT.mkdir(parents=True, exist_ok=True)


def load(name: str):
    p = RES / name
    return json.loads(p.read_text()) if p.exists() else None


def esc(s) -> str:
    return html.escape(str(s))


def svg_wrap(w: int, h: int, title: str, subtitle: str, body: str) -> str:
    return f"""<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {w} {h}" width="{w}" height="{h}" font-family="-apple-system, BlinkMacSystemFont, 'Segoe UI', Roboto, sans-serif">
  <rect width="{w}" height="{h}" fill="#ffffff" rx="8"/>
  <rect x="0.5" y="0.5" width="{w-1}" height="{h-1}" fill="none" stroke="#e2e8f0" rx="8"/>
  <text x="28" y="34" font-size="17" font-weight="700" fill="#0f172a">{esc(title)}</text>
  <text x="28" y="54" font-size="12" fill="#475569">{esc(subtitle)}</text>
  {body}
</svg>
"""


def grouped_bar(title, subtitle, categories, series, unit="", w=960, h=430, y_max=None):
    # series: list of (name, color, [vals])
    pl, pr, pt, pb = 72, 28, 92, 92
    pw, ph = w - pl - pr, h - pt - pb
    all_v = [v for _, _, vs in series for v in vs if v is not None]
    ymax = y_max if y_max is not None else (max(all_v) * 1.15 if all_v else 1.0)
    if ymax <= 0:
        ymax = 1.0

    parts = []
    # Legend
    lx = pl
    for name, col, _ in series:
        parts.append(f'<rect x="{lx}" y="66" width="12" height="12" rx="2" fill="{col}"/>')
        parts.append(f'<text x="{lx+17}" y="76" font-size="11.5" fill="#334155">{esc(name)}</text>')
        lx += max(115, len(name) * 7 + 34)

    # Grid
    for i in range(6):
        yv = ymax * i / 5.0
        yy = pt + ph - (ph * i / 5.0)
        parts.append(f'<line x1="{pl}" y1="{yy:.1f}" x2="{pl+pw}" y2="{yy:.1f}" stroke="#e2e8f0" stroke-dasharray="3,3"/>')
        lbl = f"{yv:.1f}{unit}" if ymax < 20 else f"{yv:.0f}{unit}"
        parts.append(f'<text x="{pl-8}" y="{yy+4:.1f}" font-size="10.5" fill="#64748b" text-anchor="end">{esc(lbl)}</text>')

    parts.append(f'<line x1="{pl}" y1="{pt+ph}" x2="{pl+pw}" y2="{pt+ph}" stroke="#94a3b8"/>')
    n_cat = len(categories)
    n_ser = len(series)
    gw = pw / max(1, n_cat)
    bw = min(32.0, (gw * 0.76) / max(1, n_ser))

    for ci, cat in enumerate(categories):
        gx = pl + ci * gw + (gw - bw * n_ser) / 2.0
        for si, (_, col, vals) in enumerate(series):
            v = vals[ci] if ci < len(vals) and vals[ci] is not None else 0.0
            bh = min(ph, (v / ymax) * ph)
            bx = gx + si * bw
            by = pt + ph - bh
            parts.append(f'<rect x="{bx:.1f}" y="{by:.1f}" width="{max(2.0, bw-2):.1f}" height="{bh:.1f}" rx="2" fill="{col}"/>')
            if v > 0:
                vl = f"{v:.1f}" if v < 10 else f"{v:.0f}"
                parts.append(f'<text x="{bx + (bw-2)/2:.1f}" y="{max(pt+10, by-4):.1f}" font-size="9.5" fill="#1e293b" text-anchor="middle">{vl}</text>')
        cx = pl + ci * gw + gw / 2.0
        parts.append(f'<text x="{cx:.1f}" y="{pt+ph+16}" font-size="10.5" fill="#334155" text-anchor="end" transform="rotate(-26 {cx:.1f} {pt+ph+16})">{esc(cat)}</text>')

    return svg_wrap(w, h, title, subtitle, "\n  ".join(parts))


def chart_1_actual_vs_conservative():
    d = load("diff_test.json")
    if not d:
        return
    classes = [c for c in d["classes"] if c["name"] not in ("surface_loss", "int_scroll")]
    cats = [c["name"] for c in classes]
    actual = [c["actual_pct"] for c in classes]
    comp = [c["computed_pct"] for c in classes]
    svg = grouped_bar(
        "Actual vs Conservative Computed Damage (14,000 Bit-Exact Transitions)",
        "Zero byte mismatches (0/14,000), zero soundness violations; conservative D_hat always >= D(S, S')",
        cats,
        [("Actual Changed Pixels D(S,S') %", "#2563eb", actual),
         ("Computed Conservative Damage D_hat %", "#f59e0b", comp)],
        unit="%", w=980, h=450, y_max=100.0
    )
    (OUT / "actual_vs_conservative_damage.svg").write_text(svg)


def chart_2_coverage_vs_cost():
    d = load("econ_bench.json")
    if not d:
        return
    w, h = 960, 440
    pl, pr, pt, pb = 76, 36, 92, 66
    pw, ph = w - pl - pr, h - pt - pb
    sweep = d["coverage_sweep"]
    full_us = d["baseline_full"]["total_us"]
    ymax = max(max(x["total_us"] for x in sweep), full_us) * 1.12

    parts = []
    # Legend
    parts.append(f'<line x1="{pl}" y1="72" x2="{pl+22}" y2="72" stroke="#2563eb" stroke-width="2.5"/>')
    parts.append(f'<text x="{pl+28}" y="76" font-size="11.5" fill="#334155">Incremental Total (A + R + U) µs</text>')
    parts.append(f'<line x1="{pl+250}" y1="72" x2="{pl+272}" y2="72" stroke="#dc2626" stroke-width="2" stroke-dasharray="6,4"/>')
    parts.append(f'<text x="{pl+278}" y="76" font-size="11.5" fill="#334155">Full Repaint Baseline F ({full_us:.0f} µs)</text>')
    parts.append(f'<rect x="{pl+500}" y="66" width="12" height="12" fill="#dcfce7" stroke="#16a34a"/>')
    parts.append(f'<text x="{pl+518}" y="76" font-size="11.5" fill="#334155">Economically Profitable Zone (q &lt; 0.40)</text>')

    # Profitable shading
    x40 = pl + 0.40 * pw
    parts.append(f'<rect x="{pl}" y="{pt}" width="{x40-pl:.1f}" height="{ph}" fill="#dcfce7" opacity="0.45"/>')

    # Grid
    for i in range(6):
        yv = ymax * i / 5.0
        yy = pt + ph - (ph * i / 5.0)
        parts.append(f'<line x1="{pl}" y1="{yy:.1f}" x2="{pl+pw}" y2="{yy:.1f}" stroke="#e2e8f0" stroke-dasharray="3,3"/>')
        parts.append(f'<text x="{pl-8}" y="{yy+4:.1f}" font-size="10.5" fill="#64748b" text-anchor="end">{yv:.0f} µs</text>')
    for pct_i in range(0, 101, 10):
        xx = pl + (pct_i / 100.0) * pw
        parts.append(f'<line x1="{xx:.1f}" y1="{pt}" x2="{xx:.1f}" y2="{pt+ph}" stroke="#f1f5f9"/>')
        parts.append(f'<text x="{xx:.1f}" y="{pt+ph+18}" font-size="10.5" fill="#64748b" text-anchor="middle">{pct_i}%</text>')

    parts.append(f'<text x="{pl+pw/2:.1f}" y="{h-16}" font-size="12" fill="#334155" text-anchor="middle">Damage Coverage Fraction q = damaged_area / viewport_area</text>')

    # Full baseline line
    yf = pt + ph - (full_us / ymax) * ph
    parts.append(f'<line x1="{pl}" y1="{yf:.1f}" x2="{pl+pw}" y2="{yf:.1f}" stroke="#dc2626" stroke-width="2" stroke-dasharray="6,4"/>')

    # Polyline for incremental total
    pts = []
    for row in sweep:
        xx = pl + row["q"] * pw
        yy = pt + ph - (row["total_us"] / ymax) * ph
        pts.append(f"{xx:.1f},{yy:.1f}")
        parts.append(f'<circle cx="{xx:.1f}" cy="{yy:.1f}" r="4.2" fill="#2563eb"/>')
        if row["q"] in (0.01, 0.10, 0.20, 0.35, 0.50, 0.80, 1.00):
            parts.append(f'<text x="{xx:.1f}" y="{yy-9:.1f}" font-size="10" fill="#1e293b" text-anchor="middle">{row["total_us"]:.0f}µs ({row["speedup"]:.1f}×)</text>')
    parts.insert(len(parts) - len(sweep), f'<polyline fill="none" stroke="#2563eb" stroke-width="2.5" points="{" ".join(pts)}"/>')

    svg = svg_wrap(
        w, h,
        "Damage Coverage vs Rendering Cost (Wikipedia TR, 2880×1800 @2x)",
        f"Measured break-even q*={d['empirical_breakeven_q']:.2f} (warm A={d['baseline_full']['analysis_us']:.0f}µs); conservative fallback set at q=0.40",
        "\n  ".join(parts)
    )
    (OUT / "coverage_vs_cost.svg").write_text(svg)


def chart_3_metadata_overhead():
    d = load("rep_bench.json")
    if not d:
        return
    # Show overestimation & update cost across B_bbox, C_list_16, D_bitset_64px, D_bitset_32px
    ws = d["workloads"]
    cats = [w["name"] for w in ws]
    svg = grouped_bar(
        "Minimal Damage Representations — Damaged Area Fraction vs Exact Union (1440×900)",
        f"Metadata: B_bbox={d['metadata_bytes']['B_bbox']}B, C_list_16={d['metadata_bytes']['C_list_16']}B (selected), D_bit64={d['metadata_bytes']['D_bitset_64px']}B, D_bit32={d['metadata_bytes']['D_bitset_32px']}B (0 heap allocs)",
        cats,
        [("Exact Union %", "#0f172a", [w["exact_q"] * 100 for w in ws]),
         ("B: Single BBox %", "#dc2626", [w["B_bbox"]["q"] * 100 for w in ws]),
         ("C: 16-Rect List %", "#16a34a", [w["C_list_16"]["q"] * 100 for w in ws]),
         ("D: 64px Bitset %", "#7c3aed", [w["D_bitset_64px"]["q"] * 100 for w in ws])],
        unit="%", w=980, h=450, y_max=105.0
    )
    (OUT / "metadata_overhead.svg").write_text(svg)


def chart_4_repainted_pixels():
    d = load("real_web_008.json")
    if not d:
        return
    cats = [x["fixture"].replace(".html", "") for x in d]
    full_mpx = [(x["full"]["summary"].get("total_raster_px_med", 0) or 0) / 1e6 for x in d]
    dmg_mpx = [(x["damage"]["summary"].get("total_raster_px_med", 0) or 0) / 1e6 for x in d]
    svg = grouped_bar(
        "Total Repainted Pixels per Completed Trace — Full vs Damage (Live Hokka.app)",
        "Median across 7 independent runs per workload (Megapixels rasterized per 2.5s trace)",
        cats,
        [("Full Repaint (MPx)", "#94a3b8", full_mpx),
         ("Incremental Damage (MPx)", "#0284c7", dmg_mpx)],
        unit="M", w=1040, h=450
    )
    (OUT / "repainted_pixels_over_time.svg").write_text(svg)


def chart_5_memory_vs_perf():
    rw = load("real_web_008.json")
    br = load("browsers_008.json")
    w, h = 960, 440
    pl, pr, pt, pb = 78, 36, 92, 66
    pw, ph = w - pl - pr, h - pt - pb

    points = []
    if rw:
        for row in rw:
            if row["fixture"] in ("F01_wikipedia_tr.html", "F05_chat_app.html", "F09_sticky_nav.html", "F10_animated_opacity.html"):
                lbl = row["fixture"].split("_")[0]
                fp_f = row["full"]["summary"].get("peak_fp_mb_med") or 0
                lat_f = (row["full"]["summary"].get("trace_wall_p50_us_med") or 0) / 1000.0
                fp_d = row["damage"]["summary"].get("peak_fp_mb_med") or 0
                lat_d = (row["damage"]["summary"].get("trace_wall_p50_us_med") or 0) / 1000.0
                points.append((f"Hokka Full {lbl}", "#64748b", fp_f, lat_f))
                points.append((f"Hokka Dmg {lbl}", "#16a34a", fp_d, lat_d))
    if br:
        col_map = {"chrome": "#ea4335", "firefox": "#f97316", "safari": "#2563eb"}
        for row in br:
            if row.get("p50_ms_med") is not None and row.get("peak_fp_mb_med"):
                lbl = row["fixture"].split("_")[0]
                points.append((f"{row['browser'].title()} {lbl}", col_map.get(row["browser"], "#333"), row["peak_fp_mb_med"], row["p50_ms_med"]))

    if not points:
        return
    xmax = max(p[2] for p in points) * 1.15
    ymax = max(p[3] for p in points) * 1.18
    parts = []
    # Legend
    leg = [("Hokka Full", "#64748b"), ("Hokka Damage (+56 KiB meta)", "#16a34a"),
           ("Chrome", "#ea4335"), ("Firefox", "#f97316"), ("Safari", "#2563eb")]
    lx = pl
    for name, col in leg:
        parts.append(f'<circle cx="{lx+6}" cy="72" r="5" fill="{col}"/>')
        parts.append(f'<text x="{lx+16}" y="76" font-size="11.5" fill="#334155">{esc(name)}</text>')
        lx += max(95, len(name) * 7 + 30)

    for i in range(6):
        yv = ymax * i / 5.0
        yy = pt + ph - ph * i / 5.0
        parts.append(f'<line x1="{pl}" y1="{yy:.1f}" x2="{pl+pw}" y2="{yy:.1f}" stroke="#e2e8f0" stroke-dasharray="3,3"/>')
        parts.append(f'<text x="{pl-8}" y="{yy+4:.1f}" font-size="10.5" fill="#64748b" text-anchor="end">{yv:.1f} ms</text>')
    for i in range(6):
        xv = xmax * i / 5.0
        xx = pl + pw * i / 5.0
        parts.append(f'<line x1="{xx:.1f}" y1="{pt}" x2="{xx:.1f}" y2="{pt+ph}" stroke="#f1f5f9"/>')
        parts.append(f'<text x="{xx:.1f}" y="{pt+ph+18}" font-size="10.5" fill="#64748b" text-anchor="middle">{xv:.0f} MB</text>')

    parts.append(f'<text x="{pl+pw/2:.1f}" y="{h-16}" font-size="12" fill="#334155" text-anchor="middle">Peak Process-Tree phys_footprint (MiB) — Lower-Left is Better</text>')

    for name, col, x, y in points:
        xx = pl + (x / xmax) * pw
        yy = pt + ph - (y / ymax) * ph
        parts.append(f'<circle cx="{xx:.1f}" cy="{yy:.1f}" r="5.5" fill="{col}" opacity="0.88"/>')
        parts.append(f'<text x="{xx+7:.1f}" y="{yy+3:.1f}" font-size="9.5" fill="#1e293b">{esc(name)}</text>')

    svg = svg_wrap(
        w, h,
        "Memory Footprint vs Frame Latency (Hokka Full/Damage & Native Browsers)",
        "Note: Hokka is single-process preview (#19); Chrome/Firefox/Safari run full multi-process site isolation",
        "\n  ".join(parts)
    )
    (OUT / "memory_vs_performance.svg").write_text(svg)


def chart_6_energy():
    d = load("real_web_008.json")
    if not d:
        return
    cats = [x["fixture"].replace(".html", "") for x in d]
    full_e = [x["full"]["summary"].get("energy_mj_med") or 0 for x in d]
    dmg_e = [x["damage"]["summary"].get("energy_mj_med") or 0 for x in d]
    svg = grouped_bar(
        "Hardware Energy per Completed Trace (Apple M3 Pro proc_pid_rusage ri_energy_nj)",
        "Median millijoules (mJ) across 7 independent runs per workload — Full Repaint vs Incremental Damage",
        cats,
        [("Full Repaint (mJ)", "#ef4444", full_e),
         ("Incremental Damage (mJ)", "#10b981", dmg_e)],
        unit=" mJ", w=1040, h=450
    )
    (OUT / "energy_consumption.svg").write_text(svg)


def chart_7_ablation():
    d = load("ablation_008.json")
    if not d:
        return
    cases = ["low_damage_arscc", "full_damage_arscc"]
    labels = ["F10 Low-Damage Opacity (q≈2.3%)", "F15 Full-Damage Opacity (q≈85%)"]
    cfg_defs = [
        ("A: Full + No AR-SCC", "A_full_no_arscc", "#94a3b8"),
        ("B: Full + AR-SCC",    "B_full_arscc",    "#3b82f6"),
        ("C: Damage + No AR-SCC","C_dmg_no_arscc", "#f59e0b"),
        ("D: Damage + AR-SCC",  "D_dmg_arscc",     "#10b981"),
    ]
    series = []
    for title, key, col in cfg_defs:
        vals = []
        for c in cases:
            g = d.get(c, {}).get("configs", {}).get(key, {}).get("summary", {})
            # Use GPU exec p50 ms (dominant GPU cost) or wall p50 ms
            v = (g.get("trace_gpu_p50_us_med") or g.get("trace_wall_p50_us_med") or 0.0) / 1000.0
            vals.append(v)
        series.append((title, col, vals))

    svg = grouped_bar(
        "2×2 Ablation: Algebra of Pixels (AR-SCC) × Algebra of Damage (WebGPU Metal)",
        "Median GPU execution time (ms) across 7 independent runs on identical WebGPU Metal backend",
        labels, series, unit=" ms", w=920, h=430
    )
    (OUT / "arscc_damage_ablation.svg").write_text(svg)


def main():
    chart_1_actual_vs_conservative()
    chart_2_coverage_vs_cost()
    chart_3_metadata_overhead()
    chart_4_repainted_pixels()
    chart_5_memory_vs_perf()
    chart_6_energy()
    chart_7_ablation()
    svgs = sorted(OUT.glob("*.svg"))
    print(f"Generated {len(svgs)} SVG charts in {OUT}:")
    for p in svgs:
        print(" ", p.name)


if __name__ == "__main__":
    main()
