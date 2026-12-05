#!/usr/bin/env python3
# ============================================================================
# scripts/gen-charts.py — Generate crisp SVG charts from real benchmark JSON
# ============================================================================
#
# WHY
#   Renders reproducible, data-driven SVG charts for README.md directly from
#   build/browser-bench.json and build/wpt-report.json (no hand-drawn numbers).
#
# MONOGRAPH   [M:I8] [M:H0]
# ============================================================================
import json
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
CHARTS = ROOT / "docs" / "charts"
CHARTS.mkdir(parents=True, exist_ok=True)


def make_ram_chart(bench: dict) -> str:
    sites = bench["sites"]
    W, H = 860, 420
    left, right, top, bottom = 205, 40, 74, 58
    plot_w = W - left - right
    max_val = 1050.0  # MiB scale

    lines = [
        f'<svg xmlns="http://www.w3.org/2000/svg" width="{W}" height="{H}" viewBox="0 0 {W} {H}">',
        '<style>',
        '  text { font-family: -apple-system, BlinkMacSystemFont, "Segoe UI", Helvetica, Arial, sans-serif; }',
        '  .title { font-size: 17px; font-weight: 700; fill: #0f172a; }',
        '  .sub { font-size: 12px; fill: #475569; }',
        '  .lbl { font-size: 12.5px; font-weight: 600; fill: #1e293b; }',
        '  .val { font-size: 11px; font-weight: 600; fill: #334155; }',
        '  .axis { font-size: 11px; fill: #64748b; }',
        '</style>',
        f'<rect width="{W}" height="{H}" rx="10" fill="#faf9f5" stroke="#e2dfd7"/>',
        '<text x="24" y="32" class="title">Peak Process-Tree RAM Usage Across 5 Websites (Lower is Better)</text>',
        '<text x="24" y="51" class="sub">Total VmRSS (MiB) across main + all child processes · Linux x86_64 · 900×700 viewport</text>',
        # Legend
        '<rect x="570" y="20" width="12" height="12" rx="2" fill="#2563eb"/><text x="587" y="30" class="axis">Hokka v0.2.0</text>',
        '<rect x="670" y="20" width="12" height="12" rx="2" fill="#f97316"/><text x="687" y="30" class="axis">Firefox 153</text>',
        '<rect x="762" y="20" width="12" height="12" rx="2" fill="#64748b"/><text x="779" y="30" class="axis">Chromium 156</text>',
    ]

    # Grid lines
    for tick in [0, 200, 400, 600, 800, 1000]:
        gx = left + (tick / max_val) * plot_w
        lines.append(f'<line x1="{gx:.1f}" y1="{top}" x2="{gx:.1f}" y2="{H - bottom}" stroke="#e2e8f0" stroke-dasharray="3,3"/>')
        lines.append(f'<text x="{gx:.1f}" y="{H - bottom + 18}" text-anchor="middle" class="axis">{tick} MiB</text>')

    row_h = (H - top - bottom) / len(sites)
    for idx, s in enumerate(sites):
        ry = top + idx * row_h + 6
        lines.append(f'<text x="{left - 12}" y="{ry + 25}" text-anchor="end" class="lbl">{s["site"]}</text>')
        bars = [
            (s["hokka_rss_mib"], "#2563eb"),
            (s["firefox_rss_mib"], "#f97316"),
            (s["chrome_rss_mib"], "#64748b"),
        ]
        for bi, (val, col) in enumerate(bars):
            by = ry + bi * 14
            bw = max(3.0, (val / max_val) * plot_w)
            lines.append(f'<rect x="{left}" y="{by:.1f}" width="{bw:.1f}" height="11" rx="2" fill="{col}"/>')
            lines.append(f'<text x="{left + bw + 6:.1f}" y="{by + 9.5:.1f}" class="val">{val:.1f} MiB</text>')

    lines.append(f'<text x="24" y="{H - 12}" class="axis">Note: Hokka v0.2.0 is single-process with partial web platform coverage; Chrome &amp; Firefox are full multi-process browsers.</text>')
    lines.append('</svg>')
    return "\n".join(lines) + "\n"


def make_wpt_chart(wpt: dict) -> str:
    suites = [s for s in wpt["suites"] if s["total"] > 1]
    t = wpt["totals"]
    rows = [
        ("URL Standard (150)", 100*suites[0]["hokka"]/suites[0]["total"], 100*suites[0]["firefox"]/suites[0]["total"], 100*suites[0]["chrome"]/suites[0]["total"]),
        ("DOM Nodes (265)",    100*suites[1]["hokka"]/suites[1]["total"], 100*suites[1]["firefox"]/suites[1]["total"], 100*suites[1]["chrome"]/suites[1]["total"]),
        ("DOM Events (34)",    100*suites[2]["hokka"]/suites[2]["total"], 100*suites[2]["firefox"]/suites[2]["total"], 100*suites[2]["chrome"]/suites[2]["total"]),
        (f"Total Subset ({t['total']})", t["hokka_pct"], t["firefox_pct"], t["chrome_pct"]),
    ]

    W, H = 860, 360
    left, right, top, bottom = 185, 55, 74, 58
    plot_w = W - left - right

    lines = [
        f'<svg xmlns="http://www.w3.org/2000/svg" width="{W}" height="{H}" viewBox="0 0 {W} {H}">',
        '<style>',
        '  text { font-family: -apple-system, BlinkMacSystemFont, "Segoe UI", Helvetica, Arial, sans-serif; }',
        '  .title { font-size: 17px; font-weight: 700; fill: #0f172a; }',
        '  .sub { font-size: 12px; fill: #475569; }',
        '  .lbl { font-size: 12.5px; font-weight: 600; fill: #1e293b; }',
        '  .val { font-size: 11px; font-weight: 600; fill: #334155; }',
        '  .axis { font-size: 11px; fill: #64748b; }',
        '</style>',
        f'<rect width="{W}" height="{H}" rx="10" fill="#faf9f5" stroke="#e2dfd7"/>',
        f'<text x="24" y="32" class="title">Upstream WPT ({wpt["wpt_commit"]}) Pass Rate: Hokka vs Firefox 153 vs Chromium 156</text>',
        f'<text x="24" y="51" class="sub">450 upstream subtests · Hokka parity: {t["hokka_vs_chrome_pct"]}% of Chrome, {t["hokka_vs_firefox_pct"]}% of Firefox</text>',
        '<rect x="570" y="20" width="12" height="12" rx="2" fill="#2563eb"/><text x="587" y="30" class="axis">Hokka v0.2.0</text>',
        '<rect x="670" y="20" width="12" height="12" rx="2" fill="#f97316"/><text x="687" y="30" class="axis">Firefox 153</text>',
        '<rect x="762" y="20" width="12" height="12" rx="2" fill="#64748b"/><text x="779" y="30" class="axis">Chromium 156</text>',
    ]

    for tick in [0, 25, 50, 75, 100]:
        gx = left + (tick / 100.0) * plot_w
        lines.append(f'<line x1="{gx:.1f}" y1="{top}" x2="{gx:.1f}" y2="{H - bottom}" stroke="#e2e8f0" stroke-dasharray="3,3"/>')
        lines.append(f'<text x="{gx:.1f}" y="{H - bottom + 18}" text-anchor="middle" class="axis">{tick}%</text>')

    row_h = (H - top - bottom) / len(rows)
    for idx, (label, hp, fp, cp) in enumerate(rows):
        ry = top + idx * row_h + 6
        lines.append(f'<text x="{left - 12}" y="{ry + 25}" text-anchor="end" class="lbl">{label}</text>')
        for bi, (val, col) in enumerate([(hp, "#2563eb"), (fp, "#f97316"), (cp, "#64748b")]):
            by = ry + bi * 14
            bw = max(2.0, (val / 100.0) * plot_w) if val > 0 else 2.0
            lines.append(f'<rect x="{left}" y="{by:.1f}" width="{bw:.1f}" height="11" rx="2" fill="{col}"/>')
            lines.append(f'<text x="{left + bw + 6:.1f}" y="{by + 9.5:.1f}" class="val">{val:.1f}%</text>')

    lines.append(f'<text x="24" y="{H - 12}" class="axis">Honest baseline: upstream WPT dom/nodes &amp; dom/events require NodeList/DocumentFragment/CustomEvent APIs not yet implemented in v0.2.0.</text>')
    lines.append('</svg>')
    return "\n".join(lines) + "\n"


def main():
    bench = json.loads((ROOT / "build" / "browser-bench.json").read_text(encoding="utf-8"))
    wpt = json.loads((ROOT / "build" / "wpt-report.json").read_text(encoding="utf-8"))
    (CHARTS / "ram-comparison.svg").write_text(make_ram_chart(bench), encoding="utf-8")
    (CHARTS / "wpt-comparison.svg").write_text(make_wpt_chart(wpt), encoding="utf-8")
    print("Generated docs/charts/ram-comparison.svg and docs/charts/wpt-comparison.svg")


if __name__ == "__main__":
    main()
