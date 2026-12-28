#!/usr/bin/env python3
# ============================================================================
# tests/judges/m3_live_dom_judge.py — M3 Integrated V8 Live DOM, WASM & Flexbox Judge
# ============================================================================
#
# WHY
#   Verifies that real V8 is integrated directly into the main Hokka binary
#   (`build/hokka --js`), exercising DOM wrapper identity, live mutation,
#   CSSOM, detached-node lifetime, EventTarget dispatch via Goose Y8,
#   Promise/microtask/setTimeout ordering, WebAssembly execution, watchdog
#   termination, and CSS Flexbox layout [M:M3] [M:Y8] [M:I10].
#
# MONOGRAPH   [M:M3] [M:Y8] [M:HANDLE] [M:I10] [M:0.5.2§9.2]
# ============================================================================
import json
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent.parent
CLI = ROOT / "build" / "hokka"


def run_js_html(html: str, mode: str = "--scene", expect_rc: int = 0) -> subprocess.CompletedProcess:
    with tempfile.NamedTemporaryFile("w", suffix=".html", delete=False, encoding="utf-8") as tf:
        tf.write(html)
        p = Path(tf.name)
    try:
        res = subprocess.run([str(CLI), mode, str(p), "--js", "--width", "800"],
                             capture_output=True, text=True)
        if res.returncode != expect_rc:
            raise AssertionError(
                f"hokka {mode} --js exited {res.returncode} (expected {expect_rc})\n"
                f"stderr: {res.stderr}\nstdout: {res.stdout[:300]}"
            )
        return res
    finally:
        p.unlink(missing_ok=True)


def test_wrapper_identity_mutation_cssom_and_detached():
    html = """<!doctype html><html lang="en"><head><title>M3 Live</title></head><body>
    <p id="msg">Initial</p>
    <p id="det">DetachedOriginal</p>
    <script>
      // 1. Wrapper identity: same Goose generational handle -> same JS object
      const a = document.getElementById('msg');
      const b = document.querySelector('#msg');
      if (a !== b) throw new Error('wrapper identity failed');
      if (a.tagName !== 'P') throw new Error('bad tagName: ' + a.tagName);

      // 2. Live textContent + CSSOM style mutation
      a.textContent = 'MutatedByV8';
      a.style.color = '#00aa00';

      // 3. Detached node stays alive, mutates, and re-inserts cleanly
      const d = document.getElementById('det');
      d.remove();
      d.textContent = 'ReinsertedDetached';
      document.body.appendChild(d);

      // 4. createElement + appendChild
      const created = document.createElement('p');
      // Sequential additions extend the tail. Interleaving another node
      // forces relocation without changing either node's attributes.
      created.setAttribute('data-first', 'one');
      created.setAttribute('data-second', 'two');
      d.setAttribute('data-other', 'other');
      created.setAttribute('data-third', 'three');
      created.setAttribute('data-fourth', 'four');
      created.setAttribute('data-second', 'updated');
      if (created.getAttribute('data-first') !== 'one' ||
          created.getAttribute('data-second') !== 'updated' ||
          created.getAttribute('data-third') !== 'three' ||
          created.getAttribute('data-fourth') !== 'four' ||
          d.getAttribute('data-other') !== 'other')
        throw new Error('attribute range ownership failed');
      created.textContent = 'CreatedElement';
      document.body.appendChild(created);
    </script></body></html>"""
    sc = json.loads(run_js_html(html, "--scene").stdout)
    by_txt = {it["text"]: it for it in sc["items"] if it["kind"] == "text"}
    assert "MutatedByV8" in by_txt, f"DOM text mutation missing: {list(by_txt)}"
    assert by_txt["MutatedByV8"]["color"] == 0xFF00AA00, "CSSOM style.color did not invalidate layout"
    assert "ReinsertedDetached" in by_txt, "detached node re-insertion failed"
    assert "CreatedElement" in by_txt, "createElement + appendChild failed"
    print("[PASS] M3-1: DOM wrapper identity, live mutation, CSSOM invalidation, detached lifetime, createElement")


def test_events_promises_timers_and_wasm():
    # Minimal valid WebAssembly module exporting add(i32, i32) -> i32
    html = """<!doctype html><html><body>
    <button id="btn">Click</button>
    <p id="log"></p>
    <p id="iv-out"></p>
    <p id="wasm-out"></p>
    <script>
      const order = [];
      const btn = document.getElementById('btn');
      btn.addEventListener('click', (ev) => { order.push('ev:' + ev.type); });
      btn.dispatchEvent(new Event('click'));

      let ivCount = 0;
      const iv = setInterval(() => {
        ivCount += 1;
        if (ivCount === 2) clearInterval(iv);
      }, 1);
      setTimeout(() => {
        document.getElementById('iv-out').textContent = 'iv=' + ivCount;
      }, 40);

      setTimeout(() => {
        order.push('timer');
        document.getElementById('log').textContent = order.join(',');
      }, 0);
      queueMicrotask(() => order.push('micro'));
      Promise.resolve().then(() => order.push('promise'));
      order.push('sync');

      // Real WebAssembly module: (func (export "add") (param i32 i32) (result i32) local.get 0 local.get 1 i32.add)
      const wasmBytes = new Uint8Array([
        0x00,0x61,0x73,0x6d, 0x01,0x00,0x00,0x00,
        0x01,0x07,0x01,0x60,0x02,0x7f,0x7f,0x01,0x7f,
        0x03,0x02,0x01,0x00,
        0x07,0x07,0x01,0x03,0x61,0x64,0x64,0x00,0x00,
        0x0a,0x09,0x01,0x07,0x00,0x20,0x00,0x20,0x01,0x6a,0x0b
      ]);
      const mod = new WebAssembly.Module(wasmBytes);
      const inst = new WebAssembly.Instance(mod);
      document.getElementById('wasm-out').textContent = 'wasm=' + inst.exports.add(19, 23);
    </script></body></html>"""
    sem = json.loads(run_js_html(html, "--semantic").stdout)
    paras = [n["name"] for n in sem["nodes"] if n["role"] == "paragraph"]
    assert "ev:click,sync,micro,promise,timer" in paras, f"unexpected event/microtask/timer order: {paras}"
    assert "iv=2" in paras, f"clearInterval failed to stop interval: {paras}"
    assert "wasm=42" in paras, f"WebAssembly execution failed: {paras}"
    print("[PASS] M3-2: EventTarget Y8 dispatch, sync->microtask->Promise->setTimeout ordering, and real V8 WebAssembly")


def test_watchdog_termination():
    html = "<!doctype html><html><body><script>while (true) {}</script></body></html>"
    res = run_js_html(html, "--semantic", expect_rc=3)
    assert "terminated" in res.stderr.lower(), f"expected timeout termination message: {res.stderr}"
    print("[PASS] M3-3: Watchdog TerminateExecution safely interrupted runaway document <script>")


def test_innerhtml_processing_instruction_roundtrip():
    html = """<!doctype html><html><body><div id="host"></div><script>
      const host = document.getElementById('host');
      host.innerHTML = '<?xml-stylesheet href="a.css"?><?pi  data ?>text';
      const kids = Array.from(host.childNodes);
      if (kids.length !== 3) throw new Error('child count: ' + kids.length);
      if (kids[0].nodeType !== 8 || kids[0].data !== '?xml-stylesheet href="a.css"?')
        throw new Error('reserved target should be a bogus comment: ' + kids[0].nodeType + ' ' + kids[0].data);
      if (kids[1].nodeType !== 7 || kids[1].target !== 'pi' || kids[1].data !== 'data')
        throw new Error('PI parse: ' + JSON.stringify([kids[1].nodeType, kids[1].target, kids[1].data]));
      const out = host.innerHTML;
      const expected = '<!--?xml-stylesheet href="a.css"?--><?pi data?>text';
      if (out !== expected) throw new Error('round trip: ' + out);
      host.innerHTML = out;
      if (host.innerHTML !== expected) throw new Error('second round trip: ' + host.innerHTML);
    </script></body></html>"""
    run_js_html(html, "--scene")
    print("[PASS] M3-9: innerHTML processing instructions round-trip")


def test_flexbox_row_layout():
    html = """<!doctype html><html><head><style>
      .row { display: flex; gap: 20px; width: 620px; }
      .col { flex: 1; background-color: #dbeafe; padding: 10px; }
    </style></head><body>
      <div class="row">
        <div class="col"><p>ColLeft</p></div>
        <div class="col"><p>ColRight</p></div>
      </div>
    </body></html>"""
    sc = json.loads(run_js_html(html, "--scene").stdout)
    by_txt = {it["text"]: it for it in sc["items"] if it["kind"] == "text"}
    left = by_txt["ColLeft"]
    right = by_txt["ColRight"]
    assert abs(left["y"] - right["y"]) <= 1, f"flex row items not aligned: left.y={left['y']} right.y={right['y']}"
    assert right["x"] >= left["x"] + 250, f"flex row items did not lay out side-by-side: left.x={left['x']} right.x={right['x']}"
    print(f"[PASS] M3-4: CSS Flexbox row layout verified (ColLeft x={left['x']} y={left['y']}, ColRight x={right['x']} y={right['y']})")


def test_es_modules_and_fetch_cors():
    import http.server
    import threading

    # Two local HTTP servers on distinct ports to test same-origin vs cross-origin CORS.
    class MainHandler(http.server.BaseHTTPRequestHandler):
        def log_message(self, *args): pass
        def do_GET(self):
            if self.path == "/index.html":
                body = b"""<!doctype html><html><body>
                  <h1 id="out">init</h1>
                  <script type="module">
                    import { sumCycle, hits } from './a.mjs';
                    import { hits as hits2 } from './counter.mjs';
                    const out = document.getElementById('out');
                    out.textContent = 'mod:' + sumCycle() + ':' + hits + ':' + hits2;
                  </script>
                </body></html>"""
                self.send_response(200)
                self.send_header("Content-Type", "text/html")
                self.end_headers()
                self.wfile.write(body)
            elif self.path == "/a.mjs":
                body = b"import { bVal, sumCycle } from './b.mjs'; import { hits } from './counter.mjs'; export const aVal = 19; export { sumCycle, hits };"
                self.send_response(200)
                self.send_header("Content-Type", "text/javascript")
                self.end_headers()
                self.wfile.write(body)
            elif self.path == "/b.mjs":
                body = b"import { aVal } from './a.mjs'; export const bVal = 23; export function sumCycle() { return aVal + bVal; }"
                self.send_response(200)
                self.send_header("Content-Type", "application/javascript")
                self.end_headers()
                self.wfile.write(body)
            elif self.path == "/counter.mjs":
                body = b"globalThis.__c = (globalThis.__c || 0) + 1; export const hits = globalThis.__c;"
                self.send_response(200)
                self.send_header("Content-Type", "text/javascript")
                self.end_headers()
                self.wfile.write(body)
            elif self.path == "/bad_mime.html":
                body = b"""<!doctype html><html><body><script type="module">import './bad.txt';</script></body></html>"""
                self.send_response(200)
                self.send_header("Content-Type", "text/html")
                self.end_headers()
                self.wfile.write(body)
            elif self.path == "/bad.txt":
                self.send_response(200)
                self.send_header("Content-Type", "text/plain")
                self.end_headers()
                self.wfile.write(b"export const x = 1;")
            elif self.path == "/redir":
                self.send_response(302)
                self.send_header("Location", "/api/echo")
                self.end_headers()
            elif self.path.startswith("/fetch_test.html"):
                cors_port = self.server.cors_port
                body = f"""<!doctype html><html><body>
                  <h1 id="res">pending</h1>
                  <script>
                    (async () => {{
                      const out = [];
                      // 1. Same-origin POST + custom header + JSON response
                      const r1 = await fetch('/api/echo', {{
                        method: 'POST',
                        headers: {{ 'X-Hokka': 'v060' }},
                        body: 'ping'
                      }});
                      const j1 = await r1.json();
                      out.push('post=' + j1.method + ':' + j1.hdr + ':' + j1.body);

                      // 2. Pre-aborted AbortSignal rejects with AbortError
                      const ac = new AbortController();
                      ac.abort();
                      try {{
                        await fetch('/api/echo', {{ signal: ac.signal }});
                        out.push('abort=FAIL');
                      }} catch (e) {{
                        out.push('abort=' + e.name);
                      }}

                      // 3. redirect: 'error' rejects on 302
                      try {{
                        await fetch('/redir', {{ redirect: 'error' }});
                        out.push('redir=FAIL');
                      }} catch (e) {{
                        out.push('redir=rejected');
                      }}

                      // 4. Cross-origin without ACAO blocked; with ACAO allowed
                      try {{
                        await fetch('http://127.0.0.1:{cors_port}/no-cors');
                        out.push('nocors=FAIL');
                      }} catch (e) {{
                        out.push('nocors=blocked');
                      }}
                      const r2 = await fetch('http://127.0.0.1:{cors_port}/ok-cors');
                      out.push('cors=' + (await r2.text()));

                      document.getElementById('res').textContent = out.join('|');
                    }})();
                  </script>
                </body></html>""".encode("utf-8")
                self.send_response(200)
                self.send_header("Content-Type", "text/html")
                self.end_headers()
                self.wfile.write(body)
            else:
                self.send_response(404)
                self.end_headers()

        def do_POST(self):
            ln = int(self.headers.get("Content-Length", "0"))
            data = self.rfile.read(ln).decode("utf-8", "replace")
            payload = json.dumps({
                "method": "POST",
                "hdr": self.headers.get("X-Hokka", ""),
                "body": data,
            }).encode("utf-8")
            self.send_response(200)
            self.send_header("Content-Type", "application/json")
            self.end_headers()
            self.wfile.write(payload)

    class CorsHandler(http.server.BaseHTTPRequestHandler):
        def log_message(self, *args): pass
        def do_GET(self):
            if self.path == "/ok-cors":
                self.send_response(200)
                self.send_header("Content-Type", "text/plain")
                self.send_header("Access-Control-Allow-Origin", "*")
                self.end_headers()
                self.wfile.write(b"allowed")
            else:
                self.send_response(200)
                self.send_header("Content-Type", "text/plain")
                self.end_headers()
                self.wfile.write(b"secret")

    cors_srv = http.server.HTTPServer(("127.0.0.1", 0), CorsHandler)
    main_srv = http.server.HTTPServer(("127.0.0.1", 0), MainHandler)
    main_srv.cors_port = cors_srv.server_port
    t1 = threading.Thread(target=cors_srv.serve_forever, daemon=True)
    t2 = threading.Thread(target=main_srv.serve_forever, daemon=True)
    t1.start()
    t2.start()
    try:
        base = f"http://127.0.0.1:{main_srv.server_port}"
        # M3-5a: Cyclic ES modules + module identity (counter.mjs evaluated once)
        r = subprocess.run([str(CLI), "--semantic", f"{base}/index.html", "--js"],
                           capture_output=True, text=True, check=True)
        sem = json.loads(r.stdout)
        h1 = next(n["name"] for n in sem["nodes"] if n["role"] == "heading")
        assert h1 == "mod:42:1:1", f"ES module mismatch: {h1}"

        # M3-5b: Non-JS MIME type rejected
        r_bad = subprocess.run([str(CLI), "--semantic", f"{base}/bad_mime.html", "--js"],
                               capture_output=True, text=True)
        assert r_bad.returncode != 0, "expected non-JS MIME module to fail"
        print("[PASS] M3-5: ES Modules (cyclic graph, identity=1, MIME check enforced)")

        # M3-6: Fetch POST/JSON + AbortSignal + redirect=error + CORS enforcement
        rf = subprocess.run([str(CLI), "--semantic", f"{base}/fetch_test.html", "--js"],
                            capture_output=True, text=True, check=True)
        fsem = json.loads(rf.stdout)
        fh1 = next(n["name"] for n in fsem["nodes"] if n["role"] == "heading")
        expected = "post=POST:v060:ping|abort=AbortError|redir=rejected|nocors=blocked|cors=allowed"
        assert fh1 == expected, f"Fetch mismatch:\n  got:  {fh1}\n  want: {expected}"
        print("[PASS] M3-6: Fetch API (POST/headers/JSON, AbortSignal, redirect=error, CORS)")
    finally:
        main_srv.shutdown()
        cors_srv.shutdown()


def test_mutation_observer_cssom_and_raf():
    html = """<!doctype html><html><head><style>
      #box { width: 200px; height: 80px; color: #ff0000; background-color: #00ff00; overflow: hidden; }
    </style></head><body>
      <div id="box" class="a b">hello</div>
      <h1 id="out">init</h1>
      <script>
        const box = document.getElementById('box');
        const out = document.getElementById('out');
        const log = [];

        const mo = new MutationObserver((recs) => {
          for (const r of recs) {
            log.push(r.type + ':' + (r.attributeName || r.addedNodes.length));
          }
          mo.disconnect();
        });
        mo.observe(box, { childList: true, attributes: true, attributeOldValue: true });

        box.classList.add('c');
        box.classList.remove('a');
        const hasB = box.classList.contains('b');
        const toggled = box.classList.toggle('d');
        const sp = document.createElement('span');
        sp.textContent = 'kid';
        box.appendChild(sp);

        box.focus();
        const focused = (document.activeElement === box);
        const rect = box.getBoundingClientRect();
        const cs = getComputedStyle(box);

        requestAnimationFrame(() => {
          out.textContent = [
            'cls=' + box.className + ':' + hasB + ':' + toggled,
            'mo=' + log.join(','),
            'focus=' + focused,
            'rect=' + rect.width + 'x' + rect.height,
            'cs=' + cs.display + ':' + cs.overflow
          ].join('|');
        });
      </script>
    </body></html>"""
    sem = json.loads(run_js_html(html, "--semantic").stdout)
    h1 = next(n["name"] for n in sem["nodes"] if n["role"] == "heading")
    assert "cls=b c d:true:true" in h1, f"classList mismatch: {h1}"
    assert "mo=attributes:class,attributes:class,attributes:class,childList:1" in h1, f"MutationObserver mismatch: {h1}"
    assert "focus=true" in h1, f"focus/activeElement mismatch: {h1}"
    assert "rect=200x80" in h1, f"getBoundingClientRect mismatch: {h1}"
    assert "cs=block:hidden" in h1, f"getComputedStyle mismatch: {h1}"
    print(f"[PASS] M3-7: MutationObserver, classList, focus/activeElement, getBoundingClientRect, getComputedStyle, rAF")


def test_html_forms_and_password_protection():
    """M3-8: HTML Forms (text, password protection, checkbox, radio, select, textarea, FormData, submit/reset)."""
    html = """<!doctype html><html><body>
      <form id="f" action="https://example.invalid/search" method="get">
        <label for="q">Query</label>
        <input id="q" name="q" type="text" value="init">
        <input id="pw" name="secret" type="password" value="SHOULD_NOT_LEAK">
        <input id="cb" name="agree" type="checkbox">
        <input id="r1" name="mode" type="radio" value="fast" checked>
        <input id="r2" name="mode" type="radio" value="deep">
        <select id="sel" name="lang">
          <option value="en">English</option>
          <option value="tr">Turkish</option>
        </select>
        <textarea id="bio" name="bio">hello</textarea>
        <input id="dis" name="ignored" value="nope" disabled>
        <button id="sub" type="submit">Go</button>
      </form>
      <h1 id="out">pending</h1>
      <script>
        const f = document.getElementById('f');
        const q = document.getElementById('q');
        const pw = document.getElementById('pw');
        const cb = document.getElementById('cb');
        const r1 = document.getElementById('r1');
        const r2 = document.getElementById('r2');
        const sel = document.getElementById('sel');
        const bio = document.getElementById('bio');
        let evLog = [];

        q.value = 'hokka';
        pw.value = 'TopSecretPass99';
        cb.addEventListener('change', () => evLog.push('cb:' + cb.checked));
        cb.click();
        r2.click();
        sel.value = 'tr';
        bio.value = 'wuwei';

        // Cancelable submit check
        let submitted = 0;
        f.addEventListener('submit', (e) => { submitted++; e.preventDefault(); });
        document.getElementById('sub').click();

        const fd = new FormData(f);
        const pairs = Array.from(fd.entries()).map(([k, v]) => k + '=' + v).join('&');

        // Reset restores defaults
        f.reset();
        const afterReset = q.value + ':' + cb.checked + ':' + r1.checked + ':' + r2.checked + ':' + sel.value;

        document.getElementById('out').textContent = [
          'ev=' + evLog.join(','),
          'sub=' + submitted,
          'fd=' + pairs,
          'pwAttr=' + pw.hasAttribute('value'),
          'rst=' + afterReset
        ].join('|');
      </script>
    </body></html>"""
    sem_raw = run_js_html(html, "--semantic").stdout
    # Password plaintext must NEVER appear anywhere in Semantic IR output unless explicitly written by test script.
    # Verify pw.hasAttribute('value') became false when pw.value was set.
    sem = json.loads(sem_raw)
    h1 = next(n["name"] for n in sem["nodes"] if n["role"] == "heading")
    assert "ev=cb:true" in h1, f"checkbox event mismatch: {h1}"
    assert "sub=1" in h1, f"submit event mismatch: {h1}"
    assert "fd=q=hokka&secret=TopSecretPass99&agree=on&mode=deep&lang=tr&bio=wuwei" in h1, f"FormData mismatch: {h1}"
    assert "pwAttr=false" in h1, f"password attribute was not scrubbed: {h1}"
    assert "rst=init:false:true:false:en" in h1, f"form.reset() mismatch: {h1}"
    print("[PASS] M3-8: HTML Forms (inputs, radio/checkbox, select, textarea, FormData, submit/reset, password scrub)")


def test_dom_parser_mime_and_url_errors():
    html = """<!doctype html><html><body><h1 id="out">NotRun</h1><script>
      const parser = new DOMParser();
      const markup = '<p>Parsed</p>';
      const rejected = [
        () => parser.parseFromString(markup),
        () => parser.parseFromString(markup, undefined),
        () => parser.parseFromString(markup, null),
        () => parser.parseFromString(markup, 'text/plain'),
        () => parser.parseFromString(markup, 'TEXT/HTML'),
        () => new URL('https://[invalid]'),
      ];
      const results = rejected.map(run => {
        try { run(); return 'no error'; }
        catch (error) { return error instanceof TypeError ? 'TypeError' : error.name; }
      });
      const parsed = parser.parseFromString(markup, 'text/html');
      results.push(parsed.contentType, parsed.body.textContent);
      document.getElementById('out').textContent = results.join('|');
    </script></body></html>"""
    sem = json.loads(run_js_html(html, "--semantic").stdout)
    heading = next(node["name"] for node in sem["nodes"] if node["role"] == "heading")
    expected = "|".join(["TypeError"] * 6 + ["text/html", "Parsed"])
    assert heading == expected, f"DOMParser/URL Web IDL mismatch: {heading}"
    print("[PASS] M3-9: DOMParser MIME validation and invalid URL TypeError")


def main() -> int:
    if not CLI.exists():
        print(f"error: {CLI} not found", file=sys.stderr)
        return 1
    test_wrapper_identity_mutation_cssom_and_detached()
    test_events_promises_timers_and_wasm()
    test_watchdog_termination()
    test_innerhtml_processing_instruction_roundtrip()
    test_flexbox_row_layout()
    test_es_modules_and_fetch_cors()
    test_mutation_observer_cssom_and_raf()
    test_html_forms_and_password_protection()
    test_dom_parser_mime_and_url_errors()
    print("ALL M3 INTEGRATED V8 + LIVE DOM + WASM + FLEXBOX + MODULES + FETCH + FORMS JUDGES PASSED")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
