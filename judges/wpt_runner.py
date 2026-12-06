#!/usr/bin/env python3
# ============================================================================
# judges/wpt_runner.py — Genuine upstream WPT conformance judge
# ============================================================================
#
# WHY
#   Measures Hokka's real web-platform conformance against upstream
#   web-platform-tests/wpt (pinned in judges/wpt_manifest.json) alongside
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

ROOT = Path(__file__).resolve().parent.parent
WPT_DIR = ROOT / ".toolchain" / "wpt"
MANIFEST_PATH = ROOT / "judges" / "wpt_manifest.json"
CLI = ROOT / "build" / "hokka"
OUT_JSON = ROOT / "build" / "wpt-report.json"

MIME_TYPES = {
    ".html": "text/html; charset=utf-8",
    ".htm": "text/html; charset=utf-8",
    ".xhtml": "application/xhtml+xml; charset=utf-8",
    ".xml": "application/xml; charset=utf-8",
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
    """Extracts a missing API identifier from common V8 TypeError/ReferenceError messages."""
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
            return m.group(1)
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
                    js_rel = path[:-5] + ".js"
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
            "harness_status": "TIMEOUT",
            "harness_message": f"process timeout after {timeout_s}s",
            "harness_stack": None,
            "missing_api": None,
            "duration_ms": round((time.monotonic() - t0) * 1000.0, 1),
            "tests": [],
        }

    dur_ms = round((time.monotonic() - t0) * 1000.0, 1)
    if res.returncode != 0:
        return {
            "harness_status": "CRASH" if res.returncode < 0 else "ERROR",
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
    return {
        "harness_status": data.get("harness_status", "ERROR"),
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

    total = expected_total if (expected_total and len(subtest_ids) < expected_total) else len(subtest_ids)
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

    # If Hokka errored at harness level before registering subtests, account for NOTRUN.
    if total > len(subtest_ids):
        h_counts["NOTRUN"] += total - len(subtest_ids)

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
                ref = (WPT_DIR / href.lstrip("/")) if href.startswith("/") else (html_path.parent / href)
                return rel, ref.resolve()
    return None, None


def render_ppm_bytes(html_path: Path, width: int = 800, height: int = 600) -> tuple[str, bytes | None, str | None]:
    """Renders `html_path` via Hokka's real CLI PPM renderer and returns (status, rgb_bytes, err)."""
    with tempfile.NamedTemporaryFile(suffix=".ppm", delete=False) as tf:
        out_ppm = Path(tf.name)
    try:
        cmd = [str(CLI), "--render-ppm", str(html_path), str(out_ppm), "--width", str(width), "--height", str(height)]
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


def run_reftest_suite(label: str, files: list[str]) -> dict:
    """Executes genuine upstream WPT reftests via real PPM pixel comparison in Hokka."""
    counts = Counter()
    cases = []
    for rel_file in files:
        fpath = WPT_DIR / rel_file
        if not fpath.is_file():
            counts["NOT_EXECUTED"] += 1
            cases.append({"file": rel_file, "status": "NOT_EXECUTED", "detail": "missing from WPT checkout"})
            continue
        rel_kind, ref_path = parse_reftest_link(fpath)
        if not rel_kind or not ref_path or not ref_path.is_file():
            counts["UNSUPPORTED"] += 1
            cases.append({"file": rel_file, "status": "UNSUPPORTED", "detail": "no local match/mismatch reference"})
            continue
        st_a, pix_a, err_a = render_ppm_bytes(fpath)
        st_b, pix_b, err_b = render_ppm_bytes(ref_path)
        if st_a != "OK" or st_b != "OK" or pix_a is None or pix_b is None:
            st = "TIMEOUT" if "TIMEOUT" in (st_a, st_b) else "HARNESS_ERROR"
            counts[st] += 1
            cases.append({"file": rel_file, "status": st, "detail": err_a or err_b})
            continue
        total_px = len(pix_a) // 3
        if pix_a == pix_b:
            diff_px = 0
        else:
            diff_px = sum(
                1 for i in range(0, min(len(pix_a), len(pix_b)), 3)
                if pix_a[i:i + 3] != pix_b[i:i + 3]
            )
        passed = (diff_px == 0) if rel_kind == "match" else (diff_px > 0)
        status = "PASS" if passed else "FAIL"
        counts[status] += 1
        cases.append({
            "file": rel_file,
            "ref": str(ref_path.relative_to(WPT_DIR)),
            "rel": rel_kind,
            "status": status,
            "diff_pixels": diff_px,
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


def main() -> int:
    ap = argparse.ArgumentParser(description="Hokka genuine upstream WPT runner")
    ap.add_argument("--hokka-only", action="store_true", help="Skip Chromium/Firefox for fast local iteration")
    ap.add_argument(
        "--suite",
        choices=["all", "url", "dom_nodes", "dom_events", "encoding", "wasm_jsapi", "reftests"],
        default="all",
    )
    args = ap.parse_args()

    if not WPT_DIR.exists():
        print(f"error: upstream WPT not found at {WPT_DIR}", file=sys.stderr)
        return 1

    manifest = json.loads(MANIFEST_PATH.read_text(encoding="utf-8"))
    wpt_rev = subprocess.check_output(["git", "-C", str(WPT_DIR), "rev-parse", "--short", "HEAD"], text=True).strip()
    suites = []
    all_404s = []

    if args.suite in ("all", "url"):
        print("Running WPT url/resources/urltestdata.json (915 vectors)...", flush=True)
        suites.append(run_url_suite(args.hokka_only))

    for key in ("dom_nodes", "dom_events", "encoding", "wasm_jsapi"):
        if args.suite not in ("all", key):
            continue
        spec = manifest["suites"][key]
        files = spec["files"]
        missing_local = [
            f for f in files
            if not (WPT_DIR / f).is_file()
            and not (f.endswith(".any.html") and (WPT_DIR / (f[:-5] + ".js")).is_file())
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
        for rkey, rspec in manifest["reftests"].items():
            print(f"Running {rspec['label']} ({len(rspec['files'])} reftests, real PPM pixel compare)...", flush=True)
            reftest_suites.append(run_reftest_suite(rspec["label"], rspec["files"]))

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

    report = {
        "wpt_commit": wpt_rev,
        "harness": "upstream /resources/testharness.js (unmodified) + real PPM reftest comparison",
        "scope_disclaimer": "Selected pinned suites only; not overall web compatibility.",
        "unexpected_404s": sorted(set(all_404s)),
        "suites": suites,
        "reftest_suites": reftest_suites,
        "reftest_totals": {
            "total": ref_tot,
            "passed": ref_pass,
            "pass_pct": round(100.0 * ref_pass / max(ref_tot, 1), 1) if ref_tot else 0.0,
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
    OUT_JSON.parent.mkdir(parents=True, exist_ok=True)
    OUT_JSON.write_text(json.dumps(report, indent=2), encoding="utf-8")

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
    print(f"Saved -> {OUT_JSON.relative_to(ROOT)}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
