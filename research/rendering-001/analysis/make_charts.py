#!/usr/bin/env python3
"""Generates clean SVG charts from measured raw JSON data (no synthetic curves)."""
import json
import statistics
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
RAW = ROOT / "docs" / "research" / "rendering-001" / "raw"
CHARTS = ROOT / "docs" / "research" / "rendering-001" / "charts"
CHARTS.mkdir(parents=True, exist_ok=True)


def svg_header(w: int, h: int, title: str) -> str:
    return (
        f'<svg xmlns="http://www.w3.org/2000/svg" width="{w}" height="{h}" viewBox="0 0 {w} {h}" '
        f'style="font-family: -apple-system, BlinkMacSystemFont, sans-serif; background: #faf9f6;">\n'
        f'<text x="24" y="32" font-size="16" font-weight="600" fill="#18181b">{title}</text>\n'
    )


def make_gui_chart() -> None:
    rows = json.loads((RAW / "gui_cross_browser.json").read_text())
    cases = ["R01_empty", "R02_typo_10k", "R05_scroll_text", "R06_small_inv", "R10_images"]
    browsers = ["hokka", "safari", "chrome", "firefox"]
    colors = {"hokka": "#2563eb", "safari": "#059669", "chrome": "#d97706", "firefox": "#dc2626"}
    labels = {"hokka": "Hokka.app (JS OFF; JS ON on R06)", "safari": "Safari 26.1", "chrome": "Chrome 158", "firefox": "Firefox 161"}

    w, h = 820, 420
    out = [svg_header(w, h, "Measured Native GUI Physical Footprint (macOS footprint -j, Median of 3 Trials)")]
    out.append('<text x="24" y="52" font-size="11" fill="#52525b">Note: Hokka.app is single-process without site/GPU isolation (#19); Chrome/Firefox/Safari run full multi-process sandboxes.</text>\n')

    # Legend
    lx = 24
    for b in browsers:
        out.append(f'<rect x="{lx}" y="66" width="12" height="12" fill="{colors[b]}" rx="2"/>')
        out.append(f'<text x="{lx+18}" y="76" font-size="11" fill="#27272a">{labels[b]}</text>')
        lx += 200 if b == "hokka" else 140

    max_val = 1150.0
    plot_x, plot_y, plot_w, plot_h = 70, 100, 720, 260
    for tick in [0, 250, 500, 750, 1000]:
        y = plot_y + plot_h - (tick / max_val) * plot_h
        out.append(f'<line x1="{plot_x}" y1="{y:.1f}" x2="{plot_x+plot_w}" y2="{y:.1f}" stroke="#e4e4e7" stroke-width="1"/>')
        out.append(f'<text x="{plot_x-8}" y="{y+4:.1f}" font-size="10" text-anchor="end" fill="#71717a">{tick} MiB</text>')

    group_w = plot_w / len(cases)
    bar_w = 26
    for ci, c in enumerate(cases):
        gx = plot_x + ci * group_w + 20
        out.append(f'<text x="{gx + 55}" y="{plot_y + plot_h + 20}" font-size="11" text-anchor="middle" fill="#27272a">{c}</text>')
        for bi, b in enumerate(browsers):
            b_key = "hokka_js" if (c == "R06_small_inv" and b == "hokka") else b
            vals = [r["footprint_mib"] for r in rows if r["case_id"] == c and r["browser"] == b_key]
            med = statistics.median(vals) if vals else 0.0
            bh = (med / max_val) * plot_h
            bx = gx + bi * (bar_w + 4)
            by = plot_y + plot_h - bh
            out.append(f'<rect x="{bx:.1f}" y="{by:.1f}" width="{bar_w}" height="{bh:.1f}" fill="{colors[b]}" rx="2"/>')
            out.append(f'<text x="{bx + bar_w/2:.1f}" y="{by - 4:.1f}" font-size="9" text-anchor="middle" fill="#3f3f46">{med:.0f}</text>')

    out.append("</svg>\n")
    (CHARTS / "gui_footprint_comparison.svg").write_text("".join(out))


def make_r16_chart() -> None:
    lines = [json.loads(l) for l in (RAW / "r16_microbench.jsonl").read_text().splitlines() if l.strip()]
    ns = [100, 1000, 10000]
    backends = ["cpu_cg_wgpu_upload", "direct_wgsl_instanced", "cached_texture_blit"]
    colors = {"cpu_cg_wgpu_upload": "#dc2626", "direct_wgsl_instanced": "#2563eb", "cached_texture_blit": "#059669"}
    names = {"cpu_cg_wgpu_upload": "CPU CoreGraphics + wgpu Upload", "direct_wgsl_instanced": "Direct WGSL Instanced SDF", "cached_texture_blit": "Cached Texture Blit"}

    w, h = 760, 380
    out = [svg_header(w, h, "R16 Backend Microbenchmark: Frame Time p50 (ms) at 2560x1600 (Apple M3 Pro)")]
    lx = 24
    for b in backends:
        out.append(f'<rect x="{lx}" y="50" width="12" height="12" fill="{colors[b]}" rx="2"/>')
        out.append(f'<text x="{lx+18}" y="60" font-size="11" fill="#27272a">{names[b]}</text>')
        lx += 235

    max_val = 300.0
    plot_x, plot_y, plot_w, plot_h = 70, 90, 650, 230
    for tick in [0, 50, 100, 150, 200, 250, 300]:
        y = plot_y + plot_h - (tick / max_val) * plot_h
        out.append(f'<line x1="{plot_x}" y1="{y:.1f}" x2="{plot_x+plot_w}" y2="{y:.1f}" stroke="#e4e4e7" stroke-width="1"/>')
        out.append(f'<text x="{plot_x-8}" y="{y+4:.1f}" font-size="10" text-anchor="end" fill="#71717a">{tick} ms</text>')

    # 16.6ms 60Hz budget line
    y60 = plot_y + plot_h - (16.67 / max_val) * plot_h
    out.append(f'<line x1="{plot_x}" y1="{y60:.1f}" x2="{plot_x+plot_w}" y2="{y60:.1f}" stroke="#71717a" stroke-dasharray="4,4" stroke-width="1"/>')
    out.append(f'<text x="{plot_x+plot_w-4}" y="{y60-4:.1f}" font-size="9" text-anchor="end" fill="#52525b">16.67ms (60 Hz)</text>')

    group_w = plot_w / len(ns)
    bar_w = 40
    for ni, n in enumerate(ns):
        gx = plot_x + ni * group_w + 45
        out.append(f'<text x="{gx + 65}" y="{plot_y + plot_h + 20}" font-size="11" text-anchor="middle" fill="#27272a">N = {n:,} rects</text>')
        for bi, b in enumerate(backends):
            val = next((r["p50_ms"] for r in lines if r["backend"] == b and r["n"] == n), 0.0)
            bh = min(plot_h, (val / max_val) * plot_h)
            bx = gx + bi * (bar_w + 8)
            by = plot_y + plot_h - bh
            out.append(f'<rect x="{bx:.1f}" y="{by:.1f}" width="{bar_w}" height="{bh:.1f}" fill="{colors[b]}" rx="2"/>')
            out.append(f'<text x="{bx + bar_w/2:.1f}" y="{by - 4:.1f}" font-size="10" text-anchor="middle" fill="#3f3f46">{val:.2f}</text>')

    out.append("</svg>\n")
    (CHARTS / "r16_backend_comparison.svg").write_text("".join(out))


def make_scene_scaling_chart() -> None:
    rows = json.loads((RAW / "engine_scaling.json").read_text())
    r04 = [r for r in rows if r["case_id"].startswith("R04_")]
    w, h = 720, 340
    out = [svg_header(w, h, "R04 Engine Scaling: Actual Scene IR (104 B/item) vs Ledger Estimate (76 B/item)")]
    plot_x, plot_y, plot_w, plot_h = 80, 75, 600, 200
    max_mb = 11.0
    for tick in [0, 2.5, 5.0, 7.5, 10.0]:
        y = plot_y + plot_h - (tick / max_mb) * plot_h
        out.append(f'<line x1="{plot_x}" y1="{y:.1f}" x2="{plot_x+plot_w}" y2="{y:.1f}" stroke="#e4e4e7"/>')
        out.append(f'<text x="{plot_x-8}" y="{y+4:.1f}" font-size="10" text-anchor="end" fill="#71717a">{tick:.1f} MiB</text>')

    group_w = plot_w / len(r04)
    for i, r in enumerate(r04):
        gx = plot_x + i * group_w + 35
        act_mb = r["scene_ir_actual_bytes"] / (1024 * 1024)
        led_mb = r["scene_ir_ledger_bytes"] / (1024 * 1024)
        for bi, (val, col) in enumerate([(act_mb, "#2563eb"), (led_mb, "#94a3b8")]):
            bh = (val / max_mb) * plot_h
            bx = gx + bi * 34
            by = plot_y + plot_h - bh
            out.append(f'<rect x="{bx:.1f}" y="{by:.1f}" width="30" height="{bh:.1f}" fill="{col}" rx="2"/>')
            out.append(f'<text x="{bx+15:.1f}" y="{by-4:.1f}" font-size="9" text-anchor="middle" fill="#3f3f46">{val:.2f}</text>')
        out.append(f'<text x="{gx+32:.1f}" y="{plot_y+plot_h+18}" font-size="11" text-anchor="middle" fill="#27272a">{r["case_id"]}</text>')

    out.append('<rect x="80" y="305" width="12" height="12" fill="#2563eb"/><text x="98" y="315" font-size="11">Actual SceneItem_g (104 B)</text>')
    out.append('<rect x="280" y="305" width="12" height="12" fill="#94a3b8"/><text x="298" y="315" font-size="11">Ledger Estimate (76 B, -26.9%)</text>')
    out.append("</svg>\n")
    (CHARTS / "scene_ir_scaling.svg").write_text("".join(out))


def main() -> None:
    make_gui_chart()
    make_r16_chart()
    make_scene_scaling_chart()
    print("Generated SVG charts in", CHARTS)


if __name__ == "__main__":
    main()
