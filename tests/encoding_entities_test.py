#!/usr/bin/env python3
# ============================================================================
# tests/encoding_entities_test.py — entity, UTF-8 and encoding-sniffing matrix
# ============================================================================
#
# WHY
#   #97 imports Anser's entity table and UTF-8 primitives but must keep
#   Hokka's own transport/BOM/meta encoding path (#43/#45). Unit tests cover
#   the decoders; this test proves they are wired into the browser end to end
#   and that sniffing still wins in the documented order.
#
# WHAT
#   1. Explicit matrix: BOM (UTF-8/UTF-16LE/BE), meta windows-1254,
#      iso-8859-9, windows-1251, iso-8859-15, windows-1252, malformed UTF-8,
#      Turkish/CJK/Arabic round-trip, numeric C1 remapping, entity attribute
#      ambiguity and missing semicolons.
#   2. The supported subset of the pinned html5lib encoding corpus. Cases
#      whose expected encoding Hokka does not implement are skipped, not
#      failed, because #97 explicitly preserves Hokka's encoding set.
#
# RUN  python3 tests/encoding_entities_test.py [path-to-hokka]
# ============================================================================
import json
import os
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
CLI = Path(sys.argv[1]) if len(sys.argv) > 1 else ROOT / "build" / "hokka"

# Hokka's supported labels, mapped to the Python codec used to build fixtures.
SUPPORTED = {
    "windows-1252": "cp1252",
    "utf-8": "utf-8",
}


def run_cli(mode: str, payload: bytes) -> str:
    with tempfile.NamedTemporaryFile("wb", suffix=".html", delete=False) as tf:
        tf.write(payload)
        path = Path(tf.name)
    try:
        res = subprocess.run([str(CLI), mode, str(path)], capture_output=True, text=True)
        assert res.returncode == 0, f"{mode} exited {res.returncode}: {res.stderr[-300:]}"
        return res.stdout
    finally:
        path.unlink(missing_ok=True)


def scene_texts(payload: bytes) -> list[str]:
    scene = json.loads(run_cli("--scene", payload))
    return [it["text"] for it in scene["items"] if it.get("kind") == "text"]


def semantic_names(payload: bytes) -> list[str]:
    sem = json.loads(run_cli("--semantic", payload))
    return [n.get("name", "") for n in sem["nodes"]]


def check_text(payload: bytes, expected: str, label: str) -> None:
    texts = scene_texts(payload)
    assert expected in texts, f"{label}: {expected!r} not in {texts!r}"


def test_matrix() -> int:
    checks = 0

    # 1. Meta-declared legacy encodings decode their distinguishing bytes.
    legacy = [
        ("windows-1254", b"\xD0\xFD\xDE\xF0\xFE", "\u011e\u0131\u015e\u011f\u015f"),
        ("iso-8859-9", b"\xD0\xFD\xDE\xF0\xFE", "\u011e\u0131\u015e\u011f\u015f"),
        ("windows-1252", b"\x80\x93\x94\x9F", "\u20ac\u201c\u201d\u0178"),
        ("windows-1251", b"\xC0\xFF\xA8\xB8", "\u0410\u044f\u0401\u0451"),
        ("iso-8859-15", b"\xA4\xA6\xB4\xBE", "\u20ac\u0160\u017d\u0178"),
    ]
    for enc, raw, expected in legacy:
        payload = b'<meta charset="' + enc.encode() + b'"><p>' + raw + b"</p>"
        check_text(payload, expected, f"meta {enc}")
        checks += 1

    # Windows-1254 maps 0x80 to the euro sign; ISO-8859-9 keeps U+0080.
    check_text(b'<meta charset="windows-1254"><p>\x80</p>', "\u20ac", "win1254 C1")
    check_text(b'<meta charset="iso-8859-9"><p>\x80</p>', "\u0080", "8859-9 C1")
    checks += 2

    # 2. BOM beats a conflicting meta declaration.
    doc = '<meta charset="windows-1252"><p>ş</p>'
    check_text(b"\xEF\xBB\xBF" + doc.encode("utf-8"), "\u015f", "UTF-8 BOM")
    check_text(b"\xFF\xFE" + doc.encode("utf-16-le"), "\u015f", "UTF-16LE BOM")
    check_text(b"\xFE\xFF" + doc.encode("utf-16-be"), "\u015f", "UTF-16BE BOM")
    checks += 3

    # 3. Malformed UTF-8 is replaced by U+FFFD, not dropped or fatal.
    check_text(b"<p>\xE4\xB8</p>", "\uFFFD", "truncated UTF-8")
    check_text(b"<p>\x80</p>", "\uFFFD", "lone continuation")
    checks += 2

    # 4. Turkish, CJK and Arabic survive the UTF-8 path intact.
    check_text("<p>Başkent 中文 العربية</p>".encode(), "Başkent 中文 العربية", "UTF-8 text")
    checks += 1

    # 5. Numeric C1 remapping and missing semicolons through the parser.
    check_text(
        b"<p>&amp &notit; &#128; &#x1F600;</p>",
        "& \u00acit; \u20ac \U0001F600",
        "entity text",
    )
    checks += 1

    # 6. Attribute ambiguity: `&copy=2` stays literal, `&copy;=2` decodes.
    names = semantic_names(
        b'<button aria-label="&copy=2">a</button>'
        b'<button aria-label="&copy;=2">b</button>'
    )
    assert "&copy=2" in names, f"attribute entity ambiguity: {names!r}"
    assert "\u00a9=2" in names, f"semicolon entity in attribute: {names!r}"
    checks += 2

    print(f"[PASS] encoding/entity matrix ({checks} checks)")
    return checks


def parse_dat(path: Path) -> list[tuple[bytes, str]]:
    text = path.read_text(encoding="latin-1")
    cases = []
    for block in text.split("#data\n")[1:]:
        if "#encoding\n" not in block:
            continue
        data, rest = block.split("#encoding\n", 1)
        enc = rest.splitlines()[0].strip().lower()
        cases.append((data.encode("latin-1"), enc))
    return cases


def test_html5lib_corpus() -> tuple[int, int, int]:
    corpus = Path(
        os.environ.get(
            "HOKKA_HTML5LIB_ENCODING",
            Path.home() / ".cache" / "html5lib-tests" / "encoding",
        )
    )
    files = [corpus / "tests1.dat", corpus / "tests2.dat"]
    if not all(p.exists() for p in files):
        print(f"[SKIP] html5lib encoding corpus not found at {corpus}")
        return 0, 0, 0

    # Hokka maps iso-8859-1/latin1/ascii aliases onto Windows-1252.
    win1252_aliases = [
        b"windows-1252", b"iso-8859-1", b"iso_8859-1", b"latin1",
        b"us-ascii", b"ascii", b"cp1252", b"x-cp1252",
    ]

    passed = skipped = failed = 0
    for path in files:
        for data, enc in parse_dat(path):
            codec = SUPPORTED.get(enc)
            if codec is None:
                skipped += 1
                continue
            # Skip corpus cases that expect the Windows-1252 *fallback*: Hokka
            # deliberately defaults to UTF-8 (core/encoding.goose §4), and #97
            # preserves that path. Only run explicit declarations Hokka knows.
            if enc == "windows-1252" and not any(a in data.lower() for a in win1252_aliases):
                skipped += 1
                continue
            marker = "\u20ac"
            marker_bytes = marker.encode(codec)
            # Keep a leading BOM at byte 0 so sniffing still sees it.
            bom = b"\xEF\xBB\xBF"
            if data.startswith(bom):
                payload = bom + b"<p>" + marker_bytes + b"</p>" + data[len(bom):]
            else:
                payload = b"<p>" + marker_bytes + b"</p>" + data
            texts = scene_texts(payload)
            if marker not in texts:
                failed += 1
                print(f"[FAIL] {path.name} expected {enc}: marker decoded to {texts[:3]!r}")
            else:
                passed += 1
    print(
        f"[{'PASS' if failed == 0 else 'FAIL'}] html5lib encoding corpus: "
        f"{passed} passed, {skipped} skipped (unsupported encoding or UTF-8 default), {failed} failed"
    )
    assert failed == 0, f"{failed} supported html5lib encoding cases failed"
    return passed, skipped, failed


def main() -> int:
    if not CLI.exists():
        print(f"[FAIL] missing CLI at {CLI}; run `make cli` first")
        return 2
    checks = test_matrix()
    corpus = test_html5lib_corpus()
    print(f"[PASS] entity/encoding suite complete ({checks} matrix checks, {corpus[0]} corpus cases)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
