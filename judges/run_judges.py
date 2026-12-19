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
DEMOS = ROOT / "fixtures" / "demos.html"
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
    assert doc["title"] == "Hokka v0.7.0 — Developer Preview", f"bad title: {doc['title']!r}"
    assert doc["lang"] == "en"
    assert "Goose" in doc["description"]
    assert doc["canonical"] == "https://github.com/ddawnlll/hokka-browser"
    assert doc["robots"] == "index,follow"

    nodes = data["nodes"]
    headings = [n for n in nodes if n["role"] == "heading"]
    assert any(h["level"] == 1 and "Hokka v0.7.0" in h["name"] for h in headings)
    assert len([h for h in headings if h["level"] == 2]) == 4

    links = [n for n in nodes if n["role"] == "link"]
    assert len(links) == 2
    assert links[0]["href"] == "https://github.com/ddawnlll/hokka-browser"
    assert links[1]["href"] == "demos.html"

    # display: none paragraph must be excluded from Semantic IR.
    all_names = " ".join(n.get("name", "") for n in nodes)
    assert "must never appear" not in all_names, "display:none leaked into Semantic IR"
    print("[PASS] J1: Semantic IR document record, headings, links, and display:none exclusion")


def test_demos_page():
    # The linked demos page must stay renderable: flex playground, grid,
    # CSS variables, table spans, forms and JS controls all reach Scene IR.
    if not DEMOS.exists():
        raise AssertionError("missing fixture: fixtures/demos.html")
    sem = json.loads(run(["--semantic", str(DEMOS)]).stdout)
    assert sem["document"]["title"] == "Hokka Demos — Flex, Grid, CSS & JS Playground"
    h2 = [n["name"] for n in sem["nodes"] if n["role"] == "heading" and n["level"] == 2]
    assert "Flex Playground" in h2 and "Grid Gallery" in h2
    scene = json.loads(run(["--scene", str(DEMOS), "--width", "900"]).stdout)
    assert scene["item_count"] > 100
    texts = [it.get("text", "") for it in scene["items"] if it["kind"] == "text"]
    for needle in ("Alpha", "Bravo grows", "Space between", "Grid 1", "Wide track", "Greet", "colspan"):
        assert any(needle in t for t in texts), f"demos page missing {needle!r} in Scene IR"
    js_scene = json.loads(run(["--scene", str(DEMOS), "--width", "900", "--js"]).stdout)
    assert js_scene["item_count"] > 100
    print(f"[PASS] J2b: demos page semantic, flex/grid/CSS/table/form demos in Scene IR (items={scene['item_count']})")


def test_welcome_scene_and_layout():
    res900 = run(["--scene", str(WELCOME), "--width", "900"])
    s900 = json.loads(res900.stdout)
    assert s900["item_count"] > 20
    assert s900["content_height"] > 300

    # display: none text must not appear in Scene IR.
    texts = [it.get("text", "") for it in s900["items"] if it["kind"] == "text"]
    assert any("Hokka v0.7.0" in t for t in texts)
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


def test_generated_content_regressions():
    html = """<!doctype html><style>
      body { margin: 8px }
      #pair::before { content: "A" }
      #pair::after { content: "B" }
      #attr::before { content: attr(data-x) }
      #pre::before { content: "one\\A two"; white-space: pre }
      td::before { content: attr(abbr); color: green }
      td { border: 2px solid black }
      #bg::before { content: "BG"; display: block; background-color: rgb(0, 128, 0) }
      #cdata { color: red }
      </style>
      <p id="pair">mid</p>
      <p id="attr" data-x="ATTR">x</p>
      <div id="pre"></div>
      <table><tr><td abbr="PASS PASS"></td></tr></table>
      <div id="bg"></div>
      <style type="text/css"><![CDATA[ #cdata { color: rgb(0, 0, 255); } ]]></style>
      <p id="cdata">cdata</p>"""
    with tempfile.NamedTemporaryFile("w", suffix=".html", delete=False, encoding="utf-8") as tf:
        tf.write(html)
        p = Path(tf.name)
    try:
        sc = json.loads(run(["--scene", str(p)]).stdout)
        texts = [it["text"] for it in sc["items"] if it["kind"] == "text"]
        # Distinct ::before/::after content must not be deduplicated by style interning.
        assert "A" in texts and "B" in texts and "mid" in texts, f"pseudo pair: {texts}"
        assert "ATTR" in texts, f"attr() content missing: {texts}"
        assert "one" in texts and "two" in texts, f"content newline missing: {texts}"
        # Generated content participates in intrinsic sizing: the cell must fit "PASS PASS".
        cell = [it for it in sc["items"] if it["kind"] == "text" and it["text"] == "PASS PASS"]
        assert cell, f"table cell pseudo content split: {texts}"
        assert cell[0].get("w", 0) > 20, f"cell intrinsic width ignored generated content: {cell[0]}"
        # XHTML CDATA markers must not reach the CSS parser.
        # A generated block paints its own background, without body/canvas propagation.
        bg = [it for it in sc["items"] if it["kind"] == "rect" and it["color"] == 0xFF008000]
        assert bg and bg[0]["w"] > 100 and sc["canvas_bg"] == 0xFFFFFFFF, f"pseudo background: {bg}"
        cdata = [it for it in sc["items"] if it["kind"] == "text" and it["text"] == "cdata"]
        assert cdata and cdata[0]["color"] == 0xFF0000FF, f"CDATA style ignored: {cdata}"
        print("[PASS] J18: generated content dedup, attr(), newlines, intrinsic sizing, CDATA")
    finally:
        p.unlink(missing_ok=True)


def test_supports_condition_grammar():
    html = """<!doctype html><style>
      div { background: red; width: 40px; height: 10px }
      @supports (display: grid) { .t1 { background: green } }
      @supports not (display: nonsense) { .t2 { background: green } }
      @supports not(display: grid) { .t3 { background: red } }
      @supports (margin: 0 or padding: 0) { .t4 { background: red } }
      @supports at-rule(@supports) { .t5 { background: green } }
      @supports font-format(woff) { .t6 { background: green } }
      @supports font-tech(xyzzy) { .t7 { background: red } }
      @supports not selector(div, div) { .t8 { background: green } }
      </style>
      <div class="t1"></div><div class="t2"></div><div class="t3"></div><div class="t4"></div>
      <div class="t5"></div><div class="t6"></div><div class="t7"></div><div class="t8"></div>"""
    with tempfile.NamedTemporaryFile("w", suffix=".html", delete=False, encoding="utf-8") as tf:
        tf.write(html)
        p = Path(tf.name)
    try:
        sc = json.loads(run(["--scene", str(p)]).stdout)
        rects = [it["color"] for it in sc["items"] if it["kind"] == "rect"]
        expected = [0xFF008000] * 2 + [0xFFFF0000] * 2 + [0xFF008000] * 2 + [0xFFFF0000] + [0xFF008000]
        assert rects == expected, f"@supports grammar: {[hex(c) for c in rects]}"
        print("[PASS] J19: @supports grammar, at-rule(), font-format/tech(), selector()")
    finally:
        p.unlink(missing_ok=True)


def test_nth_child_of_selector():
    html = """<!doctype html><style>
      body { margin: 0 }
      li:nth-child(2 of .x) { color: red }
      li:nth-child(odd of .x) { color: rgb(0, 128, 0) }
      div:nth-child(3 of.target) { color: red }
      #t { color: blue }
      li:nth-child(1 of #t) { color: red }
      li:nth-child(of) { outline: solid 4px rgb(255, 0, 0) }
      </style>
      <ul><li class="x">a</li><li>b</li><li class="x">c</li><li class="x">d</li></ul>
      <div><div class="target">t1</div><div class="target">t2</div><div class="target">t3</div></div>
      <ul><li id="t">spec</li></ul>"""
    with tempfile.NamedTemporaryFile("w", suffix=".html", delete=False, encoding="utf-8") as tf:
        tf.write(html)
        p = Path(tf.name)
    try:
        sc = json.loads(run(["--scene", str(p)]).stdout)
        by_text = {it["text"]: it for it in sc["items"] if it["kind"] == "text"}
        assert by_text["c"]["color"] == 0xFFFF0000, f"2 of .x: {by_text['c']}"
        assert by_text["a"]["color"] == 0xFF008000 and by_text["d"]["color"] == 0xFF008000, "odd of .x"
        assert by_text["b"]["color"] != 0xFF008000, "non-matching sibling selected"
        assert by_text["t3"]["color"] == 0xFFFF0000, f"3 of.target: {by_text['t3']}"
        assert by_text["spec"]["color"] == 0xFFFF0000, f"nth-of specificity: {by_text['spec']}"
        outline = [it for it in sc["items"] if it["kind"] == "rect" and it["color"] == 0xFFFF0000]
        assert not outline, f"invalid 'of' list was accepted: {outline}"
        print("[PASS] J20: :nth-child(An+B of S) matching, specificity and invalid forms")
    finally:
        p.unlink(missing_ok=True)


def test_currentcolor_used_value():
    html = """<!doctype html><style>
      body { margin: 0 }
      div { width: 40px; height: 20px; margin: 0 }
      #bg { background-color: currentcolor; color: rgb(255, 0, 0) }
      #bd { border: 6px solid currentcolor; color: rgb(0, 128, 0) }
      #ol { outline: 4px solid currentcolor; color: rgb(0, 0, 255) }
      #mix { background-color: color-mix(in srgb, currentcolor, currentcolor); color: red }
      #endpoint { background-color: color-mix(in srgb, red 0%, currentcolor); color: lime }
      </style><div id="bg"></div><div id="bd"></div><div id="ol"></div>
      <div id="mix"></div><div id="endpoint"></div>"""
    with tempfile.TemporaryDirectory() as tmp:
        page = Path(tmp) / "currentcolor.html"
        image = Path(tmp) / "currentcolor.ppm"
        page.write_text(html, encoding="utf-8")
        run(["--render-ppm", str(page), str(image), "--width", "100", "--height", "120"])
        raw = image.read_bytes()
        header = b"P6\n100 120\n255\n"
        assert raw.startswith(header), "invalid PPM header"
        px = raw[len(header):]
        def at(x, y):
            o = (y * 100 + x) * 3
            return px[o:o + 3]
        assert at(10, 10) == b"\xff\x00\x00", f"background currentcolor: {at(10,10).hex()}"
        assert at(2, 40) == b"\x00\x80\x00", f"border currentcolor: {at(2,40).hex()}"
        assert at(20, 40) == b"\xff\xff\xff", f"border leaked into content: {at(20,40).hex()}"
        assert at(10, 50) == b"\x00\x00\xff", f"outline currentcolor: {at(10,50).hex()}"
        assert at(10, 82) == b"\xff\x00\x00", f"mixed currentcolor: {at(10,82).hex()}"
        assert at(10, 102) == b"\x00\xff\x00", f"currentcolor endpoint: {at(10,102).hex()}"
        print("[PASS] J21: currentcolor resolves against the final color")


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


# CSS Color 4: decode escapes, preserve fallback and clip converted channels.
def test_color_declarations():
    # Both the tokenizer and fast percentage parser must scale before narrowing.
    hundred = f"{10**49}e-47"
    # The significand alone can overflow or underflow even a double.
    large_hundred = "1" + "0" * 410 + "e-408"
    tiny_hundred = "." + "0" * 410 + "1e413"
    invalid = (
        "0,100% 50%", "0 100%,50%", "0,,100%,50%", "0,100%,50%,",
        "0 100% 50% /", "0 100% 50% 1", "0,100%,50% / 1", "0,100%,50",
    )
    valid = ("0,100%,50%", "0,100%,50%,1", "0 100 50", "0 100% 50% / 1")
    cases = {arguments: 0xFF0000FF for arguments in invalid}
    cases.update({arguments: 0xFFFF0000 for arguments in valid})
    cases.update({
        "0 200% 25%": 0xFFBF0000,
        # Tiny lightness still contributes when extended saturation amplifies it.
        "0 1e24% 1e-20%": 0xFFFF0000,
        "0 1e24% -1e-20%": 0xFF00FFFF,
        # Halfway through a hue sector the middle channel equals lightness.
        "30 1e24% 50%": 0xFFFF8000,
        "210 1e24% 25%": 0xFF0040FF,
        # One binary64 step past a rising or falling sector midpoint.
        "30.000000000000003552713678800500929355621337890625 1e17% 50%": 0xFFFF8F00,
        "90.0000000000000142108547152020037174224853515625 1e17% 50%": 0xFF43FF00,
        # Narrowing to float32 loses the last degree or the half turn.
        "16777217 100% 50%": 0xFF00FF48,
        "16777217deg 100% 50%": 0xFF00FF48,
        "16777216.5turn 100% 50%": 0xFF00FFFF,
        # Rounded once to binary64, 3e23 and 5e24 wrap to 8 and 32 degrees.
        "3e23 100% 50%": 0xFFFF2200,
        "-3e23deg 100% 50%": 0xFFFF0022,
        "5e24 100% 50%": 0xFFFF8800,
        # Scaling 2**53 + 1 after narrowing loses the low bit in both hues.
        "9007199254740993e1 100% 50%": 0xFFFF0066,
        "-9007199254740993e2deg 100% 50%": 0xFF8800FF,
        # A nonzero fractional tail breaks the binary64 tie at 10**18 + 64.
        "1000000000000000064.0 100% 50%": 0xFFAA00FF,
        "1000000000000000064.1 100% 50%": 0xFFFFCC00,
        # The twentieth integer digit breaks a tie after scaling by ten.
        "10000000000000005120 100% 50%": 0xFFFFEE00,
        "10000000000000005121 100% 50%": 0xFFFF00EE,
        # 2**64 is exactly representable and leaves 16 grad (14.4 degrees).
        "18446744073709551616grad 100% 50%": 0xFFFF3D00,
        "-18446744073709551616grad 100% 50%": 0xFFFF003D,
        # 2**64 radians wraps to 178.647779 degrees, not 128 degrees.
        "18446744073709551616rad 100% 50%": 0xFF00FFF9,
        "-18446744073709551616rad 100% 50%": 0xFF00F9FF,
        "1e999grad 100% 50%": 0xFF0000FF,
        "0e999grad 100% 50%": 0xFFFF0000,
        # Decode escaped unit letters without dropping unknown suffixes.
        r"120d\65 g 100% 50%": 0xFF00FF00,
        r"120deg\x 100% 50%": 0xFF0000FF,
        f"0 {hundred}% 25%": 0xFF800000,
        f"0 {large_hundred}% 25%": 0xFF800000,
        f"0 {tiny_hundred}% 25%": 0xFF800000,
        "0,200%,-25%": 0xFF004040,
        "0 200% 125%": 0xFFBFFFFF,
        "0 -100% 50%": 0xFF808080,
    })
    declarations = {f"hsl({arguments})": color for arguments, color in cases.items()}
    declarations.update({
        # A stray ')' must not swallow later ordinary or custom declarations.
        "red);color:green": 0xFF008000,
        "red);--ink:green;color:var(--ink, red)": 0xFF008000,
        # Delimiters in strings, comments and escapes are not declaration syntax.
        "red;--note:'(';color:green": 0xFF008000,
        "red/* ( */;--ink:green;color:var(--ink, red)": 0xFF008000,
        r"red;--note:'it\'s;color:green;'": 0xFFFF0000,
        r"red;--note:\;color:green": 0xFFFF0000,
        # Semicolons inside simple blocks cannot introduce declarations.
        "red;--note:[;color:green;]": 0xFFFF0000,
        "red;--note:{;--ink:green;};color:var(--ink, red)": 0xFFFF0000,
        "red;--note:([);color:green;])": 0xFFFF0000,
        "red;--note:[{a;b}];color:green": 0xFF008000,
        # URL tokens consume brackets and bad URL remnants through the ')'.
        "red;--note:url(a[b);color:green": 0xFF008000,
        r"red;--note:u\72 l(a{b);--ink:green;color:var(--ink, red)": 0xFF008000,
        "red;--note:url(a'b);color:green": 0xFF008000,
        "red;--note:noturl(a[b);color:green": 0xFFFF0000,
        # A block at-rule ends at its closing brace, without a semicolon.
        "red;@at {}color:green": 0xFF008000,
        "red; /**/ @at ({}) {a{color:blue;} color:blue;}--ink:green;color:var(--ink, red)": 0xFF008000,
        "red;@at ({} color:green;) {color:green;}": 0xFFFF0000,
        "red;--note:{}color:green": 0xFFFF0000,
        # Comments around a property name cannot hide the next declaration.
        "red;--note:'bad\n; /*:*/ color:green": 0xFF008000,
        "red;/**/ /*;*/ --ink:green;color:var(--ink, red)": 0xFF008000,
        # Comment punctuation cannot end var() or start its fallback.
        "red;--ink:green;color:var(/*)*/ --ink /*,*/, red)": 0xFF008000,
        "red;--ink:green;color:var(--ink/**/, red)": 0xFF008000,
        # Even unused fallbacks must be valid declaration values.
        "red;--ink:green;color:var(--ink, blue; red)": 0xFFFF0000,
        "red;--ink:green;color:var(--ink, blue !important)": 0xFFFF0000,
        "red;--ink:green;color:var(--ink, [blue})": 0xFFFF0000,
        "red;--ink:green;color:var(--ink, [a; {b!}])": 0xFF008000,
        # Substitute only complete function tokens, after decoding escapes.
        "red;color:darkvar(--missing,green)": 0xFFFF0000,
        r"red;--ink:green;color:v\61 r(--ink, red)": 0xFF008000,
        r"red;--ink:v\61 r(--missing,green);color:var(--ink)": 0xFF008000,
        # A defined empty token list contributes nothing, not the fallback.
        "red;--empty:;color:var(--empty,red) green": 0xFF008000,
        # A standalone initial resets the custom property to guaranteed-invalid.
        "red;--ink:initial;color:var(--ink,green)": 0xFF008000,
        r"red;--ink:/**/In\69 tial/**/;color:var(--ink,green)": 0xFF008000,
        # A fallback cannot rescue a malformed custom property name.
        "red;color:var(ink, green)": 0xFFFF0000,
        "red;color:var(-ink, green)": 0xFFFF0000,
        "red;color:var(--, green)": 0xFFFF0000,
        r"red;color:var(\2d -missing, green)": 0xFF008000,
        # Compare decoded identifiers, preserving case and escaped spaces.
        r"red;--ink:green;color:var(--\69 nk, red)": 0xFF008000,
        r"red;--ink:green;color:var(--\49 nk, red)": 0xFFFF0000,
        r"red;--ink\20 :green;color:var(--ink\ , red)": 0xFF008000,
        "red;color /*:*/ :green": 0xFF008000,
        "red;co/**/lor:green": 0xFFFF0000,
        # Decode escapes within one property identifier, not across trivia.
        r"red;\63 olor:green": 0xFF008000,
        r"red;co\lor/**/:green": 0xFF008000,
        r"red;\63  olor:green": 0xFFFF0000,
        r"red;color\ :green": 0xFFFF0000,
        # Priority requires a delimiter and one decoded identifier, ignoring trivia.
        "red!/**/IMPORTANT/**/;color:green": 0xFFFF0000,
        r"red!\69 mportant;color:green": 0xFFFF0000,
        "red!im/**/portant;color:green": 0xFF008000,
        "red;--ink:green!/**/important;--ink:red;color:var(--ink)": 0xFF008000,
        # Rounding either percentage to 50 before conversion raises gray to 128.
        "hsl(0 0% 49.999999%)": 0xFF7F7F7F,
        "hwb(0 49.999999% 50.000001%)": 0xFF7F7F7F,
        "color-mix(in oklab, black, white)": 0xFF636363,
        # With atan2 hues the blue midpoint is 4.4996, just below the tie.
        "color-mix(in oklch, #f5f403, #a5a704)": 0xFFCCCD04,
        "color-mix(in srgb, red -0e999%, lime)": 0xFF00FF00,
        # 10.2% of 250 is exactly 25.5; narrowing the weight rounds down.
        "color-mix(in srgb, #fa0000 10.2%, black)": 0xFF1A0000,
        "color-mix(in srgb, black, 10.2% #00fa00)": 0xFF001A00,
        # A shared nonzero alpha cancels: 0.6% of 250 rounds from 1.5 to 2.
        "color-mix(in srgb, #fa00007f 0.6%, #0000007f)": 0x7F020000,
        "color-mix(in srgb, #00000033, #00fa0033 0.6%)": 0x33000200,
        "color-mix(in srgb, black 50.04%, white 50.04%)": 0xFF808080,
        # Equal overweight stops average alpha before rounding, without fading.
        "color-mix(in srgb, red 50.04%, transparent 50.04%)": 0x80FF0000,
        "color-mix(in oklab, #0000004c 50.01%, black 50.01%)": 0xA6000000,
        # Equal alpha scales by the combined 50% coverage, exactly 127.5.
        "color-mix(in srgb, white 0.06%, black 49.94%)": 0x80000000,
        "color-mix(in oklab, black 49.94%, white 0.06%)": 0x80000000,
        f"color-mix(in srgb, red {hundred}%, lime)": 0xFFFF0000,
        f"color-mix(in srgb, red {large_hundred}%, lime)": 0xFFFF0000,
        f"color-mix(in srgb, red {tiny_hundred}%, lime)": 0xFFFF0000,
        "color-mix(in xyz, red, green)": 0xFFBC5C00,
        # Low sRGB bytes share a linear segment, even alongside nonlinear channels.
        "color-mix(in srgb-linear, #000207, #05050a)": 0xFF030409,
        "color-mix(in xyz, #000800, #0509ff)": 0xFF0309BC,
        "color-mix(in display-p3-linear, red, green)": 0xFFBC5C00,
        "color-mix(in DISPLAY-P3-LINEAR, red 25%, lime 25%)": 0x80BCBC00,
        "color-mix(in display-p3-linear longer hue, red, lime)": 0xFF0000FF,
        "color-mix(in XYZ-D65, red, green 90%)": 0xFF597A00,
        "color-mix(in xyz-d50, red 90%, green)": 0xFFF32800,
        "color-mix(in xyz longer hue, red, green)": 0xFF0000FF,
        "color-mix(in lch, purple 80%, plum 80%)": 0xFFAF5CAE,
        "color-mix(in lch longer hue, purple, plum)": 0xFF218D45,
        "color-mix(in lab, black, white)": 0xFF777777,
        "color-mix(in lab longer hue, purple, plum)": 0xFF0000FF,
        # Hue is not premultiplied; only achromatic stops borrow a hue.
        "color-mix(in oklch, red, rgb(0 0 255 / 0))": 0x80D232D7,
        "color-mix(in oklch, #00f0, red)": 0x80D232D7,
        "color-mix(in oklch, transparent, red)": 0x80FF0000,
        "color-mix(in oklab, red, #00f0)": 0x80FF0000,
        "color-mix(black, white)": 0xFF636363,
        "color-mix(black, white)/**/": 0xFF636363,
        "light-dark(red, red) /**/": 0xFFFF0000,
        "red/**/": 0xFFFF0000,
        "red /* outer /* text */ /**/": 0xFFFF0000,
        "red/**/junk/**/": 0xFF0000FF,
        "#f00/**/": 0xFFFF0000,
        "color-mix(red, red)/**/junk": 0xFF0000FF,
        r"\63 olor-mix(in srgb, red 100%, lime)": 0xFFFF0000,
        r"light-\64 ark(lime, lime)": 0xFF00FF00,
        "light-dark(red/**/, red)": 0xFFFF0000,
        "light-dark(#f00 /*a*/ /**/, #f00/**/)": 0xFFFF0000,
        "light-dark(color-mix(red, red)/**/, red)": 0xFFFF0000,
        "light-dark(red, /**/)": 0xFF0000FF,
        "light-dark(lime, red/**/junk)": 0xFF0000FF,
        r"\63 olor-mix(red, lime) junk": 0xFF0000FF,
        "color-mix(rgb(255, 0, 0) 100%, lime)": 0xFFFF0000,
        "color-mix(in srgb, 100%red, lime)": 0xFFFF0000,
        r"color-mix(in srgb, \72 ed 100%, lime)": 0xFFFF0000,
        r"color-mix(in srgb, 100%#\66 00, lime)": 0xFFFF0000,
        r"color-mix(in srgb, \72 ed junk, lime)": 0xFF0000FF,
        "color-mix(in srgb, rgb(255 0 0)100%, lime)": 0xFFFF0000,
        "color-mix(in srgb, red100%, lime)": 0xFF0000FF,
        "color-mix(in srgb, red+100%, lime)": 0xFFFF0000,
        "color-mix(in srgb, red/**/100%, lime)": 0xFFFF0000,
        "color-mix(in srgb, red/*,*/100%, lime)": 0xFFFF0000,
        "color-mix(in srgb, red/*(*/100%, lime)": 0xFFFF0000,
        "color-mix(in srgb, red/*,*/ lime)": 0xFF0000FF,
        "color-mix(in srgb, 100% /*stop*/ red/**/, lime)": 0xFFFF0000,
        "color-mix(in srgb, r/**/ed 100%, lime)": 0xFF0000FF,
        "color-mix(in srgb, red 100%/**/5%, lime)": 0xFF0000FF,
        "color-mix(in srgb, #f00.5%, lime)": 0xFF01FE00,
        "color-mix(in srgb, red-0%, lime)": 0xFF0000FF,
        "color-mix(in srgb, 1e+2%red, lime)": 0xFFFF0000,
        "color-mix(in srgb, 100%red 5%, lime)": 0xFF0000FF,
        "color-mix(black,, white)": 0xFF0000FF,
        "color-mix(in srgb, red -10%, lime 50%)": 0xFF0000FF,
        "color-mix(in srgb, red 50%, 110% lime)": 0xFF0000FF,
        "color-mix(in srgb, red 100%, lime 0%)": 0xFFFF0000,
        # 45 * 70 / 100 is exactly halfway between bytes 31 and 32.
        "color-mix(in srgb, #2d0000 70%, black)": 0xFF200000,
        "color-mix(in srgb, transparent, #ff00002d 70%)": 0x20FF0000,
        # 250 at 35% gives 87.5 alpha, including underweight mixes.
        "color-mix(in oklab, transparent, #000000fa 35%)": 0x58000000,
        "color-mix(in lch, #000000fa 35%, transparent 15%)": 0x58000000,
        "color-mix(in srgb, red .005%, transparent)": 0x00FF0000,
        "color-mix(in srgb, red 0%, transparent)": 0x00000000,
        "color-mix(in srgb, red 100%, red 100%)": 0xFFFF0000,
        "LAB(50% none 0 / .5)": 0x80777777,
        # Neutral OKLab: scaling this f32 percentage in f32 drops below 152.5.
        "oklab(68.1317367553711% 0 0)": 0xFF999999,
        # Narrowing to f32 moves each lightness across 152.5 in opposite directions.
        "oklab(.68131735 0 0)": 0xFF999999,
        "oklab(68.1317335% 0 0)": 0xFF989898,
        # Lab-family alpha must round half bytes up and clamp finite overflow.
        "lab(50% 0 0 / 50%)": 0x80777777,
        "lab(50% 0 0 / 49.999999%)": 0x7F777777,
        "color(srgb .49999999 49.999999% .5 / .49999999)": 0x7F7F7F80,
        "lch(50% 0 0 / 1e37)": 0xFF777777,
        "oklab(0 0 0 / 2e38%)": 0xFF000000,
        "oklch(0 0 0 / 48.039215087890625%)": 0x7A000000,
        # Exact f32 percentage scales just below 122.5, not to the tie.
        "hsl(0 100% 50% / 48.039215087890625%)": 0x7AFF0000,
        "hwb(0 0% 0% / 48.039215087890625%)": 0x7AFF0000,
        # Exactly representable even in f32: 2**50 degrees wraps to 184.
        f"hsl({2**50} 100% 50%)": 0xFF00EEFF,
        # Converting turns to degrees in f32 loses the exact revolution.
        "hsl(1000001turn 100% 50%)": 0xFFFF0000,
        "hwb(-1000001turn 0% 0%)": 0xFFFF0000,
        "oklch(.7 .4 1000001turn)": 0xFFFF0094,
        # At 45 degrees both axes equal chroma / sqrt(2); red is 148.50012.
        "oklch(53% 0.085 45)": 0xFF955B41,
        "oklch(.7 .4 184)": 0xFF00DDBB,
        f"oklch(.7 .4 {2**50})": 0xFF00DDBB,
        "oklch(.7 .4 176)": 0xFF00DE95,
        f"oklch(.7 .4 {-2**50})": 0xFF00DE95,
        "lab(54.29 64.648% 69.89)": 0xFFFF0000,
        "lab(5 0 0)": 0xFF111111,
        "lab(105 50 -30)": 0xFFFFFFFF,
        "lab(-1 -50 30)": 0xFF000000,
        "lab(50,0,0)": 0xFF0000FF,
        "LCH(54.29 71.227% 40.855deg)": 0xFFFF0000,
        "lch(50% -10 .5turn / .5)": 0x80777777,
        "lch(50 20 30%)": 0xFF0000FF,
        "oklab(0 .3 .1 / 50%)": 0x80000000,
        # Near the lightness endpoints, clipping chromatic channels can tint black or white.
        "lab(.0002% 80 40 / 50%)": 0x80000000,
        "lch(99.9998% 80 135 / 25%)": 0x40FFFFFF,
        "oklab(.000002 .3 .1 / 50%)": 0x80000000,
        "oklch(99.9998% .2 135 / 25%)": 0x40FFFFFF,
        "oklab(120% .3 .1)": 0xFFFFFFFF,
        "oklch(-.1 .3 120)": 0xFF000000,
        "oklch(1 .3 120 / .5)": 0x80FFFFFF,
        "color(srgb .5 100% -1 / 1)": 0xFF80FF00,
        "color(SRGB-linear .5 50% none / 50%)": 0x80BCBC00,
        "color(srgb-linear -1 0 2 / none)": 0x000000FF,
        "color(srgb-linear 1,0,0)": 0xFF0000FF,
        "color(A98-RGB .6 40% .3 / 50%)": 0x80AA664A,
        "color(a98-rgb .3 -.5 .4)": 0xFF77006B,
        "color(a98-rgb none 1 0)": 0xFF00FF00,
        "color(a98-rgb 1,0,0)": 0xFF0000FF,
        "color(PROPHOTO-RGB .6 40% .3 / 50%)": 0x80D16A59,
        "color(prophoto-rgb .3 -.5 .4)": 0xFFA6008D,
        "color(prophoto-rgb .02 .02 .02)": 0xFF040404,
        "color(prophoto-rgb 1,0,0)": 0xFF0000FF,
        "color(REC2020 .8 40% .2 / 50%)": 0x80F44106,
        "color(rec2020 .3 -.5 .4)": 0xFF7A0069,
        "color(rec2020 1,0,0)": 0xFF0000FF,
        "color(DISPLAY-P3 .8 40% .2 / 50%)": 0x80DB5E1F,
        # Encoded Display P3 and sRGB share the same neutral axis.
        "color(display-p3 10% 10% 10%)": 0xFF1A1A1A,
        "color(display-p3 30% 30% 30%)": 0xFF4D4D4D,
        "color(display-p3 50% 50% 50% / 50%)": 0x80808080,
        "color(display-p3 70% 70% 70%)": 0xFFB3B3B3,
        "color(display-p3 90% 90% 90%)": 0xFFE6E6E6,
        # P3 blue does not contribute to sRGB red or green.
        "color(display-p3 10% 10% 0)": 0xFF1A1A00,
        "color(display-p3 30% 30% 1 / 50%)": 0x804D4DFF,
        "color(display-p3 50% 50% 0)": 0xFF808000,
        "color(display-p3 -.5 .4 .6)": 0xFF006B9E,
        "color(display-p3 1.2 .5 .5)": 0xFFFF6F78,
        "color(display-p3 none 1 0)": 0xFF00FF00,
        "color(display-p3 1,0,0)": 0xFF0000FF,
        "color(DISPLAY-P3-linear .0383 .2087 .0156 / 50%)": 0x80008000,
        "color(display-p3-linear 50% .5 .5)": 0xFFBCBCBC,
        "color(display-p3-linear none 1 0)": 0xFF00FF00,
        "color(display-p3-linear 1,0,0)": 0xFF0000FF,
        "color(xyz .412391 .212639 .019331 / 50%)": 0x80FF0000,
        # Equal finite XYZ channels stay positive after matrix conversion.
        "color(xyz 1e37 1e37 1e37)": 0xFFFFFFFF,
        "color(xyz-d50 2e38% 2e38% 2e38%)": 0xFFFFFFFF,
        "color(XYZ-D65 95.0456% 1 1.089058)": 0xFFFFFFFF,
        "color(xyz none 1 0)": 0xFF00FF00,
        "color(xyz-d65 1,0,0)": 0xFF0000FF,
        "color(XYZ-D50 20% .2 .2 / 50%)": 0x807D7A89,
        "color(xyz-d50 .964296 1 .825105)": 0xFFFFFFFF,
        "color(xyz-d50 1,0,0)": 0xFF0000FF,
        "color(srgb 1,0,0)": 0xFF0000FF,
        "color(unknown 1 0 0)": 0xFF0000FF,
        "rgb(1,0,0)": 0xFF010000,
        # Adding 0.5 to the binary64 predecessor of 0.5 rounds up to 1.
        "rgb(.49999999999999994 .5 0)": 0xFF000100,
        # Rounding the integer significand first can turn a near miss into a tie.
        "rgb(90.49999999999999 90.499999999999990 90.5)": 0xFF5A5A5B,
        # At 19 decimal places, 10^19 no longer fits a signed 64-bit divisor.
        "color(srgb .0019607843137254899 137254901960784297e-19 0)": 0xFF000300,
        # The 19th significant digit distinguishes binary64 ties from their predecessors.
        "rgb(.4999999999999999729 1499999999999999889e-18 9999999999999999999e-18)": 0xFF01020A,
        # The 21st digit straddles the binary64 midpoint below 1.5 in both notations.
        "rgb(1.49999999999999988898 149999999999999988898e-20 1.49999999999999988897)": 0xFF020201,
        "rgb(NONE 255 none)": 0xFF00FF00,
        "rgba(100% none 0 / none)": 0x00FF0000,
        "color(srgb none 1 none / 50%)": 0x8000FF00,
        "rgb(none,255,0)": 0xFF0000FF,
        "rgba(255,0,0,none)": 0xFF0000FF,
        "rgb(255 unknown 0)": 0xFF0000FF,
        "hwb(120 30% 50% / 0.5)": 0x804D804D,
        # Finite alpha still saturates when byte scaling overflows.
        "hsl(0 100% 50% / 1e37)": 0xFFFF0000,
        "hsla(0,100%,50%,-1e37)": 0x00FF0000,
        "hwb(120 0 0 / 2e38%)": 0xFF00FF00,
        "hwb(.5turn 0 0)": 0xFF00FFFF,
        "hwb(90 75% 75%)": 0xFF808080,
        # Equal decimal weights normalize to exactly half intensity.
        "hwb(90 50.2% 50.2%)": 0xFF808080,
        # Normalized gray is exactly 42.5 before byte rounding.
        "hwb(0 20% 100% / 50%)": 0x802B2B2B,
        # Scaling both weights by 1.09 preserves the 1:5 ratio (42.5).
        "hwb(0 21.8% 109% / 50%)": 0x802B2B2B,
        # Chroma plus white reaches exactly 76.5 before byte rounding.
        "hwb(0 1% 70%)": 0xFF4D0303,
        # At full hue intensity only blackness determines the channel.
        "hwb(60 -1e24% 50%)": 0xFF808000,
        # One binary64 step either side of yellow, amplified by negative white.
        "hwb(59.99999999999999289457264239899814128875732421875 -1e17% 0%)": 0xFFFFE100,
        "hwb(60.00000000000000710542735760100185871124267578125 -1e17% 0%)": 0xFFE1FF00,
        "hwb(180 50% -1e24%)": 0xFF80FFFF,
        # Equal white and black leave the sector midpoint at 50%.
        "hwb(30 -1e24% -1e24%)": 0xFFFF8000,
        "hwb(90 -1e24% -1e24% / 50%)": 0x8080FF00,
        # At one and two thirds of a sector the weighted offsets cancel.
        "hwb(20 -1e24% -2e24%)": 0xFFFF5500,
        "hwb(40 -2e24% -1e24%)": 0xFFFFAA00,
        # Tiny signed hues still contribute 1/3 green or blue at high chroma.
        "hwb(1e-20 0% -2e23%)": 0xFFFF5500,
        "hwb(-1e-20 0% -2e23%)": 0xFFFF0055,
        # One binary64 step either side of green contributes 60.396 bytes.
        "hwb(119.9999999999999857891452847979962825775146484375 0% -1e17%)": 0xFF3CFF00,
        "hwb(120.0000000000000142108547152020037174224853515625 0% -1e17%)": 0xFF00FF3C,
        # One turn minus 2^-53: the residual scales to 169.864 blue or green.
        "hwb(0.99999999999999988897769753748434595763683319091796875turn 0% -1e17%)": 0xFFFF00AA,
        "hwb(-0.99999999999999988897769753748434595763683319091796875turn 0% -1e17%)": 0xFFFFAA00,
        # Negative white offsets the rising channel before clipping.
        "hwb(1e-21 -10% -1e24%)": 0xFFFF1100,
        "hsl(0 25% 8%)": 0xFF1A0F0F,
        # Green is exactly 8.5 on the 0–255 scale before rounding.
        "hsl(55 80% 2%)": 0xFF090901,
        # 4 grad = 3.6 degrees: green is 7% + 50% * 3.6/60 = 10%.
        "hwb(4grad 7% 43%)": 0xFF911A12,
        # A full turn minus 4 grad gives the same half-byte tie in blue.
        "hwb(396grad 7% 43%)": 0xFF91121A,
        # At 93.6 degrees the falling red channel is exactly 30% (76.5).
        "hwb(104grad 8% 42%)": 0xFF4D9414,
        # Reflect 86.4 degrees to 33.6 before interpolation: red is 30%.
        "hwb(96grad 2% 48%)": 0xFF4D8505,
        # The rising blue channel at 129.6 degrees is exactly 10%.
        "hwb(144grad 2% 48%)": 0xFF05851A,
        "hwb(90, 50%, 50%)": 0xFF0000FF,
        "hwb(0 0% 0% /)": 0xFF0000FF,
        "hsl(NONE 100% 50%)": 0xFFFF0000,
        "hsl(120 none 50%)": 0xFF808080,
        "hwb(120 none none)": 0xFF00FF00,
        "hwb(0 0 0 / none)": 0x00FF0000,
        "hsl(none,100%,50%)": 0xFF0000FF,
        "hsla(0,100%,50%,none)": 0xFF0000FF,
        r"\72 ed": 0xFFFF0000,
        r"#\66 00": 0xFFFF0000,
        r"#0\66 0f": 0xFF00FF00,
        r"#\67 00": 0xFF0000FF,
        r"#\66 00 junk": 0xFF0000FF,
        r"\72 ed junk": 0xFF0000FF,
    })
    with tempfile.TemporaryDirectory() as directory:
        page = Path(directory) / "colors.html"
        page.write_text("<!doctype html>" + "".join(
            f'<p style="color:blue;color:{value}">case{index}</p>'
            for index, value in enumerate(declarations)
        ), encoding="utf-8")
        scene = json.loads(run(["--scene", str(page)]).stdout)
        colors = {item["text"]: item["color"] for item in scene["items"] if item["kind"] == "text"}
        for index, (value, expected) in enumerate(declarations.items()):
            assert colors[f"case{index}"] == expected, f"{value}: {colors}"


# The background shorthand must rasterize the color without its repeat keyword.
def test_background_shorthand_color():
    html = """<!doctype html><style>
      body { margin: 0 }
      div { width: 20px; height: 20px }
      .first { background: rgb(255,0,0) no-repeat }
      .last { background: no-repeat rgb(0, 0, 255) }
      .guard { background-color: rgb(0,128,0); background: red nonsense }
      .multi { background: url(missing.png) no-repeat, rgb(0, 0, 255) }
      .badmulti { background-color: rgb(0,128,0); background: url(missing.png) no-repeat, nonsense }
      .cur { color: rgb(0, 0, 255); background: currentcolor url(missing.png) no-repeat }
      .calcpos { background: calc(10px) center rgb(255, 0, 0) }
      .translucent { background: rgba(102, 103, 104, 0.4) }
    </style><div class="first"></div><div class="last"></div><div class="guard"></div>
    <div class="multi"></div><div class="badmulti"></div><div class="cur"></div>
    <div class="calcpos"></div><div class="translucent"></div>"""
    with tempfile.TemporaryDirectory() as tmp:
        page = Path(tmp) / "background.html"
        image = Path(tmp) / "background.ppm"
        page.write_text(html, encoding="utf-8")
        run(["--render-ppm", str(page), str(image), "--width", "80", "--height", "160"])
        header = b"P6\n80 160\n255\n"
        raw = image.read_bytes()
        assert raw.startswith(header), "invalid PPM header"
        pixels = raw[len(header):]
        # An unknown shorthand component invalidates the declaration, so the
        # earlier background-color must survive. Multi-layer bounds must not be
        # overwritten by the per-layer token split.
        for y, expected in [
            (10, b"\xff\x00\x00"),
            (30, b"\x00\x00\xff"),
            (50, b"\x00\x80\x00"),
            (70, b"\x00\x00\xff"),
            (90, b"\x00\x80\x00"),
            (110, b"\x00\x00\xff"),
            (130, b"\xff\x00\x00"),
            # Over white, round (193.8, 194.2, 194.6) to the nearest byte.
            (150, bytes((194, 194, 195))),
        ]:
            offset = (y * 80 + 10) * 3
            actual = pixels[offset:offset + 3]
            assert actual == expected, f"background pixel at y={y}: {actual.hex()} != {expected.hex()}"
    print("[PASS] Background shorthand color rasterization")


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


def test_ua_defaults_and_overrides():
    html = """<!doctype html><html><head><style>
      .plain-link { text-decoration: none; color: #008000; }
    </style></head><body>
      <h1>Heading 1</h1>
      <h2>Heading 2</h2>
      <p>Plain paragraph</p>
      <p><a href="https://example.com">Default link</a> <a class="plain-link" href="https://example.com">Override link</a> <a>No href</a></p>
      <blockquote>Quoted text</blockquote>
      <pre>preformatted</pre>
    </body></html>"""
    with tempfile.NamedTemporaryFile("w", suffix=".html", delete=False) as tf:
        tf.write(html)
        p = Path(tf.name)
    try:
        sc = json.loads(run(["--scene", str(p)]).stdout)
        # No decorative background rects on body, blockquote, or pre.
        rects = [it for it in sc["items"] if it["kind"] == "rect"]
        assert len(rects) == 0, f"unexpected decorative UA rects: {rects}"
        by_text = {it["text"].strip(): it for it in sc["items"] if it["kind"] == "text"}
        # Body margin 8px -> h1 starts at x=8; h1=32px (2em), h2=24px (1.5em), p=16px black.
        assert by_text["Heading 1"]["x"] == 8 and by_text["Heading 1"]["font_size"] == 32
        assert by_text["Heading 2"]["font_size"] == 24
        assert by_text["Plain paragraph"]["color"] == 0xFF000000
        # Link defaults: #0000EE + underline (text_deco=1); author CSS overrides both; <a> without href is black & no underline.
        assert by_text["Default link"]["color"] == 0xFF0000EE and by_text["Default link"].get("text_deco") == 1
        assert by_text["Override link"]["color"] == 0xFF008000 and by_text["Override link"].get("text_deco", 0) == 0
        assert by_text["No href"]["color"] == 0xFF000000 and by_text["No href"].get("text_deco", 0) == 0
        # Blockquote indented by body(8) + blockquote(40) = 48px.
        assert by_text["Quoted text"]["x"] == 48
        print("[PASS] J8: Interoperable UA defaults (8px body, relative h1-h6, #0000EE underlined links, clean blockquote/pre)")
    finally:
        p.unlink(missing_ok=True)


def test_html_tree_construction_and_cern():
    # 1. CERN project page: single <body>, <dl> with sibling <dt>/<dd>, <dd> indented 48px, <dt> at 8px.
    dom = run(["--dom", str(ROOT / "fixtures" / "cern_project.html")]).stdout
    assert dom.count("<body>") == 1, f"expected exactly one <body>, got:\n{dom[:500]}"
    assert "<dl>" in dom and "<dt>" in dom and "<dd>" in dom
    # <dt> and <dd> must be siblings at the same indentation level inside <dl>.
    dt_indents = {len(l) - len(l.lstrip()) for l in dom.splitlines() if l.lstrip().startswith("<dt>")}
    dd_indents = {len(l) - len(l.lstrip()) for l in dom.splitlines() if l.lstrip().startswith("<dd>")}
    assert dt_indents == dd_indents and len(dt_indents) == 1, f"dt/dd nesting wrong: dt={dt_indents} dd={dd_indents}"

    sc = json.loads(run(["--scene", str(ROOT / "fixtures" / "cern_project.html")]).stdout)
    by_text = {it["text"].strip(): it for it in sc["items"] if it["kind"] == "text"}
    assert by_text["What's out there?"]["x"] == 8, f"dt should be at x=8, got {by_text['What\'s out there?']}"
    assert by_text["Pointers to the world's online information,"]["x"] == 48, (
        f"dd should be indented to x=48, got {by_text['Pointers to the world\'s online information,']}"
    )

    # 2. Scope-aware implicit close of <p><b>...<dl> and <li><b>...<li>.
    html = "<p><b>One<dl><dt>T1<dd>D1<dt>T2<dd>D2</dl><ul><li><b>A<li>B</ul>"
    with tempfile.NamedTemporaryFile("w", suffix=".html", delete=False) as tf:
        tf.write(html)
        p = Path(tf.name)
    try:
        d2 = run(["--dom", str(p)]).stdout
        assert d2.count("<body>") == 1
        li_indents = {len(l) - len(l.lstrip()) for l in d2.splitlines() if l.lstrip().startswith("<li>")}
        assert len(li_indents) == 1, f"<li> elements must be siblings, got indents {li_indents}"
        print("[PASS] J9: HTML tree construction (CERN legacy <header>+<body>, <dl>/<dt>/<dd>, scope-aware implicit close)")
    finally:
        p.unlink(missing_ok=True)


# Normal and nowrap paragraphs must not share a whitespace mode (#221).
def test_nowrap_style_runs():
    html = """<!doctype html><meta charset="utf-8"><style>body{width:100px}</style><body>
        <p>AV office İstanbul 東京 café</p>
        <p style="white-space:nowrap">  AV   office  <b>  İstanbul 東京 </b>  café é 👋</p>
        </body>"""
    with tempfile.TemporaryDirectory() as directory:
        page = Path(directory) / "mixed.html"
        page.write_text(html, encoding="utf-8")
        scene = json.loads(run(["--scene", str(page), "--width", "320"]).stdout)
    lines = [item for item in scene["items"] if item["kind"] == "text"]
    normal, nowrap = lines[:-3], lines[-3:]
    assert len({item["y"] for item in normal}) > 1, "normal text should wrap"
    assert [item["text"] for item in nowrap] == ["AV office ", "İstanbul 東京 ", "café é 👋"]
    assert len({item["y"] for item in nowrap}) == 1, "styled runs must stay together"
    assert nowrap[-1]["x"] + nowrap[-1]["w"] > nowrap[0]["x"] + 100
    print("[PASS] nowrap: mixed Unicode, collapsed spaces, style boundaries and overflow")


def test_normal_flow_layout():
    html = """<!doctype html><html><head><style>
      body { margin: 0; }
      .a { height: 20px; margin-bottom: 20px; background: #112233; }
      .b { height: 20px; margin-top: 30px; margin-bottom: 30px; background: #223344; }
      .c { height: 20px; margin-top: -10px; background: #334455; }
      .empty { margin-top: 25px; margin-bottom: 25px; }
      .d { height: 20px; margin-top: 10px; background: #445566; }
      .ib { display: inline-block; width: 60px; height: 20px; background: #556677; }
    </style></head><body>
      <div class="a"></div>
      <div class="b"></div>
      <div class="c"></div>
      <div class="empty"></div>
      <div class="d"></div>
      <p><span style="font-size:12px">small</span><span style="font-size:32px">BIG</span></p>
      <div><span class="ib"></span><span class="ib"></span></div>
    </body></html>"""
    with tempfile.NamedTemporaryFile("w", suffix=".html", delete=False) as tf:
        tf.write(html)
        p = Path(tf.name)
    try:
        sc = json.loads(run(["--scene", str(p)]).stdout)
        rects = [it for it in sc["items"] if it["kind"] == "rect"]
        by_col = {r["color"]: r for r in rects}
        # .a at y=0..20; .b collapses max(20,30)=30 -> y=50..70
        assert by_col[0xFF112233]["y"] == 0 and by_col[0xFF112233]["h"] == 20
        assert by_col[0xFF223344]["y"] == 50, f"sibling margin collapse failed: {by_col[0xFF223344]}"
        # .c collapses 30 + (-10) = 20 -> y = 70 + 20 = 90..110
        assert by_col[0xFF334455]["y"] == 90, f"negative margin collapse failed: {by_col[0xFF334455]}"
        # .empty (25/25) + .d (10) collapses to max(25,25,10)=25 -> y = 110 + 25 = 135
        assert by_col[0xFF445566]["y"] == 135, f"empty block collapse failed: {by_col[0xFF445566]}"
        # Mixed font sizes on same line: small shifted down to share baseline with BIG.
        by_text = {it["text"].strip(): it for it in sc["items"] if it["kind"] == "text"}
        assert by_text["small"]["y"] > by_text["BIG"]["y"], f"baseline alignment failed: {by_text}"
        # Two inline-blocks sit side-by-side on the same y at x=0 and x=60.
        ibs = [r for r in rects if r["color"] == 0xFF556677]
        assert len(ibs) == 2 and ibs[0]["y"] == ibs[1]["y"] and ibs[1]["x"] == 60, f"inline-block failed: {ibs}"
        print("[PASS] J10: Normal-flow layout (margin collapse, negative/empty collapse, baselines, inline-block)")
    finally:
        p.unlink(missing_ok=True)


def _make_solid_png(w: int, h: int, r: int, g: int, b: int) -> bytes:
    import struct, zlib
    def chunk(tag: bytes, data: bytes) -> bytes:
        crc = zlib.crc32(tag + data) & 0xFFFFFFFF
        return struct.pack(">I", len(data)) + tag + data + struct.pack(">I", crc)
    raw = b"".join(b"\x00" + bytes([r, g, b, 255]) * w for _ in range(h))
    ihdr = struct.pack(">IIBBBBB", w, h, 8, 6, 0, 0, 0)
    return b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", ihdr) + chunk(b"IDAT", zlib.compress(raw)) + chunk(b"IEND", b"")


def test_images_pipeline():
    with tempfile.TemporaryDirectory() as td:
        tdp = Path(td)
        (tdp / "red.png").write_bytes(_make_solid_png(40, 20, 220, 30, 40))
        (tdp / "bad.png").write_bytes(b"not a valid png file")
        html_path = tdp / "img.html"
        html_path.write_text(
            "<!doctype html><html><body style='margin:0'>"
            "<img src='red.png'>"
            "<img src='red.png' style='width:80px'>"
            "<img src='missing.png' alt='MissingAlt'>"
            "<img src='bad.png' alt='CorruptAlt'>"
            "</body></html>",
            encoding="utf-8",
        )
        sc = json.loads(run(["--scene", str(html_path)]).stdout)
        imgs = [it for it in sc["items"] if it["kind"] == "image"]
        assert len(imgs) == 2, f"expected 2 decoded SCENE_IMAGE items, got {imgs}"
        # 1st image: intrinsic 40x20; 2nd image: CSS width=80 -> aspect-ratio height=40.
        assert imgs[0]["w"] == 40 and imgs[0]["h"] == 20, f"intrinsic size wrong: {imgs[0]}"
        assert imgs[1]["w"] == 80 and imgs[1]["h"] == 40, f"aspect ratio scaling wrong: {imgs[1]}"
        # Missing & corrupt images fall back to alt text cleanly.
        texts = " ".join(it["text"] for it in sc["items"] if it["kind"] == "text")
        assert "MissingAlt" in texts and "CorruptAlt" in texts, f"alt fallback missing: {texts!r}"
        # Verify real pixels painted in headless PPM inside the first image (baseline-aligned to second image).
        ppm = tdp / "out.ppm"
        run(["--render-ppm", str(html_path), str(ppm), "--width", "200", "--height", "100"])
        raw = ppm.read_bytes()
        pix = raw[raw.index(b"255\n") + 4:]
        off = ((int(imgs[0]["y"]) + 10) * 200 + 10) * 3
        assert pix[off:off + 3] == bytes([220, 30, 40]), f"expected red PNG pixel, got {list(pix[off:off+3])}"
        print("[PASS] J11: Image pipeline (PNG decode, intrinsic 40x20, aspect-ratio 80x40, PPM paint, missing/corrupt alt)")


def test_tables_and_flexbox():
    html = """<!doctype html><html><head><style>
      body { margin: 0; }
      .flex-grow { display: flex; width: 300px; }
      .g1 { flex: 1 0 0px; height: 20px; background: #112233; }
      .g2 { flex: 2 0 0px; height: 20px; background: #223344; }
      .flex-center { display: flex; width: 300px; justify-content: center; }
      .fc { width: 100px; height: 20px; background: #334455; }
      .flex-shrink { display: flex; width: 100px; }
      .fs { flex: 0 1 100px; height: 20px; background: #445566; }
    </style></head><body>
      <div class="flex-grow"><div class="g1"></div><div class="g2"></div></div>
      <div class="flex-center"><div class="fc"></div></div>
      <div class="flex-shrink"><div class="fs"></div><div class="fs"></div></div>
      <table>
        <tr><td>A</td><td>LongSecondCol</td></tr>
        <tr><td>VeryLongFirstColumn</td><td>B</td></tr>
      </table>
    </body></html>"""
    with tempfile.NamedTemporaryFile("w", suffix=".html", delete=False) as tf:
        tf.write(html)
        p = Path(tf.name)
    try:
        sc = json.loads(run(["--scene", str(p)]).stdout)
        rects = [it for it in sc["items"] if it["kind"] == "rect"]
        by_col = {r["color"]: r for r in rects}
        # flex-grow 1:2 across 300px -> 100px and 200px.
        assert by_col[0xFF112233]["w"] == 100 and by_col[0xFF223344]["w"] == 200 and by_col[0xFF223344]["x"] == 100
        # justify-content: center of 100px in 300px -> x=100.
        assert by_col[0xFF334455]["x"] == 100
        # flex-shrink: two 100px items in 100px container -> each 50px.
        sh = [r for r in rects if r["color"] == 0xFF445566]
        assert len(sh) == 2 and sh[0]["w"] == 50 and sh[1]["w"] == 50 and sh[1]["x"] == 50
        # Table column 2 aligns vertically across both rows!
        by_text = {it["text"].strip(): it for it in sc["items"] if it["kind"] == "text"}
        assert by_text["LongSecondCol"]["x"] == by_text["B"]["x"], (
            f"table column 2 misaligned: row1={by_text['LongSecondCol']} row2={by_text['B']}"
        )
        print("[PASS] J12: Intrinsic sizing, multi-row table column alignment, Flexbox grow/shrink/basis/justify")
    finally:
        p.unlink(missing_ok=True)


# Check actual slots: a zero-vs-explicit rowspan reftest also matches if both are ignored.
def test_table_span_columns():
    scene = json.loads(run(["--scene", str(ROOT / "fixtures/table-spans.html")]).stdout)
    markers = [(item["x"], item["y"]) for item in scene["items"] if item["kind"] == "rect"]
    assert markers == [
        (40, 20), (120, 20),  # occupied columns 0 and 2
        (40, 40), (80, 40),   # only the zero span persists
        (0, 60), (0, 80), (80, 80),  # invalid negative span; positive span in column 1
        (0, 100), (40, 100),  # oversized positive span ends with its group
    ], markers
    print("[PASS] Table column occupancy and row group boundaries")


# Adapt Anser tests/layout_test.goose's combined-width check to zero spacing
# and verify that a spanning cell reserves both unequal tracks in the next row.
def test_table_combined_spans():
    scene = json.loads(run(["--scene", str(ROOT / "fixtures/table-combined-spans.html")]).stdout)
    markers = [(item["x"], item["w"]) for item in scene["items"] if item["kind"] == "rect"]
    assert markers == [(80, 40), (80, 40), (0, 80)], markers
    print("[PASS] Combined row and column spans")


# Require only the broker denial and check malformed input recovery.
def test_security_boundaries_and_hostile_input():
    # 1. Blocked URL schemes (javascript:, data:, ftp:) must be rejected by net_broker.
    for bad_url in ["javascript:alert(1)", "data:text/html,<h1>x</h1>", "ftp://example.com/a"]:
        result = run(["--semantic", bad_url], expect_rc=1)
        label = "[redacted]" if bad_url.startswith(("data:", "javascript:")) else bad_url
        denial = f"error: fetch failed for {label}: blocked URL scheme (only http, https, file allowed)"
        if result.stdout:
            raise AssertionError(f"unexpected stdout for blocked URL {bad_url}")
        if result.stderr.splitlines() != [denial]:
            raise AssertionError(f"expected only {denial!r}, got: {result.stderr!r}")
    # 2. Text must survive malformed entities inside 200 nested divs.
    deep_html = "<!doctype html><html><body>" + ("<div>" * 200) + "Safe&#999999999;&#xZZZ;End" + ("</div>" * 200) + "</body></html>"
    with tempfile.NamedTemporaryFile("w", suffix=".html", delete=False) as tf:
        tf.write(deep_html)
        p = Path(tf.name)
    try:
        scene = json.loads(run(["--scene", str(p)]).stdout)
        text = "".join(item.get("text", "") for item in scene.get("items", []))
        if text != "Safe\ufffd&#xZZZ;End":
            raise AssertionError(f"unexpected text after malformed entity recovery: {text!r}")
        print("[PASS] J13: Security boundaries (blocked schemes, 200-deep hostile HTML, malformed entities)")
    finally:
        p.unlink(missing_ok=True)


def test_text_indent_and_overflow_clip():
    html = """<!doctype html><html><head><style>
      body { margin: 0; }
      .ti-px { width: 200px; text-indent: 24px; }
      .ti-pct-wrap { width: 200px; text-indent: 10%; }
      .ti-hide { display: inline-block; width: 32px; height: 20px; overflow: hidden; text-indent: -9999px; }
      .ti-btn { display: inline-block; width: 32px; height: 20px; text-align: center; text-indent: -9999px; }
      .collapsed { max-height: 0; overflow: hidden; }
      .collapsed-box { height: 40px; background: #aa1122; }
      .outer-clip { width: 100px; height: 50px; overflow: hidden; }
      .inner-clip { margin-left: 60px; margin-top: 20px; width: 80px; height: 60px; overflow: hidden; }
      .clipped-target { height: 20px; background: #11aa22; }
    </style></head><body>
      <p class="ti-px">FirstLineWord SecondLineShouldNotIndentIfWrappedLongEnoughForSure</p>
      <div class="ti-pct-wrap"><p>InheritedPct</p></div>
      <span class="ti-hide">HiddenByIndent</span>
      <span class="ti-btn">OffscreenLabel</span>
      <div class="collapsed"><div class="collapsed-box"></div><p>CollapsedText</p></div>
      <div class="outer-clip"><div class="inner-clip"><div class="clipped-target">ClippedHello</div></div></div>
    </body></html>"""
    with tempfile.NamedTemporaryFile("w", suffix=".html", delete=False) as tf:
        tf.write(html)
        p = Path(tf.name)
    try:
        sc = json.loads(run(["--scene", str(p), "--width", "300"]).stdout)
        texts = [it for it in sc["items"] if it["kind"] == "text"]
        by_text = {it["text"].strip(): it for it in texts}
        # Positive text-indent shifts only the first line; wrapped second line returns to x=0.
        first_runs = [it for it in texts if "FirstLineWord" in it["text"]]
        assert first_runs and first_runs[0]["x"] == 24, f"expected 24px first-line indent, got {first_runs}"
        # Inherited 10% text-indent resolves against 200px containing block -> x=20.
        assert by_text["InheritedPct"]["x"] == 20, f"expected 20px inherited % indent, got {by_text['InheritedPct']}"
        # text-indent: -9999px inside overflow:hidden is completely outside clip and suppressed.
        assert "HiddenByIndent" not in by_text, f"negative text-indent inside overflow:hidden should be suppressed: {by_text.get('HiddenByIndent')}"
        # text-indent: -9999px with text-align:center stays far off-screen left (< 0).
        assert by_text["OffscreenLabel"]["x"] + by_text["OffscreenLabel"]["w"] < 0, f"offscreen label not shifted left: {by_text['OffscreenLabel']}"
        # max-height:0 + overflow:hidden suppresses all descendant rects and text.
        rects = [it for it in sc["items"] if it["kind"] == "rect"]
        assert not any(r["color"] == 0xFFAA1122 for r in rects), "collapsed max-height:0 container painted child rect"
        assert "CollapsedText" not in by_text, "collapsed max-height:0 container painted child text"
        # Nested overflow:hidden (100x50 at 0,0) and (80x60 at 60,y) intersects to x=60, w=40, h=30.
        target_rects = [r for r in rects if r["color"] == 0xFF11AA22]
        assert len(target_rects) == 1, f"expected 1 clipped target rect, got {target_rects}"
        tr = target_rects[0]
        assert tr["clip_x"] == 60 and tr["clip_w"] == 40 and tr["clip_h"] == 30, f"wrong nested clip: {tr}"
        assert by_text["ClippedHello"]["clip_x"] == 60 and by_text["ClippedHello"]["clip_w"] == 40 and by_text["ClippedHello"]["clip_h"] == 30
        print("[PASS] J14: Generic CSS text-indent and ancestor overflow:hidden clip propagation + empty-clip suppression")
    finally:
        p.unlink(missing_ok=True)


def test_button_outline_zindex_trim_body():
    html = """<!doctype html><html><head><style>
      body { margin: 4px 0 0 0; overflow-x: hidden; }
      .first { height: 20px; margin-top: 40px; background: #102030; }
      .wrap { text-align: center; width: 200px; }
      .ib-trim { display: inline-block; text-align: center; }
      .ib-top { display: inline-block; width: 80px; height: 20px; background: #203040; }
      .blk-bot { display: block; width: 60px; height: 12px; }
      .btn {
        display: inline;
        position: relative;
        z-index: 1;
        padding: 6px 12px;
        border: 1px solid #223344;
        background-color: #ddeeff;
        outline: 8px solid #ffffff;
      }
      .bar {
        position: relative;
        margin-top: -10px;
        height: 2px;
        background-color: #998877;
      }
    </style></head><body>
      <div class="first"></div>
      <div class="wrap"><div class="ib-trim"><span class="ib-top"></span>
      <span class="blk-bot">Sub</span></div></div>
      <div><button class="btn">Action</button><div class="bar"></div></div>
    </body></html>"""
    with tempfile.NamedTemporaryFile("w", suffix=".html", delete=False) as tf:
        tf.write(html)
        p = Path(tf.name)
    try:
        sc = json.loads(run(["--scene", str(p), "--width", "300"]).stdout)
        rects = [it for it in sc["items"] if it["kind"] == "rect"]
        texts = [it for it in sc["items"] if it["kind"] == "text"]
        # 1. body overflow-x:hidden propagates -> body 4px collapses with .first 40px => y=40.
        first = [r for r in rects if r["color"] == 0xFF102030][0]
        assert first["y"] == 40, f"body margin-top should collapse with child 40px: {first}"
        # 2. Trailing whitespace before block child .blk-bot is trimmed from .ib-trim line 1:
        #    .ib-top (80px) is centered inside 200px .wrap -> x=(200-80)/2 = 60, and no ' ' text on line 1.
        top_box = [r for r in rects if r["color"] == 0xFF203040][0]
        assert top_box["x"] == 60, f"expected centered 80px box at x=60 without trailing space, got {top_box}"
        ws_items = [t for t in texts if t["text"] == " "]
        assert not ws_items, f"trailing whitespace before block should be trimmed: {ws_items}"
        # 3. <button class="btn"> with display:inline behaves as inline-block (bg + border + padding),
        #    paints 4 solid white outline rects, and z-index:1 paints AFTER .bar (z-index:0).
        btn_idx = next(i for i, it in enumerate(sc["items"]) if it["kind"] == "rect" and it["color"] == 0xFFDDEEFF)
        bar_idx = next(i for i, it in enumerate(sc["items"]) if it["kind"] == "rect" and it["color"] == 0xFF998877)
        outline_idxs = [i for i, it in enumerate(sc["items"]) if it["kind"] == "rect" and it["color"] == 0xFFFFFFFF]
        assert len(outline_idxs) == 4, f"expected 4 outline rects, got {len(outline_idxs)}"
        assert bar_idx < outline_idxs[0] < btn_idx, f"expected bar({bar_idx}) < outline({outline_idxs}) < btn({btn_idx})"
        btn_rect = sc["items"][btn_idx]
        assert btn_rect["h"] >= 26, f"button padding+border height missing: {btn_rect}"
        print("[PASS] J15: Atomic <button>, solid CSS outline + z-index stacking, line-end trim, body viewport overflow")
    finally:
        p.unlink(missing_ok=True)


# CSS 2.1 §10.8.1: line-box baseline, middle, top, bottom alignment and inline-block
# last-line-box baseline propagation (even when the child line holds only an inline-block).
def test_line_box_vertical_align():
    html = """<!doctype html><html><head><style>
      body { margin: 0; font-size: 14px; line-height: 21px; }
      .icon-wrap { display: inline-block; width: 50px; }
      .sprite { display: inline-block; vertical-align: middle; width: 47px; height: 47px; background: #112233; }
      .text-mid { display: inline-block; vertical-align: middle; width: 60px; height: 60px; background: #223344; }
      .row2-top { display: inline-block; vertical-align: top; width: 20px; height: 10px; background: #334455; }
      .row2-bot { display: inline-block; vertical-align: bottom; width: 20px; height: 10px; background: #445566; }
      .row2-tall { display: inline-block; vertical-align: baseline; width: 20px; height: 40px; background: #556677; }
      .row3-small { display: inline-block; vertical-align: baseline; width: 20px; height: 12px; background: #667788; }
    </style></head><body>
      <div><div class="icon-wrap"><div class="sprite"></div></div><div class="text-mid"></div></div>
      <div><div class="row2-top"></div><div class="row2-bot"></div><div class="row2-tall"></div></div>
      <div><div class="row3-small"></div><span style="font-size:40px;line-height:48px">Big</span></div>
    </body></html>"""
    with tempfile.NamedTemporaryFile("w", suffix=".html", delete=False) as tf:
        tf.write(html)
        p = Path(tf.name)
    try:
        sc = json.loads(run(["--scene", str(p), "--width", "300"]).stdout)
        rects = {r["color"]: r for r in sc["items"] if r["kind"] == "rect"}
        sprite = rects[0xFF112233]
        text_mid = rects[0xFF223344]
        # Row 1: .icon-wrap baseline is its middle-aligned 47px child (23.5 + 3.5 = 27.0);
        # .text-mid (60px, middle) extends 30 + 3.5 = 33.5 above baseline, pushing .sprite down +6px.
        assert text_mid["y"] == 0, f"tall middle box should sit at row top (y=0): {text_mid}"
        assert 5 <= sprite["y"] <= 8, f"baseline-aligned icon-wrap should shift down ~6.5px beside 60px middle sibling: {sprite}"
        # Row 2: top stays at row top (60), bottom aligns to row bottom (100 - 10 = 90) even though tall comes AFTER bottom.
        r2_top = rects[0xFF334455]
        r2_bot = rects[0xFF445566]
        r2_tall = rects[0xFF556677]
        assert r2_top["y"] == r2_tall["y"], f"vertical-align:top should stay at line top: {r2_top} vs {r2_tall}"
        assert r2_bot["y"] + r2_bot["h"] >= r2_tall["y"] + r2_tall["h"], f"vertical-align:bottom should align to line bottom: {r2_bot} vs {r2_tall}"
        # Row 3: 12px inline-block before 40px text shifts down to share the taller baseline.
        r3_small = rects[0xFF667788]
        big_txt = next(t for t in sc["items"] if t["kind"] == "text" and t["text"] == "Big")
        assert r3_small["y"] > big_txt["y"] + 10, f"small inline-block before tall text should shift down to baseline: {r3_small} vs {big_txt}"
        print("[PASS] J16: CSS 2.1 §10.8.1 vertical-align (middle/top/bottom/baseline + inline-block baseline)")
    finally:
        p.unlink(missing_ok=True)


# CSS Variables §2: custom properties inherit/cascade per element and resolve recursively.
def test_scoped_css_vars():
    html = """<!doctype html><html><head><style>
      :root { --color: #ff0000; --alias: var(--color); }
      @media (prefers-color-scheme: dark) { :root { --color: #000000; } }
      .container { --color: #0000ff; }
      p { color: var(--alias); }
    </style></head><body>
      <p>Outside</p>
      <div class="container"><p>Inside</p></div>
      <p style="color: blue ! IMPORTANT; color: red">Priority</p>
      <p style="--color: blue ! important; --color: red">Variable</p>
      <p style="--color: initial; color: var(--color, blue)">Reset</p>
      <p style="--color: inherit; color: var(--color, blue)">Inherited</p>
      <p style="--color: unset; color: var(--color, blue)">Unset</p>
      <p style="color: blue; color: red !importantExtra">Suffix</p>
    </body></html>"""
    with tempfile.NamedTemporaryFile("w", suffix=".html", delete=False) as tf:
        tf.write(html)
        p = Path(tf.name)
    try:
        sc = json.loads(run(["--scene", str(p), "--width", "300"]).stdout)
        texts = {t["text"]: t["color"] for t in sc["items"] if t["kind"] == "text"}
        assert texts["Outside"] == 0xFFFF0000, f"expected :root red outside container, got {texts}"
        assert texts["Inside"] == 0xFF0000FF, f"expected scoped blue inside .container, got {texts}"
        assert texts["Reset"] == 0xFF0000FF, texts
        assert texts["Inherited"] == texts["Unset"] == 0xFFFF0000, texts
        for label in ("Priority", "Variable", "Suffix"):
            assert texts[label] == 0xFF0000FF, f"incorrect !important parsing: {texts}"
        print("[PASS] J17: CSS Variables §2 per-element cascade, inheritance, and recursive var()")
    finally:
        p.unlink(missing_ok=True)


def main() -> int:
    if not CLI.exists():
        print(f"error: {CLI} not found; run `make` first", file=sys.stderr)
        return 1
    test_welcome_semantic()
    test_demos_page()
    test_welcome_scene_and_layout()
    test_css_specificity_and_entities()
    test_generated_content_regressions()
    test_supports_condition_grammar()
    test_nth_child_of_selector()
    test_currentcolor_used_value()
    test_malformed_html_and_cli_errors()
    test_headless_ppm_render()
    test_color_declarations()
    test_background_shorthand_color()
    test_bench_and_style_sharing()
    test_canvas_background_propagation()
    test_ua_defaults_and_overrides()
    test_html_tree_construction_and_cern()
    test_nowrap_style_runs()
    test_normal_flow_layout()
    test_images_pipeline()
    test_tables_and_flexbox()
    test_table_span_columns()
    test_table_combined_spans()
    test_security_boundaries_and_hostile_input()
    test_text_indent_and_overflow_clip()
    test_button_outline_zindex_trim_body()
    test_line_box_vertical_align()
    test_scoped_css_vars()
    print("ALL ENGINE JUDGES PASSED")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
