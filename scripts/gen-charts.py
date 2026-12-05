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
    sm = bench["summary"]
    W, H = 880, 440
    left, right, top, bottom = 205, 85, 76, 62
    plot_w = W - left - right
    max_val = 450.0  # MiB PSS scale

    lines = [
        f'<svg xmlns="http://www.w3.org/2000/svg" width="{W}" height="{H}" viewBox="0 0 {W} {H}">',
        '<style>',
        '  text { font-family: -apple-system, BlinkMacSystemFont, "Segoe UI", Helvetica, Arial, sans-serif; }',
        '  .title { font-size: 16.5px; font-weight: 700; fill: #0f172a; }',
        '  .sub { font-size: 11.5px; fill: #475569; }',
        '  .lbl { font-size: 12.5px; font-weight: 600; fill: #1e293b; }',
        '  .val { font-size: 11px; font-weight: 600; fill: #334155; }',
        '  .axis { font-size: 11px; fill: #64748b; }',
        '</style>',
        f'<rect width="{W}" height="{H}" rx="10" fill="#faf9f5" stroke="#e2dfd7"/>',
        '<text x="24" y="32" class="title">Peak Process-Tree PSS Memory Across 5 Websites (Lower is Better)</text>',
        f'<text x="24" y="51" class="sub">Proportional Set Size (/proc/&lt;pid&gt;/smaps_rollup) · Avg PSS: Hokka {sm["hokka_avg_pss_mib"]} MiB vs Firefox {sm["firefox_avg_pss_mib"]} MiB ({sm["ratio_vs_firefox_pss"]}×) vs Chrome {sm["chrome_avg_pss_mib"]} MiB ({sm["ratio_vs_chrome_pss"]}×)</text>',
        '<rect x="590" y="19" width="12" height="12" rx="2" fill="#2563eb"/><text x="607" y="29" class="axis">Hokka v0.3.0</text>',
        '<rect x="690" y="19" width="12" height="12" rx="2" fill="#f97316"/><text x="707" y="29" class="axis">Firefox 153</text>',
        '<rect x="782" y="19" width="12" height="12" rx="2" fill="#64748b"/><text x="799" y="29" class="axis">Chromium 156</text>',
    ]

    for tick in [0, 100, 200, 300, 400]:
        gx = left + (tick / max_val) * plot_w
        lines.append(f'<line x1="{gx:.1f}" y1="{top}" x2="{gx:.1f}" y2="{H - bottom}" stroke="#e2e8f0" stroke-dasharray="3,3"/>')
        lines.append(f'<text x="{gx:.1f}" y="{H - bottom + 18}" text-anchor="middle" class="axis">{tick} MiB</text>')

    row_h = (H - top - bottom) / len(sites)
    for idx, s in enumerate(sites):
        ry = top + idx * row_h + 6
        lines.append(f'<text x="{left - 12}" y="{ry + 25}" text-anchor="end" class="lbl">{s["site"]}</text>')
        bars = [
            (s["hokka_pss_mib"], "#2563eb", f'{s["hokka_pss_mib"]:.1f} MiB (RSS {s["hokka_mib"]:.1f})'),
            (s["firefox_pss_mib"], "#f97316", f'{s["firefox_pss_mib"]:.1f} MiB'),
            (s["chrome_pss_mib"], "#64748b", f'{s["chrome_pss_mib"]:.1f} MiB'),
        ]
        for bi, (val, col, txt) in enumerate(bars):
            by = ry + bi * 14
            bw = max(3.0, (val / max_val) * plot_w)
            lines.append(f'<rect x="{left}" y="{by:.1f}" width="{bw:.1f}" height="11" rx="2" fill="{col}"/>')
            lines.append(f'<text x="{left + bw + 6:.1f}" y="{by + 9.5:.1f}" class="val">{txt}</text>')

    lines.append(f'<text x="24" y="{H - 14}" class="axis">PSS avoids double-counting shared libraries across Chrome/Firefox child processes. Avg RSS: Hokka {sm["hokka_avg_mib"]} vs Firefox {sm["firefox_avg_mib"]} vs Chrome {sm["chrome_avg_mib"]} MiB.</text>')
    lines.append('</svg>')
    return "\n".join(lines) + "\n"


def make_wpt_chart(wpt: dict) -> str:
    suites = wpt["suites"]
    t = wpt["totals"]
    labels = [
        ("URL Standard (915)", suites[0]),
        ("DOM Nodes (1,897)", suites[1]),
        ("DOM Events (79)", suites[2]),
        ("Encoding (123)", suites[3]),
        ("WASM JS API (75)", suites[4]),
    ]
    rows = []
    for lbl, s in labels:
        rows.append((
            lbl,
            100.0 * s["hokka"] / max(s["total"], 1),
            100.0 * s["firefox"] / max(s["total"], 1),
            100.0 * s["chrome"] / max(s["total"], 1),
        ))
    rows.append((f"Total ({t['total']:,})", t["hokka_pct"], t["firefox_pct"], t["chrome_pct"]))

    W, H = 880, 440
    left, right, top, bottom = 185, 60, 76, 58
    plot_w = W - left - right

    lines = [
        f'<svg xmlns="http://www.w3.org/2000/svg" width="{W}" height="{H}" viewBox="0 0 {W} {H}">',
        '<style>',
        '  text { font-family: -apple-system, BlinkMacSystemFont, "Segoe UI", Helvetica, Arial, sans-serif; }',
        '  .title { font-size: 16.5px; font-weight: 700; fill: #0f172a; }',
        '  .sub { font-size: 11.5px; fill: #475569; }',
        '  .lbl { font-size: 12.5px; font-weight: 600; fill: #1e293b; }',
        '  .val { font-size: 11px; font-weight: 600; fill: #334155; }',
        '  .axis { font-size: 11px; fill: #64748b; }',
        '</style>',
        f'<rect width="{W}" height="{H}" rx="10" fill="#faf9f5" stroke="#e2dfd7"/>',
        f'<text x="24" y="32" class="title">Genuine Upstream WPT ({wpt["wpt_commit"]}) Conformance: Hokka v0.3.0 vs Firefox vs Chrome</text>',
        f'<text x="24" y="51" class="sub">Unmodified /resources/testharness.js · {t["total"]:,} subtests · Matched-subtest parity: {t["matched_vs_chrome_pct"]}% vs Chrome, {t["matched_vs_firefox_pct"]}% vs Firefox</text>',
        '<rect x="590" y="19" width="12" height="12" rx="2" fill="#2563eb"/><text x="607" y="29" class="axis">Hokka v0.3.0</text>',
        '<rect x="690" y="19" width="12" height="12" rx="2" fill="#f97316"/><text x="707" y="29" class="axis">Firefox 153</text>',
        '<rect x="782" y="19" width="12" height="12" rx="2" fill="#64748b"/><text x="799" y="29" class="axis">Chromium 156</text>',
    ]

    for tick in [0, 25, 50, 75, 100]:
        gx = left + (tick / 100.0) * plot_w
        lines.append(f'<line x1="{gx:.1f}" y1="{top}" x2="{gx:.1f}" y2="{H - bottom}" stroke="#e2e8f0" stroke-dasharray="3,3"/>')
        lines.append(f'<text x="{gx:.1f}" y="{H - bottom + 18}" text-anchor="middle" class="axis">{tick}%</text>')

    row_h = (H - top - bottom) / len(rows)
    for idx, (label, hp, fp, cp) in enumerate(rows):
        ry = top + idx * row_h + 4
        lines.append(f'<text x="{left - 12}" y="{ry + 24}" text-anchor="end" class="lbl">{label}</text>')
        for bi, (val, col) in enumerate([(hp, "#2563eb"), (fp, "#f97316"), (cp, "#64748b")]):
            by = ry + bi * 13
            bw = max(2.0, (val / 100.0) * plot_w) if val > 0 else 2.0
            lines.append(f'<rect x="{left}" y="{by:.1f}" width="{bw:.1f}" height="10" rx="2" fill="{col}"/>')
            lines.append(f'<text x="{left + bw + 6:.1f}" y="{by + 9.0:.1f}" class="val">{val:.1f}%</text>')

    lines.append(f'<text x="24" y="{H - 12}" class="axis">Pinned manifest (judges/wpt_manifest.json): 915 URL vectors + 24 dom/nodes + 15 dom/events + 3 encoding + 3 wasm/jsapi files.</text>')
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
