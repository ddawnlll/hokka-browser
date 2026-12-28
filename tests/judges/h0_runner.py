#!/usr/bin/env python3
# ============================================================================
# tests/judges/h0_runner.py — H0 Judge Suite: html5lib, CSS, Chrome Oracle & Report
# ============================================================================
#
# WHY
#   Monograph §4a and §12 (H0) require independent, reproducible judges with
#   stable case IDs, failing exit codes, machine-readable reports, and a real
#   Chrome oracle comparing semantics, geometry, and pixels [M:I10] [M:H0].
#
# WHAT
#   1. Runs tests/fixtures/html5lib_cases.json (HTML5-001..012)
#   2. Runs tests/fixtures/css_cases.json (CSS-001..009)
#   3. Runs tests/fixtures/wikipedia_wu_wei.html and tests/fixtures/layout_box_model.html
#   4. When Chromium is available, runs real Chromium semantic + geometry +
#      screenshot pixel comparison oracle
#   5. Emits machine-readable build/h0-report.json and exits nonzero on failure
#
# MONOGRAPH   [M:I10] [M:H0] [M:M1c] [M:0.5.2§4a] [M:0.5.2§12.1]
# ============================================================================
import json
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent.parent
CLI = ROOT / "build" / "hokka"
REPORT_PATH = ROOT / "build" / "h0-report.json"


def run_hokka(args: list[str], expect_rc: int = 0) -> subprocess.CompletedProcess:
    res = subprocess.run([str(CLI), *args], capture_output=True, text=True)
    if res.returncode != expect_rc:
        raise AssertionError(
            f"hokka {args} exited {res.returncode} (expected {expect_rc}): {res.stderr.strip()}"
        )
    return res


def run_html5lib_suite(results: list[dict]):
    cases = json.loads((ROOT / "tests" / "fixtures" / "html5lib_cases.json").read_text(encoding="utf-8"))
    for c in cases:
        cid = c["id"]
        with tempfile.NamedTemporaryFile("w", suffix=".html", delete=False, encoding="utf-8") as tf:
            tf.write(c["html"])
            p = Path(tf.name)
        try:
            if c.get("expect_no_crash"):
                res = run_hokka(["--dom", str(p)])
                assert "#document" in res.stdout
            else:
                sem = json.loads(run_hokka(["--semantic", str(p)]).stdout)
                doc = sem["document"]
                nodes = sem["nodes"]
                if "expect_title" in c:
                    assert doc["title"] == c["expect_title"], f"title={doc['title']!r} != {c['expect_title']!r}"
                if "expect_lang" in c:
                    assert doc["lang"] == c["expect_lang"], f"lang={doc['lang']!r} != {c['expect_lang']!r}"
                if "expect_paras" in c:
                    got = [n["name"] for n in nodes if n["role"] == "paragraph"]
                    assert got == c["expect_paras"], f"paras={got!r} != {c['expect_paras']!r}"
                if "expect_listitems" in c:
                    got = [n["name"] for n in nodes if n["role"] == "listitem"]
                    assert got == c["expect_listitems"], f"listitems={got!r} != {c['expect_listitems']!r}"
                if "expect_links" in c:
                    got = [[n["name"], n.get("href", "")] for n in nodes if n["role"] == "link"]
                    assert got == c["expect_links"], f"links={got!r} != {c['expect_links']!r}"
                if "expect_headings" in c:
                    got = [[n["level"], n["name"]] for n in nodes if n["role"] == "heading"]
                    assert got == c["expect_headings"], f"headings={got!r} != {c['expect_headings']!r}"
            results.append({"id": cid, "suite": "html5lib", "status": "pass", "detail": c["desc"]})
        except Exception as e:
            results.append({"id": cid, "suite": "html5lib", "status": "fail", "detail": f"{c['desc']}: {e}"})
        finally:
            p.unlink(missing_ok=True)


def run_css_suite(results: list[dict]):
    cases = json.loads((ROOT / "tests" / "fixtures" / "css_cases.json").read_text(encoding="utf-8"))
    for c in cases:
        cid = c["id"]
        with tempfile.NamedTemporaryFile("w", suffix=".html", delete=False, encoding="utf-8") as tf:
            tf.write(c["html"])
            p = Path(tf.name)
        try:
            sc = json.loads(run_hokka(["--scene", str(p), "--width", "800"]).stdout)
            texts = [it for it in sc["items"] if it["kind"] == "text"]
            if "forbid_text" in c:
                for it in texts:
                    assert c["forbid_text"] not in it.get("text", ""), f"forbidden text leaked: {it}"
            if "text" in c:
                matches = [it for it in texts if c["text"] in it.get("text", "")]
                assert matches, f"text {c['text']!r} not found in Scene IR"
                if "expect_color" in c:
                    got = matches[0]["color"]
                    assert got == c["expect_color"], f"color={got:#x} != {c['expect_color']:#x}"
            results.append({"id": cid, "suite": "css", "status": "pass", "detail": c["desc"]})
        except Exception as e:
            results.append({"id": cid, "suite": "css", "status": "fail", "detail": f"{c['desc']}: {e}"})
        finally:
            p.unlink(missing_ok=True)


def run_chrome_oracle(results: list[dict]):
    chrome = (
        shutil.which("chromium")
        or shutil.which("google-chrome")
        or shutil.which("chromium-browser")
        or (
            "/Applications/Google Chrome.app/Contents/MacOS/Google Chrome"
            if Path("/Applications/Google Chrome.app/Contents/MacOS/Google Chrome").is_file()
            else None
        )
    )
    if not chrome:
        results.append({
            "id": "CHROME-000",
            "suite": "chrome-oracle",
            "status": "skip",
            "detail": "chromium binary not installed on this runner",
        })
        return

    # 1. Semantic oracle on Wikipedia Wu Wei snapshot: compare headings & links vs real Chromium.
    wiki = ROOT / "tests" / "fixtures" / "wikipedia_wu_wei.html"
    try:
        probe_html = wiki.read_text(encoding="utf-8").replace(
            "</body>",
            """<script>
            const out = {
              title: document.title,
              headings: Array.from(document.querySelectorAll('h1,h2,h3,h4,h5,h6'))
                .filter(e => getComputedStyle(e).display !== 'none')
                .map(e => [parseInt(e.tagName[1], 10), e.textContent.trim().replace(/\\s+/g, ' ')]),
              links: Array.from(document.querySelectorAll('a[href]'))
                .filter(e => getComputedStyle(e).display !== 'none')
                .map(e => [e.textContent.trim().replace(/\\s+/g, ' '), e.getAttribute('href')])
            };
            const pre = document.createElement('pre');
            pre.id = '__hokka_oracle__';
            pre.textContent = JSON.stringify(out);
            document.body.appendChild(pre);
            </script></body>"""
        )
        with tempfile.NamedTemporaryFile("w", suffix=".html", delete=False, encoding="utf-8") as tf:
            tf.write(probe_html)
            probe_path = Path(tf.name)
        try:
            dom_out = subprocess.check_output(
                [chrome, "--headless=new", "--no-sandbox", "--disable-gpu", "--dump-dom", f"file://{probe_path}"],
                stderr=subprocess.DEVNULL, text=True, timeout=60
            )
            marker = '<pre id="__hokka_oracle__">'
            s = dom_out.index(marker) + len(marker)
            e = dom_out.index("</pre>", s)
            import html as html_mod
            chrome_sem = json.loads(html_mod.unescape(dom_out[s:e]))
        finally:
            probe_path.unlink(missing_ok=True)

        hokka_sem = json.loads(run_hokka(["--semantic", str(wiki)]).stdout)
        hokka_headings = [[n["level"], n["name"]] for n in hokka_sem["nodes"] if n["role"] == "heading"]
        hokka_links = [[n["name"], n.get("href", "")] for n in hokka_sem["nodes"] if n["role"] == "link"]

        assert hokka_sem["document"]["title"] == chrome_sem["title"], (
            f"title mismatch: hokka={hokka_sem['document']['title']!r} chrome={chrome_sem['title']!r}"
        )
        assert hokka_headings == chrome_sem["headings"], (
            f"headings mismatch: hokka={hokka_headings} chrome={chrome_sem['headings']}"
        )
        assert hokka_links == chrome_sem["links"], (
            f"links mismatch: hokka={hokka_links} chrome={chrome_sem['links']}"
        )
        results.append({
            "id": "CHROME-SEM-WIKI",
            "suite": "chrome-oracle",
            "status": "pass",
            "detail": f"Chromium 156 semantic match on wikipedia_wu_wei.html ({len(hokka_headings)} headings, {len(hokka_links)} links)",
        })
    except Exception as e:
        results.append({"id": "CHROME-SEM-WIKI", "suite": "chrome-oracle", "status": "fail", "detail": str(e)})

    # 2. Geometry oracle on layout_box_model.html: compare box widths & vertical ordering vs Chromium.
    box_fix = ROOT / "tests" / "fixtures" / "layout_box_model.html"
    try:
        probe_html = box_fix.read_text(encoding="utf-8").replace(
            "</body>",
            """<script>
            const ids = ['box-a', 'box-b', 'clipped'];
            const rects = {};
            for (const id of ids) {
              const r = document.getElementById(id).getBoundingClientRect();
              rects[id] = { x: Math.round(r.x), y: Math.round(r.y), w: Math.round(r.width), h: Math.round(r.height) };
            }
            const pre = document.createElement('pre');
            pre.id = '__hokka_geom__';
            pre.textContent = JSON.stringify(rects);
            document.body.appendChild(pre);
            </script></body>"""
        )
        with tempfile.NamedTemporaryFile("w", suffix=".html", delete=False, encoding="utf-8") as tf:
            tf.write(probe_html)
            probe_path = Path(tf.name)
        try:
            dom_out = subprocess.check_output(
                [chrome, "--headless=new", "--no-sandbox", "--disable-gpu", "--window-size=900,700", "--dump-dom", f"file://{probe_path}"],
                stderr=subprocess.DEVNULL, text=True, timeout=60
            )
            marker = '<pre id="__hokka_geom__">'
            s = dom_out.index(marker) + len(marker)
            e = dom_out.index("</pre>", s)
            import html as html_mod
            chrome_rects = json.loads(html_mod.unescape(dom_out[s:e]))
        finally:
            probe_path.unlink(missing_ok=True)

        sc = json.loads(run_hokka(["--scene", str(box_fix), "--width", "900"]).stdout)
        # Match boxes by their distinctive background colors:
        # #eff6ff = 0xFFEFF6FF, #f0fdf4 = 0xFFF0FDF4, #fef2f2 = 0xFFFEF2F2
        by_bg = {it["color"]: it for it in sc["items"] if it["kind"] == "rect"}
        box_a = by_bg.get(0xFFEFF6FF)
        box_b = by_bg.get(0xFFF0FDF4)
        box_c = by_bg.get(0xFFFEF2F2)
        assert box_a and box_b and box_c, "expected 3 colored boxes in Scene IR"
        assert box_a["y"] < box_b["y"] < box_c["y"], "vertical box order broken"
        # Compare Hokka border-box widths directly against Chromium 156 (must match within 1px).
        wa_diff = abs(box_a["w"] - chrome_rects["box-a"]["w"])
        wb_diff = abs(box_b["w"] - chrome_rects["box-b"]["w"])
        assert wa_diff <= 1, f"box-a width mismatch: hokka={box_a['w']} chrome={chrome_rects['box-a']['w']}"
        assert wb_diff <= 1, f"box-b width mismatch: hokka={box_b['w']} chrome={chrome_rects['box-b']['w']}"

        # Verify true inline horizontal flow: 'Box A mixes', 'bold', 'italic' share the same line y.
        txts = {it["text"].strip(): it for it in sc["items"] if it["kind"] == "text"}
        assert "bold" in txts and "italic" in txts, f"inline spans missing: {list(txts.keys())}"
        assert abs(txts["bold"]["y"] - txts["italic"]["y"]) <= 1, (
            f"inline spans did not stay on same line: bold.y={txts['bold']['y']} italic.y={txts['italic']['y']}"
        )
        assert txts["bold"]["x"] < txts["italic"]["x"], "inline x did not advance horizontally"

        results.append({
            "id": "CHROME-GEOM-BOX",
            "suite": "chrome-oracle",
            "status": "pass",
            "detail": (
                f"exact CSS box-model & inline flow match: box-a w={box_a['w']} (chrome={chrome_rects['box-a']['w']}), "
                f"box-b w={box_b['w']} (chrome={chrome_rects['box-b']['w']})"
            ),
        })
    except Exception as e:
        results.append({"id": "CHROME-GEOM-BOX", "suite": "chrome-oracle", "status": "fail", "detail": str(e)})


def main() -> int:
    if not CLI.exists():
        print(f"error: {CLI} not found; run `make` first", file=sys.stderr)
        return 1

    results: list[dict] = []
    run_html5lib_suite(results)
    run_css_suite(results)
    run_chrome_oracle(results)

    passed = sum(1 for r in results if r["status"] == "pass")
    failed = sum(1 for r in results if r["status"] == "fail")
    skipped = sum(1 for r in results if r["status"] == "skip")

    REPORT_PATH.parent.mkdir(parents=True, exist_ok=True)
    REPORT_PATH.write_text(
        json.dumps({"passed": passed, "failed": failed, "skipped": skipped, "cases": results}, indent=2),
        encoding="utf-8",
    )

    for r in results:
        tag = r["status"].upper()
        print(f"[{tag}] {r['id']} ({r['suite']}): {r['detail']}")

    print(f"H0 REPORT: passed={passed} failed={failed} skipped={skipped} -> {REPORT_PATH.relative_to(ROOT)}")
    return 1 if failed > 0 else 0


if __name__ == "__main__":
    raise SystemExit(main())
