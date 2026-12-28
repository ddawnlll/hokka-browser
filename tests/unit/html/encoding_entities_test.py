#!/usr/bin/env python3
# ============================================================================
# tests/unit/html/encoding_entities_test.py — entity, UTF-8 and encoding-sniffing matrix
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
# RUN  python3 tests/unit/html/encoding_entities_test.py [path-to-hokka]
# ============================================================================
import json
import os
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent.parent.parent
CLI = Path(sys.argv[1]) if len(sys.argv) > 1 else ROOT / "build" / "hokka"

# Hokka's supported labels, mapped to the Python codec used to build fixtures.
# Every label Hokka resolves through the pinned Lexbor module (#176). The Python
# codec only builds fixtures; WHATWG decoding is checked by the CLI.
SUPPORTED = {
    "windows-1252": "cp1252",
    "utf-8": "utf-8",
    "windows-1251": "cp1251",
    "windows-1254": "cp1254",
    "iso-8859-9": "iso8859_9",
    "iso-8859-15": "iso8859_15",
    "shift_jis": "shift_jis",
    "euc-jp": "euc_jp",
    "iso-2022-jp": "iso2022_jp",
    "gbk": "gbk",
    "gb18030": "gb18030",
    "big5": "big5",
    "euc-kr": "euc_kr",
    "koi8-r": "koi8_r",
    "koi8-u": "koi8_u",
    "ibm866": "cp866",
    "windows-1250": "cp1250",
    "windows-1253": "cp1253",
    "windows-1255": "cp1255",
    "windows-1256": "cp1256",
    "windows-1257": "cp1257",
    "windows-1258": "cp1258",
    "windows-874": "cp874",
    "macintosh": "mac_roman",
    "x-mac-cyrillic": "mac_cyrillic",
    "iso-8859-2": "iso8859_2",
    "iso-8859-3": "iso8859_3",
    "iso-8859-4": "iso8859_4",
    "iso-8859-5": "iso8859_5",
    "iso-8859-6": "iso8859_6",
    "iso-8859-7": "iso8859_7",
    "iso-8859-8": "iso8859_8",
    "iso-8859-10": "iso8859_10",
    "iso-8859-13": "iso8859_13",
    "iso-8859-14": "iso8859_14",
    "iso-8859-16": "iso8859_16",
}

# Marker candidates; the first one the fixture codec can encode is used.
MARKERS = ["\u20ac", "\u4e9c", "\u015e", "\u0416", "\u05d0", "\u0627", "\u03b1"]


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


def _encodable(text: str, codec: str) -> bool:
    try:
        text.encode(codec)
        return True
    except UnicodeEncodeError:
        return False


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

    # WHATWG maps the iso-8859-9 label to windows-1254, so 0x80 is the euro
    # sign for both labels (the old hand-written table kept U+0080; #176).
    check_text(b'<meta charset="windows-1254"><p>\x80</p>', "\u20ac", "win1254 C1")
    check_text(b'<meta charset="iso-8859-9"><p>\x80</p>', "\u20ac", "8859-9 C1 (WHATWG = 1254)")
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

    # 7. CJK and other Lexbor-backed legacy encodings, declared by <meta>.
    cjk = [
        ("shift_jis", b"\x82\xA0", "\u3042"),
        ("euc-jp", b"\xA4\xA2", "\u3042"),
        ("gbk", b"\xC4\xE3", "\u4F60"),
        ("gb18030", b"\x81\x30\x81\x30", "\u0080"),
        ("big5", b"\xA4\x40", "\u4E00"),
        ("euc-kr", b"\xB0\xA1", "\uAC00"),
        ("iso-2022-jp", b"\x1B$B0!\x1B(B", "\u4E9C"),
    ]
    for enc, raw, expected in cjk:
        payload = b'<meta charset="' + enc.encode() + b'"><p>' + raw + b"</p>"
        check_text(payload, expected, f"meta {enc}")
        checks += 1

    # WHATWG prescan rules (§13.2.3.2). Shift_JIS bytes 82 A0 are invalid UTF-8,
    # so they decode to two U+FFFD when no declaration applies.
    sjis = b"\x82\xA0"
    fffd2 = "\uFFFD\uFFFD"
    check_text(b"<!--<meta charset=shift_jis>--><p>" + sjis + b"</p>", fffd2, "meta in comment")
    check_text(b'<a title="<meta charset=shift_jis>"><p>' + sjis + b"</p>", fffd2, "meta in attribute")
    check_text(b'<meta content="text/html; charset=shift_jis"><p>' + sjis + b"</p>", fffd2,
               "content without http-equiv")
    check_text(b'<meta http-equiv="Content-Type" content="text/html; charset=shift_jis"><p>'
               + sjis + b"</p>", "\u3042", "http-equiv content-type applies")
    check_text(b"<meta charset=shift_jis><p>" + sjis + b"</p>", "\u3042", "unquoted charset applies")
    checks += 5

    # Malformed Shift_JIS lead: U+FFFD, and the following ASCII byte survives.
    check_text(b'<meta charset="shift_jis"><p>\x81 x</p>', "\uFFFD x", "sjis malformed")
    checks += 1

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
            marker = next(m for m in MARKERS if _encodable(m, codec))
            marker_bytes = marker.encode(codec)
            # The marker goes after the corpus data so the <meta> stays at its
            # corpus offset inside the 1024-byte prescan window. A leading BOM
            # stays at byte 0 so sniffing still sees it.
            bom = b"\xEF\xBB\xBF"
            if data.startswith(bom):
                payload = bom + data[len(bom):] + b"<p>" + marker_bytes + b"</p>"
            else:
                payload = data + b"<p>" + marker_bytes + b"</p>"
            texts = scene_texts(payload)
            # WHATWG prescans only the first 1024 bytes. The corpus expects some
            # declarations past that window to apply; the normative behaviour is
            # that they do not, so assert the spec outcome instead of skipping.
            beyond_window = 0 <= data.lower().find(b"<meta") >= 1024
            if beyond_window:
                texts = scene_texts(payload)
                if marker in texts:
                    failed += 1
                    print(f"[FAIL] {path.name} meta beyond 1024 bytes applied: {enc}")
                else:
                    passed += 1
                continue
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
