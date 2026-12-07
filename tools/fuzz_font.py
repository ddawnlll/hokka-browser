# SPDX-License-Identifier: Apache-2.0
# Copyright (c) 2026 The Anser Contributors

"""24/7 fuzz driver for Anser SFNT/WOFF1/WOFF2/OT/outline/raster & Unicode."""

from __future__ import annotations

import argparse
import hashlib
import os
import pathlib
import random
import shutil
import struct
import subprocess
import sys
import tempfile
import time

REPO_ROOT = pathlib.Path(__file__).resolve().parent.parent
BIN_DIR = REPO_ROOT / "build"
TARGET_PATH = BIN_DIR / ("font_fuzz_target.exe" if os.name == "nt" else "font_fuzz_target")
BATCH_SIZE = 64
BATCH_TIMEOUT_S = 10.0
MAX_INPUT_BYTES = 8192


def build_env() -> dict[str, str]:
    env = os.environ.copy()
    cc_wrapper = REPO_ROOT / "tools" / ("gcc_noavx.cmd" if os.name == "nt" else "clutch_cc.sh")
    if cc_wrapper.exists():
        env.setdefault("GOOSE_CC", str(cc_wrapper))
    return env


def resolve_goose() -> str:
    env_goose = os.environ.get("GOOSE")
    if env_goose:
        return env_goose
    installer = REPO_ROOT / "scripts" / "install-goose.sh"
    if installer.exists():
        res = subprocess.run([str(installer)], cwd=REPO_ROOT, capture_output=True, text=True, check=True)
        path = res.stdout.strip().splitlines()[-1].strip()
        if path:
            return path
    found = shutil.which("goose")
    if found:
        return found
    raise RuntimeError("goose binary not found; set GOOSE or run scripts/install-goose.sh")


def shaper_link_flags() -> tuple[list[str], list[str]]:
    if sys.platform == "darwin":
        return [], [
            "-framework", "CoreText",
            "-framework", "CoreGraphics",
            "-framework", "CoreFoundation",
            "-framework", "ImageIO",
            "-framework", "AppKit",
            "-lz",
        ]
    cflags = subprocess.check_output(["pkg-config", "--cflags", "harfbuzz", "freetype2"], text=True).split()
    libs = subprocess.check_output(["pkg-config", "--libs", "harfbuzz", "freetype2"], text=True).split()
    return ["-DHOKKA_USE_HARFBUZZ", *cflags], libs


def build_target() -> None:
    BIN_DIR.mkdir(parents=True, exist_ok=True)
    subprocess.run(["make", "core"], cwd=REPO_ROOT, check=True)
    goose_bin = resolve_goose()
    gen_c = BIN_DIR / "font_fuzz_target.c"
    cmd_goose = [goose_bin, "--standalone", "-o", str(gen_c), "tools/font_fuzz_target.goose"]
    print(f"[fuzz-build] {' '.join(cmd_goose)}", flush=True)
    subprocess.run(cmd_goose, cwd=REPO_ROOT, env=build_env(), check=True)

    cc = os.environ.get("CC", "cc")
    scflags, slibs = shaper_link_flags()
    cmd_cc = [
        cc, "-O2", *scflags,
        str(gen_c),
        str(REPO_ROOT / "tools" / "font_fuzz_shim.c"),
        str(BIN_DIR / "shaper.o"),
        *slibs, "-lm",
        "-o", str(TARGET_PATH),
    ]
    print(f"[fuzz-build] {' '.join(cmd_cc)}", flush=True)
    subprocess.run(cmd_cc, cwd=REPO_ROOT, env=build_env(), check=True)


def make_minimal_sfnt() -> bytes:
    """Build a minimal 6-table SFNT seed (head, hhea, maxp, hmtx, loca, glyf)."""
    tags = [b"glyf", b"head", b"hhea", b"hmtx", b"loca", b"maxp"]
    head = bytearray(54)
    struct.pack_into(">IIHH", head, 0, 0x00010000, 0x00010000, 1000, 0)
    struct.pack_into(">Hhhhh", head, 18, 1000, 0, 0, 500, 800)
    struct.pack_into(">HH", head, 50, 0, 0)  # indexToLocFormat = 0 (short)

    hhea = bytearray(36)
    struct.pack_into(">Ihhh", hhea, 0, 0x00010000, 800, -200, 0)
    struct.pack_into(">H", hhea, 34, 2)  # numberOfHMetrics = 2

    maxp = bytearray(6)
    struct.pack_into(">IH", maxp, 0, 0x00005000, 2)  # numGlyphs = 2

    hmtx = struct.pack(">HhHh", 500, 0, 600, 40)
    loca = struct.pack(">HHH", 0, 0, 16)

    glyf = bytearray(16)
    struct.pack_into(">hhhhh", glyf, 0, 1, 0, 0, 500, 700)
    struct.pack_into(">HH", glyf, 10, 2, 0)  # endPtsOfContours=[2], instrLen=0
    glyf[14:16] = b"\x00\x00"

    tables = {
        b"glyf": bytes(glyf),
        b"head": bytes(head),
        b"hhea": bytes(hhea),
        b"hmtx": hmtx,
        b"loca": loca,
        b"maxp": bytes(maxp),
    }
    num_t = len(tags)
    header = struct.pack(">IHHHH", 0x00010000, num_t, 64, 2, 32)
    off = 12 + num_t * 16
    dir_bytes = bytearray()
    body = bytearray()
    for tag in tags:
        td = tables[tag]
        dir_bytes.extend(struct.pack(">4sIII", tag, 0, off, len(td)))
        pad = (-len(td)) & 3
        body.extend(td + b"\x00" * pad)
        off += len(td) + pad
    return header + bytes(dir_bytes) + bytes(body)


def make_woff1_seed(sfnt: bytes) -> bytes:
    hdr = bytearray(44)
    struct.pack_into(">IIIIHHII", hdr, 0, 0x774F4646, 0x00010000, len(sfnt) + 44, 1, 0, 0, len(sfnt), 0)
    return bytes(hdr) + sfnt[12:32]


def make_woff2_seed() -> bytes:
    hdr = bytearray(48)
    struct.pack_into(">IIIIHHI", hdr, 0, 0x774F4632, 0x00010000, 64, 1, 0, 0, 128)
    return bytes(hdr) + b"\x00\x10\x00\x00" * 4


def initial_corpus() -> list[tuple[int, bytes]]:
    sfnt = make_minimal_sfnt()
    seeds: list[tuple[int, bytes]] = [
        (0, sfnt),
        (1, make_woff1_seed(sfnt)),
        (2, make_woff2_seed()),
        (3, b"Hello (world) 123"),
        (3, "سلام العالم 2026".encode()),
        (3, "שלום \u2067(abc [123])\u2069!".encode()),
        (3, ("e\u0301\u200d👨‍👩‍👧‍👦日本語" + "\u202e" * 32).encode()),
        (3, ("\u2066\u2067\u2068" * 50 + "\u2069" * 150).encode()),
    ]
    win_arial = pathlib.Path(r"C:\Windows\Fonts\arial.ttf")
    if win_arial.exists():
        raw = win_arial.read_bytes()
        seeds.append((0, raw[: min(len(raw), 4096)]))
    return seeds


def mutate_payload(rng: random.Random, kind: int, base: bytes) -> bytes:
    if not base:
        return b"\x00\x01\x02\x03"
    buf = bytearray(base[:MAX_INPUT_BYTES])
    ops = rng.randint(1, 5)
    for _ in range(ops):
        choice = rng.randrange(6)
        if choice == 0 and len(buf) > 0:
            buf[rng.randrange(len(buf))] ^= 1 << rng.randrange(8)
        elif choice == 1 and len(buf) > 0:
            buf[rng.randrange(len(buf))] = rng.choice([0, 1, 0x7F, 0x80, 0xFF])
        elif choice == 2 and len(buf) >= 4:
            off = rng.randrange(len(buf) - 3)
            val = rng.choice([0, 1, 2, 255, 0x7FFF, 0xFFFF, 0x7FFFFFFF, 0xFFFFFFFF])
            struct.pack_into(">I" if kind < 3 else "<I", buf, off, val)
        elif choice == 3 and len(buf) > 4:
            cut = rng.randrange(1, len(buf))
            del buf[cut : min(len(buf), cut + rng.randint(1, 16))]
        elif choice == 4 and len(buf) < MAX_INPUT_BYTES - 32:
            ins = bytes(rng.randrange(256) for _ in range(rng.randint(1, 32)))
            pos = rng.randrange(len(buf) + 1)
            buf[pos:pos] = ins
        elif choice == 5 and kind == 3 and len(buf) < MAX_INPUT_BYTES - 12:
            token = rng.choice(
                [b"\xe2\x81\xa6", b"\xe2\x81\xa7", b"\xe2\x81\xa9", b"\xe2\x80\xae", b"\xd8\xa7", b"\xf0\x9f\x98\x80"]
            )
            pos = rng.randrange(len(buf) + 1)
            buf[pos:pos] = token * rng.randint(1, 4)
    return bytes(buf[:MAX_INPUT_BYTES])


def pack_batch(items: list[tuple[int, bytes]]) -> bytes:
    parts = [struct.pack("<I", len(items))]
    for kind, data in items:
        parts.append(struct.pack("<BI", kind, len(data)))
        parts.append(data)
    return b"".join(parts)


def run_batch_file(batch_path: pathlib.Path, items: list[tuple[int, bytes]]) -> str:
    batch_path.write_bytes(pack_batch(items))
    try:
        proc = subprocess.run(
            [str(TARGET_PATH), str(batch_path)],
            cwd=REPO_ROOT,
            env=build_env(),
            capture_output=True,
            timeout=BATCH_TIMEOUT_S,
        )
    except subprocess.TimeoutExpired:
        return "timeout"
    if proc.returncode != 0:
        return "crash"
    return "ok"


def isolate_culprit(
    batch_path: pathlib.Path, items: list[tuple[int, bytes]]
) -> tuple[str, tuple[int, bytes]] | None:
    lo = 0
    hi = len(items)
    last_kind = "crash"
    while hi - lo > 1:
        mid = (lo + hi) // 2
        res = run_batch_file(batch_path, items[lo:mid])
        if res != "ok":
            last_kind = res
            hi = mid
        else:
            lo = mid
    res = run_batch_file(batch_path, [items[lo]])
    if res != "ok":
        return res, items[lo]
    return last_kind, items[lo]


def save_artifact(crash_dir: pathlib.Path, kind: str, item: tuple[int, bytes]) -> pathlib.Path:
    crash_dir.mkdir(parents=True, exist_ok=True)
    tkind, data = item
    framed = bytes([tkind]) + data
    digest = hashlib.sha256(framed).hexdigest()[:12]
    prefix = "timeout" if kind == "timeout" else "crash"
    out = crash_dir / f"{prefix}-{digest}.bin"
    out.write_bytes(framed)
    return out


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--max-iters", type=int, default=0, help="0 runs forever")
    parser.add_argument("--seed", type=int, default=20261205)
    args = parser.parse_args()

    build_target()
    rng = random.Random(args.seed)
    corpus = initial_corpus()
    crash_dir = pathlib.Path(os.environ.get("LAPTOP_CRASH_DIR", str(REPO_ROOT / "build" / "crashes")))

    iters = 0
    crashes = 0
    timeouts = 0
    started = time.monotonic()
    last_log = started

    with tempfile.TemporaryDirectory() as td:
        batch_path = pathlib.Path(td) / "batch.bin"
        while args.max_iters == 0 or iters < args.max_iters:
            n_items = BATCH_SIZE
            if args.max_iters > 0:
                n_items = min(BATCH_SIZE, args.max_iters - iters)
            items = [
                (k, mutate_payload(rng, k, base))
                for k, base in (rng.choice(corpus) for _ in range(n_items))
            ]
            res = run_batch_file(batch_path, items)
            if res != "ok":
                found = isolate_culprit(batch_path, items)
                if found is not None:
                    fkind, fitem = found
                    if fkind == "timeout":
                        timeouts += 1
                    else:
                        crashes += 1
                    art = save_artifact(crash_dir, fkind, fitem)
                    print(f"[!] {fkind} saved: {art}", flush=True)
            iters += n_items

            now = time.monotonic()
            if now - last_log >= 10.0 or (args.max_iters > 0 and iters >= args.max_iters):
                dt = max(now - started, 1e-6)
                print(
                    f"[fuzz] iters={iters} rate={iters / dt:.1f}/s "
                    f"crashes={crashes} timeouts={timeouts} elapsed={dt:.1f}s",
                    flush=True,
                )
                last_log = now

    return 0 if (crashes == 0 and timeouts == 0) else 1


if __name__ == "__main__":
    raise SystemExit(main())
