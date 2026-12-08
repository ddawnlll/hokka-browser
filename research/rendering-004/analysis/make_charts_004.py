#!/usr/bin/env python3
"""Zero-dependency pure-SVG chart generator for Experiment 004 from raw JSON data."""
import html
import json
import statistics
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
REPO = ROOT.parent.parent
BENCH_DIR = ROOT / "benchmarks" / "results"
BROW_DIR = ROOT / "browser" / "results"
OUT_DIR = REPO / "docs" / "research" / "rendering-004" / "charts"
OUT_DIR.mkdir(parents=True, exist_ok=True)


def load_json(path: Path):
    return json.loads(path.read_text()) if path.exists() else None


def med(vals):
    clean = [v for v in vals if v is not None]
    return statistics.median(clean) if clean else 0.0


def grouped_bar_svg(title: str, subtitle: str, labels: list[str],
                    series: list[tuple[str, str, list[float]]], unit: str,
                    ref_lines: list[tuple[float, str, str]] | None = None) -> str:
    w, h = 860, 420
    pad_l, pad_r, pad_t, pad_b = 76, 28, 76, 76
    cw, ch = w - pad_l - pad_r, h - pad_t - pad_b
    all_vals = [v for _, _, vals in series for v in vals] + ([r[0] for r in ref_lines] if ref_lines else [])
    min_v = min(0.0, min(all_vals) if all_vals else 0.0)
    max_v = max(1e-6, max(all_vals) if all_vals else 1.0) * 1.15
    span = max_v - min_v

    def y_of(val):
        return pad_t + ch - ((val - min_v) / span) * ch

    zero_y = y_of(0.0)
    parts = [
        f'<svg xmlns="http://www.w3.org/2000/svg" width="{w}" height="{h}" viewBox="0 0 {w} {h}" '
        f'style="background:#fff;font-family:-apple-system,Helvetica,Arial,sans-serif;">',
        f'<text x="{pad_l}" y="26" font-size="16" font-weight="700" fill="#111827">{html.escape(title)}</text>',
        f'<text x="{pad_l}" y="44" font-size="11" fill="#6b7280">{html.escape(subtitle)}</text>',
    ]
    # Legend
    lx = pad_l
    for name, color, _ in series:
        parts.append(f'<rect x="{lx}" y="54" width="11" height="11" rx="2" fill="{color}"/>')
        parts.append(f'<text x="{lx+15}" y="63" font-size="10.5" fill="#374151">{html.escape(name)}</text>')
        lx += 16 + len(name) * 6.5 + 14

    # Grid
    for i in range(5):
        val = min_v + span * i / 4.0
        yy = y_of(val)
        parts.append(f'<line x1="{pad_l}" y1="{yy:.1f}" x2="{w-pad_r}" y2="{yy:.1f}" stroke="#e5e7eb" stroke-width="1"/>')
        parts.append(f'<text x="{pad_l-8}" y="{yy+4:.1f}" text-anchor="end" font-size="10" fill="#6b7280">{val:.1f} {html.escape(unit)}</text>')

    parts.append(f'<line x1="{pad_l}" y1="{zero_y:.1f}" x2="{w-pad_r}" y2="{zero_y:.1f}" stroke="#374151" stroke-width="1.2"/>')

    # Reference lines
    if ref_lines:
        for rval, rlabel, rcol in ref_lines:
            ry = y_of(rval)
            parts.append(f'<line x1="{pad_l}" y1="{ry:.1f}" x2="{w-pad_r}" y2="{ry:.1f}" stroke="{rcol}" stroke-dasharray="5,4" stroke-width="1.2"/>')
            parts.append(f'<text x="{w-pad_r-4}" y="{ry-4:.1f}" text-anchor="end" font-size="9.5" fill="{rcol}">{html.escape(rlabel)}</text>')

    n_g = max(1, len(labels))
    n_s = max(1, len(series))
    gw = cw / n_g
    bw = min(30.0, (gw * 0.78) / n_s)
    for gi, lbl in enumerate(labels):
        gx = pad_l + gi * gw + (gw - bw * n_s) / 2.0
        for si, (_, color, vals) in enumerate(series):
            v = vals[gi] if gi < len(vals) else 0.0
            bx = gx + si * bw
            y_val = y_of(v)
            by = min(zero_y, y_val)
            bh = max(1.0, abs(zero_y - y_val))
            parts.append(f'<rect x="{bx:.1f}" y="{by:.1f}" width="{bw-2:.1f}" height="{bh:.1f}" rx="2" fill="{color}"/>')
            if n_g * n_s <= 20:
                ty = by - 3 if v >= 0 else by + bh + 10
                parts.append(f'<text x="{bx+(bw-2)/2:.1f}" y="{ty:.1f}" text-anchor="middle" font-size="8.5" fill="#374151">{v:.1f}</text>')
        cx = pad_l + (gi + 0.5) * gw
        parts.append(f'<text x="{cx:.1f}" y="{h-pad_b+18}" text-anchor="middle" font-size="10.5" fill="#1f2937">{html.escape(lbl)}</text>')

    parts.append("</svg>")
    return "\n".join(parts)


def line_chart_svg(title: str, subtitle: str, xlabel: str, ylabel: str,
                   series: list[tuple[str, str, list[tuple[float, float]]]],
                   annotate_points: list[tuple[str, list[str]]] | None = None) -> str:
    w, h = 860, 400
    pad_l, pad_r, pad_t, pad_b = 76, 30, 74, 58
    cw, ch = w - pad_l - pad_r, h - pad_t - pad_b
    xs = [x for _, _, pts in series for x, _ in pts]
    ys = [y for _, _, pts in series for _, y in pts]
    if not xs or not ys:
        return ""
    min_x, max_x = min(xs), max(xs)
    if max_x <= min_x:
        max_x = min_x + 1.0
    min_y, max_y = min(0.0, min(ys)), max(ys) * 1.15
    if max_y <= min_y:
        max_y = min_y + 1.0

    def sx(x):
        return pad_l + ((x - min_x) / (max_x - min_x)) * cw

    def sy(y):
        return pad_t + ch - ((y - min_y) / (max_y - min_y)) * ch

    parts = [
        f'<svg xmlns="http://www.w3.org/2000/svg" width="{w}" height="{h}" viewBox="0 0 {w} {h}" '
        f'style="background:#fff;font-family:-apple-system,Helvetica,Arial,sans-serif;">',
        f'<text x="{pad_l}" y="26" font-size="16" font-weight="700" fill="#111827">{html.escape(title)}</text>',
        f'<text x="{pad_l}" y="44" font-size="11" fill="#6b7280">{html.escape(subtitle)}</text>',
    ]
    lx = pad_l
    for name, color, _ in series:
        parts.append(f'<line x1="{lx}" y1="59" x2="{lx+16}" y2="59" stroke="{color}" stroke-width="2.5"/>')
        parts.append(f'<text x="{lx+20}" y="63" font-size="10.5" fill="#374151">{html.escape(name)}</text>')
        lx += 24 + len(name) * 6.5 + 14

    for i in range(5):
        yv = min_y + (max_y - min_y) * i / 4.0
        yy = sy(yv)
        parts.append(f'<line x1="{pad_l}" y1="{yy:.1f}" x2="{w-pad_r}" y2="{yy:.1f}" stroke="#e5e7eb" stroke-width="1"/>')
        parts.append(f'<text x="{pad_l-8}" y="{yy+4:.1f}" text-anchor="end" font-size="10" fill="#6b7280">{yv:.1f}</text>')
    for i in range(5):
        xv = min_x + (max_x - min_x) * i / 4.0
        xx = sx(xv)
        parts.append(f'<line x1="{xx:.1f}" y1="{pad_t}" x2="{xx:.1f}" y2="{h-pad_b}" stroke="#f3f4f6" stroke-width="1"/>')
        parts.append(f'<text x="{xx:.1f}" y="{h-pad_b+16}" text-anchor="middle" font-size="10" fill="#6b7280">{xv:.1f}</text>')

    parts.append(f'<text x="{pad_l + cw/2:.1f}" y="{h-14}" text-anchor="middle" font-size="11" fill="#374151">{html.escape(xlabel)}</text>')
    parts.append(f'<text x="18" y="{pad_t + ch/2:.1f}" text-anchor="middle" font-size="11" fill="#374151" transform="rotate(-90 18 {pad_t+ch/2:.1f})">{html.escape(ylabel)}</text>')

    ann_map = dict(annotate_points) if annotate_points else {}
    for name, color, pts in series:
        d = " ".join(f"{sx(x):.1f},{sy(y):.1f}" for x, y in pts)
        parts.append(f'<polyline fill="none" stroke="{color}" stroke-width="2.0" points="{d}"/>')
        if name in ann_map:
            for (x, y), tag in zip(pts, ann_map[name]):
                parts.append(f'<circle cx="{sx(x):.1f}" cy="{sy(y):.1f}" r="3.5" fill="{color}"/>')
                parts.append(f'<text x="{sx(x)+5:.1f}" y="{sy(y)-4:.1f}" font-size="8.5" fill="{color}">{html.escape(tag)}</text>')

    parts.append("</svg>")
    return "\n".join(parts)


def main():
    p3 = load_json(BENCH_DIR / "phase3_cpu_overhead.json")
    stab = load_json(BENCH_DIR / "phase4_60s_stability.json")
    p8 = load_json(BENCH_DIR / "phase8_pareto.json")
    census = load_json(BENCH_DIR / "opportunity_census.json")
    cb = load_json(BROW_DIR / "cross_browser_004.json")

    if p3:
        # 1. CPU/GPU critical-path breakdown on W05
        sub = [r for r in p3 if r["workload"] == "W05_occluded_revealed.html"] or p3
        modes = ["gpu_raw", "gpu_scc", "gpu_arscc", "gpu_arscc_cached"]
        mlbls = ["A: Raw GPU", "B: Orig SCC", "C: AR-SCC", "D: AR-SCC Cached"]
        svg1 = grouped_bar_svg(
            "CPU/Host Critical-Path Breakdown (W05 Occluded, Median µs)",
            "CPU thread compile, upload, encode, submit, and present measured separately from async GPU execution",
            mlbls,
            [
                ("Compile CPU", "#2563eb", [med([r["trace_agg"].get("med_compile_cpu_us") for r in sub if r["mode"] == m]) for m in modes]),
                ("Upload", "#0ea5e9", [med([r["trace_agg"].get("med_upload_us") for r in sub if r["mode"] == m]) for m in modes]),
                ("Encode", "#10b981", [med([r["trace_agg"].get("med_encode_us") for r in sub if r["mode"] == m]) for m in modes]),
                ("Submit+Present", "#f59e0b", [med([(r["trace_agg"].get("med_submit_us") or 0) + (r["trace_agg"].get("med_present_us") or 0) for r in sub if r["mode"] == m]) for m in modes]),
            ],
            "µs",
        )
        (OUT_DIR / "cpu_gpu_critical_path.svg").write_text(svg1)

        # 2. Frame-time distribution (p95 across workloads & configs)
        wls = sorted({r["workload"] for r in p3})
        wl_lbls = [w.split("_")[0] + " " + w.split("_")[1] for w in wls]
        svg2 = grouped_bar_svg(
            "p95 Active-Scroll Frame Latency Across Controlled Hokka Configurations (N=7)",
            "Same live Hokka.app WebGPU/Metal window; CoreGraphics included as separate product baseline",
            wl_lbls,
            [
                ("CG Baseline", "#475569", [med([r["summary"].get("p95") for r in p3 if r["workload"] == w and r["mode"] == "cg"]) for w in wls]),
                ("A: Raw GPU", "#ef4444", [med([r["summary"].get("p95") for r in p3 if r["workload"] == w and r["mode"] == "gpu_raw"]) for w in wls]),
                ("B: Orig SCC", "#f59e0b", [med([r["summary"].get("p95") for r in p3 if r["workload"] == w and r["mode"] == "gpu_scc"]) for w in wls]),
                ("C: AR-SCC", "#10b981", [med([r["summary"].get("p95") for r in p3 if r["workload"] == w and r["mode"] == "gpu_arscc"]) for w in wls]),
                ("D: Cached", "#6366f1", [med([r["summary"].get("p95") for r in p3 if r["workload"] == w and r["mode"] == "gpu_arscc_cached"]) for w in wls]),
            ],
            "ms",
            ref_lines=[(8.33, "120 Hz (8.33 ms)", "#dc2626"), (16.67, "60 Hz (16.67 ms)", "#9333ea")],
        )
        (OUT_DIR / "frame_time_distribution.svg").write_text(svg2)

        # 5. Compiler CPU overhead vs net p95 latency delta
        svg5 = grouped_bar_svg(
            "AR-SCC Compile CPU Overhead vs Net p95 Latency Delta (A − C)",
            "Positive latency delta = AR-SCC beats Raw GPU; compare µs compile cost vs µs net frame savings",
            [w.split("_")[0] for w in wls],
            [
                ("C Compile CPU", "#2563eb", [med([r["trace_agg"].get("med_compile_cpu_us") for r in p3 if r["workload"] == w and r["mode"] == "gpu_arscc"]) for w in wls]),
                ("D Compile CPU", "#8b5cf6", [med([r["trace_agg"].get("med_compile_cpu_us") for r in p3 if r["workload"] == w and r["mode"] == "gpu_arscc_cached"]) for w in wls]),
                ("Net p95 Saved (A-C)", "#10b981", [
                    (med([r["summary"].get("p95") for r in p3 if r["workload"] == w and r["mode"] == "gpu_raw"]) -
                     med([r["summary"].get("p95") for r in p3 if r["workload"] == w and r["mode"] == "gpu_arscc"])) * 1000.0
                    for w in wls
                ]),
            ],
            "µs",
        )
        (OUT_DIR / "compiler_vs_gpu_savings.svg").write_text(svg5)

    if stab:
        colors = ["#10b981", "#6366f1", "#475569"]
        s_pos, s_fp = [], []
        for idx, run in enumerate(stab):
            samples = run.get("scroll_samples", [])
            if not samples:
                continue
            lbl = f"{run['workload'].split('_')[0]} ({run['mode']})"
            s_pos.append((lbl, colors[idx % len(colors)], [(s.get("t", 0.0), s.get("scrollY", 0.0)) for s in samples]))
            s_fp.append((lbl, colors[idx % len(colors)], [(s.get("t", 0.0), s.get("fp", 0.0)) for s in samples]))
        (OUT_DIR / "scroll_position_vs_time.svg").write_text(
            line_chart_svg("60-Second Active Scroll Position vs Time", "Deterministic 120 Hz scroll trajectory across eligible and CG-fallback workloads", "Time (s)", "Scroll Y (px)", s_pos)
        )
        (OUT_DIR / "footprint_vs_time.svg").write_text(
            line_chart_svg("60-Second Active Scroll Physical Footprint vs Time", "Process physical footprint stability during continuous scroll", "Time (s)", "Physical Footprint (MiB)", s_fp)
        )

    if p8:
        wls = sorted({r["workload"] for r in p8})
        budgets = sorted({r["budget_kb"] for r in p8})
        colors = ["#10b981", "#2563eb", "#ef4444"]
        s_par, anns = [], []
        for idx, w in enumerate(wls):
            pts, tags = [], []
            for b in budgets:
                sub = [r for r in p8 if r["workload"] == w and r["budget_kb"] == b]
                pts.append((med([r["summary"].get("peak_fp") for r in sub]), med([r["summary"].get("p95") for r in sub])))
                tags.append(f"{b}K")
            lbl = w.split("_")[0] + "_" + w.split("_")[1]
            s_par.append((lbl, colors[idx % len(colors)], pts))
            anns.append((lbl, tags))
        (OUT_DIR / "memory_latency_pareto.svg").write_text(
            line_chart_svg("Memory vs Frame-Latency Pareto Frontier (Cache Budget 0–512 KiB)", "Bounded spatial band cache sweep (I1/I3/I5/I9)", "Peak Physical Footprint (MiB)", "p95 Frame Latency (ms)", s_par, anns)
        )

    if census:
        lbls = [r["file"].replace(".html", "").split("_")[0] for r in census]
        tot = [max(1, r["total_items"]) for r in census]
        alg = [100.0 * (r["avg_id_elim"] + r["avg_occluded"] + r["avg_flattened"] + r["avg_folded"]) / t for r, t in zip(census, tot)]
        txt = [100.0 * r["texts"] / t for r, t in zip(census, tot)]
        (OUT_DIR / "optimization_opportunities.svg").write_text(
            grouped_bar_svg(
                "Real-Web Optimization Opportunity vs Text Fallback Rate (W01–W13 + welcome)",
                "Percentage of Scene IR ops reduced algebraically (R2–R5) vs unsupported text ops triggering CG fallback",
                lbls,
                [("Algebraic Reductions (R2–R5)", "#10b981", alg), ("Unsupported Text Ops", "#ef4444", txt)],
                "%",
            )
        )

    if cb:
        wls = sorted({r["workload"] for r in cb})
        wl_lbls = [w.split("_")[0] + " " + w.split("_")[1] for w in wls]
        browsers = [("Safari", "safari", "#0ea5e9"), ("Chrome", "chrome", "#f59e0b"), ("Firefox", "firefox", "#ef4444"), ("Hokka.app", "hokka", "#10b981")]
        (OUT_DIR / "cross_browser_latency.svg").write_text(
            grouped_bar_svg(
                "Cross-Browser Active Scroll p95 Frame Latency (Gate-Passed Runs, N=7)",
                "Safari/Chrome/Firefox via programmatic rAF scrollTo; Hokka.app via native 120 Hz scroll-bench",
                wl_lbls,
                [(nm, col, [med([r.get("p95_ms") for r in cb if r["workload"] == w and r["browser"] == b and r.get("gate_pass")]) for w in wls]) for nm, b, col in browsers],
                "ms",
                ref_lines=[(8.33, "120 Hz (8.33 ms)", "#dc2626"), (16.67, "60 Hz (16.67 ms)", "#9333ea")],
            )
        )
        (OUT_DIR / "cross_browser_footprint.svg").write_text(
            grouped_bar_svg(
                "Cross-Browser Active Scroll Peak Physical Footprint (Full Process Tree, N=7)",
                "Includes WebKit/Chrome/Firefox child processes; Hokka.app is single-process preview (#19)",
                wl_lbls,
                [(nm, col, [med([r.get("peak_fp_mb") for r in cb if r["workload"] == w and r["browser"] == b and r.get("gate_pass")]) for w in wls]) for nm, b, col in browsers],
                "MiB",
            )
        )

    print(f"Generated SVG charts in {OUT_DIR}: {[p.name for p in sorted(OUT_DIR.glob('*.svg'))]}")


if __name__ == "__main__":
    main()
