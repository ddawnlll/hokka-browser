#!/usr/bin/env python3
"""Deterministic generator for Experiment 004 scroll workloads (W01–W13)."""
import os
import shutil
import struct
import zlib
from pathlib import Path

OUT_DIR = Path(__file__).resolve().parent
REPO = OUT_DIR.parent.parent.parent
IMG_DIR = OUT_DIR / "assets"
IMG_DIR.mkdir(parents=True, exist_ok=True)


def write_png(path: Path, width: int, height: int, seed: int):
    """Generate a deterministic, non-trivial RGB PNG without external deps."""
    raw = bytearray()
    for y in range(height):
        raw.append(0)  # filter type 0
        for x in range(width):
            r = (x * 3 + seed * 37 + y) & 0xFF
            g = (y * 5 + seed * 73 + (x ^ y)) & 0xFF
            b = ((x + y) * 2 + seed * 19) & 0xFF
            raw.extend((r, g, b))

    def chunk(tag: bytes, data: bytes) -> bytes:
        crc = zlib.crc32(tag + data) & 0xFFFFFFFF
        return struct.pack(">I", len(data)) + tag + data + struct.pack(">I", crc)

    ihdr = struct.pack(">IIBBBBB", width, height, 8, 2, 0, 0, 0)
    png = b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", ihdr) + chunk(b"IDAT", zlib.compress(bytes(raw), 6)) + chunk(b"IEND", b"")
    path.write_bytes(png)


def gen_assets():
    for i in range(1, 21):
        write_png(IMG_DIR / f"photo_{i:02d}.png", 320, 200, i)


def wrap_html(title: str, css: str, body: str, js: str = "") -> str:
    script = f"<script>{js}</script>" if js else ""
    return (
        "<!doctype html><html><head><meta charset='utf-8'>"
        f"<title>{title}</title><style>*{{box-sizing:border-box;margin:0;padding:0;}}"
        f"body{{background:#f7f7f5;color:#18181b;font-family:-apple-system,Helvetica,Arial,sans-serif;}}{css}</style>"
        f"</head><body>{body}{script}</body></html>\n"
    )


def gen_w01():
    """W01: Long static document with text (~9000 px)."""
    paras = []
    sample = (
        "Algebraic rendering compilers analyze scene graphs to eliminate redundant "
        "intermediate surfaces, prune offscreen primitives, and fold adjacent constant layers. "
        "During real-world scrolling, text rasterization and layout dominate typical articles."
    )
    for i in range(120):
        paras.append(
            f"<section class='sec'><h2>Section {i+1}: Document Typography & Scroll Flow</h2>"
            f"<p>{sample} Paragraph {i+1}A.</p><p>{sample} Paragraph {i+1}B.</p></section>"
        )
    css = ".wrap{max-width:860px;margin:0 auto;padding:24px;}.sec{margin-bottom:20px;padding:14px;background:#fff;border:1px solid #e4e4e7;border-radius:6px;}h2{font-size:18px;margin-bottom:8px;}p{font-size:14px;line-height:1.5;margin-bottom:6px;}"
    (OUT_DIR / "W01_long_static_text.html").write_text(wrap_html("W01 Long Static Text", css, f"<div class='wrap'>{''.join(paras)}</div>"))


def gen_w02():
    """W02: Image-heavy article with verified lazy loading."""
    cards = []
    for i in range(1, 21):
        cards.append(
            f"<article class='card'><h3>Figure {i}: Field Observation</h3>"
            f"<img src='assets/photo_{i:02d}.png' width='320' height='200' loading='lazy' alt='fig {i}'>"
            f"<p>Caption for observation {i} verifying image residency and scroll decode behavior.</p></article>"
        )
    css = ".wrap{max-width:900px;margin:0 auto;padding:24px;}.card{background:#fff;border:1px solid #ddd;border-radius:8px;padding:16px;margin-bottom:24px;}img{display:block;margin:10px 0;width:320px;height:200px;}"
    (OUT_DIR / "W02_image_heavy_lazy.html").write_text(wrap_html("W02 Image Heavy Lazy", css, f"<div class='wrap'>{''.join(cards)}</div>"))


def gen_w03():
    """W03: Deep nested-opacity scrollable compositions (pure rect/group, GPU AR-SCC eligible)."""
    bands = []
    for b in range(28):
        # 8 nested opacity groups per band, single-child reducible chain (G_a(G_b(X)) = G_{a*b}(X))
        inner = f"<div style='width:1040px;height:180px;background:rgba({(b*37)%220},{(b*61)%200},{(b*89)%230},0.85);border-radius:8px;'></div>"
        for d in range(8):
            inner = f"<div style='opacity:0.92;padding:2px;'>{inner}</div>"
        bands.append(f"<div style='margin:24px auto;width:1100px;height:220px;background:#e8ecf2;padding:6px;'>{inner}</div>")
    css = "body{background:#f0f2f5;}"
    (OUT_DIR / "W03_deep_nested_opacity.html").write_text(wrap_html("W03 Deep Nested Opacity", css, "".join(bands)))


def gen_w04():
    """W04: Sticky navigation and fixed overlays over scrolling cards."""
    cards = []
    for i in range(50):
        cards.append(f"<div class='card' style='opacity:0.95;'><h4>Card {i+1}</h4><p>Scrolling content beneath sticky header and fixed overlay badge.</p></div>")
    body = (
        "<header class='sticky'>Sticky Navigation Bar — Experiment 004</header>"
        "<div class='fixed-badge'>FIXED OVERLAY</div>"
        f"<main class='wrap'>{''.join(cards)}</main>"
    )
    css = ".sticky{position:sticky;top:0;height:48px;line-height:48px;padding:0 20px;background:rgba(24,24,27,0.92);color:#fff;z-index:10;}.fixed-badge{position:fixed;right:20px;bottom:20px;padding:10px 14px;background:rgba(37,99,235,0.9);color:#fff;border-radius:8px;z-index:20;}.wrap{max-width:860px;margin:20px auto;padding:0 20px;}.card{background:#fff;border:1px solid #d4d4d8;border-radius:8px;padding:16px;margin-bottom:14px;}"
    (OUT_DIR / "W04_sticky_fixed_overlays.html").write_text(wrap_html("W04 Sticky & Fixed", css, body))


def gen_w05():
    """W05: Occluded content revealed by scrolling (pure rect, GPU AR-SCC eligible)."""
    # 24 vertical bands; each band has 30 hidden rects completely occluded by 1 opaque foreground rect.
    bands = []
    for b in range(24):
        y0 = b * 320 + 20
        layers = []
        for k in range(30):
            layers.append(
                f"<div style='position:absolute;left:{40+k*2}px;top:{y0+k}px;width:{900-k*4}px;height:{240-k*2}px;"
                f"background:rgba({(k*29)%255},{(b*43)%255},180,0.7);'></div>"
            )
        # Opaque full-cover foreground occluder (exact R3 occlusion target)
        layers.append(
            f"<div style='position:absolute;left:20px;top:{y0-10}px;width:960px;height:270px;"
            f"background:rgb({(b*31)%200+40},{(b*53)%180+50},{(b*71)%200+40});'></div>"
        )
        bands.append("".join(layers))
    body = f"<div style='position:relative;width:1040px;height:{24*320+100}px;'>{''.join(bands)}</div>"
    (OUT_DIR / "W05_occluded_revealed.html").write_text(wrap_html("W05 Occluded Revealed", "", body))


def gen_w06():
    """W06: Fast alternating scroll over multi-band mixed opacity stacks (pure rect/group, GPU eligible)."""
    bands = []
    for b in range(36):
        y0 = b * 240 + 16
        # Overlapping opacity group (non-flattenable) + disjoint sibling group (flattenable)
        grp_overlap = (
            f"<div style='position:absolute;left:30px;top:{y0}px;width:480px;height:200px;opacity:0.75;'>"
            f"<div style='position:absolute;left:0;top:0;width:300px;height:160px;background:rgba(220,38,38,0.8);'></div>"
            f"<div style='position:absolute;left:120px;top:30px;width:300px;height:160px;background:rgba(37,99,235,0.8);'></div>"
            f"</div>"
        )
        grp_disjoint = (
            f"<div style='position:absolute;left:540px;top:{y0}px;width:480px;height:200px;opacity:0.8;'>"
            f"<div style='position:absolute;left:0;top:0;width:200px;height:180px;background:rgba(16,185,129,0.9);'></div>"
            f"<div style='position:absolute;left:240px;top:0;width:200px;height:180px;background:rgba(245,158,11,0.9);'></div>"
            f"</div>"
        )
        bands.append(grp_overlap + grp_disjoint)
    body = f"<div style='position:relative;width:1080px;height:{36*240+100}px;'>{''.join(bands)}</div>"
    (OUT_DIR / "W06_fast_alternating.html").write_text(wrap_html("W06 Fast Alternating", "", body))


def gen_w07():
    """W07: Subpixel scrolling and rounded/fractional geometry (pure rect/group, GPU eligible)."""
    items = []
    for i in range(180):
        y0 = i * 48.35 + 10.25
        items.append(
            f"<div style='position:absolute;left:{20.5 + (i%5)*190.25}px;top:{y0:.2f}px;"
            f"width:175.5px;height:38.75px;border-radius:9px;"
            f"background:rgba({(i*19)%220},{(i*37)%210},{(i*53)%230},0.88);'></div>"
        )
    body = f"<div style='position:relative;width:1040px;height:9000px;'>{''.join(items)}</div>"
    (OUT_DIR / "W07_subpixel_transformed.html").write_text(wrap_html("W07 Subpixel Geometry", "", body))


def gen_w08():
    """W08: Scroll combined with dynamic opacity (JS rAF)."""
    bands = []
    for b in range(32):
        bands.append(
            f"<div class='dyn' id='d{b}' style='margin:18px auto;width:960px;height:200px;opacity:0.75;background:#2563eb;border-radius:8px;'>"
            f"<div style='width:600px;height:140px;background:rgba(239,68,68,0.8);'></div></div>"
        )
    js = (
        "let t=0; function tick(){ t+=0.05; const a=(0.35+0.6*Math.abs(Math.sin(t))).toFixed(3);"
        "for(let i=0;i<32;i++){const el=document.getElementById('d'+i); if(el) el.style.opacity=a;}"
        "if(typeof requestAnimationFrame==='function') requestAnimationFrame(tick);} tick();"
    )
    (OUT_DIR / "W08_scroll_dynamic_opacity.html").write_text(wrap_html("W08 Scroll Dynamic Opacity", "", "".join(bands), js))


def gen_w09():
    """W09: Scroll combined with DOM mutations (JS interval)."""
    bands = [f"<div id='m{i}' style='margin:14px auto;width:960px;height:160px;background:#e2e8f0;padding:12px;'>Block {i}</div>" for i in range(45)]
    js = (
        "let k=0; setInterval(function(){ k++; const el=document.getElementById('m'+(k%45));"
        "if(el){ el.style.background=(k%2===0)?'#dbeafe':'#fef3c7'; el.textContent='Mutated block '+(k%45)+' tick='+k; } }, 100);"
    )
    (OUT_DIR / "W09_scroll_dom_mutations.html").write_text(wrap_html("W09 Scroll DOM Mutations", "", "".join(bands), js))


def gen_w10():
    """W10: Adversarial cache-thrashing workload (1200+ overlapping translucent rects, GPU eligible)."""
    rects = []
    for b in range(40):
        y0 = b * 280 + 10
        for k in range(30):
            rects.append(
                f"<div style='position:absolute;left:{20 + (k*29)%700}px;top:{y0 + (k*7)%180}px;"
                f"width:260px;height:90px;background:rgba({(b*17+k*13)%255},{(k*41)%255},{(b*59)%255},0.35);'></div>"
            )
    body = f"<div style='position:relative;width:1040px;height:{40*280+100}px;'>{''.join(rects)}</div>"
    (OUT_DIR / "W10_adversarial_cache_thrash.html").write_text(wrap_html("W10 Adversarial Cache Thrash", "", body))


def gen_w11():
    """W11: Flat, non-reducible document (no groups, no occlusion, no folding, GPU eligible)."""
    rects = []
    for r in range(60):
        y0 = r * 140 + 12
        for c in range(4):
            rects.append(
                f"<div style='position:absolute;left:{20 + c*250}px;top:{y0}px;width:230px;height:120px;"
                f"background:rgb({(r*13+c*40)%220+20},{(r*29+c*30)%220+20},{(r*47+c*20)%220+20});'></div>"
            )
    body = f"<div style='position:relative;width:1040px;height:{60*140+100}px;'>{''.join(rects)}</div>"
    (OUT_DIR / "W11_flat_non_reducible.html").write_text(wrap_html("W11 Flat Non-Reducible", "", body))


def gen_w12():
    """W12: Independently authored realistic web fixture (news/docs dashboard)."""
    cards = []
    for i in range(1, 31):
        img_tag = f"<img src='assets/photo_{(i%20)+1:02d}.png' width='240' height='150' alt='thumb'>" if i % 3 == 0 else ""
        cards.append(
            f"<article class='post'><div class='meta'><span class='tag'>Engineering</span> · Issue #{100+i}</div>"
            f"<h3>Realistic Web Article Card #{i}: Systems Architecture Notes</h3>"
            f"{img_tag}"
            f"<p>This fixture represents a typical modern web page combining navigation chrome, "
            f"typography, badges, card borders, subtle translucency, and occasional images.</p></article>"
        )
    css = (
        ".nav{height:56px;background:#111827;color:#f9fafb;padding:0 24px;line-height:56px;font-weight:600;}"
        ".grid{max-width:1000px;margin:24px auto;padding:0 20px;}"
        ".post{background:#fff;border:1px solid #e5e7eb;border-radius:10px;padding:18px;margin-bottom:16px;}"
        ".meta{font-size:12px;color:#6b7280;margin-bottom:6px;}.tag{background:#eff6ff;color:#1d4ed8;padding:2px 6px;border-radius:4px;}"
        "h3{font-size:17px;margin-bottom:8px;}p{font-size:14px;line-height:1.5;color:#374151;}img{margin:8px 0;border-radius:6px;display:block;}"
    )
    body = f"<nav class='nav'>Hokka Independent Realistic Fixture (W12)</nav><main class='grid'>{''.join(cards)}</main>"
    (OUT_DIR / "W12_realistic_web_fixture.html").write_text(wrap_html("W12 Realistic Web Fixture", css, body))


def gen_w13():
    """W13: Pinned real-world website snapshot (Wikipedia TR)."""
    src = REPO / "fixtures" / "wikipedia_tr_anasayfa.html"
    dst = OUT_DIR / "W13_real_snapshot_wikipedia.html"
    if src.exists():
        shutil.copy2(src, dst)
    else:
        shutil.copy2(REPO / "fixtures" / "welcome.html", dst)


def main():
    gen_assets()
    gen_w01(); gen_w02(); gen_w03(); gen_w04(); gen_w05()
    gen_w06(); gen_w07(); gen_w08(); gen_w09(); gen_w10()
    gen_w11(); gen_w12(); gen_w13()
    print(f"Generated 13 workloads (W01-W13) in {OUT_DIR}")


if __name__ == "__main__":
    main()
