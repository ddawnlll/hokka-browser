#!/usr/bin/env python3
# ============================================================================
# tools/gen-image-display-charts.py — SVG charts for #127 evidence
# ============================================================================
#
# WHY
#   #127 must show both the retained-byte drop and the visual delta, not only
#   assert them in prose.
#
# WHAT
#   Reads docs/evidence/issue-127/summary.json and the frozen #126 baseline,
#   writes charts under docs/evidence/issue-127/charts/.
#
# WHERE
#   tests/judges/image_display_decode_judge.py ──writes──▶ summary.json
#   This script ──reads──▶ summary.json + ../issue-126/summary.json
#
# MONOGRAPH   [M:I1] [M:I6]
# ============================================================================
import json
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
EVIDENCE = ROOT / "docs" / "evidence" / "issue-127"
CHARTS = EVIDENCE / "charts"
CHARTS.mkdir(parents=True, exist_ok=True)
MIB = 1024.0 * 1024.0


def esc(text):
    return (str(text).replace("&", "&amp;").replace("<", "&lt;")
            .replace(">", "&gt;").replace('"', "&quot;"))


def svg_open(w, h, title, subtitle):
    return [
        f'<svg xmlns="http://www.w3.org/2000/svg" width="{w}" height="{h}" viewBox="0 0 {w} {h}">',
        "<style>",
        ' text{font-family:-apple-system,BlinkMacSystemFont,"Segoe UI",Helvetica,Arial,sans-serif}',
        " .title{font-size:17px;font-weight:700;fill:#0f172a}",
        " .sub{font-size:11.5px;fill:#475569}",
        " .axis{font-size:11px;fill:#64748b}",
        " .val{font-size:10.5px;fill:#334155;font-weight:600}",
        "</style>",
        f'<rect width="{w}" height="{h}" fill="#ffffff"/>',
        f'<text x="24" y="30" class="title">{esc(title)}</text>',
        f'<text x="24" y="50" class="sub">{esc(subtitle)}</text>',
    ]


def y_axis(left, top, plot_w, plot_h, max_val, unit, ticks=5):
    out = []
    for i in range(ticks + 1):
        val = max_val * i / ticks
        y = top + plot_h - plot_h * i / ticks
        out.append(f'<line x1="{left}" y1="{y:.1f}" x2="{left+plot_w}" y2="{y:.1f}" stroke="#e2e8f0"/>')
        out.append(f'<text x="{left-8}" y="{y+4:.1f}" text-anchor="end" class="axis">{val:.0f}{esc(unit)}</text>')
    return out


def bar_chart(path, title, subtitle, groups, series, colors, unit=" MiB"):
    """groups: x labels; series: list of value lists aligned to groups."""
    max_val = max([v for s in series for v in s] + [1.0])
    max_val = ((int(max_val) // 5) + 1) * 5
    W, H = 1040, 520
    left, top, plot_w, plot_h = 70, 88, 900, 340
    out = svg_open(W, H, title, subtitle)
    out += y_axis(left, top, plot_w, plot_h, max_val, unit)
    group_w = plot_w / max(1, len(groups))
    bar_w = group_w / (len(series) + 1.6)
    for i, name in enumerate(groups):
        gx = left + i * group_w + group_w * 0.1
        for j, values in enumerate(series):
            v = values[i]
            bh = plot_h * v / max_val
            x = gx + j * (bar_w + 4)
            y = top + plot_h - bh
            out.append(f'<rect x="{x:.1f}" y="{y:.1f}" width="{bar_w:.1f}" height="{bh:.1f}" '
                       f'fill="{colors[j]}" rx="2"/>')
            if v >= 0.05:
                out.append(f'<text x="{x+bar_w/2:.1f}" y="{y-4:.1f}" text-anchor="middle" class="val">{v:.1f}</text>')
        out.append(f'<text x="{left+i*group_w+group_w/2:.1f}" y="{top+plot_h+22}" '
                   f'text-anchor="middle" class="axis">{esc(name)}</text>')
    lx = left
    for j, label in enumerate(["before / baseline", "after / display-sized", "visual p99"]):
        if j >= len(series):
            break
        out.append(f'<rect x="{lx}" y="{H-52}" width="14" height="14" fill="{colors[j]}" rx="2"/>')
        out.append(f'<text x="{lx+20}" y="{H-40}" class="axis">{esc(label)}</text>')
        lx += 190
    out.append("</svg>")
    path.write_text("\n".join(out) + "\n")
    return max_val


def main():
    summary = json.loads((EVIDENCE / "summary.json").read_text())
    baseline = summary.get("baseline") or {}
    aggs = summary["aggregates"]

    # 1. Hero DPR baseline vs sized residency and transient peak.
    groups = ["DPR 1", "DPR 2"]
    before_res = [baseline["resident_bytes"]["p50"] / MIB] * 2
    after_res = [aggs["hero_jpeg_1x"]["resident_bytes"]["p50"] / MIB,
                 aggs["hero_jpeg_2x"]["resident_bytes"]["p50"] / MIB]
    bar_chart(CHARTS / "hero-baseline-vs-sized.svg",
              "4000x3000 JPEG in a 400x300 CSS box",
              f"Resident RGBA before vs after display-sized decode. SHA {summary['candidate'][:7]}. "
              "Before is the same binary with --no-sized-decode.",
              groups, [before_res, after_res], ["#94a3b8", "#2563eb"])

    # 2. Transient decode peak is reported separately from retention.
    before_inf = [baseline["inflight_peak_bytes"]["p50"] / MIB] * 2
    after_inf = [aggs["hero_jpeg_1x"]["inflight_peak_bytes"]["p50"] / MIB,
                 aggs["hero_jpeg_2x"]["inflight_peak_bytes"]["p50"] / MIB]
    bar_chart(CHARTS / "hero-transient-peak.svg",
              "Transient decode peak, not just retained bytes",
              "Codec-scaled JPEG keeps the full-size RGBA buffer out of the normal path; "
              "PNG still needs a full decode before resampling.",
              groups, [before_inf, after_inf], ["#94a3b8", "#f59e0b"])

    # 3. Retained bytes across the corpus against the #126 baseline.
    old_path = ROOT / "docs" / "evidence" / "issue-126" / "summary.json"
    mapping = [("hero_jpeg_1x", "hero_jpeg"), ("hero_jpeg_2x", "hero_png_dpr2"),
               ("alpha", "alpha"), ("repeated", "repeated"),
               ("offscreen_many", "offscreen_many"), ("scroll", "scroll"),
               ("sprite", "sprite")]
    labels, before, after = [], [], []
    if old_path.is_file():
        old = json.loads(old_path.read_text())["aggregates"]
        for new_name, old_name in mapping:
            if new_name in aggs and old_name in old:
                labels.append(new_name.replace("hero_jpeg_1x", "hero 1x").replace("hero_jpeg_2x", "hero 2x"))
                before.append(old[old_name]["resident_bytes"]["p50"] / MIB)
                after.append(aggs[new_name]["resident_bytes"]["p50"] / MIB)
    if labels:
        bar_chart(CHARTS / "residency-by-fixture.svg",
                  "Retained decoded bytes by fixture",
                  "Before = #126 baseline; after = display-sized decode. Background sprites stay "
                  "intrinsic (no DOM box) and are left to #128/#129.",
                  labels, [before, after], ["#94a3b8", "#2563eb"])

    # 4. Visual deltas against frozen area-scaled references.
    vis_labels, means, p99s, maxes = [], [], [], []
    for name in ("hero_png_1x", "hero_png_2x", "hero_jpeg_1x", "hero_jpeg_2x"):
        if name in aggs and aggs[name].get("visual_mean"):
            vis_labels.append(name.replace("_", " "))
            means.append(aggs[name]["visual_mean"]["p50"])
            p99s.append(aggs[name]["visual_p99"]["p50"])
    if vis_labels:
        bar_chart(CHARTS / "visual-delta.svg",
                  "Visual delta vs frozen area-scaled references",
                  "Mean and p99 absolute channel delta (0-255). PNG is exact; JPEG stays "
                  "within codec/DCT rounding after 1/4 DCT scaling plus box resampling.",
                  vis_labels, [means, p99s], ["#10b981", "#f59e0b"], unit="")
    print("wrote", ", ".join(sorted(p.name for p in CHARTS.glob("*.svg"))))


if __name__ == "__main__":
    main()
