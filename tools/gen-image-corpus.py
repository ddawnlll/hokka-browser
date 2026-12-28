#!/usr/bin/env python3
# ============================================================================
# tools/gen-image-corpus.py — Deterministic image-memory corpus (#126)
# ============================================================================
#
# WHY
#   Issue #126 needs a frozen, reproducible corpus that distinguishes decoded
#   residency from transient decode buffers. Generated fixtures keep exact
#   dimensions and deterministic pixels without committing opaque binaries.
#
# WHAT
#   Writes PNG fixtures and matching HTML pages under tests/fixtures/image_memory/.
#   The 4000x3000 JPEG is produced with ffmpeg when available; otherwise the
#   already-committed JPEG is left untouched.
#
# WHERE
#   tests/judges/image_memory_judge.py ──runs──▶ build/hokka --image-mem <page>
#   This script is the provenance for every pixel in the corpus.
#
# INVARIANTS
#   - No randomness: every pixel is a pure function of (x, y).
#   - PNG rows use filter 0 and zlib level 9 for stable encoded bytes.
#   - Existing fixtures are only rewritten by explicit --force.
#
# MONOGRAPH   [M:I1] [M:I8] [M:M1c]
# ============================================================================
import argparse
import hashlib
import json
import struct
import subprocess
import zlib
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
OUT = ROOT / "tests" / "fixtures" / "image_memory"


def png_chunk(tag: bytes, data: bytes) -> bytes:
    return (struct.pack(">I", len(data)) + tag + data +
            struct.pack(">I", zlib.crc32(tag + data) & 0xFFFFFFFF))


def write_png(path: Path, w: int, h: int, row_fn) -> None:
    """Writes an RGBA8 PNG using filter 0 per row and maximum compression."""
    raw = bytearray()
    for y in range(h):
        raw.append(0)
        raw.extend(row_fn(y))
    png = (b"\x89PNG\r\n\x1a\n" +
           png_chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 6, 0, 0, 0)) +
           png_chunk(b"IDAT", zlib.compress(bytes(raw), 9)) +
           png_chunk(b"IEND", b""))
    path.write_bytes(png)


def band_row(w: int, y: int, band: int, bands: int) -> bytes:
    """A banded horizontal gradient; one unique row is reused within each band."""
    row = bytearray(w * 4)
    for x in range(w):
        i = x * 4
        row[i] = (x * 255) // max(1, w - 1)
        row[i + 1] = (band * 255) // max(1, bands - 1)
        row[i + 2] = ((x // 64 + band * 37) * 13) & 0xFF
        row[i + 3] = 255
    return bytes(row)


def make_banded(path: Path, w: int, h: int, band_h: int = 64) -> None:
    bands = (h + band_h - 1) // band_h
    cache = {}
    def row(y: int) -> bytes:
        b = min(bands - 1, y // band_h)
        if b not in cache:
            cache[b] = band_row(w, y, b, bands)
        return cache[b]
    write_png(path, w, h, row)


def make_alpha(path: Path, w: int, h: int) -> None:
    cx, cy = w / 2, h / 2
    cache = {}
    def row(y: int) -> bytes:
        if y in cache:
            return cache[y]
        out = bytearray(w * 4)
        for x in range(w):
            dx = (x - cx) / cx
            dy = (y - cy) / cy
            d = min(1.0, (dx * dx + dy * dy) ** 0.5)
            i = x * 4
            out[i] = int(255 * (1.0 - d))
            out[i + 1] = int(180 * d)
            out[i + 2] = int(90 + 120 * d)
            out[i + 3] = int(255 * (1.0 - d * 0.75))
        cache[y] = bytes(out)
        return cache[y]
    write_png(path, w, h, row)


def make_sprite(path: Path, w: int = 1024, h: int = 1024, cell: int = 256) -> None:
    cache = {}
    def row(y: int) -> bytes:
        if y in cache:
            return cache[y]
        cy = y // cell
        out = bytearray(w * 4)
        for x in range(w):
            cx = x // cell
            i = x * 4
            out[i] = (cx * 61 + cy * 17) & 0xFF
            out[i + 1] = (cx * 23 + cy * 71) & 0xFF
            out[i + 2] = (x + y) & 0xFF
            out[i + 3] = 255
        cache[y] = bytes(out)
        return cache[y]
    write_png(path, w, h, row)


def make_checker(path: Path, w: int, h: int, size: int = 32) -> None:
    cache = {}
    def row(y: int) -> bytes:
        if y in cache:
            return cache[y]
        out = bytearray(w * 4)
        for x in range(w):
            on = ((x // size) + (y // size)) & 1
            i = x * 4
            out[i] = 230 if on else 40
            out[i + 1] = 70 if on else 170
            out[i + 2] = 50 if on else 210
            out[i + 3] = 255
        cache[y] = bytes(out)
        return cache[y]
    write_png(path, w, h, row)


def write_html(name: str, body: str) -> None:
    (OUT / name).write_text(
        "<!doctype html><html><head><meta charset=utf-8>"
        "<style>html,body{margin:0;padding:0}</style>"
        f"</head><body>{body}</body></html>\n",
        encoding="utf-8",
    )


def make_jpeg(src: Path, dst: Path) -> bool:
    """Converts the hero PNG to JPEG with ffmpeg; keeps an existing file if ffmpeg is absent."""
    if dst.exists():
        return True
    try:
        subprocess.run(
            ["ffmpeg", "-loglevel", "error", "-y", "-i", str(src),
             "-q:v", "5", str(dst)],
            check=True,
        )
        return True
    except (OSError, subprocess.CalledProcessError):
        return False


def main() -> int:
    ap = argparse.ArgumentParser(description="Generate the #126 image-memory corpus")
    ap.add_argument("--force", action="store_true", help="rewrite existing PNG fixtures")
    args = ap.parse_args()
    OUT.mkdir(parents=True, exist_ok=True)

    fixtures = [
        ("hero_4000x3000.png", lambda p: make_banded(p, 4000, 3000)),
        ("alpha_800x600.png", lambda p: make_alpha(p, 800, 600)),
        ("sprite_1024x1024.png", lambda p: make_sprite(p)),
        ("offscreen_1200x900.png", lambda p: make_banded(p, 1200, 900)),
        ("offscreen_1600x1200.png", lambda p: make_banded(p, 1600, 1200)),
        ("tile_512x512.png", lambda p: make_checker(p, 512, 512)),
    ]
    for name, fn in fixtures:
        path = OUT / name
        if args.force or not path.exists():
            fn(path)

    hero_jpg = OUT / "hero_4000x3000.jpg"
    jpeg_ok = make_jpeg(OUT / "hero_4000x3000.png", hero_jpg)

    write_html("hero_png.html",
               '<img src="hero_4000x3000.png" width="400" height="300">'
               "<h1>Hero</h1>")
    jpg_ref = "hero_4000x3000.jpg" if jpeg_ok else "hero_4000x3000.png"
    write_html("hero_jpeg.html",
               f'<img src="{jpg_ref}" width="400" height="300">'
               "<h1>Hero</h1>")
    write_html("alpha.html",
               '<img src="alpha_800x600.png" width="400" height="300">'
               "<p>alpha</p>")
    write_html("sprite.html",
               '<div style="width:64px;height:64px;background-image:url(sprite_1024x1024.png);'
               'background-size:1024px 1024px;background-position:0 0"></div>'
               '<div style="width:64px;height:64px;background-image:url(sprite_1024x1024.png);'
               'background-size:1024px 1024px;background-position:-256px -256px"></div>'
               '<div style="width:64px;height:64px;background-image:url(sprite_1024x1024.png);'
               'background-size:1024px 1024px;background-position:-512px -512px"></div>'
               '<div style="width:64px;height:64px;background-image:url(sprite_1024x1024.png);'
               'background-size:1024px 1024px;background-position:-768px -768px"></div>')
    write_html("repeated.html",
               '<img src="hero_4000x3000.png" width="400" height="300">' +
               "".join('<img src="tile_512x512.png" width="512" height="512">'
                       for _ in range(11)) + "<p>end</p>")
    write_html("offscreen_many.html",
               '<img src="hero_4000x3000.png" width="400" height="300">' +
               "".join('<img src="tile_512x512.png" width="512" height="512">'
                       for _ in range(11)) +
               '<img src="offscreen_1600x1200.png" width="300" height="225">'
               "<p>end</p>")
    write_html("scroll.html",
               "".join('<img src="tile_512x512.png" width="512" height="512">'
                       for _ in range(10)) + "<p>end</p>")
    write_html("text_only.html",
               "<h1>Text only control</h1>" +
               "".join(f"<p>Paragraph {i} has no images and no decode work.</p>"
                       for i in range(40)))

    # Freeze exact bytes so the judge can reject an accidental corpus drift.
    manifest = {"generated_by": "tools/gen-image-corpus.py", "files": {}}
    for p in sorted(OUT.iterdir()):
        if p.name == "manifest.json":
            continue
        manifest["files"][p.name] = {
            "sha256": hashlib.sha256(p.read_bytes()).hexdigest(),
            "bytes": p.stat().st_size,
        }
    (OUT / "manifest.json").write_text(
        json.dumps(manifest, indent=2, sort_keys=True) + "\n", encoding="utf-8")

    print(f"corpus: {OUT}")
    for p in sorted(OUT.iterdir()):
        print(f"  {p.name:28s} {p.stat().st_size:>9d} bytes")
    return 0 if jpeg_ok else 1


if __name__ == "__main__":
    raise SystemExit(main())
