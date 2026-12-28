#!/usr/bin/env python3
# ============================================================================
# tests/judges/typography_judge.py — Cross-platform typography & Unicode judge (#51)
# ============================================================================
#
# WHY
#   Verifies real native font metrics (no approximate width heuristics),
#   CSS font-family differentiation, Unicode integrity across DOM/Semantic/Scene
#   IR, UAX #14 CJK line wrapping, and real rasterized PPM glyph coverage.
#
# MONOGRAPH   [M:I10] [M:0.5.2§10b] [M:0.5.2§10d]
# ============================================================================
import json
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent.parent
CLI = ROOT / "build" / "hokka"


def run_scene(html: str, width: int = 800) -> dict:
    with tempfile.NamedTemporaryFile("w", suffix=".html", delete=False, encoding="utf-8") as tf:
        tf.write(html)
        p = Path(tf.name)
    try:
        out = subprocess.check_output([str(CLI), "--scene", str(p), "--width", str(width)], text=True)
        return json.loads(out)
    finally:
        p.unlink(missing_ok=True)


def run_semantic(html: str) -> dict:
    with tempfile.NamedTemporaryFile("w", suffix=".html", delete=False, encoding="utf-8") as tf:
        tf.write(html)
        p = Path(tf.name)
    try:
        out = subprocess.check_output([str(CLI), "--semantic", str(p)], text=True)
        return json.loads(out)
    finally:
        p.unlink(missing_ok=True)


def test_real_proportional_and_mono_metrics() -> None:
    sc = run_scene(
        '<!doctype html><html><body>'
        '<p style="font-size:16px">iiii</p>'
        '<p style="font-size:16px">WWWW</p>'
        '<p style="font-size:16px;font-family:monospace">iiii</p>'
        '<p style="font-size:16px;font-family:monospace">WWWW</p>'
        '</body></html>'
    )
    texts = [it for it in sc["items"] if it["kind"] == "text"]
    assert len(texts) == 4
    assert texts[0]["w"] < texts[1]["w"], f"proportional iiii ({texts[0]['w']}) >= WWWW ({texts[1]['w']})"
    assert abs(texts[2]["w"] - texts[3]["w"]) <= 1, f"monospace iiii ({texts[2]['w']}) != WWWW ({texts[3]['w']})"
    print(f"[PASS] TYPO-1: proportional ({texts[0]['w']} vs {texts[1]['w']}) & monospace ({texts[2]['w']}) metrics")


def test_unicode_and_entity_integrity() -> None:
    html = '<!doctype html><html><body><p>🚀&nbsp;ğ ş ı İ&hellip;&zwj;&#xD800;&#0;</p></body></html>'
    expected = "🚀\u00a0ğ ş ı İ…\u200d\ufffd\ufffd"
    sem = run_semantic(html)
    got_sem = [n["name"] for n in sem["nodes"] if n["role"] == "paragraph"][0]
    assert got_sem == expected, f"Semantic IR mismatch: {got_sem!r} != {expected!r}"
    sc = run_scene(html)
    got_sc = "".join(it.get("text", "") for it in sc["items"] if it["kind"] == "text")
    assert got_sc == expected, f"Scene IR mismatch: {got_sc!r} != {expected!r}"
    print("[PASS] TYPO-2: Unicode astral/Turkish/ZWJ/U+FFFD integrity across DOM -> Semantic -> Scene")


def test_cjk_line_wrapping() -> None:
    sc = run_scene(
        '<!doctype html><html><body><div style="width:80px;font-size:16px">'
        '日本語のテキスト折り返しテスト漢字ひらがなカタカナ'
        '</div></body></html>'
    )
    lines = [it for it in sc["items"] if it["kind"] == "text"]
    assert len(lines) >= 3, f"expected >= 3 wrapped CJK lines, got {len(lines)}"
    joined = "".join(it["text"] for it in lines)
    assert joined == "日本語のテキスト折り返しテスト漢字ひらがなカタカナ"
    print(f"[PASS] TYPO-3: CJK UAX #14 line wrapping ({len(lines)} lines, 0 split codepoints)")


def test_ppm_font_rasterization_differs_between_families() -> None:
    def render_bytes(ff: str) -> bytes:
        html = f'<!doctype html><html><body><p style="font-size:24px;font-family:{ff}">HgflM</p></body></html>'
        with tempfile.NamedTemporaryFile("w", suffix=".html", delete=False) as hf, \
             tempfile.NamedTemporaryFile(suffix=".ppm", delete=False) as pf:
            hf.write(html)
            hp, pp = Path(hf.name), Path(pf.name)
        try:
            subprocess.run([str(CLI), "--render-ppm", str(hp), str(pp), "--width", "200", "--height", "80"],
                           check=True, capture_output=True)
            raw = pp.read_bytes()
            return raw[raw.find(b"255\n") + 4:]
        finally:
            hp.unlink(missing_ok=True)
            pp.unlink(missing_ok=True)

    sans = render_bytes("sans-serif")
    serif = render_bytes("serif")
    mono = render_bytes("monospace")
    assert sans != serif and sans != mono and serif != mono, "font-family PPM renders must differ"
    assert any(b != 255 for b in sans), "sans-serif PPM rendered blank"
    print("[PASS] TYPO-4: sans-serif, serif, and monospace produce distinct non-blank PPM glyph renders")


def main() -> int:
    if not CLI.exists():
        print(f"error: {CLI} not found", file=sys.stderr)
        return 1
    test_real_proportional_and_mono_metrics()
    test_unicode_and_entity_integrity()
    test_cjk_line_wrapping()
    test_ppm_font_rasterization_differs_between_families()
    print("ALL TYPOGRAPHY & UNICODE JUDGES PASSED")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
