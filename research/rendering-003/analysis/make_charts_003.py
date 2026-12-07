#!/usr/bin/env python3
"""Generate SVG charts for Experiment 003 from preserved raw JSON data."""
import json
import statistics
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
REPO = ROOT.parent.parent
CHARTS = REPO / "docs" / "research" / "rendering-003" / "charts"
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
    lx = w - pad_r
    for name, color, _ in reversed(series):
        lx -= len(name) * 6.5 + 24
        parts.append(f'<rect x="{lx:.1f}" y="18" width="10" height="10" fill="{color}" rx="2"/>')
        parts.append(f'<text x="{lx+14:.1f}" y="27" fill="#cbd2d9" font-size="11">{name}</text>')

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
    b003 = json.loads((ROOT / "benchmarks" / "results" / "bench_003_runs.json").read_text())

    # 1. Original SCC vs AR-SCC across W02/W07/W12
    wls = ["W02_deep_d8_2560x1600", "W02_deep_d16_2560x1600", "W02_deep_d32_2560x1600", "W07_occlusion_100_1280x800", "W12_adversarial_100_1280x800"]
    lbls = ["d8 2K (R4a)", "d16 2K (R4a)", "d32 2K (tie)", "100-occ (R3+R5)", "100-adv (R3)"]
    s_cmp = []
    for m, col, name in [("orig_scc", "#ff922b", "Original SCC (Exp 002)"), ("ar_scc", "#20c997", "AR-SCC (Exp 003)")]:
        vals = [statistics.median(r["gpu_median_ms"] for r in b003 if r["workload"] == w and r["mode"] == m) for w in wls]
        s_cmp.append((name, col, vals))
    (CHARTS / "ar_scc_vs_orig_scc.svg").write_text(
        bar_chart_svg("Original SCC vs Algebraically Reduced SCC (AC Power)",
                      "Median GPU time (N=7 independent launches x 30 frames, RGBA32F)",
                      lbls, s_cmp, "GPU Time (ms)")
    )

    # 2. Browser chart if available
    br_path = ROOT / "browser" / "results" / "browser_runs.json"
    if br_path.exists():
        br = json.loads(br_path.read_text())
        bwls = ["c1_nested_opacity.html", "c2_scroll_opacity.html"]
        b_series = []
        for b, col, lbl in [("hokka", "#20c997", "Hokka.app (AR-SCC+JS=1)"), ("safari", "#339af0", "Safari 26.1"), ("chrome", "#fcc419", "Chrome"), ("firefox", "#ff6b6b", "Firefox")]:
            b_series.append((lbl, col, [statistics.median(r["fp_mb"] for r in br if r["workload"] == w and r["browser"] == b) for w in bwls]))
        (CHARTS / "browser_footprint_003.svg").write_text(
            bar_chart_svg("Track C: 4-Browser Process-Tree Footprint (AC Power)",
                          "Median footprint -j (N=7 rotated launches; Hokka single-process without site/GPU isolation)",
                          ["C1 Nested Opacity", "C2 Scroll Opacity"], b_series, "phys_footprint (MiB)")
        )
    print("Charts generated in", CHARTS)


if __name__ == "__main__":
    main()
