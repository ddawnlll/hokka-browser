#!/usr/bin/env python3
# ============================================================================
# judges/run_judges.py — Automated correctness & resource judges for Hokka
# ============================================================================
#
# WHY
#   Monograph I10 requires every subsystem to stand behind an independent judge
#   that returns a nonzero exit code on any failure [M:I10] [M:H0].
#
# WHAT
#   Exercises the compiled `build/hokka` CLI (linked to the real Goose core)
#   against deterministic fixtures covering HTML tokenization, DOM building,
#   CSS cascade/specificity, style deduplication, layout geometry, Scene IR,
#   Semantic IR JSON, headless PPM rendering, malformed input handling, CLI
#   error codes, and memory reclamation.
#
# MONOGRAPH   [M:I10] [M:H0] [M:M1c] [M:0.5.2§4a]
# ============================================================================
import json
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
CLI = ROOT / "build" / "hokka"
WELCOME = ROOT / "fixtures" / "welcome.html"


def run(args: list[str], expect_rc: int = 0) -> subprocess.CompletedProcess:
    res = subprocess.run([str(CLI), *args], capture_output=True, text=True)
    if res.returncode != expect_rc:
        raise AssertionError(
            f"command {args} exited {res.returncode}, expected {expect_rc}\n"
            f"stderr: {res.stderr}\nstdout: {res.stdout[:300]}"
        )
    return res


def test_welcome_semantic():
    res = run(["--semantic", str(WELCOME)])
    data = json.loads(res.stdout)
    doc = data["document"]
    assert doc["title"] == "Hokka v0.4.0 — Developer Preview", f"bad title: {doc['title']!r}"
    assert doc["lang"] == "en"
    assert "Goose" in doc["description"]
    assert doc["canonical"] == "https://github.com/ddawnlll/hokka-browser"
    assert doc["robots"] == "index,follow"

    nodes = data["nodes"]
    headings = [n for n in nodes if n["role"] == "heading"]
    assert any(h["level"] == 1 and "Hokka v0.4.0" in h["name"] for h in headings)
    assert len([h for h in headings if h["level"] == 2]) == 4

    links = [n for n in nodes if n["role"] == "link"]
    assert len(links) == 1
    assert links[0]["href"] == "https://github.com/ddawnlll/hokka-browser"

    # display: none paragraph must be excluded from Semantic IR.
    all_names = " ".join(n.get("name", "") for n in nodes)
    assert "must never appear" not in all_names, "display:none leaked into Semantic IR"
    print("[PASS] J1: Semantic IR document record, headings, links, and display:none exclusion")


def test_welcome_scene_and_layout():
    res900 = run(["--scene", str(WELCOME), "--width", "900"])
    s900 = json.loads(res900.stdout)
    assert s900["item_count"] > 20
    assert s900["content_height"] > 300

    # display: none text must not appear in Scene IR.
    texts = [it.get("text", "") for it in s900["items"] if it["kind"] == "text"]
    assert any("Hokka v0.4.0" in t for t in texts)
    assert not any("must never appear" in t for t in texts), "display:none leaked into Scene IR"

    # Narrower viewport must wrap more lines and produce greater content height.
    res360 = run(["--scene", str(WELCOME), "--width", "360"])
    s360 = json.loads(res360.stdout)
    assert s360["content_height"] > s900["content_height"], (
        f"expected narrow layout taller: 360px={s360['content_height']} vs 900px={s900['content_height']}"
    )
    print(f"[PASS] J2: Scene IR geometry & reflow (900px h={s900['content_height']}px, 360px h={s360['content_height']}px)")


def test_css_specificity_and_entities():
    html = """<!doctype html>
    <html lang="en"><head><title>A &amp; B &lt;C&gt;</title>
    <style>
      p { color: #112233; }
      .hi { color: #224466; }
      #top { color: #aa0000; }
      div .nested { background-color: rgb(10, 20, 30); }
    </style></head>
    <body>
      <!-- ignored comment -->
      <p id="top" class="hi">Top &quot;quoted&quot; &#39;ok&#39;</p>
      <div><p class="nested">Nested box</p></div>
      <p style="color: #00ff00;">Inline wins</p>
      <p>Unclosed paragraph 1
      <p>Unclosed paragraph 2
    </body></html>"""
    with tempfile.NamedTemporaryFile("w", suffix=".html", delete=False) as tf:
        tf.write(html)
        p = Path(tf.name)
    try:
        sem = json.loads(run(["--semantic", str(p)]).stdout)
        assert sem["document"]["title"] == "A & B <C>", f"entity decode failed: {sem['document']['title']!r}"
        paras = [n["name"] for n in sem["nodes"] if n["role"] == "paragraph"]
        assert 'Top "quoted" \'ok\'' in paras, f"bad quote entities: {paras}"
        assert "Unclosed paragraph 1" in paras and "Unclosed paragraph 2" in paras

        sc = json.loads(run(["--scene", str(p)]).stdout)
        by_text = {it["text"]: it for it in sc["items"] if it["kind"] == "text"}
        # 0xFFAA0000 = 4289331200, 0xFF00FF00 = 4278255360
        assert by_text['Top "quoted" \'ok\'']["color"] == 0xFFAA0000, "ID selector specificity failed"
        assert by_text["Inline wins"]["color"] == 0xFF00FF00, "inline style priority failed"
        rects = [it for it in sc["items"] if it["kind"] == "rect" and it["color"] == 0xFF0A141E]
        assert len(rects) == 1, "descendant selector rgb(10,20,30) failed"
        print("[PASS] J3: HTML entities, implicit <p> close, CSS specificity (#id/.class/descendant/inline)")
    finally:
        p.unlink(missing_ok=True)


def test_malformed_html_and_cli_errors():
    # Hostile / truncated input must not crash.
    bad_html = "<div attr='unterminated><p>hello <<<< <b>world</p><!-- unterminated"
    with tempfile.NamedTemporaryFile("w", suffix=".html", delete=False) as tf:
        tf.write(bad_html)
        p = Path(tf.name)
    try:
        res = run(["--dom", str(p)])
        assert "#document" in res.stdout
    finally:
        p.unlink(missing_ok=True)

    # Missing file and unknown flags must return nonzero exit codes.
    run(["--semantic", "/nonexistent/hokka-missing-file.html"], expect_rc=1)
    run(["--unknown-flag", str(WELCOME)], expect_rc=2)
    print("[PASS] J4: Malformed HTML resilience and nonzero CLI error exit codes")


def test_headless_ppm_render():
    with tempfile.NamedTemporaryFile(suffix=".ppm", delete=False) as tf:
        out_ppm = Path(tf.name)
    try:
        run(["--render-ppm", str(WELCOME), str(out_ppm), "--width", "800", "--height", "600"])
        raw = out_ppm.read_bytes()
        assert raw.startswith(b"P6\n800 600\n255\n"), "invalid PPM header"
        header_end = raw.index(b"255\n") + 4
        pixels = raw[header_end:]
        assert len(pixels) == 800 * 600 * 3
        # Verify non-uniform output (boxes + text actually rasterized).
        unique_triples = {pixels[i:i+3] for i in range(0, len(pixels), 97)}
        assert len(unique_triples) >= 4, f"rendered PPM looks blank ({len(unique_triples)} colors)"
        print(f"[PASS] J5: Headless PPM render verified ({len(unique_triples)} sampled colors)")
    finally:
        out_ppm.unlink(missing_ok=True)


def test_bench_and_style_sharing():
    res = run(["--bench", str(WELCOME)])
    b = json.loads(res.stdout)
    assert b["dom_nodes"] > 30
    assert b["shared_styles"] < b["dom_nodes"], "styles must be deduplicated"
    assert b["scene_items"] > 20
    assert b["semantic_nodes"] > 10
    print(
        f"[PASS] J6: Bench & style sharing (nodes={b['dom_nodes']}, shared_styles={b['shared_styles']}, "
        f"load={b['load_parse_style_layout_us']}us, sem={b['semantic_build_us']}us, "
        f"rss_peak={b['mem_peak_kib']}KiB, rss_after_trim={b['mem_after_reset_trim_kib']}KiB)"
    )


def test_canvas_background_propagation():
    # 1. Unstyled short document (CERN home) must fill viewport with opaque white, no floating body rect.
    sc = json.loads(run(["--scene", str(ROOT / "fixtures" / "cern_home.html")]).stdout)
    assert sc["canvas_bg"] == 0xFFFFFFFF, f"expected white canvas_bg, got {hex(sc['canvas_bg'])}"
    body_rects = [it for it in sc["items"] if it["kind"] == "rect"]
    assert len(body_rects) == 0, f"unstyled body must not emit a floating card rect: {body_rects}"

    with tempfile.NamedTemporaryFile(suffix=".ppm", delete=False) as tf:
        out_ppm = Path(tf.name)
    try:
        run(["--render-ppm", str(ROOT / "fixtures" / "cern_home.html"), str(out_ppm), "--width", "400", "--height", "400"])
        raw = out_ppm.read_bytes()
        pixels = raw[raw.index(b"255\n") + 4:]
        # Bottom-right corner well below content height must be opaque white, not dark shell.
        br = (390 * 400 + 390) * 3
        assert pixels[br:br + 3] == bytes([255, 255, 255]), f"bottom-right pixel not white: {list(pixels[br:br+3])}"
    finally:
        out_ppm.unlink(missing_ok=True)

    # 2. Body background propagates to canvas when <html> is transparent; explicit <html> wins.
    cases = [
        ("<html><head><style>body{background:#112233;}</style></head><body><p>hi</p></body></html>", 0xFF112233, 0),
        ("<html><head><style>html{background:#224466;} body{background:#112233;}</style></head><body><p>hi</p></body></html>", 0xFF224466, 1),
        ("<html><head><meta name='color-scheme' content='dark'></head><body><p>hi</p></body></html>", 0xFF121212, 0),
    ]
    for html, exp_canvas, exp_rects in cases:
        with tempfile.NamedTemporaryFile("w", suffix=".html", delete=False) as tf:
            tf.write(html)
            p = Path(tf.name)
        try:
            sc2 = json.loads(run(["--scene", str(p)]).stdout)
            assert sc2["canvas_bg"] == exp_canvas, f"expected {hex(exp_canvas)}, got {hex(sc2['canvas_bg'])}"
            rects = [it for it in sc2["items"] if it["kind"] == "rect"]
            assert len(rects) == exp_rects, f"expected {exp_rects} rects, got {rects}"
        finally:
            p.unlink(missing_ok=True)
    print("[PASS] J7: CSS canvas background propagation (unstyled white, body->canvas, html wins, color-scheme)")


def main() -> int:
    if not CLI.exists():
        print(f"error: {CLI} not found; run `make` first", file=sys.stderr)
        return 1
    test_welcome_semantic()
    test_welcome_scene_and_layout()
    test_css_specificity_and_entities()
    test_malformed_html_and_cli_errors()
    test_headless_ppm_render()
    test_bench_and_style_sharing()
    test_canvas_background_propagation()
    print("ALL ENGINE JUDGES PASSED")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
