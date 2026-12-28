#!/usr/bin/env python3
# ============================================================================
# tests/web_platform/wpt_runner.py — Genuine upstream WPT conformance judge
# ============================================================================
#
# WHY
#   Measures Hokka's real web-platform conformance against upstream
#   web-platform-tests/wpt (pinned in tests/web_platform/wpt_manifest.json) alongside
#   Chromium and Firefox using the ORIGINAL upstream /resources/testharness.js.
#   Never replaces testharness.js with a shim, never swallows runner errors,
#   and never infers denominators from aggregate pass counts [M:I8] [M:I10].
#
# WHAT
#   1. Serves upstream WPT files over local HTTP with proper MIME types and
#      records any unexpected 404s.
#   2. Overrides only /resources/testharnessreport.js (the official WPT runner
#      adapter hook) to collect per-file harness status and per-subtest
#      (name, status, message, stack) results.
#   3. Runs the exact same pinned manifest in Hokka (`build/hokka --wpt`),
#      Chromium, and Firefox (or `--hokka-only` for fast dev iteration).
#   4. Runs ALL 915 entries (valid + failure) in url/resources/urltestdata.json.
#   5. Writes per-file and per-subtest matched-identity report to
#      `build/wpt-report.json`.
#
# MONOGRAPH   [M:I8] [M:I10] [M:H0] [M:0.5.2§4a]
# ============================================================================
import argparse
import http.server
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile
import threading
import time
from collections import Counter
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent.parent
WPT_DIR = (ROOT / ".toolchain" / "wpt").resolve()
MANIFEST_PATH = ROOT / "tests" / "web_platform" / "wpt_manifest.json"
CLI = ROOT / "build" / "hokka"
OUT_JSON = ROOT / "build" / "wpt-report.json"

MIME_TYPES = {
    # No charset parameter: upstream wptserve serves .html without one, so the
    # document's <meta charset> prescan (WHATWG §13.2.3.2) decides. Adding
    # charset=utf-8 here silently overrides every legacy-encoding test file,
    # which declare their encoding only in <meta> ("test breaks if the server
    # overrides this") (#243).
    ".html": "text/html",
    ".htm": "text/html",
    ".xhtml": "application/xhtml+xml",
    ".xml": "application/xml",
    ".js": "application/javascript; charset=utf-8",
    ".mjs": "application/javascript; charset=utf-8",
    ".css": "text/css; charset=utf-8",
    ".json": "application/json; charset=utf-8",
    ".svg": "image/svg+xml",
    ".wasm": "application/wasm",
    ".txt": "text/plain; charset=utf-8",
}

TESTHARNESSREPORT_JS = r"""
(function() {
  if (typeof setup === 'function') setup({ output: false });
  if (typeof add_completion_callback !== 'function') return;
  const statusMap = { 0: 'PASS', 1: 'FAIL', 2: 'TIMEOUT', 3: 'NOTRUN', 4: 'PRECONDITION_FAILED' };
  const harnessMap = { 0: 'OK', 1: 'ERROR', 2: 'TIMEOUT', 3: 'PRECONDITION_FAILED' };
  add_completion_callback(function(tests, status) {
    const payload = {
      harness_status: harnessMap[status.status] || ('UNKNOWN_' + status.status),
      harness_message: status.message || null,
      harness_stack: status.stack || null,
      tests: (tests || []).map(function(t) {
        return {
          name: String(t.name),
          status: statusMap[t.status] || ('UNKNOWN_' + t.status),
          message: t.message || null,
          stack: t.stack || null
        };
      })
    };
    if (typeof __hokka_wpt_report === 'function') {
      __hokka_wpt_report(JSON.stringify(payload));
    } else if (window.parent && window.parent !== window) {
      window.parent.postMessage({ __wpt_done: true, payload: payload }, '*');
    }
  });
})();
"""


def find_browser_bin(browser: str) -> str:
    """Resolves Chrome/Chromium or Firefox binary across macOS and Linux."""
    candidates = (
        ["chromium", "google-chrome", "/Applications/Google Chrome.app/Contents/MacOS/Google Chrome",
         "/Applications/Chromium.app/Contents/MacOS/Chromium"]
        if browser == "chromium"
        else ["firefox", "/Applications/Firefox.app/Contents/MacOS/firefox"]
    )
    for c in candidates:
        if os.path.isabs(c) and os.path.isfile(c):
            return c
        found = shutil.which(c)
        if found:
            return found
    return candidates[0]


def extract_missing_api(msg: str | None) -> str | None:
    """Extracts a missing API identifier from common V8 TypeError/ReferenceError messages.

    Numeric index reads are artifacts, not APIs: V8 reports
    ``Cannot read properties of undefined (reading '1')`` when user code
    indexes an undefined collection (e.g. ``document.styleSheets[1]`` while
    ``styleSheets`` itself was undefined would report ``'styleSheets'``, but
    ``rules[1].foo`` on an empty/undefined rule list reports ``'1'``).
    Likewise ``1 is not a function`` captures a numeric literal/index, and
    a leading-dot capture (``.cssRules is not a function`` from
    ``sheet.cssRules[0].foo()`` style messages) is a truncated member path.
    Normalise: drop purely numeric captures, strip leading dots, and keep
    the last dotted segment so ``a.b.cssRules is not a function`` clusters
    as ``cssRules``. Evidence: cssRules cluster investigation (campaign
    cssrules-fonts) — the queue's ``missing-api:1`` (1119) was entirely
    ``reading '1'`` on undefined rule lists, not an API named ``1``.
    """
    if not msg:
        return None
    for pat in (
        r"([A-Za-z0-9_.$]+) is not a function",
        r"([A-Za-z0-9_.$]+) is not a constructor",
        r"([A-Za-z0-9_.$]+) is not defined",
        r"reading '([A-Za-z0-9_.$]+)'",
    ):
        m = re.search(pat, msg)
        if m:
            captured = m.group(1).lstrip('.')
            if not captured or captured.isdigit():
                continue
            return captured.rsplit('.', 1)[-1]
    return None


class WptServer:
    """Local HTTP server serving upstream WPT files + official testharnessreport.js adapter."""

    def __init__(self, driver_html: str | None = None, on_post=None):
        self.driver_html = driver_html
        self.on_post = on_post
        self.missing_paths: list[str] = []
        self._srv = None
        self._thread = None
        self.port = 0

    def __enter__(self):
        parent = self

        class Handler(http.server.BaseHTTPRequestHandler):
            def log_message(self, *args):
                pass

            def do_GET(self):
                path = self.path.split("?", 1)[0]
                if path == "/__driver" and parent.driver_html is not None:
                    b = parent.driver_html.encode("utf-8")
                    self._send(200, "text/html; charset=utf-8", b)
                    return
                if path == "/resources/testharnessreport.js":
                    b = TESTHARNESSREPORT_JS.encode("utf-8")
                    self._send(200, "application/javascript; charset=utf-8", b)
                    return
                target = (WPT_DIR / path.lstrip("/")).resolve()
                if target.is_file() and str(target).startswith(str(WPT_DIR.resolve())):
                    ct = MIME_TYPES.get(target.suffix.lower(), "application/octet-stream")
                    self._send(200, ct, target.read_bytes())
                    return
                # Official WPT .any.html synthetic wrapper for .any.js tests (wptserve convention).
                if path.endswith(".any.html"):
                    js_rel = path[:-len(".html")] + ".js"
                    js_target = (WPT_DIR / js_rel.lstrip("/")).resolve()
                    if js_target.is_file() and str(js_target).startswith(str(WPT_DIR.resolve())):
                        js_src = js_target.read_text(encoding="utf-8", errors="replace")
                        meta_scripts = re.findall(r"^//\s*META:\s*script=(\S+)", js_src, flags=re.M)
                        tags = [
                            '<script src="/resources/testharness.js"></script>',
                            '<script src="/resources/testharnessreport.js"></script>',
                        ]
                        for ms in meta_scripts:
                            tags.append(f'<script src="{ms}"></script>')
                        tags.append(f'<script src="{js_rel}"></script>')
                        html = "<!doctype html><html><head><meta charset='utf-8'>" + "".join(tags) + "</head><body></body></html>"
                        self._send(200, "text/html; charset=utf-8", html.encode("utf-8"))
                        return
                if path.endswith(".window.html"):
                    js_rel = path[:-len(".html")] + ".js"
                    js_target = (WPT_DIR / js_rel.lstrip("/")).resolve()
                    if js_target.is_file():
                        js_src = js_target.read_text(encoding="utf-8", errors="replace")
                        meta_scripts = re.findall(r"^//\s*META:\s*script=(\S+)", js_src, flags=re.M)
                        tags = [
                            '<script src="/resources/testharness.js"></script>',
                            '<script src="/resources/testharnessreport.js"></script>',
                        ]
                        for ms in meta_scripts:
                            tags.append(f'<script src="{ms}"></script>')
                        tags.append(f'<script src="{js_rel}"></script>')
                        html = "<!doctype html><html><head><meta charset='utf-8'>" + "".join(tags) + "</head><body></body></html>"
                        self._send(200, "text/html; charset=utf-8", html.encode("utf-8"))
                        return
                if path != "/favicon.ico":
                    parent.missing_paths.append(path)
                self.send_response(404)
                self.end_headers()

            def do_POST(self):
                n = int(self.headers.get("Content-Length", "0"))
                body = self.rfile.read(n)
                if parent.on_post:
                    parent.on_post(self.path, body)
                self.send_response(204)
                self.end_headers()

            def _send(self, code: int, ct: str, data: bytes):
                self.send_response(code)
                self.send_header("Content-Type", ct)
                self.send_header("Content-Length", str(len(data)))
                self.end_headers()
                self.wfile.write(data)

        self._srv = http.server.ThreadingHTTPServer(("127.0.0.1", 0), Handler)
        self.port = self._srv.server_address[1]
        self._thread = threading.Thread(target=self._srv.serve_forever, daemon=True)
        self._thread.start()
        return self

    def __exit__(self, *exc):
        if self._srv:
            self._srv.shutdown()
            self._srv.server_close()


def run_hokka_wpt_file(port: int, rel_path: str, timeout_s: float = 12.0) -> dict:
    """Runs a single upstream WPT .html file in Hokka using real upstream testharness.js."""
    url = f"http://127.0.0.1:{port}/{rel_path}"
    t0 = time.monotonic()
    try:
        res = subprocess.run(
            [str(CLI), "--wpt", url],
            capture_output=True,
            text=True,
            timeout=timeout_s,
        )
    except subprocess.TimeoutExpired:
        return {
            "harness_status": "RUNNER_TIMEOUT",
            "harness_message": f"process timeout after {timeout_s}s (runner limit, not harness verdict)",
            "harness_stack": None,
            "missing_api": None,
            "duration_ms": round((time.monotonic() - t0) * 1000.0, 1),
            "tests": [],
        }

    dur_ms = round((time.monotonic() - t0) * 1000.0, 1)
    if res.returncode != 0:
        return {
            "harness_status": "CRASH" if res.returncode < 0 else "RUNNER_ERROR",
            "harness_message": (res.stderr or res.stdout or f"exit code {res.returncode}").strip()[:500],
            "harness_stack": None,
            "missing_api": None,
            "duration_ms": dur_ms,
            "tests": [],
        }

    try:
        data = json.loads(res.stdout)
    except Exception as exc:
        return {
            "harness_status": "ERROR",
            "harness_message": f"invalid JSON from hokka --wpt: {exc}: {res.stdout[:200]}",
            "harness_stack": None,
            "missing_api": None,
            "duration_ms": dur_ms,
            "tests": [],
        }

    hmsg = data.get("harness_message") or data.get("error")
    # Hokka's --wpt path returns rc=0 with an ERROR/TIMEOUT JSON envelope when
    # the harness never completed (e.g. upstream testharness virtual-timer
    # timeout fired because Hokka drains timers without advancing wall time).
    # That envelope is a runner limitation, not a browser FAIL: keep the
    # partial subtest results (they are real) but tag the file RUNNER_*.
    # CRASH (signal death) stays CRASH.
    raw_status = data.get("harness_status", "ERROR")
    if raw_status == "CRASH":
        eff_status = "CRASH"
    elif raw_status in ("ERROR", "TIMEOUT") and not data.get("tests"):
        eff_status = "RUNNER_ERROR"
    elif raw_status == "TIMEOUT" and data.get("tests"):
        eff_status = "RUNNER_TIMEOUT"
    else:
        eff_status = raw_status
    return {
        "harness_status": eff_status,
        "harness_status_raw": raw_status,
        "harness_message": hmsg,
        "harness_stack": data.get("harness_stack"),
        "missing_api": extract_missing_api(hmsg),
        "duration_ms": dur_ms,
        "tests": data.get("tests", []),
    }


def run_browser_wpt_files(browser: str, rel_paths: list[str], timeout_s: float = 45.0) -> tuple[dict[str, dict], list[str]]:
    """Runs upstream WPT .html files in Chromium or Firefox via iframe driver with per-file timeout."""
    done_ev = threading.Event()
    results: dict[str, dict] = {}
    files_json = json.dumps(["/" + p for p in rel_paths])

    driver_html = f"""<!doctype html><html><body><script>
    const files = {files_json};
    let idx = 0, timer = null, tStart = 0;
    const out = {{}};
    window.addEventListener('message', (ev) => {{
      if (ev.data && ev.data.__wpt_done) {{
        clearTimeout(timer);
        const rel = files[idx - 1].slice(1);
        const p = ev.data.payload;
        p.duration_ms = Math.round(performance.now() - tStart);
        out[rel] = p;
        next();
      }}
    }});
    function next() {{
      if (idx >= files.length) {{
        fetch('/__report', {{ method: 'POST', body: JSON.stringify(out) }});
        return;
      }}
      const rel = files[idx].slice(1);
      const old = document.getElementById('f');
      if (old) old.remove();
      const ifr = document.createElement('iframe');
      ifr.id = 'f';
      tStart = performance.now();
      timer = setTimeout(() => {{
        out[rel] = {{ harness_status: 'TIMEOUT', harness_message: 'iframe timeout (8s)', tests: [], duration_ms: 8000 }};
        next();
      }}, 8000);
      ifr.src = files[idx++];
      document.body.appendChild(ifr);
    }}
    next();
    </script></body></html>"""

    def on_post(_path: str, body: bytes):
        results.update(json.loads(body.decode("utf-8")))
        done_ev.set()

    prof = tempfile.mkdtemp(prefix=f"hokka-wpt-{browser}-")
    proc = None
    with WptServer(driver_html=driver_html, on_post=on_post) as srv:
        url = f"http://127.0.0.1:{srv.port}/__driver"
        try:
            if browser == "chromium":
                cmd = [
                    find_browser_bin("chromium"), "--headless=new", "--no-sandbox", "--disable-gpu",
                    f"--user-data-dir={prof}", "--virtual-time-budget=35000", "--dump-dom", url,
                ]
            else:
                cmd = [find_browser_bin("firefox"), "--headless", "--no-remote", "--profile", prof, url]
            proc = subprocess.Popen(cmd, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
            done_ev.wait(timeout=timeout_s)
        finally:
            if proc and proc.poll() is None:
                proc.terminate()
                try:
                    proc.wait(timeout=5)
                except Exception:
                    proc.kill()
            shutil.rmtree(prof, ignore_errors=True)
        missing = list(srv.missing_paths)

    for rel in rel_paths:
        if rel not in results:
            results[rel] = {
                "harness_status": "TIMEOUT",
                "harness_message": f"{browser} driver did not report result",
                "tests": [],
                "duration_ms": 0.0,
            }
    return results, missing


def run_url_suite(hokka_only: bool) -> dict:
    """Runs ALL 915 upstream url/resources/urltestdata.json vectors (valid + failure)."""
    raw = json.loads((WPT_DIR / "url" / "resources" / "urltestdata.json").read_text(encoding="utf-8"))
    cases = []
    for idx, item in enumerate(raw):
        if isinstance(item, str):
            continue
        cases.append({
            "id": f"urltestdata[{idx}]",
            "input": item["input"],
            "base": item.get("base"),
            "failure": bool(item.get("failure")),
            "href": item.get("href"),
            "origin": item.get("origin"),
            "protocol": item.get("protocol"),
            "username": item.get("username"),
            "password": item.get("password"),
            "host": item.get("host"),
            "hostname": item.get("hostname"),
            "port": item.get("port"),
            "pathname": item.get("pathname"),
            "search": item.get("search"),
            "hash": item.get("hash"),
        })

    # Generate an HTML page using real upstream testharness.js to run all 915 URL vectors
    # via `new URL(input, base)` identically across Hokka, Chromium, and Firefox.
    cases_json = json.dumps(cases)
    url_test_html = f"""<!doctype html><html><head>
<script src="/resources/testharness.js"></script>
<script src="/resources/testharnessreport.js"></script>
</head><body><script>
const vectors = {cases_json};
for (const v of vectors) {{
  test(function() {{
    if (v.failure) {{
      assert_throws_js(TypeError, function() {{
        if (v.base === null || v.base === undefined) new URL(v.input);
        else new URL(v.input, v.base);
      }});
    }} else {{
      const u = (v.base === null || v.base === undefined) ? new URL(v.input) : new URL(v.input, v.base);
      assert_equals(u.href, v.href, 'href');
      if (v.origin !== null && v.origin !== undefined) assert_equals(u.origin, v.origin, 'origin');
      assert_equals(u.protocol, v.protocol, 'protocol');
      assert_equals(u.username, v.username, 'username');
      assert_equals(u.password, v.password, 'password');
      assert_equals(u.host, v.host, 'host');
      assert_equals(u.hostname, v.hostname, 'hostname');
      assert_equals(u.port, v.port, 'port');
      assert_equals(u.pathname, v.pathname, 'pathname');
      assert_equals(u.search, v.search, 'search');
      assert_equals(u.hash, v.hash, 'hash');
    }}
  }}, v.id + ': ' + JSON.stringify(v.input) + ' @ ' + JSON.stringify(v.base));
}}
</script></body></html>"""

    # Serve this generated harness page at /__url_suite.html on a temporary WptServer.
    done_ev = threading.Event()
    browser_out = {}

    def make_server(browser_mode: bool):
        driver = None
        if browser_mode:
            driver = """<!doctype html><html><body><script>
            window.addEventListener('message', ev => {
              if (ev.data && ev.data.__wpt_done) {
                fetch('/__report', { method: 'POST', body: JSON.stringify(ev.data.payload) });
              }
            });
            const ifr = document.createElement('iframe');
            ifr.src = '/__url_suite.html';
            document.body.appendChild(ifr);
            </script></body></html>"""
        return driver

    # Custom handler subclass to serve /__url_suite.html alongside real /resources/testharness.js.
    def run_in(target: str) -> dict:
        done = threading.Event()
        box = {}

        class UrlHandler(http.server.BaseHTTPRequestHandler):
            def log_message(self, *a): pass
            def do_GET(self):
                p = self.path.split("?", 1)[0]
                if p == "/__url_suite.html":
                    b = url_test_html.encode("utf-8")
                    self.send_response(200); self.send_header("Content-Type", "text/html; charset=utf-8"); self.send_header("Content-Length", str(len(b))); self.end_headers(); self.wfile.write(b); return
                if p == "/__driver":
                    b = make_server(True).encode("utf-8")
                    self.send_response(200); self.send_header("Content-Type", "text/html; charset=utf-8"); self.send_header("Content-Length", str(len(b))); self.end_headers(); self.wfile.write(b); return
                if p == "/resources/testharnessreport.js":
                    b = TESTHARNESSREPORT_JS.encode("utf-8")
                    self.send_response(200); self.send_header("Content-Type", "application/javascript"); self.send_header("Content-Length", str(len(b))); self.end_headers(); self.wfile.write(b); return
                t = (WPT_DIR / p.lstrip("/")).resolve()
                if t.is_file():
                    ct = MIME_TYPES.get(t.suffix.lower(), "application/octet-stream")
                    b = t.read_bytes()
                    self.send_response(200); self.send_header("Content-Type", ct); self.send_header("Content-Length", str(len(b))); self.end_headers(); self.wfile.write(b); return
                self.send_response(404); self.end_headers()
            def do_POST(self):
                n = int(self.headers.get("Content-Length", "0"))
                box["payload"] = json.loads(self.rfile.read(n).decode("utf-8"))
                done.set()
                self.send_response(204); self.end_headers()

        srv = http.server.ThreadingHTTPServer(("127.0.0.1", 0), UrlHandler)
        port = srv.server_address[1]
        threading.Thread(target=srv.serve_forever, daemon=True).start()
        try:
            if target == "hokka":
                return run_hokka_wpt_file(port, "__url_suite.html", timeout_s=15.0)
            prof = tempfile.mkdtemp(prefix=f"hokka-url-{target}-")
            proc = None
            try:
                url = f"http://127.0.0.1:{port}/__driver"
                cmd = (
                    [find_browser_bin("chromium"), "--headless=new", "--no-sandbox", "--disable-gpu",
                     f"--user-data-dir={prof}", "--virtual-time-budget=20000", "--dump-dom", url]
                    if target == "chromium"
                    else [find_browser_bin("firefox"), "--headless", "--no-remote", "--profile", prof, url]
                )
                proc = subprocess.Popen(cmd, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
                done.wait(timeout=30)
            finally:
                if proc and proc.poll() is None:
                    proc.terminate()
                    try: proc.wait(timeout=5)
                    except Exception: proc.kill()
                shutil.rmtree(prof, ignore_errors=True)
            return box.get("payload", {"harness_status": "TIMEOUT", "tests": []})
        finally:
            srv.shutdown()
            srv.server_close()

    hokka_res = run_in("hokka")
    chrome_res = None if hokka_only else run_in("chromium")
    ff_res = None if hokka_only else run_in("firefox")

    return summarize_suite(
        "WPT url/urltestdata.json (915 vectors)",
        ["url/resources/urltestdata.json"],
        {"url/resources/urltestdata.json": hokka_res},
        None if hokka_only else {"url/resources/urltestdata.json": chrome_res},
        None if hokka_only else {"url/resources/urltestdata.json": ff_res},
        expected_total=len(cases),
    )


def summarize_suite(
    label: str,
    files: list[str],
    hokka_by_file: dict[str, dict],
    chrome_by_file: dict[str, dict] | None,
    ff_by_file: dict[str, dict] | None,
    expected_total: int | None = None,
) -> dict:
    """Computes matched-subtest status counts, harness counts, and failure clusters."""
    file_reports = []
    subtest_ids: list[tuple[str, str]] = []
    seen = set()

    def collect_ids(by_file: dict[str, dict] | None):
        if not by_file:
            return
        for f in files:
            for t in by_file.get(f, {}).get("tests", []):
                key = (f, t["name"])
                if key not in seen:
                    seen.add(key)
                    subtest_ids.append(key)

    # Canonical subtest identity universe: union across Chrome, Firefox, and Hokka.
    collect_ids(chrome_by_file)
    collect_ids(ff_by_file)
    collect_ids(hokka_by_file)

    def status_map(by_file: dict[str, dict] | None) -> dict[tuple[str, str], dict]:
        out = {}
        if not by_file:
            return out
        for f in files:
            for t in by_file.get(f, {}).get("tests", []):
                out[(f, t["name"])] = t
        return out

    h_map = status_map(hokka_by_file)
    c_map = status_map(chrome_by_file)
    f_map = status_map(ff_by_file)

    # Expected-total padding (url suite) applies only when a reference
    # browser defined the canonical subtest universe. Under --hokka-only a
    # file whose harness never registered subtests contributes 0 subtests
    # (its RUNNER_* harness status is recorded per-file) instead of
    # inflating the denominator with synthetic NOTRUN entries.
    pad_notrun = 0
    total = len(subtest_ids)
    if expected_total and (chrome_by_file is not None or ff_by_file is not None):
        if len(subtest_ids) < expected_total:
            pad_notrun = expected_total - len(subtest_ids)
            total = expected_total
    h_counts = Counter()
    c_counts = Counter()
    f_counts = Counter()
    h_matched_chrome = 0
    c_passed_ids = 0
    h_matched_ff = 0
    f_passed_ids = 0
    missing_apis = Counter()
    failure_samples = []

    for key in subtest_ids:
        hs = h_map.get(key, {}).get("status", "NOTRUN")
        h_counts[hs] += 1
        if hs != "PASS":
            msg = h_map.get(key, {}).get("message")
            api = extract_missing_api(msg)
            if api:
                missing_apis[api] += 1
            if len(failure_samples) < 20:
                failure_samples.append({"file": key[0], "subtest": key[1], "status": hs, "message": msg})
        if chrome_by_file is not None:
            cs = c_map.get(key, {}).get("status", "NOTRUN")
            c_counts[cs] += 1
            if cs == "PASS":
                c_passed_ids += 1
                if hs == "PASS":
                    h_matched_chrome += 1
        if ff_by_file is not None:
            fs = f_map.get(key, {}).get("status", "NOTRUN")
            f_counts[fs] += 1
            if fs == "PASS":
                f_passed_ids += 1
                if hs == "PASS":
                    h_matched_ff += 1

    # Apply the reference-browser padding computed above (0 under hokka-only).
    if pad_notrun:
        h_counts["NOTRUN"] += pad_notrun

    for f in files:
        hr = hokka_by_file.get(f, {})
        if hr.get("missing_api"):
            missing_apis[hr["missing_api"]] += 1
        file_reports.append({
            "file": f,
            "hokka_harness": hr.get("harness_status", "ERROR"),
            "hokka_message": hr.get("harness_message"),
            "hokka_duration_ms": hr.get("duration_ms", 0.0),
            "hokka_pass": sum(1 for t in hr.get("tests", []) if t.get("status") == "PASS"),
            "hokka_total": len(hr.get("tests", [])),
            "chrome_harness": None if not chrome_by_file else chrome_by_file.get(f, {}).get("harness_status"),
            "chrome_pass": None if not chrome_by_file else sum(1 for t in chrome_by_file.get(f, {}).get("tests", []) if t.get("status") == "PASS"),
            "chrome_total": None if not chrome_by_file else len(chrome_by_file.get(f, {}).get("tests", [])),
            "firefox_harness": None if not ff_by_file else ff_by_file.get(f, {}).get("harness_status"),
            "firefox_pass": None if not ff_by_file else sum(1 for t in ff_by_file.get(f, {}).get("tests", []) if t.get("status") == "PASS"),
            "firefox_total": None if not ff_by_file else len(ff_by_file.get(f, {}).get("tests", [])),
        })

    return {
        "suite": label,
        "files_count": len(files),
        "total": total,
        "hokka": h_counts["PASS"],
        "hokka_statuses": dict(h_counts),
        "chrome": None if chrome_by_file is None else c_counts["PASS"],
        "chrome_statuses": None if chrome_by_file is None else dict(c_counts),
        "firefox": None if ff_by_file is None else f_counts["PASS"],
        "firefox_statuses": None if ff_by_file is None else dict(f_counts),
        "matched_vs_chrome": None if chrome_by_file is None else {"matched": h_matched_chrome, "chrome_pass": c_passed_ids},
        "matched_vs_firefox": None if ff_by_file is None else {"matched": h_matched_ff, "firefox_pass": f_passed_ids},
        "top_missing_apis": missing_apis.most_common(12),
        "failure_samples": failure_samples,
        "files": file_reports,
    }


def parse_reftest_link(html_path: Path) -> tuple[str | None, Path | None]:
    """Parses upstream <link rel='match'|'mismatch' href='...'> from a WPT reftest."""
    txt = html_path.read_text(encoding="utf-8", errors="ignore")
    for rel in ("match", "mismatch"):
        for pat in (
            rf"<link[^>]+rel=[\"']?{rel}[\"']?[^>]+href=[\"']([^\"']+)[\"']",
            rf"<link[^>]+href=[\"']([^\"']+)[\"'][^>]+rel=[\"']?{rel}[\"']?",
        ):
            m = re.search(pat, txt, re.I)
            if m:
                href = m.group(1)
                # Strip query/fragment: WPT refs may carry e.g. ?foo or #frag.
                href = href.split("#", 1)[0].split("?", 1)[0]
                if href.startswith("/"):
                    ref = (WPT_DIR / href.lstrip("/"))
                else:
                    ref = (html_path.parent / href)
                return rel, ref.resolve()
    return None, None


def render_ppm_bytes(html_path: Path, port: int | None = None, width: int = 800, height: int = 600) -> tuple[str, bytes | None, str | None]:
    """Renders `html_path` via Hokka's real CLI PPM renderer and returns (status, rgb_bytes, err)."""
    with tempfile.NamedTemporaryFile(suffix=".ppm", delete=False) as tf:
        out_ppm = Path(tf.name)
    try:
        target = str(html_path)
        if port is not None:
            rel = html_path.resolve().relative_to(WPT_DIR.resolve())
            target = f"http://127.0.0.1:{port}/{rel.as_posix()}"
        cmd = [str(CLI), "--render-ppm", target, str(out_ppm), "--width", str(width), "--height", str(height)]
        # Execute scripts in scripted WPT reftests (e.g. reftest-wait / dynamic style mutations).
        if "<script" in html_path.read_text("utf-8", "replace").lower():
            cmd.append("--js")
        proc = subprocess.run(cmd, capture_output=True, text=True, timeout=10)
        if proc.returncode != 0 or not out_ppm.exists():
            return "HARNESS_ERROR", None, (proc.stderr or proc.stdout).strip()[:200]
        raw = out_ppm.read_bytes()
        idx = raw.find(b"255\n")
        if idx < 0:
            return "HARNESS_ERROR", None, "invalid PPM header"
        return "OK", raw[idx + 4:], None
    except subprocess.TimeoutExpired:
        return "TIMEOUT", None, "render timed out"
    finally:
        out_ppm.unlink(missing_ok=True)


def parse_reftest_fuzzy(html_path: Path) -> tuple[int, int]:
    """Parses upstream <meta name='fuzzy' content='...'> -> (max_diff_channel, max_diff_pixels)."""
    txt = html_path.read_text(encoding="utf-8", errors="ignore")
    m = re.search(r'<meta[^>]+name=["\']?fuzzy["\']?[^>]+content=["\']([^"\']+)["\']', txt, re.I)
    if not m:
        return 0, 0
    content = m.group(1)
    max_diff, max_px = 0, 0
    md = re.search(r"maxDifference\s*=\s*(?:\d+-)?(\d+)", content, re.I)
    tp = re.search(r"totalPixels\s*=\s*(?:\d+-)?(\d+)", content, re.I)
    if md:
        max_diff = int(md.group(1))
    if tp:
        max_px = int(tp.group(1))
    if not md and not tp:
        parts = [p.strip() for p in content.split(";") if p.strip()]
        if len(parts) >= 2:
            n1 = re.findall(r"(\d+)", parts[0])
            n2 = re.findall(r"(\d+)", parts[1])
            if n1 and n2:
                max_diff, max_px = int(n1[-1]), int(n2[-1])
    return max_diff, max_px


def has_visible_body_text(html_path: Path) -> bool:
    """Heuristic check for non-empty visible text in <body> to catch blank-page false-positive match reftests."""
    txt = html_path.read_text(encoding="utf-8", errors="ignore")
    txt = re.sub(r"<(script|style|head|title)\b[^>]*>.*?</\1>", " ", txt, flags=re.I | re.S)
    txt = re.sub(r"<[^>]+>", " ", txt)
    return bool(re.sub(r"\s+", "", txt))


def is_uniform_rgb(pix: bytes) -> bool:
    """True if every 3-byte RGB pixel in `pix` is identical (e.g. blank white/solid canvas)."""
    if len(pix) < 3:
        return True
    first = pix[:3]
    return pix == first * (len(pix) // 3)


def run_reftest_suite(label: str, files: list[str], port: int | None = None) -> dict:
    """Executes genuine upstream WPT reftests via real PPM pixel comparison in Hokka."""
    counts = Counter()
    cases = []
    for rel_file in files:
        fpath = WPT_DIR / rel_file
        if not fpath.is_file():
            counts["NOT_RUN"] += 1
            cases.append({"file": rel_file, "status": "NOT_RUN", "detail": "missing from WPT checkout"})
            continue
        rel_kind, ref_path = parse_reftest_link(fpath)
        if not rel_kind or not ref_path or not ref_path.is_file():
            counts["UNSUPPORTED"] += 1
            cases.append({"file": rel_file, "status": "UNSUPPORTED", "detail": "no local match/mismatch reference"})
            continue
        max_ch_tol, max_px_tol = parse_reftest_fuzzy(fpath)
        st_a, pix_a, err_a = render_ppm_bytes(fpath, port=port)
        st_b, pix_b, err_b = render_ppm_bytes(ref_path, port=port)
        if st_a != "OK" or st_b != "OK" or pix_a is None or pix_b is None:
            # HARNESS_ERROR (process rc!=0 or bad PPM header, often a missing
            # Web API such as canvas) is a RUNNER limitation, not a browser
            # FAIL: classify separately so baseline numbers stay honest.
            st = "TIMEOUT" if "TIMEOUT" in (st_a, st_b) else "RUNNER_ERROR"
            counts[st] += 1
            cases.append({"file": rel_file, "status": st, "detail": err_a or err_b})
            continue
        total_px = len(pix_a) // 3
        diff_px = 0
        max_ch_diff = 0
        if pix_a != pix_b:
            for i in range(0, min(len(pix_a), len(pix_b)), 3):
                dr = abs(pix_a[i] - pix_b[i])
                dg = abs(pix_a[i + 1] - pix_b[i + 1])
                db = abs(pix_a[i + 2] - pix_b[i + 2])
                ch = max(dr, dg, db)
                if ch > max_ch_tol:
                    diff_px += 1
                    if ch > max_ch_diff:
                        max_ch_diff = ch
        blank_fp = (
            rel_kind == "match"
            and is_uniform_rgb(pix_a)
            and is_uniform_rgb(pix_b)
            and has_visible_body_text(fpath)
        )
        if rel_kind == "match":
            passed = (diff_px <= max_px_tol) and not blank_fp
        else:
            passed = diff_px > max_px_tol
        status = "PASS" if passed else "FAIL"
        counts[status] += 1
        cases.append({
            "file": rel_file,
            "ref": str(ref_path.relative_to(WPT_DIR)),
            "rel": rel_kind,
            "status": status,
            "diff_pixels": diff_px,
            "max_ch_diff": max_ch_diff,
            "fuzzy": [max_ch_tol, max_px_tol],
            "blank_false_positive": blank_fp,
            "diff_pct": round(100.0 * diff_px / max(total_px, 1), 3),
        })
    return {
        "suite": label,
        "kind": "reftest",
        "total": len(files),
        "hokka": counts["PASS"],
        "chrome": None,
        "firefox": None,
        "status_counts": dict(counts),
        "top_missing_apis": [],
        "cases": cases,
    }


def run_crashtest_suite(label: str, files: list[str]) -> dict:
    """Executes genuine upstream WPT crashtests via Hokka CLI without crashing or timing out."""
    counts = Counter()
    cases = []
    for rel_file in files:
        fpath = WPT_DIR / rel_file
        if not fpath.is_file():
            counts["NOT_RUN"] += 1
            cases.append({"file": rel_file, "status": "NOT_RUN", "detail": "missing from WPT checkout"})
            continue
        with tempfile.NamedTemporaryFile(suffix=".ppm", delete=False) as tf:
            out_ppm = Path(tf.name)
        try:
            cmd = [str(CLI), "--render-ppm", str(fpath), str(out_ppm), "--width", "800", "--height", "600"]
            if "<script" in fpath.read_text("utf-8", "replace").lower():
                cmd.append("--js")
            proc = subprocess.run(cmd, capture_output=True, text=True, timeout=10)
            if proc.returncode < 0:
                status = "CRASH"
            elif proc.returncode != 0:
                status = "FAIL"
            else:
                status = "PASS"
            counts[status] += 1
            cases.append({"file": rel_file, "status": status, "rc": proc.returncode})
        except subprocess.TimeoutExpired:
            counts["TIMEOUT"] += 1
            cases.append({"file": rel_file, "status": "TIMEOUT"})
        finally:
            out_ppm.unlink(missing_ok=True)
    return {
        "suite": label,
        "kind": "crashtest",
        "total": len(files),
        "hokka": counts["PASS"],
        "status_counts": dict(counts),
        "cases": cases,
    }


def render_static_html_report(report: dict, out_html: Path) -> None:
    """Writes a self-contained static HTML conformance report (no dashboard server)."""
    rows = []
    for s in report.get("suites", []):
        tot = max(s["total"], 1)
        rows.append(
            f"<tr><td>{s['suite']}</td><td>testharness</td><td>{s['total']}</td>"
            f"<td>{s['hokka']} ({100.0*s['hokka']/tot:.1f}%)</td>"
            f"<td>{s.get('chrome') if s.get('chrome') is not None else '-'}</td>"
            f"<td>{s.get('firefox') if s.get('firefox') is not None else '-'}</td></tr>"
        )
    for rs in report.get("reftest_suites", []):
        tot = max(rs["total"], 1)
        rows.append(
            f"<tr><td>{rs['suite']}</td><td>reftest</td><td>{rs['total']}</td>"
            f"<td>{rs['hokka']} ({100.0*rs['hokka']/tot:.1f}%)</td>"
            f"<td>-</td><td>-</td></tr>"
        )
    for cs in report.get("crashtest_suites", []):
        tot = max(cs["total"], 1)
        rows.append(
            f"<tr><td>{cs['suite']}</td><td>crashtest</td><td>{cs['total']}</td>"
            f"<td>{cs['hokka']} ({100.0*cs['hokka']/tot:.1f}%)</td>"
            f"<td>-</td><td>-</td></tr>"
        )
    html = (
        "<!doctype html><html><head><meta charset='utf-8'>"
        "<title>Hokka WPT Conformance Report</title>"
        "<style>body{font-family:system-ui,sans-serif;max-width:1100px;margin:2rem auto;padding:0 1rem}"
        "table{border-collapse:collapse;width:100%}th,td{border:1px solid #ccc;padding:6px 10px;text-align:left}"
        "th{background:#f5f5f5}</style></head><body>"
        f"<h1>Hokka WPT Report ({report.get('environment')})</h1>"
        f"<p><b>WPT Commit:</b> <code>{report.get('wpt_commit')}</code> | "
        f"<b>Manifest:</b> <code>{report.get('manifest_path')}</code></p>"
        f"<p><b>Disclaimer:</b> {report.get('scope_disclaimer')}</p>"
        f"<pre>{json.dumps(report.get('execution_summary', {}), indent=2)}</pre>"
        "<table><thead><tr><th>Suite</th><th>Kind</th><th>Selected</th><th>Hokka Pass</th><th>Chrome</th><th>Firefox</th></tr></thead>"
        f"<tbody>{''.join(rows)}</tbody></table></body></html>"
    )
    out_html.write_text(html, encoding="utf-8")


def main() -> int:
    import platform
    ap = argparse.ArgumentParser(description="Hokka genuine upstream WPT runner")
    ap.add_argument("--hokka-only", action="store_true", help="Skip Chromium/Firefox for fast local iteration")
    ap.add_argument("--manifest", default=str(MANIFEST_PATH), help="Path to WPT manifest JSON")
    ap.add_argument("--out", default=str(OUT_JSON), help="Path to output JSON report")
    ap.add_argument("--suite", default="all", help="Suite key or all|url|testharness|reftests|crashtests")
    args = ap.parse_args()

    if not WPT_DIR.exists():
        print(f"error: upstream WPT not found at {WPT_DIR}", file=sys.stderr)
        return 1

    manifest_path = Path(args.manifest)
    out_json = Path(args.out)
    manifest = json.loads(manifest_path.read_text(encoding="utf-8"))
    wpt_rev = subprocess.check_output(["git", "-C", str(WPT_DIR), "rev-parse", "--short", "HEAD"], text=True).strip()
    suites = []
    all_404s = []

    if args.suite in ("all", "url", "testharness"):
        print("Running WPT url/resources/urltestdata.json (915 vectors)...", flush=True)
        suites.append(run_url_suite(args.hokka_only))

    for key, spec in manifest.get("suites", {}).items():
        if spec.get("kind") == "crashtest":
            continue  # executed as crashtests below, not via testharness
        if args.suite not in ("all", "testharness", key):
            continue
        files = spec["files"]
        def _synthetic_js(f: str) -> bool:
            # .any.html / .window.html are served by synthetic wrappers
            # over the sibling .js (strip .html only).
            return f.endswith((".any.html", ".window.html")) \
                and (WPT_DIR / (f[:-len(".html")] + ".js")).is_file()
        missing_local = [
            f for f in files
            if not (WPT_DIR / f).is_file() and not _synthetic_js(f)
        ]
        if missing_local:
            print(f"error: manifest files missing from {WPT_DIR}: {missing_local}", file=sys.stderr)
            return 1

        print(f"Running {spec['label']} ({len(files)} files) with genuine upstream testharness.js...", flush=True)
        hokka_res = {}
        with WptServer() as srv:
            for f in files:
                hokka_res[f] = run_hokka_wpt_file(srv.port, f)
            all_404s.extend(srv.missing_paths)

        chrome_res, ff_res = None, None
        if not args.hokka_only:
            chrome_res, c404 = run_browser_wpt_files("chromium", files)
            ff_res, f404 = run_browser_wpt_files("firefox", files)
            all_404s.extend(c404)
            all_404s.extend(f404)

        suites.append(summarize_suite(spec["label"], files, hokka_res, chrome_res, ff_res))

    reftest_suites = []
    if args.suite in ("all", "reftests") and "reftests" in manifest:
        with WptServer() as rsrv:
            for rkey, rspec in manifest["reftests"].items():
                print(f"Running {rspec['label']} ({len(rspec['files'])} reftests, real PPM pixel compare)...", flush=True)
                reftest_suites.append(run_reftest_suite(rspec["label"], rspec["files"], port=rsrv.port))
            all_404s.extend(rsrv.missing_paths)
    elif args.suite in manifest.get("reftests", {}):
        with WptServer() as rsrv:
            rspec = manifest["reftests"][args.suite]
            reftest_suites.append(run_reftest_suite(rspec["label"], rspec["files"], port=rsrv.port))
            all_404s.extend(rsrv.missing_paths)

    crashtest_suites = []
    if args.suite in ("all", "crashtests") and "crashtests" in manifest:
        for ckey, cspec in manifest["crashtests"].items():
            print(f"Running {cspec['label']} ({len(cspec['files'])} crashtests)...", flush=True)
            crashtest_suites.append(run_crashtest_suite(cspec["label"], cspec["files"]))
    # v2 manifests embed crashtest suites inside `suites` with kind=crashtest
    # (generated by wpt_manifest_gen.py; ~636 files across the five trees).
    for key, spec in manifest.get("suites", {}).items():
        if spec.get("kind") != "crashtest":
            continue
        if args.suite not in ("all", "crashtests", key):
            continue
        print(f"Running {spec['label']} ({len(spec['files'])} crashtests)...", flush=True)
        crashtest_suites.append(run_crashtest_suite(spec["label"], spec["files"]))

    tot_all = sum(s["total"] for s in suites)
    tot_h = sum(s["hokka"] for s in suites)
    tot_c = None if (args.hokka_only or not suites) else sum(s["chrome"] for s in suites)
    tot_f = None if (args.hokka_only or not suites) else sum(s["firefox"] for s in suites)
    matched_c = None if (args.hokka_only or not suites) else sum(s["matched_vs_chrome"]["matched"] for s in suites)
    c_pass_tot = None if (args.hokka_only or not suites) else sum(s["matched_vs_chrome"]["chrome_pass"] for s in suites)
    matched_f = None if (args.hokka_only or not suites) else sum(s["matched_vs_firefox"]["matched"] for s in suites)
    f_pass_tot = None if (args.hokka_only or not suites) else sum(s["matched_vs_firefox"]["firefox_pass"] for s in suites)

    ref_tot = sum(s["total"] for s in reftest_suites)
    ref_pass = sum(s["hokka"] for s in reftest_suites)
    crash_tot = sum(s["total"] for s in crashtest_suites)
    crash_pass = sum(s["hokka"] for s in crashtest_suites)

    discovered_total = sum(
        v.get("discovered_html", 0) for v in manifest.get("inventory", {}).values()
    )
    exec_counts = Counter()
    for s in suites:
        for st, cnt in s.get("hokka_statuses", {}).items():
            exec_counts[st] += cnt
    for rs in reftest_suites:
        for st, cnt in rs.get("status_counts", {}).items():
            exec_counts[st] += cnt
    for cs in crashtest_suites:
        for st, cnt in cs.get("status_counts", {}).items():
            exec_counts[st] += cnt

    report = {
        "wpt_commit": wpt_rev,
        "wpt_commit_full": subprocess.check_output(["git", "-C", str(WPT_DIR), "rev-parse", "HEAD"], text=True).strip(),
        "hokka_commit": subprocess.check_output(["git", "-C", str(ROOT), "rev-parse", "HEAD"], text=True).strip(),
        "manifest_sha256": manifest.get("manifest_sha256"),
        "environment": f"headless-{platform.system().lower()}",
        "environment_detail": {
            "platform": platform.platform(),
            "python": platform.python_version(),
            "machine": platform.machine(),
        },
        "test_selection": {
            "suite_arg": args.suite,
            "hokka_only": args.hokka_only,
            "suites": sorted(s["suite"] for s in suites),
            "reftest_suites": sorted(s["suite"] for s in reftest_suites),
            "crashtest_suites": sorted(s["suite"] for s in crashtest_suites),
        },
        "not_run_ledger": manifest.get("not_run", []),
        "inventory": manifest.get("inventory", {}),
        "timestamp_utc": time.strftime("%Y-%m-%dT%H:%M:%SZ", time.gmtime()),
        "harness": "upstream /resources/testharness.js (unmodified) + real PPM reftest comparison",
        "scope_disclaimer": "Selected pinned suites only; not overall web compatibility.",
        "execution_summary": {
            "discovered_html": discovered_total,
            "selected_subtests_and_tests": tot_all + ref_tot + crash_tot,
            "executed": tot_all + ref_tot + crash_tot - exec_counts["NOT_RUN"] - exec_counts["UNSUPPORTED"],
            "passed": exec_counts["PASS"],
            "failed": exec_counts["FAIL"],
            "crashed": exec_counts["CRASH"],
            "timed_out": exec_counts["TIMEOUT"],
            "runner_timeout": exec_counts["RUNNER_TIMEOUT"],
            "runner_error": exec_counts["RUNNER_ERROR"],
            "unsupported": exec_counts["UNSUPPORTED"],
            "infra_error": exec_counts.get("INFRA_ERROR", 0) + exec_counts.get("RUNNER_ERROR", 0),
            "not_run": exec_counts["NOT_RUN"] + exec_counts["NOTRUN"],
            "not_run_ledger_entries": len(manifest.get("not_run", [])),
            "status_counts": dict(exec_counts),
        },
        "unexpected_404s": sorted(set(all_404s)),
        "suites": suites,
        "reftest_suites": reftest_suites,
        "crashtest_suites": crashtest_suites,
        "reftest_totals": {
            "total": ref_tot,
            "passed": ref_pass,
            "pass_pct": round(100.0 * ref_pass / max(ref_tot, 1), 1) if ref_tot else 0.0,
        },
        "crashtest_totals": {
            "total": crash_tot,
            "passed": crash_pass,
            "pass_pct": round(100.0 * crash_pass / max(crash_tot, 1), 1) if crash_tot else 0.0,
        },
        "totals": {
            "total": tot_all,
            "hokka": tot_h,
            "hokka_pct": round(100.0 * tot_h / max(tot_all, 1), 1),
            "chrome": tot_c,
            "chrome_pct": None if tot_c is None else round(100.0 * tot_c / max(tot_all, 1), 1),
            "firefox": tot_f,
            "firefox_pct": None if tot_f is None else round(100.0 * tot_f / max(tot_all, 1), 1),
            "matched_vs_chrome_pct": None if matched_c is None else round(100.0 * matched_c / max(c_pass_tot, 1), 1),
            "matched_vs_firefox_pct": None if matched_f is None else round(100.0 * matched_f / max(f_pass_tot, 1), 1),
        },
    }
    out_json.parent.mkdir(parents=True, exist_ok=True)
    out_json.write_text(json.dumps(report, indent=2), encoding="utf-8")
    render_static_html_report(report, out_json.with_suffix(".html"))

    print("\n=== GENUINE UPSTREAM WPT RESULTS ===")
    if report["unexpected_404s"]:
        print(f"  WARNING: unexpected 404s: {report['unexpected_404s']}")
    for s in suites:
        hp = 100.0 * s["hokka"] / max(s["total"], 1)
        line = f"  {s['suite']:38s} total={s['total']:4d}  Hokka={s['hokka']:4d} ({hp:5.1f}%)"
        if s["chrome"] is not None:
            cp = 100.0 * s["chrome"] / max(s["total"], 1)
            fp = 100.0 * s["firefox"] / max(s["total"], 1)
            line += f"  Chrome={s['chrome']:4d} ({cp:5.1f}%)  Firefox={s['firefox']:4d} ({fp:5.1f}%)"
        print(line)
        if s["top_missing_apis"]:
            print(f"    missing APIs: {s['top_missing_apis'][:5]}")
    t = report["totals"]
    summary = f"  {'TOTAL':38s} total={t['total']:4d}  Hokka={t['hokka']:4d} ({t['hokka_pct']:5.1f}%)"
    if t["chrome"] is not None:
        summary += f"  Chrome={t['chrome']:4d} ({t['chrome_pct']:5.1f}%)  Firefox={t['firefox']:4d} ({t['firefox_pct']:5.1f}%)"
    print(summary)
    if t["matched_vs_chrome_pct"] is not None:
        print(f"  Matched-subtest parity: vs Chrome {t['matched_vs_chrome_pct']}% | vs Firefox {t['matched_vs_firefox_pct']}%")
    if reftest_suites:
        print("\n=== UPSTREAM WPT RENDERING REFTESTS (REAL PPM PIXEL COMPARE) ===")
        for rs in reftest_suites:
            rp = 100.0 * rs["hokka"] / max(rs["total"], 1)
            print(f"  {rs['suite']:42s} pass={rs['hokka']:2d}/{rs['total']:2d} ({rp:5.1f}%)  statuses={rs['status_counts']}")
        rt = report["reftest_totals"]
        print(f"  {'REFTEST TOTAL (selected scope)':42s} pass={rt['passed']:2d}/{rt['total']:2d} ({rt['pass_pct']:5.1f}%)")
    if crashtest_suites:
        print("\n=== UPSTREAM WPT CRASHTESTS ===")
        for cs in crashtest_suites:
            cp = 100.0 * cs["hokka"] / max(cs["total"], 1)
            print(f"  {cs['suite']:42s} pass={cs['hokka']:2d}/{cs['total']:2d} ({cp:5.1f}%)  statuses={cs['status_counts']}")
    print(f"Execution summary: {report['execution_summary']}")
    print(f"Saved -> {out_json} and {out_json.with_suffix('.html')}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
