#!/usr/bin/env python3
"""Deterministic fixture generator for Hokka Rendering Research — Experiment 001."""
import hashlib
import os
import struct
import zlib
from pathlib import Path

FIX_DIR = Path(__file__).resolve().parent.parent / "fixtures"
FIX_DIR.mkdir(parents=True, exist_ok=True)


def write_png(path: Path, width: int, height: int, pattern: str = "checker") -> None:
    """Writes a deterministic RGBA PNG using only stdlib zlib/struct."""
    raw = bytearray()
    for y in range(height):
        raw.append(0)  # filter type 0
        for x in range(width):
            if pattern == "checker":
                c = 220 if ((x // 32 + y // 32) % 2 == 0) else 60
                raw.extend((c, (c + 40) % 256, 180, 255))
            else:
                raw.extend(((x * 255) // max(1, width - 1), (y * 255) // max(1, height - 1), 140, 255))

    def chunk(tag: bytes, data: bytes) -> bytes:
        return struct.pack(">I", len(data)) + tag + data + struct.pack(">I", zlib.crc32(tag + data) & 0xFFFFFFFF)

    ihdr = struct.pack(">IIBBBBB", width, height, 8, 6, 0, 0, 0)
    idat = zlib.compress(bytes(raw), level=6)
    png = b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", ihdr) + chunk(b"IDAT", idat) + chunk(b"IEND", b"")
    path.write_bytes(png)


def wrap_html(title: str, css: str, body: str, script: str = "") -> str:
    js = f"<script>\n{script}\n</script>" if script else ""
    return (
        "<!doctype html>\n<html lang=\"en\">\n<head>\n"
        "<meta charset=\"utf-8\">\n"
        f"<title>{title}</title>\n"
        f"<style>\n{css}\n</style>\n"
        "</head>\n<body>\n"
        f"{body}\n{js}\n</body>\n</html>\n"
    )


def gen_r01() -> None:
    (FIX_DIR / "r01_empty.html").write_text(
        "<!doctype html><html><head><meta charset=\"utf-8\"><title>R01 Empty</title></head><body></body></html>\n"
    )


def gen_r02() -> None:
    sample = (
        "The quick brown fox jumps over the lazy dog. "
        "Türkçe: Pijamalı hasta yağız şoföre çabucak güvendi. "
        "Deutsch: Zwölf Boxkämpfer jagen Viktor quer über den großen Sylter Deich. "
        "日本語・中文: 無為自然は道教の基本概念であり、人為を排して自然に従うことを意味する。 "
        "العربية: مرحبا بكم في اختبار قياس أداء متصفح الويب. "
    )
    words_per_block = len(sample.split())
    css = "body { font-family: system-ui, -apple-system, sans-serif; font-size: 16px; line-height: 1.5; margin: 24px; color: #1a1a1a; background: #fff; }\np { margin: 0 0 12px 0; }"
    for label, target in [("1k", 1000), ("10k", 10000), ("100k", 100000)]:
        reps = max(1, target // words_per_block)
        paras = "\n".join(f"<p data-idx=\"{i}\">{sample}</p>" for i in range(reps))
        (FIX_DIR / f"r02_typo_{label}.html").write_text(wrap_html(f"R02 Typography {label}", css, paras))


def gen_r03() -> None:
    css = "body { margin: 16px; font-family: sans-serif; background: #fafafa; }\n.sec { height: 120px; margin-bottom: 12px; padding: 12px; border: 1px solid #ddd; border-radius: 6px; background: #fff; }"
    for label, n in [("1k", 100), ("10k", 1000), ("50k", 5000)]:
        divs = "\n".join(f"<div class=\"sec\"><h3>Section {i}</h3><p>Deterministic long-document block {i} for memory scaling.</p></div>" for i in range(n))
        (FIX_DIR / f"r03_long_{label}.html").write_text(wrap_html(f"R03 Long Doc {label}", css, divs))


def gen_r04() -> None:
    css = (
        "body { margin: 16px; background: #f4f4f4; }\n"
        ".grid { font-size: 0; }\n"
        ".box { display: inline-block; width: 28px; height: 28px; margin: 2px; border: 2px solid #2b4c7e; border-radius: 6px; "
        "background-color: #4a7ec7; overflow: hidden; }"
    )
    for label, n in [("100", 100), ("1k", 1000), ("10k", 10000), ("100k", 100000)]:
        boxes = "".join("<div class=\"box\"></div>" for _ in range(n))
        (FIX_DIR / f"r04_geom_{label}.html").write_text(wrap_html(f"R04 Geometry {label}", css, f"<div class=\"grid\">{boxes}</div>"))


def gen_r05() -> None:
    # Deterministic scroll fixtures (text-only + mixed with images)
    write_png(FIX_DIR / "r05_tile_256.png", 256, 256, "checker")
    css = (
        "body { margin: 20px; font-family: system-ui, sans-serif; line-height: 1.55; color: #111; background: #fff; }\n"
        ".card { border: 1px solid #d0d7de; border-radius: 8px; padding: 14px; margin-bottom: 14px; background: #f9fafb; }\n"
        ".row { display: flex; gap: 12px; align-items: center; }\n"
        "img { width: 96px; height: 96px; border-radius: 6px; }"
    )
    text_cards = "\n".join(
        f"<div class=\"card\"><h3>Paragraph Block {i}</h3><p>Scroll benchmark deterministic text block #{i}. "
        "Measures Scene IR traversal, CoreText shaping, CPU rasterization, and Metal staging/presentation.</p></div>"
        for i in range(250)
    )
    (FIX_DIR / "r05_scroll_text.html").write_text(wrap_html("R05 Scroll Text", css, text_cards))

    mixed_cards = "\n".join(
        f"<div class=\"card row\"><img src=\"r05_tile_256.png\" alt=\"tile {i}\"><div><h3>Mixed Card {i}</h3>"
        "<p>Deterministic mixed text + decoded RGBA image scroll workload.</p></div></div>"
        for i in range(180)
    )
    (FIX_DIR / "r05_scroll_mixed.html").write_text(wrap_html("R05 Scroll Mixed", css, mixed_cards))


def gen_r06() -> None:
    css = (
        "body { margin: 20px; font-family: system-ui, sans-serif; background: #fff; }\n"
        ".hud { position: fixed; top: 12px; right: 12px; padding: 8px 14px; border: 2px solid #222; border-radius: 6px; background: #fffbe6; }\n"
        ".cursor { display: inline-block; width: 10px; height: 18px; background: #111; }\n"
        ".grid { margin-top: 20px; }\n"
        ".item { display: inline-block; width: 140px; margin: 3px; padding: 8px; border: 1px solid #ccc; border-radius: 4px; background: #f6f8fa; font-size: 12px; }"
    )
    items = "".join(f"<div class=\"item\">Static Cell #{i}<br>Complex background text</div>" for i in range(600))
    body = (
        "<div class=\"hud\">Tick: <span id=\"tick\">0</span> <span id=\"cur\" class=\"cursor\"></span> "
        "<button id=\"btn\">State A</button></div>\n"
        f"<div class=\"grid\">{items}</div>"
    )
    script = (
        "let n = 0; const tick = document.getElementById('tick'); const cur = document.getElementById('cur');\n"
        "const btn = document.getElementById('btn');\n"
        "setInterval(() => { n++; tick.textContent = String(n); "
        "cur.style.background = (n % 2 === 0) ? '#111' : '#fff'; "
        "btn.textContent = (n % 2 === 0) ? 'State A' : 'State B'; }, 100);"
    )
    (FIX_DIR / "r06_small_invalidation.html").write_text(wrap_html("R06 Small Invalidation", css, body, script))


def gen_r07() -> None:
    css = "body { margin: 16px; font-family: sans-serif; }\n.node { display: inline-block; width: 24px; height: 24px; margin: 2px; background: #4a90d9; }"
    body = "<div id=\"status\">init</div><div id=\"root\"></div>"
    script = (
        "const root = document.getElementById('root'); const status = document.getElementById('status');\n"
        "for (let i = 0; i < 200; i++) { const d = document.createElement('div'); d.className = 'node'; root.appendChild(d); }\n"
        "window.__runDynamicBench = function(iters) {\n"
        "  const t0 = performance.now();\n"
        "  const children = root.children;\n"
        "  for (let k = 0; k < iters; k++) {\n"
        "    children[k % children.length].style.background = (k % 2 === 0) ? '#e74c3c' : '#2ecc71';\n"
        "  }\n"
        "  const t1 = performance.now();\n"
        "  status.textContent = 'done:' + iters + ':' + (t1 - t0).toFixed(2) + 'ms';\n"
        "  return t1 - t0;\n"
        "};"
    )
    (FIX_DIR / "r07_dynamic_dom.html").write_text(wrap_html("R07 Dynamic DOM", css, body, script))


def gen_r08() -> None:
    css = (
        "body { margin: 24px; font-family: sans-serif; }\n"
        ".stage { position: relative; width: 600px; height: 400px; border: 2px solid #333; overflow: hidden; }\n"
        ".box { position: absolute; width: 120px; height: 120px; top: 80px; left: 80px; background: rgba(52,152,219,0.85); "
        "transform: translate(40px, 20px) rotate(15deg) scale(1.1); opacity: 0.9; }"
    )
    body = "<div class=\"stage\"><div class=\"box\" id=\"anim\">Transformed</div></div>"
    (FIX_DIR / "r08_transforms.html").write_text(wrap_html("R08 Transforms", css, body))


def gen_r09() -> None:
    css = "body { margin: 16px; }\n.wrap { position: relative; width: 400px; height: 400px; }\n.layer { position: absolute; width: 200px; height: 200px; opacity: 0.95; border: 1px solid #000; }"
    layers = "\n".join(
        f"<div class=\"layer\" style=\"top:{(i%20)*6}px;left:{(i%20)*8}px;z-index:{i};background:rgb({(i*17)%255},{(i*31)%255},180);\">L{i}</div>"
        for i in range(150)
    )
    (FIX_DIR / "r09_layer_explosion.html").write_text(wrap_html("R09 Layer Explosion", css, f"<div class=\"wrap\">{layers}</div>"))


def gen_r10() -> None:
    write_png(FIX_DIR / "r10_oversized_2048.png", 2048, 2048, "grad")
    write_png(FIX_DIR / "r10_native_128.png", 128, 128, "checker")
    css = "body { margin: 20px; font-family: sans-serif; }\n.thumb { width: 128px; height: 128px; }\n.spacer { height: 2600px; }"
    repeated = "".join("<img src=\"r10_native_128.png\" width=\"64\" height=\"64\">" for _ in range(16))
    body = (
        "<h3>Oversized 2048x2048 at 128x128</h3><img class=\"thumb\" src=\"r10_oversized_2048.png\">\n"
        f"<h3>Repeated 16x</h3><div>{repeated}</div>\n"
        "<div class=\"spacer\">Offscreen spacer</div>\n"
        "<h3>Offscreen 2048x2048</h3><img src=\"r10_oversized_2048.png\" width=\"256\" height=\"256\">"
    )
    (FIX_DIR / "r10_images.html").write_text(wrap_html("R10 Images", css, body))


def gen_r11() -> None:
    paths = "".join(
        f"<path d=\"M {10 + (i%10)*28} {10 + (i//10)*28} Q {25 + (i%10)*28} {5 + (i//10)*28} {35 + (i%10)*28} {25 + (i//10)*28}\" "
        "stroke=\"#2b4c7e\" stroke-width=\"2\" fill=\"#8ab4f8\"/>"
        for i in range(100)
    )
    body = f"<svg width=\"320\" height=\"320\" viewBox=\"0 0 320 320\">{paths}</svg>"
    (FIX_DIR / "r11_svg.html").write_text(wrap_html("R11 SVG", "body{margin:20px;background:#fff;}", body))


def gen_r14() -> None:
    body = (
        "<canvas id=\"c2d\" width=\"200\" height=\"100\"></canvas>\n"
        "<pre id=\"caps\"></pre>"
    )
    script = (
        "const c = document.getElementById('c2d');\n"
        "const ctx2d = c.getContext ? c.getContext('2d') : null;\n"
        "const gl = document.createElement('canvas').getContext('webgl2') || document.createElement('canvas').getContext('webgl');\n"
        "const wgpu = typeof navigator !== 'undefined' && !!navigator.gpu;\n"
        "const vid = typeof document.createElement('video').canPlayType === 'function';\n"
        "if (ctx2d) { ctx2d.fillStyle = '#2b4c7e'; ctx2d.fillRect(10, 10, 180, 80); }\n"
        "document.getElementById('caps').textContent = JSON.stringify({canvas2d: !!ctx2d, webgl: !!gl, webgpu: wgpu, videoElement: vid});"
    )
    (FIX_DIR / "r14_external_surfaces.html").write_text(wrap_html("R14 External Surfaces", "body{margin:20px;font-family:monospace;}", body, script))


def write_manifest() -> None:
    lines = []
    for p in sorted(FIX_DIR.iterdir()):
        if p.name == "MANIFEST.sha256" or not p.is_file():
            continue
        h = hashlib.sha256(p.read_bytes()).hexdigest()
        lines.append(f"{h}  {p.name}")
    (FIX_DIR / "MANIFEST.sha256").write_text("\n".join(lines) + "\n")


def main() -> None:
    gen_r01()
    gen_r02()
    gen_r03()
    gen_r04()
    gen_r05()
    gen_r06()
    gen_r07()
    gen_r08()
    gen_r09()
    gen_r10()
    gen_r11()
    gen_r14()
    write_manifest()
    print(f"Generated fixtures in {FIX_DIR}")


if __name__ == "__main__":
    main()
