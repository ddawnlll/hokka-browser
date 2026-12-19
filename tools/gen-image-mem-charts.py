#!/usr/bin/env python3
# ============================================================================
# tools/gen-image-mem-charts.py — SVG charts for #126 evidence
# ============================================================================
#
# WHY
#   The issue requires readable charts from the measured baseline, not prose
#   claims. Charts are generated directly from summary.json and the
#   representative timeline, so every pixel is traceable to a run artifact.
#
# WHAT
#   Writes docs/evidence/issue-126/charts/:
#     - residency-by-fixture.svg
#     - hero-timeline.svg
#     - hero-decode-vs-display.svg
#
# WHERE
#   tests/judges/image_memory_judge.py ──writes──▶ summary.json + timelines/
#   This script ──reads──▶ the same files
#
# MONOGRAPH   [M:I8] [M:I1]
# ============================================================================
import json
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
EVIDENCE = ROOT / "docs" / "evidence" / "issue-126"
CHARTS = EVIDENCE / "charts"
CHARTS.mkdir(parents=True, exist_ok=True)

MIB = 1024.0 * 1024.0


def esc(text: str) -> str:
    return (str(text).replace("&", "&amp;").replace("<", "&lt;")
            .replace(">", "&gt;").replace('"', "&quot;"))


def svg_open(w: int, h: int, title: str, subtitle: str) -> list[str]:
    return [
        f'<svg xmlns="http://www.w3.org/2000/svg" width="{w}" height="{h}" viewBox="0 0 {w} {h}">',
        "<style>",
        '  text { font-family: -apple-system, BlinkMacSystemFont, "Segoe UI", Helvetica, Arial, sans-serif; }',
        "  .title { font-size: 17px; font-weight: 700; fill: #0f172a; }",
        "  .sub { font-size: 11.5px; fill: #475569; }",
        "  .axis { font-size: 11px; fill: #64748b; }",
        "  .lbl { font-size: 11.5px; fill: #1e293b; }",
        "  .val { font-size: 10.5px; fill: #334155; font-weight: 600; }",
        "</style>",
        f'<rect width="{w}" height="{h}" fill="#ffffff"/>',
        f'<text x="24" y="30" class="title">{esc(title)}</text>',
        f'<text x="24" y="50" class="sub">{esc(subtitle)}</text>',
    ]


def axis_y(x: int, y: int, h: int, max_val: float, unit: str,
           width: int = 1000, ticks: int = 5) -> list[str]:
    out = []
    for i in range(ticks + 1):
        val = max_val * i / ticks
        yy = y + h - h * i / ticks
        out.append(f'<line x1="{x}" y1="{yy:.1f}" x2="{x + width}" y2="{yy:.1f}" stroke="#e2e8f0"/>')
        out.append(f'<text x="{x - 8}" y="{yy + 4:.1f}" text-anchor="end" class="axis">{val:.0f}{esc(unit)}</text>')
    return out


def chart_residency(summary: dict) -> str:
    names = ["hero_png", "hero_png_dpr2", "hero_jpeg", "alpha", "sprite",
             "repeated", "offscreen_many", "scroll", "text_only"]
    names = [n for n in names if n in summary["aggregates"]]
    aggs = summary["aggregates"]
    resident = [aggs[n]["resident_bytes"]["p50"] / MIB for n in names]
    transient = [aggs[n]["inflight_peak_bytes"]["p50"] / MIB for n in names]
    rss = [aggs[n]["rss_steady_kib"]["p50"] / 1024.0 for n in names]
    max_val = max(max(resident, default=0), max(transient, default=0), max(rss, default=0), 1.0)
    max_val = ((int(max_val) // 10) + 1) * 10

    W, H = 1120, 560
    left, top, plot_w, plot_h = 64, 82, 980, 360
    out = svg_open(W, H, "Image memory by corpus fixture (p50 of 20 runs)",
                   "Retained RGBA vs peak transient decode buffer vs process RSS, MiB. "
                   f"Linux {summary['metadata'].get('host_machine','')}, "
                   f"SHA {summary['metadata'].get('git_short','')}.")
    out += axis_y(left, top, plot_h, max_val, " MiB", plot_w)
    group_w = plot_w / max(1, len(names))
    bar_w = group_w / 4.4
    colors = ["#2563eb", "#f59e0b", "#10b981"]
    labels = ["Retained RGBA", "Transient peak", "RSS steady"]
    for i, name in enumerate(names):
        gx = left + i * group_w + group_w * 0.08
        for j, vals in enumerate((resident, transient, rss)):
            v = vals[i]
            bh = plot_h * (v / max_val) if max_val else 0
            x = gx + j * (bar_w + 4)
            y = top + plot_h - bh
            out.append(f'<rect x="{x:.1f}" y="{y:.1f}" width="{bar_w:.1f}" height="{bh:.1f}" '
                       f'fill="{colors[j]}" rx="2"/>')
            if v >= 0.05:
                out.append(f'<text x="{x + bar_w/2:.1f}" y="{y - 4:.1f}" text-anchor="middle" '
                           f'class="val">{v:.1f}</text>')
        out.append(f'<text x="{gx + group_w*0.38:.1f}" y="{top + plot_h + 18}" text-anchor="middle" '
                   f'class="lbl">{esc(name)}</text>')
    out.append(f'<line x1="{left}" y1="{top + plot_h}" x2="{left + plot_w}" y2="{top + plot_h}" '
               'stroke="#94a3b8"/>')
    for j, label in enumerate(labels):
        lx = left + j * 190
        out.append(f'<rect x="{lx}" y="{H - 52}" width="12" height="12" fill="{colors[j]}" rx="2"/>')
        out.append(f'<text x="{lx + 18}" y="{H - 41}" class="lbl">{label}</text>')
    out.append(f'<text x="{left}" y="{H - 16}" class="axis">Decoded RGBA is retained for every offscreen image; '
               'text-only is the zero-work control.</text>')
    out.append("</svg>")
    return "\n".join(out)


def chart_timeline(summary: dict, timeline: dict) -> str:
    samples = timeline.get("samples", [])
    if not samples:
        return ""
    times = [s["t_ms"] for s in samples]
    owned = [s["owned_bytes"] / MIB for s in samples]
    rss = [s["rss_kib"] / 1024.0 for s in samples]
    max_t = max(times) if max(times) > 0 else 1.0
    max_y = max(max(owned), max(rss), 1.0)
    max_y = ((int(max_y) // 10) + 1) * 10

    W, H = 980, 470
    left, top, plot_w, plot_h = 64, 82, 860, 300
    out = svg_open(W, H, "Hero 4000x3000 decoded at original size: decode timeline",
                   f"Fixture {timeline.get('fixture','')} run 0, 2 ms samples. "
                   f"Decoded {timeline.get('image_stats',{}).get('resident_bytes',0)/MIB:.1f} MiB "
                   f"for a 400x300 CSS box.")
    out += axis_y(left, top, plot_h, max_y, " MiB", plot_w)
    # X axis ticks.
    for i in range(5):
        t = max_t * i / 4
        x = left + plot_w * i / 4
        out.append(f'<line x1="{x:.1f}" y1="{top}" x2="{x:.1f}" y2="{top + plot_h}" stroke="#f1f5f9"/>')
        out.append(f'<text x="{x:.1f}" y="{top + plot_h + 18}" text-anchor="middle" class="axis">{t:.1f} ms</text>')

    def polyline(vals, color):
        pts = []
        for t, v in zip(times, vals):
            x = left + plot_w * (t / max_t)
            y = top + plot_h - plot_h * (v / max_y)
            pts.append(f"{x:.1f},{y:.1f}")
        return f'<polyline fill="none" stroke="{color}" stroke-width="2.2" points="{" ".join(pts)}"/>'

    out.append(polyline(owned, "#2563eb"))
    out.append(polyline(rss, "#10b981"))
    for i, s in enumerate(samples):
        if s["phase"] != (samples[i - 1]["phase"] if i else None):
            x = left + plot_w * (s["t_ms"] / max_t)
            out.append(f'<line x1="{x:.1f}" y1="{top}" x2="{x:.1f}" y2="{top + plot_h}" '
                       'stroke="#cbd5e1" stroke-dasharray="3 3"/>')
            out.append(f'<text x="{x + 4:.1f}" y="{top - 8}" class="axis">{esc(s["phase"])}</text>')
    out.append(f'<rect x="{left}" y="{H - 52}" width="12" height="12" fill="#2563eb" rx="2"/>')
    out.append(f'<text x="{left + 18}" y="{H - 41}" class="lbl">Ledger owned bytes (resident + transient)</text>')
    out.append(f'<rect x="{left + 320}" y="{H - 52}" width="12" height="12" fill="#10b981" rx="2"/>')
    out.append(f'<text x="{left + 338}" y="{H - 41}" class="lbl">Process RSS</text>')
    out.append(f'<text x="{left}" y="{H - 16}" class="axis">'
               'The transient peak is as large as the retained image; both are counted once at peak.</text>')
    out.append("</svg>")
    return "\n".join(out)


def chart_waste(summary: dict) -> str:
    hero = summary["aggregates"].get("hero_png", {})
    decoded = hero.get("resident_bytes", {}).get("p50", 0) / MIB
    display1 = 400 * 300 * 4 / MIB
    display2 = 800 * 600 * 4 / MIB
    rows = [
        ("Decoded RGBA (baseline)", decoded, "#dc2626"),
        ("Display DPR 2 (800x600)", display2, "#f59e0b"),
        ("Display DPR 1 (400x300)", display1, "#10b981"),
    ]
    W, H = 860, 320
    left, top, plot_w = 250, 86, 540
    max_val = max(v for _, v, _ in rows)
    out = svg_open(W, H, "Hero decode waste: original-size RGBA vs display-size",
                   f"SHA {summary['metadata'].get('git_short','')}; p50 retained bytes. "
                   f"{decoded/display1:.0f}x the DPR 1 display buffer, {decoded/display2:.0f}x DPR 2.")
    for i, (label, val, color) in enumerate(rows):
        y = top + i * 64
        width = plot_w * (val / max_val) if max_val else 0
        out.append(f'<text x="{left - 12}" y="{y + 18}" text-anchor="end" class="lbl">{esc(label)}</text>')
        out.append(f'<rect x="{left}" y="{y}" width="{width:.1f}" height="26" fill="{color}" rx="3"/>')
        out.append(f'<text x="{left + width + 8:.1f}" y="{y + 19}" class="val">{val:.2f} MiB</text>')
    out.append(f'<text x="24" y="{H - 24}" class="axis">'
               'Target for #127 is the display-size buffer, not the 12 MP source.</text>')
    out.append("</svg>")
    return "\n".join(out)


def main() -> int:
    summary_path = EVIDENCE / "summary.json"
    if not summary_path.is_file():
        raise SystemExit("missing summary.json; run tests/judges/image_memory_judge.py")
    summary = json.loads(summary_path.read_text())
    (CHARTS / "residency-by-fixture.svg").write_text(chart_residency(summary))
    (CHARTS / "hero-decode-vs-display.svg").write_text(chart_waste(summary))
    hero_path = EVIDENCE / "timelines" / "hero_png.json"
    if hero_path.is_file():
        (CHARTS / "hero-timeline.svg").write_text(
            chart_timeline(summary, json.loads(hero_path.read_text())))
    print(f"charts: {CHARTS}")
    for p in sorted(CHARTS.glob("*.svg")):
        print(f"  {p.name} {p.stat().st_size} bytes")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
