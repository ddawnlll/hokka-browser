#!/usr/bin/env python3
"""Generate SVG charts for Experiment 002 from raw JSON measurements."""
import json
import statistics
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
REPO = ROOT.parent.parent
CHARTS = REPO / "docs" / "research" / "rendering-002" / "charts"
CHARTS.mkdir(parents=True, exist_ok=True)


def bar_chart_svg(title: str, subtitle: str, labels: list[str], series: list[tuple[str, str, list[float]]], unit: str) -> str:
    w, h = 760, 380
    pad_l, pad_r, pad_t, pad_b = 70, 30, 68, 70
    cw, ch = w - pad_l - pad_r, h - pad_t - pad_b
    max_v = max(v for _, _, vals in series for v in vals) * 1.15 or 1.0
    n_groups = len(labels)
    n_series = len(series)
    group_w = cw / max(1, n_groups)
    bar_w = min(28.0, (group_w * 0.76) / max(1, n_series))

    parts = [
        f'<svg xmlns="http://www.w3.org/2000/svg" width="{w}" height="{h}" viewBox="0 0 {w} {h}" font-family="-apple-system, BlinkMacSystemFont, sans-serif">',
        f'<rect width="{w}" height="{h}" fill="#0f1117" rx="8"/>',
        f'<text x="{pad_l}" y="28" fill="#f0f4f8" font-size="16" font-weight="600">{title}</text>',
        f'<text x="{pad_l}" y="46" fill="#9aa5b1" font-size="11">{subtitle}</text>',
    ]
    # Legend
    lx = w - pad_r
    for name, color, _ in reversed(series):
        lx -= len(name) * 6.5 + 24
        parts.append(f'<rect x="{lx:.1f}" y="18" width="10" height="10" fill="{color}" rx="2"/>')
        parts.append(f'<text x="{lx+14:.1f}" y="27" fill="#cbd2d9" font-size="11">{name}</text>')

    # Gridlines
    for k in range(5):
        val = max_v * k / 4.0
        y = pad_t + ch - (val / max_v) * ch
        parts.append(f'<line x1="{pad_l}" y1="{y:.1f}" x2="{w-pad_r}" y2="{y:.1f}" stroke="#242936" stroke-width="1"/>')
        parts.append(f'<text x="{pad_l-8}" y="{y+4:.1f}" fill="#7b8794" font-size="10" text-anchor="end">{val:.2f}</text>')

    parts.append(f'<text x="16" y="{pad_t + ch/2:.1f}" fill="#9aa5b1" font-size="11" transform="rotate(-90 16 {pad_t + ch/2:.1f})" text-anchor="middle">{unit}</text>')

    for gi, lbl in enumerate(labels):
        gx = pad_l + gi * group_w + (group_w - n_series * bar_w) / 2.0
        for si, (_, color, vals) in enumerate(series):
            v = vals[gi]
            bh = (v / max_v) * ch
            bx = gx + si * bar_w
            by = pad_t + ch - bh
            parts.append(f'<rect x="{bx:.1f}" y="{by:.1f}" width="{bar_w-2:.1f}" height="{bh:.1f}" fill="{color}" rx="2"/>')
            parts.append(f'<text x="{bx + (bar_w-2)/2:.1f}" y="{by-4:.1f}" fill="#e4e7eb" font-size="9" text-anchor="middle">{v:.2f}</text>')
        parts.append(f'<text x="{pad_l + gi*group_w + group_w/2:.1f}" y="{h-pad_b+18}" fill="#cbd2d9" font-size="10" text-anchor="middle">{lbl}</text>')

    parts.append("</svg>")
    return "\n".join(parts)


def main():
    # 1. Precision sensitivity chart (1280x800 d=8 across RGBA8 / RGBA16F / RGBA32F)
    base = json.loads((ROOT / "baselines" / "results" / "baseline_runs.json").read_text())
    fmts = ["rgba8Unorm", "rgba16Float", "rgba32Float"]
    methods = [
        ("compute_multipass_tight", "#5c7cfa", "Compute Multipass (Tight)"),
        ("renderpass_multipass_opt", "#ff922b", "RenderPass Multipass (Opt)"),
        ("compute_fused", "#20c997", "Compute Fused (Pixel-Local)"),
        ("tile_local_renderpass", "#a9e34b", "TBDR Tile-Local RenderPass"),
    ]
    series_prec = []
    for m, col, title in methods:
        vals = [
            statistics.median(r["gpu_median_ms"] for r in base if r["width"] == 1280 and r["depth"] == 8 and r["format"] == f and r["storage"] == "private" and r["method"] == m)
            for f in fmts
        ]
        series_prec.append((title, col, vals))
    (CHARTS / "precision_sensitivity_1280x800.svg").write_text(
        bar_chart_svg("GPU Time by Pixel Format (1280x800, depth=8, Private)",
                      "Median of N=7 independent launches x 30 frames (Apple M3 Pro)",
                      fmts, series_prec, "GPU Time (ms)")
    )

    # 2. Hokka SCC End-to-End GPU Time & Physical Footprint Delta
    scc = json.loads((ROOT / "hokka_scc" / "results" / "scc_runs.json").read_text())
    wls = ["nested_d4_1280x800", "nested_d8_640x400", "nested_d8_2560x1600", "nested_d16_2560x1600", "wide_overlap_100_1280x800"]
    short_wls = ["d4 1280x800", "d8 640x400", "d8 2560x1600", "d16 2560x1600", "100-rect 1280x800"]
    s_gpu = []
    s_fp = []
    for m, col, lbl in [("multipass", "#ff922b", "SCC Fusion OFF (Multipass)"), ("fused", "#20c997", "SCC Fusion ON (Pixel-Local)")]:
        s_gpu.append((lbl, col, [statistics.median(r["gpu_median_ms"] for r in scc if r["workload"] == w and r["mode"] == m) for w in wls]))
        s_fp.append((lbl, col, [statistics.median(r["physFootprintDelta"] / (1024*1024) for r in scc if r["workload"] == w and r["mode"] == m) for w in wls]))
    (CHARTS / "scc_gpu_time.svg").write_text(
        bar_chart_svg("Hokka Spatial Compositing Compiler: Fusion ON vs OFF",
                      "Median GPU time (N=7 launches x 30 frames, RGBA32F Private)",
                      short_wls, s_gpu, "GPU Time (ms)")
    )
    (CHARTS / "scc_phys_footprint.svg").write_text(
        bar_chart_svg("Hokka SCC: Measured Physical Footprint Delta (task_vm_info)",
                      "Isolated process delta before/after allocation & execution (N=7 launches)",
                      short_wls, s_fp, "phys_footprint delta (MiB)")
    )

    # 3. Browser footprint chart (if available)
    br_path = ROOT / "browser" / "results" / "browser_runs.json"
    if br_path.exists():
        br = json.loads(br_path.read_text())
        bwls = ["c1_nested_opacity.html", "c2_scroll_opacity.html"]
        b_series = []
        for b, col, lbl in [("hokka", "#20c997", "Hokka.app (JS=1)"), ("safari", "#339af0", "Safari 26.1"), ("chrome", "#fcc419", "Chrome"), ("firefox", "#ff6b6b", "Firefox")]:
            b_series.append((lbl, col, [statistics.median(r["fp_mb"] for r in br if r["workload"] == w and r["browser"] == b) for w in bwls]))
        (CHARTS / "browser_footprint.svg").write_text(
            bar_chart_svg("4-Browser Process-Tree Footprint (Supported Common Subset)",
                          "Median footprint -j (N=7 rotated launches; Hokka single-process without site/GPU isolation)",
                          ["C1 Nested Opacity", "C2 Scroll Opacity"], b_series, "phys_footprint (MiB)")
        )
    print("Charts generated in", CHARTS)


if __name__ == "__main__":
    main()
