# SPDX-License-Identifier: Apache-2.0
# Copyright (c) 2026 The Anser Contributors

"""Generate compact sorted UCD range LUTs in `font/unicode_data.goose`."""

from __future__ import annotations

import os
import pathlib
import urllib.request

REPO_ROOT = pathlib.Path(__file__).resolve().parent.parent
UCD_DIR = pathlib.Path(os.environ.get("HOKKA_UCD_DIR", "/home/quant/.cache/ucd"))
OUT_PATH = REPO_ROOT / "tools" / "unicode_data.goose"

UCD_FILES = {
    "DerivedBidiClass.txt": (
        "https://www.unicode.org/Public/UCD/latest/ucd/extracted/DerivedBidiClass.txt"
    ),
    "BidiBrackets.txt": "https://www.unicode.org/Public/UCD/latest/ucd/BidiBrackets.txt",
    "BidiMirroring.txt": "https://www.unicode.org/Public/UCD/latest/ucd/BidiMirroring.txt",
    "GraphemeBreakProperty.txt": (
        "https://www.unicode.org/Public/UCD/latest/ucd/auxiliary/GraphemeBreakProperty.txt"
    ),
    "emoji-data.txt": "https://www.unicode.org/Public/UCD/latest/ucd/emoji/emoji-data.txt",
    "DerivedCoreProperties.txt": (
        "https://www.unicode.org/Public/UCD/latest/ucd/DerivedCoreProperties.txt"
    ),
    "ArabicShaping.txt": "https://www.unicode.org/Public/UCD/latest/ucd/ArabicShaping.txt",
    "DerivedGeneralCategory.txt": (
        "https://www.unicode.org/Public/UCD/latest/ucd/extracted/DerivedGeneralCategory.txt"
    ),
}

BIDI_CLASS_MAP = {
    "L": 0,
    "Left_To_Right": 0,
    "R": 1,
    "Right_To_Left": 1,
    "AL": 2,
    "Arabic_Letter": 2,
    "EN": 3,
    "European_Number": 3,
    "ES": 4,
    "European_Separator": 4,
    "ET": 5,
    "European_Terminator": 5,
    "AN": 6,
    "Arabic_Number": 6,
    "CS": 7,
    "Common_Separator": 7,
    "NSM": 8,
    "Nonspacing_Mark": 8,
    "BN": 9,
    "Boundary_Neutral": 9,
    "B": 10,
    "Paragraph_Separator": 10,
    "S": 11,
    "Segment_Separator": 11,
    "WS": 12,
    "White_Space": 12,
    "ON": 13,
    "Other_Neutral": 13,
    "LRI": 14,
    "Left_To_Right_Isolate": 14,
    "RLI": 15,
    "Right_To_Left_Isolate": 15,
    "FSI": 16,
    "First_Strong_Isolate": 16,
    "PDI": 17,
    "Pop_Directional_Isolate": 17,
    "LRE": 18,
    "Left_To_Right_Embedding": 18,
    "RLE": 19,
    "Right_To_Left_Embedding": 19,
    "LRO": 20,
    "Left_To_Right_Override": 20,
    "RLO": 21,
    "Right_To_Left_Override": 21,
    "PDF": 22,
    "Pop_Directional_Format": 22,
}

GBP_MAP = {
    "Other": 0,
    "CR": 1,
    "LF": 2,
    "Control": 3,
    "Extend": 4,
    "ZWJ": 5,
    "Regional_Indicator": 6,
    "Prepend": 7,
    "SpacingMark": 8,
    "L": 9,
    "V": 10,
    "T": 11,
    "LV": 12,
    "LVT": 13,
}

INCB_MAP = {"Linker": 1, "Consonant": 2, "Extend": 3}
ARABIC_MAP = {"U": 0, "R": 1, "D": 2, "C": 2, "T": 3, "L": 4}


def ensure_downloads() -> None:
    UCD_DIR.mkdir(parents=True, exist_ok=True)
    for name, url in UCD_FILES.items():
        dst = UCD_DIR / name
        if dst.exists() and dst.stat().st_size > 0:
            continue
        print(f"[fetch] {url} -> {dst.relative_to(REPO_ROOT)}")
        req = urllib.request.Request(url, headers={"User-Agent": "anser-ucd-gen/1.0"})
        with urllib.request.urlopen(req, timeout=60) as resp:
            dst.write_bytes(resp.read())


def parse_cp_range(tok: str) -> tuple[int, int]:
    if ".." in tok:
        a, b = tok.split("..", 1)
        return int(a, 16), int(b, 16)
    v = int(tok, 16)
    return v, v


def coalesce_u8(arr: list[int]) -> list[int]:
    out: list[int] = []
    prev = -1
    for cp, val in enumerate(arr):
        if val != prev:
            out.append((cp << 8) | val)
            prev = val
    return out


def build_bidi_ranges() -> tuple[list[int], list[int]]:
    arr = [0] * 0x110000
    path = UCD_DIR / "DerivedBidiClass.txt"
    missing_rules: list[tuple[int, int, int]] = []
    explicit_rules: list[tuple[int, int, int]] = []

    with path.open("r", encoding="utf-8") as fh:
        for raw in fh:
            if raw.startswith("# @missing:"):
                body = raw[len("# @missing:") :].strip()
                if ";" in body:
                    rtok, ctok = [x.strip() for x in body.split(";", 1)]
                    lo, hi = parse_cp_range(rtok)
                    missing_rules.append((lo, hi, BIDI_CLASS_MAP[ctok]))
                continue
            line = raw.split("#", 1)[0].strip()
            if not line or ";" not in line:
                continue
            rtok, ctok = [x.strip() for x in line.split(";", 1)]
            lo, hi = parse_cp_range(rtok)
            explicit_rules.append((lo, hi, BIDI_CLASS_MAP[ctok]))

    for lo, hi, cls in missing_rules:
        arr[lo : hi + 1] = [cls] * (hi - lo + 1)
    for lo, hi, cls in explicit_rules:
        arr[lo : hi + 1] = [cls] * (hi - lo + 1)
    return coalesce_u8(arr), arr[:128]


def build_brackets() -> tuple[list[int], list[int]]:
    items: list[tuple[int, int, int]] = []
    with (UCD_DIR / "BidiBrackets.txt").open("r", encoding="utf-8") as fh:
        for raw in fh:
            line = raw.split("#", 1)[0].strip()
            if not line:
                continue
            fields = [x.strip() for x in line.split(";")]
            cp = int(fields[0], 16)
            pair = int(fields[1], 16)
            kind = 1 if fields[2] == "o" else 2
            items.append((cp, (pair << 2) | kind, kind))
    items.sort(key=lambda x: x[0])
    return [x[0] for x in items], [x[1] for x in items]


def build_mirroring() -> tuple[list[int], list[int]]:
    items: list[tuple[int, int]] = []
    with (UCD_DIR / "BidiMirroring.txt").open("r", encoding="utf-8") as fh:
        for raw in fh:
            line = raw.split("#", 1)[0].strip()
            if not line or ";" not in line:
                continue
            a, b = [x.strip() for x in line.split(";", 1)]
            items.append((int(a, 16), int(b, 16)))
    items.sort(key=lambda x: x[0])
    return [x[0] for x in items], [x[1] for x in items]


def build_gbp_ranges() -> list[int]:
    gbp = [0] * 0x110000
    ext = [0] * 0x110000
    incb = [0] * 0x110000

    with (UCD_DIR / "GraphemeBreakProperty.txt").open("r", encoding="utf-8") as fh:
        for raw in fh:
            line = raw.split("#", 1)[0].strip()
            if not line or ";" not in line:
                continue
            rtok, ptok = [x.strip() for x in line.split(";", 1)]
            if ptok in GBP_MAP:
                lo, hi = parse_cp_range(rtok)
                gbp[lo : hi + 1] = [GBP_MAP[ptok]] * (hi - lo + 1)

    with (UCD_DIR / "emoji-data.txt").open("r", encoding="utf-8") as fh:
        for raw in fh:
            line = raw.split("#", 1)[0].strip()
            if not line or ";" not in line:
                continue
            rtok, ptok = [x.strip() for x in line.split(";", 1)]
            if ptok == "Extended_Pictographic":
                lo, hi = parse_cp_range(rtok)
                ext[lo : hi + 1] = [0x10] * (hi - lo + 1)

    with (UCD_DIR / "DerivedCoreProperties.txt").open("r", encoding="utf-8") as fh:
        for raw in fh:
            line = raw.split("#", 1)[0].strip()
            if not line or ";" not in line:
                continue
            fields = [x.strip() for x in line.split(";")]
            if len(fields) >= 3 and fields[1] == "InCB" and fields[2] in INCB_MAP:
                lo, hi = parse_cp_range(fields[0])
                code = INCB_MAP[fields[2]] << 5
                incb[lo : hi + 1] = [code] * (hi - lo + 1)

    packed = [gbp[i] | ext[i] | incb[i] for i in range(0x110000)]
    return coalesce_u8(packed)


def build_arabic_join_ranges() -> list[int]:
    arr = [0] * 0x110000
    with (UCD_DIR / "DerivedGeneralCategory.txt").open("r", encoding="utf-8") as fh:
        for raw in fh:
            line = raw.split("#", 1)[0].strip()
            if not line or ";" not in line:
                continue
            rtok, cat = [x.strip() for x in line.split(";", 1)]
            if cat in {"Mn", "Me", "Cf"}:
                lo, hi = parse_cp_range(rtok)
                arr[lo : hi + 1] = [3] * (hi - lo + 1)

    with (UCD_DIR / "ArabicShaping.txt").open("r", encoding="utf-8") as fh:
        for raw in fh:
            line = raw.split("#", 1)[0].strip()
            if not line:
                continue
            fields = [x.strip() for x in line.split(";")]
            if len(fields) >= 3 and fields[2] in ARABIC_MAP:
                cp = int(fields[0], 16)
                arr[cp] = ARABIC_MAP[fields[2]]
    return coalesce_u8(arr)


def fmt_u32_array(name: str, vals: list[int], per_line: int = 8) -> str:
    lines = [f"const {name}: u32[{len(vals)}] = ["]
    for i in range(0, len(vals), per_line):
        chunk = ", ".join(f"0x{v:08X}" for v in vals[i : i + per_line])
        lines.append(f"    {chunk},")
    lines.append("];")
    return "\n".join(lines)


def fmt_u8_array(name: str, vals: list[int], per_line: int = 16) -> str:
    lines = [f"const {name}: u8[{len(vals)}] = ["]
    for i in range(0, len(vals), per_line):
        chunk = ", ".join(str(v) for v in vals[i : i + per_line])
        lines.append(f"    {chunk},")
    lines.append("];")
    return "\n".join(lines)


def main() -> int:
    ensure_downloads()
    bidi_ranges, ascii_lut = build_bidi_ranges()
    brk_cp, brk_info = build_brackets()
    mir_src, mir_dst = build_mirroring()
    gbp_ranges = build_gbp_ranges()
    arab_ranges = build_arabic_join_ranges()

    parts = [
        "// SPDX-License-Identifier: Apache-2.0",
        "// Copyright (c) 2026 The Anser Contributors",
        "",
        "// Auto-generated from official Unicode UCD tables by `tools/gen_ucd_tables.py`.",
        "// Compact sorted range and pair LUTs with O(log N) lookup (`namespace anser`).",
        "namespace anser;",
        "",
        fmt_u8_array("UCD_BIDI_ASCII_LUT", ascii_lut),
        "",
        fmt_u32_array("UCD_BIDI_RANGES", bidi_ranges),
        "",
        fmt_u32_array("UCD_BRACKET_CP", brk_cp),
        "",
        fmt_u32_array("UCD_BRACKET_INFO", brk_info),
        "",
        fmt_u32_array("UCD_MIRROR_SRC", mir_src),
        "",
        fmt_u32_array("UCD_MIRROR_DST", mir_dst),
        "",
        fmt_u32_array("UCD_GBP_RANGES", gbp_ranges),
        "",
        fmt_u32_array("UCD_ARABIC_JOIN_RANGES", arab_ranges),
        "",
        "fn ucd_range_lookup(table: const u32[:], cp: u32) -> u8 {",
        "    guard table.len > 0 && cp <= 0x10FFFF else { return 0; }",
        "    var lo: i64 = 0;",
        "    var hi: i64 = table.len - 1;",
        "    var best: i64 = 0;",
        "    while lo <= hi {",
        "        let mid = lo + ((hi - lo) >> 1);",
        "        let start_cp = table[mid] >> 8;",
        "        if start_cp <= cp {",
        "            best = mid;",
        "            lo = mid + 1;",
        "        } else {",
        "            hi = mid - 1;",
        "        }",
        "    }",
        "    return (table[best] & 0xFF) as! u8;",
        "}",
        "",
        "fn ucd_exact_lookup(keys: const u32[:], vals: const u32[:], cp: u32) -> u32, bool {",
        "    guard keys.len > 0 && keys.len == vals.len else { return 0, false; }",
        "    var lo: i64 = 0;",
        "    var hi: i64 = keys.len - 1;",
        "    while lo <= hi {",
        "        let mid = lo + ((hi - lo) >> 1);",
        "        let k = keys[mid];",
        "        if k == cp { return vals[mid], true; }",
        "        if k < cp { lo = mid + 1; } else { hi = mid - 1; }",
        "    }",
        "    return 0, false;",
        "}",
        "",
        "fn ucd_bidi_class(cp: u32) -> u8 {",
        "    if cp < 0x80 { return UCD_BIDI_ASCII_LUT[cp]; }",
        "    return ucd_range_lookup(UCD_BIDI_RANGES[..], cp);",
        "}",
        "",
        "fn ucd_bidi_bracket(cp: u32) -> u32, u8 {",
        "    let canon: u32 = if cp == 0x2329 {",
        "        0x3008",
        "    } else if cp == 0x232A {",
        "        0x3009",
        "    } else {",
        "        cp",
        "    };",
        "    let info, ok = ucd_exact_lookup(UCD_BRACKET_CP[..], UCD_BRACKET_INFO[..], canon);",
        "    guard ok else { return 0, 0; }",
        "    return info >> 2, (info & 3) as! u8;",
        "}",
        "",
        "fn ucd_bidi_mirror_cp(cp: u32) -> u32 {",
        "    let dst, ok = ucd_exact_lookup(UCD_MIRROR_SRC[..], UCD_MIRROR_DST[..], cp);",
        "    return if ok { dst } else { cp };",
        "}",
        "",
        "fn ucd_gbp_prop(cp: u32) -> u8 {",
        "    return ucd_range_lookup(UCD_GBP_RANGES[..], cp);",
        "}",
        "",
        "fn ucd_arabic_join_code(cp: u32) -> u8 {",
        "    return ucd_range_lookup(UCD_ARABIC_JOIN_RANGES[..], cp);",
        "}",
        "",
    ]
    OUT_PATH.write_text("\n".join(parts), encoding="utf-8")
    print(
        f"wrote {OUT_PATH.relative_to(REPO_ROOT)}: "
        f"bidi_ranges={len(bidi_ranges)} brackets={len(brk_cp)} mirrors={len(mir_src)} "
        f"gbp_ranges={len(gbp_ranges)} arab_ranges={len(arab_ranges)}"
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
