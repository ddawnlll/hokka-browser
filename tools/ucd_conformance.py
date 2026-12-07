# SPDX-License-Identifier: Apache-2.0
# Copyright (c) 2026 The Anser Contributors

"""Run official Unicode UCD conformance tests and system-font stress checks."""

from __future__ import annotations

import os
import pathlib
import shutil
import struct
import subprocess
import tempfile
import urllib.request
from collections import Counter

REPO_ROOT = pathlib.Path(__file__).resolve().parent.parent
UCD_DIR = pathlib.Path(os.environ.get("HOKKA_UCD_DIR", "/home/quant/.cache/ucd"))
BIN_DIR = REPO_ROOT / "build"
RUNNER_PATH = BIN_DIR / ("ucd_runner.exe" if os.name == "nt" else "ucd_runner")

UCD_SOURCES = {
    "BidiTest.txt": "https://www.unicode.org/Public/UCD/latest/ucd/BidiTest.txt",
    "BidiCharacterTest.txt": (
        "https://www.unicode.org/Public/UCD/latest/ucd/BidiCharacterTest.txt"
    ),
    "GraphemeBreakTest.txt": (
        "https://www.unicode.org/Public/UCD/latest/ucd/auxiliary/GraphemeBreakTest.txt"
    ),
    "ArabicShaping.txt": "https://www.unicode.org/Public/UCD/latest/ucd/ArabicShaping.txt",
}

BIDI_CLASS_CP = {
    "L": 0x0041,
    "R": 0x05D0,
    "AL": 0x0627,
    "EN": 0x0030,
    "ES": 0x002B,
    "ET": 0x0023,
    "AN": 0x0660,
    "CS": 0x002C,
    "NSM": 0x0300,
    "BN": 0x200B,
    "B": 0x000A,
    "S": 0x0009,
    "WS": 0x0020,
    "ON": 0x0021,
    "LRI": 0x2066,
    "RLI": 0x2067,
    "FSI": 0x2068,
    "PDI": 0x2069,
    "LRE": 0x202A,
    "RLE": 0x202B,
    "LRO": 0x202D,
    "RLO": 0x202E,
    "PDF": 0x202C,
}

ISOLATE_CPS = {0x2066, 0x2067, 0x2068, 0x2069}
EXPLICIT_CPS = {0x202A, 0x202B, 0x202C, 0x202D, 0x202E}
COMMON_BRACKETS = {
    0x0028,
    0x0029,
    0x005B,
    0x005D,
    0x007B,
    0x007D,
    0x003C,
    0x003E,
    0x00AB,
    0x00BB,
    0x2039,
    0x203A,
    0x300C,
    0x300D,
    0x300E,
    0x300F,
    0x3010,
    0x3011,
    0xFF08,
    0xFF09,
    0xFF3B,
    0xFF3D,
    0xFF5B,
    0xFF5D,
}

ARABIC_JOIN_UCD_TO_CODE = {
    "U": 0,
    "R": 1,
    "D": 2,
    "C": 2,  # Join_Causing (e.g. U+0640 Tatweel) acts as DualJoining in Shaping
    "T": 3,
    "L": 4,
}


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


def ensure_ucd_files() -> None:
    UCD_DIR.mkdir(parents=True, exist_ok=True)
    for name, url in UCD_SOURCES.items():
        dst = UCD_DIR / name
        if dst.exists() and dst.stat().st_size > 0:
            continue
        print(f"[fetch] {url} -> {dst}")
        req = urllib.request.Request(url, headers={"User-Agent": "hokka-ucd-audit/1.0"})
        with urllib.request.urlopen(req, timeout=60) as resp:
            dst.write_bytes(resp.read())


def build_runner() -> None:
    BIN_DIR.mkdir(parents=True, exist_ok=True)
    goose_bin = resolve_goose()
    cmd = [goose_bin, "build", "-O2", "-o", str(RUNNER_PATH), "tools/ucd_runner.goose"]
    print(f"[build] {' '.join(cmd)}")
    subprocess.run(cmd, cwd=REPO_ROOT, env=build_env(), check=True)


def run_batch(mode: str, payload: bytes) -> bytes:
    with tempfile.TemporaryDirectory() as td:
        tdir = pathlib.Path(td)
        in_path = tdir / "in.bin"
        out_path = tdir / "out.bin"
        in_path.write_bytes(payload)
        subprocess.run(
            [str(RUNNER_PATH), mode, str(in_path), str(out_path)],
            cwd=REPO_ROOT,
            env=build_env(),
            check=True,
        )
        return out_path.read_bytes()


def pack_bidi_cases(cases: list[tuple[int, list[int]]]) -> bytes:
    parts = [struct.pack("<I", len(cases))]
    for dmode, cps in cases:
        parts.append(struct.pack("<BI", dmode, len(cps)))
        if cps:
            parts.append(struct.pack(f"<{len(cps)}I", *cps))
    return b"".join(parts)


def unpack_bidi_results(raw: bytes) -> list[tuple[int, list[int], list[int]]]:
    pos = 0
    (n,) = struct.unpack_from("<I", raw, pos)
    pos += 4
    out: list[tuple[int, list[int], list[int]]] = []
    for _ in range(n):
        para_lvl = raw[pos]
        pos += 1
        (lcnt,) = struct.unpack_from("<I", raw, pos)
        pos += 4
        levels = list(raw[pos : pos + lcnt])
        pos += lcnt
        (ocnt,) = struct.unpack_from("<I", raw, pos)
        pos += 4
        order = list(struct.unpack_from(f"<{ocnt}I", raw, pos))
        pos += 4 * ocnt
        out.append((para_lvl, levels, order))
    return out


def eval_bidi_case(
    cps: list[int],
    exp_levels: list[int | None],
    exp_reorder: list[int],
    got_levels: list[int],
    got_order: list[int],
) -> tuple[bool, bool, str]:
    levels_ok = True
    for i, elvl in enumerate(exp_levels):
        if elvl is not None and got_levels[i] != elvl:
            levels_ok = False
            break
    kept_order = [idx for idx in got_order if idx < len(exp_levels) and exp_levels[idx] is not None]
    reorder_ok = kept_order == exp_reorder
    if levels_ok and reorder_ok:
        return True, True, "ok"

    cp_set = set(cps)
    if cp_set & ISOLATE_CPS:
        cat = "isolate_X5_X6_X10"
    elif cp_set & EXPLICIT_CPS:
        cat = "explicit_LRE_RLE_PDF"
    elif cp_set & COMMON_BRACKETS:
        cat = "brackets_N0_or_neutral"
    elif not levels_ok:
        cat = "weak_neutral_or_class"
    else:
        cat = "reorder_L1_L2_only"
    return levels_ok, reorder_ok, cat


def run_bidi_test() -> None:
    path = UCD_DIR / "BidiTest.txt"
    exp_levels: list[int | None] = []
    exp_reorder: list[int] = []

    pending_inputs: list[tuple[int, list[int]]] = []
    pending_meta: list[tuple[int, list[int], list[int | None], list[int]]] = []

    total = 0
    passed = 0
    levels_passed = 0
    reorder_passed = 0
    cats: Counter[str] = Counter()
    samples: list[str] = []

    def flush() -> None:
        nonlocal total, passed, levels_passed, reorder_passed
        if not pending_inputs:
            return
        results = unpack_bidi_results(run_batch("bidi-batch", pack_bidi_cases(pending_inputs)))
        for (_, cps, elvls, erdr), (_, glvls, grdr) in zip(pending_meta, results, strict=True):
            total += 1
            lok, rok, cat = eval_bidi_case(cps, elvls, erdr, glvls, grdr)
            if lok:
                levels_passed += 1
            if rok:
                reorder_passed += 1
            if lok and rok:
                passed += 1
            else:
                cats[cat] += 1
                if len(samples) < 5:
                    samples.append(f"cat={cat} exp_lvls={elvls} got_lvls={glvls}")
        pending_inputs.clear()
        pending_meta.clear()

    dir_bits = ((1, 2), (2, 0), (4, 1))
    with path.open("r", encoding="utf-8") as fh:
        for raw_line in fh:
            line = raw_line.split("#", 1)[0].strip()
            if not line:
                continue
            if line.startswith("@Levels:"):
                toks = line[len("@Levels:") :].strip().split()
                exp_levels = [None if t == "x" else int(t) for t in toks]
                continue
            if line.startswith("@Reorder:"):
                toks = line[len("@Reorder:") :].strip().split()
                exp_reorder = [int(t) for t in toks]
                continue
            if ";" not in line:
                continue
            cls_str, mask_str = line.split(";", 1)
            cps = [BIDI_CLASS_CP[tok] for tok in cls_str.strip().split()]
            bitset = int(mask_str.strip(), 16)
            for bit, dmode in dir_bits:
                if bitset & bit:
                    pending_inputs.append((dmode, cps))
                    pending_meta.append((dmode, cps, list(exp_levels), list(exp_reorder)))
            if len(pending_inputs) >= 40000:
                flush()
    flush()

    pct = (100.0 * passed / total) if total else 0.0
    lpct = (100.0 * levels_passed / total) if total else 0.0
    rpct = (100.0 * reorder_passed / total) if total else 0.0
    print(f"\n=== UAX #9 BidiTest.txt ({total} cases) ===")
    print(f"  Full pass:    {passed}/{total} ({pct:.2f}%)")
    print(f"  Levels pass:  {levels_passed}/{total} ({lpct:.2f}%)")
    print(f"  Reorder pass: {reorder_passed}/{total} ({rpct:.2f}%)")
    if cats:
        print(f"  Failure categories: {dict(cats.most_common())}")
        for s in samples:
            print(f"    sample: {s}")


def run_bidi_character_test() -> None:
    path = UCD_DIR / "BidiCharacterTest.txt"
    pending_inputs: list[tuple[int, list[int]]] = []
    pending_meta: list[tuple[int, list[int], int, list[int | None], list[int]]] = []

    total = 0
    passed = 0
    para_ok_cnt = 0
    cats: Counter[str] = Counter()
    samples: list[str] = []

    def flush() -> None:
        nonlocal total, passed, para_ok_cnt
        if not pending_inputs:
            return
        results = unpack_bidi_results(run_batch("bidi-batch", pack_bidi_cases(pending_inputs)))
        for (dmode, cps, epara, elvls, erdr), (gpara, glvls, grdr) in zip(
            pending_meta, results, strict=True
        ):
            total += 1
            if gpara == epara:
                para_ok_cnt += 1
            lok, rok, cat = eval_bidi_case(cps, elvls, erdr, glvls, grdr)
            if gpara == epara and lok and rok:
                passed += 1
            else:
                if gpara != epara and lok and rok:
                    cat = "para_dir_detect"
                cats[cat] += 1
                if len(samples) < 5:
                    hex_cps = " ".join(f"{c:04X}" for c in cps[:10])
                    samples.append(f"cat={cat} dir={dmode} cps=[{hex_cps}] para={gpara}/{epara}")
        pending_inputs.clear()
        pending_meta.clear()

    with path.open("r", encoding="utf-8") as fh:
        for raw_line in fh:
            line = raw_line.split("#", 1)[0].strip()
            if not line:
                continue
            fields = [f.strip() for f in line.split(";")]
            if len(fields) < 5:
                continue
            cps = [int(h, 16) for h in fields[0].split()]
            dmode = int(fields[1])
            epara = int(fields[2])
            elvls = [None if t == "x" else int(t) for t in fields[3].split()]
            erdr = [int(t) for t in fields[4].split()] if fields[4] else []
            pending_inputs.append((dmode, cps))
            pending_meta.append((dmode, cps, epara, elvls, erdr))
            if len(pending_inputs) >= 40000:
                flush()
    flush()

    pct = (100.0 * passed / total) if total else 0.0
    ppct = (100.0 * para_ok_cnt / total) if total else 0.0
    print(f"\n=== UAX #9 BidiCharacterTest.txt ({total} cases) ===")
    print(f"  Full pass:       {passed}/{total} ({pct:.2f}%)")
    print(f"  Para-level pass: {para_ok_cnt}/{total} ({ppct:.2f}%)")
    if cats:
        print(f"  Failure categories: {dict(cats.most_common())}")
        for s in samples:
            print(f"    sample: {s}")


def classify_grapheme_failure(cps: list[int]) -> str:
    cp_set = set(cps)
    if 0x200D in cp_set:
        return "ZWJ_Emoji_or_InCB"
    if any(0x1F1E6 <= c <= 0x1F1FF for c in cps):
        return "Regional_Indicator"
    if any(c in {0x200C, 0x0903, 0x093E, 0x0600} for c in cps):
        return "Prepend_or_SpacingMark"
    if any(0x0900 <= c <= 0x0DFF for c in cps):
        return "Indic_InCB_or_Mark"
    if any(c >= 0x1F000 for c in cps):
        return "Extended_Pictographic"
    return "Other_UCD_property"


def run_grapheme_test() -> None:
    path = UCD_DIR / "GraphemeBreakTest.txt"
    expected: list[tuple[list[int], bytes, list[int]]] = []
    parts = [struct.pack("<I", 0)]

    with path.open("r", encoding="utf-8") as fh:
        for raw_line in fh:
            line = raw_line.split("#", 1)[0].strip()
            if not line:
                continue
            tokens = line.split()
            cps: list[int] = []
            buf = bytearray()
            breaks: list[int] = [0]
            for tok in tokens:
                if tok == "\u00f7":
                    if len(buf) > 0 and breaks[-1] != len(buf):
                        breaks.append(len(buf))
                elif tok == "\u00d7":
                    continue
                else:
                    cp = int(tok, 16)
                    cps.append(cp)
                    buf.extend(chr(cp).encode("utf-8"))
            if breaks[-1] != len(buf):
                breaks.append(len(buf))
            raw_b = bytes(buf)
            expected.append((cps, raw_b, breaks))
            parts.append(struct.pack("<I", len(raw_b)) + raw_b)

    parts[0] = struct.pack("<I", len(expected))
    raw_out = run_batch("grapheme-batch", b"".join(parts))

    pos = 0
    (n,) = struct.unpack_from("<I", raw_out, pos)
    pos += 4
    passed = 0
    stuck = 0
    cats: Counter[str] = Counter()
    samples: list[str] = []

    for i in range(n):
        status = raw_out[pos]
        pos += 1
        (bcnt,) = struct.unpack_from("<I", raw_out, pos)
        pos += 4
        got_breaks = list(struct.unpack_from(f"<{bcnt}I", raw_out, pos))
        pos += 4 * bcnt
        cps, _, exp_breaks = expected[i]
        if status != 0:
            stuck += 1
            cats["stuck_non_progress"] += 1
        elif got_breaks == exp_breaks:
            passed += 1
        else:
            cat = classify_grapheme_failure(cps)
            cats[cat] += 1
            if len(samples) < 6:
                hex_s = " ".join(f"{c:04X}" for c in cps)
                samples.append(f"cat={cat} [{hex_s}] exp={exp_breaks} got={got_breaks}")

    pct = (100.0 * passed / n) if n else 0.0
    print(f"\n=== UAX #29 GraphemeBreakTest.txt ({n} cases) ===")
    print(f"  Pass: {passed}/{n} ({pct:.2f}%), infinite-loop/stuck={stuck}")
    if cats:
        print(f"  Failure categories: {dict(cats.most_common())}")
        for s in samples:
            print(f"    sample: {s}")


def run_arabic_shaping_test() -> None:
    path = UCD_DIR / "ArabicShaping.txt"
    entries: list[tuple[int, str, str]] = []
    with path.open("r", encoding="utf-8") as fh:
        for raw_line in fh:
            line = raw_line.split("#", 1)[0].strip()
            if not line:
                continue
            fields = [f.strip() for f in line.split(";")]
            if len(fields) < 4:
                continue
            entries.append((int(fields[0], 16), fields[2], fields[3]))

    payload = bytearray(struct.pack("<I", len(entries)))
    for cp, _, _ in entries:
        payload.extend(struct.pack("<I", cp))
    raw_out = run_batch("arabic-batch", bytes(payload))
    (cnt,) = struct.unpack_from("<I", raw_out, 0)
    got = raw_out[4 : 4 + cnt]

    bmp_total = 0
    bmp_pass = 0
    full_pass = 0
    miss_groups: Counter[str] = Counter()

    for idx, (cp, jtype, jgroup) in enumerate(entries):
        exp = ARABIC_JOIN_UCD_TO_CODE.get(jtype, 255)
        ok = exp != 255 and got[idx] == exp
        if ok:
            full_pass += 1
        else:
            miss_groups[f"{jtype}:{jgroup}"] += 1
        if 0x0600 <= cp <= 0x06FF:
            bmp_total += 1
            if ok:
                bmp_pass += 1

    fpct = (100.0 * full_pass / len(entries)) if entries else 0.0
    bpct = (100.0 * bmp_pass / bmp_total) if bmp_total else 0.0
    print(f"\n=== ArabicShaping.txt ({len(entries)} total, {bmp_total} in U+0600..06FF) ===")
    print(f"  U+0600..06FF match: {bmp_pass}/{bmp_total} ({bpct:.2f}%)")
    print(f"  Full UCD match:     {full_pass}/{len(entries)} ({fpct:.2f}%)")
    if miss_groups:
        print(f"  Top misses (UCD type:group): {dict(miss_groups.most_common(8))}")


def run_real_system_fonts() -> None:
    print("\n=== Real System Fonts: skipped (Hokka uses CoreText/HarfBuzz+FreeType via core/shaper.c) ===")


def main() -> int:
    ensure_ucd_files()
    build_runner()
    run_bidi_test()
    run_bidi_character_test()
    run_grapheme_test()
    run_arabic_shaping_test()
    run_real_system_fonts()
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
