#!/usr/bin/env python3
# ============================================================================
# judges/m2_net_judge.py — M2 Network, URL resolution, external CSS & security
# ============================================================================
#
# WHY
#   Verifies M2 navigation capabilities against a deterministic local HTTP
#   server (never depending on external internet flakiness): URL resolution,
#   redirects, external stylesheet loading, link hit-testing, HTTP error codes,
#   and broker security policy enforcement [M:M2] [M:I10].
#
# WHAT
#   Spins up a local ThreadingHTTPServer on 127.0.0.1 and drives `build/hokka`
#   through URL resolution, HTTP 200/302/404, external CSS, hit-testing, and
#   the 16 MiB body cap, ten-redirect limit, scheme, HTTP-to-file and LOCAL_ONLY denials with no
#   document output or extra diagnostics. Each denial permits only its exact
#   loopback GET sequence, counting overlong request lines, other rejected
#   requests (even on disconnect) and non-GET methods. Malformed URLs count
#   without storing their text. Absolute and scheme-relative redirects with
#   userinfo and redirects to files must fail even after a safe hop.
#   File and userinfo denials cover HTTP 301, 302, 303, 307 and 308.
#   Local file paths must not truncate at encoded NUL or buffer limits.
#   Open errors must not leak raw or decoded paths or inject CR/LF, with either
#   userinfo, a query or a fragment alone triggering redaction even on scheme denial.
#   Encoded NUL in a query or fragment must not invalidate a valid path.
#   Successful commands emit no diagnostics. Loads visit only the expected
#   hops, document and stylesheet.
#   HTTP 404 and denied redirect requests preserve queries and omit fragments.
#   A safe hop before a file denial must send only its own query, not the source query.
#   Each CLI run has a 30-second deadline. Timeout failures omit the URL.
#   Denial mismatches identify the case by number, never by URL or raw output.
#   Errors and URL results end in one LF or CRLF, never a bare CR or Unicode line separator.
#   Diagnostics omit file, content, filesystem and view-source URLs, blob handles, inline documents and scripts,
#   phone, SIP, XMPP, Skype, FaceTime and email recipients, SMS/MMS bodies, geo: coordinates,
#   SMB/CIFS/NFS/AFP and WebDAV shares, SSH/SCP/SFTP and rsync paths, repository URLs over SSH,
#   PostgreSQL, MySQL, MSSQL, SQLite and DuckDB URLs with or without drivers,
#   Redis and MongoDB URLs, local and IMAP mailbox paths,
#   POP3 message selectors, mail message and content IDs,
#   OTP provisioning and migration URLs, wrapped private targets obscured by spaces, Braille blanks or joiners,
#   malformed UTF-8, URLs over 160 bytes,
#   percent signs, userinfo, path assignments, private URLs in path parameters, lists, quotes and brackets, queries, fragments and
#   ASCII and C1 controls, soft hyphens, Unicode line breaks, invisible operators,
#   Hangul fillers, bidi, combining grapheme joiner, interlinear annotation and legacy formatting controls.
#
# MONOGRAPH   [M:M2] [M:I10] [M:0.5.2§4.1] [M:0.5.2§12.1]
# ============================================================================
import http.server
import json
import subprocess
import sys
import threading
from pathlib import Path
from urllib.parse import urlsplit

ROOT = Path(__file__).resolve().parent.parent
CLI = ROOT / "build" / "hokka"
FILE_TARGET = (ROOT / "README.md").as_uri()
MAX_LABEL_BYTES = 160
REDIRECTS = {"/redir": "/index.html", "/redir-file": FILE_TARGET}
REDIRECT_STATUSES = {}
REDIRECTS["/redir-via-local-file"] = "/redir-file"
REDIRECTS["/redir-via-local"] = "/redir-relative-userinfo"
REDIRECTS["/redir-via-local?token=source-marker"] = "/redir-relative-userinfo"
REDIRECTS["/redir-via-local-absolute"] = "/redir-userinfo"
REDIRECTS["/redir-file?token=source-marker"] = FILE_TARGET
REDIRECTS["/redir-missing"] = "/missing-query?token=query-marker#fragment-marker"
REDIRECTS["/redir-missing?token=source-marker"] = REDIRECTS["/redir-missing"]
# Enter the same finite chain at either side of the broker's ten-hop limit.
for remaining in range(2, 12):
    REDIRECTS[f"/redir-{remaining}"] = "/redir" if remaining == 2 else f"/redir-{remaining - 1}"

PAGES = {
    "/index.html": (
        200, "text/html; charset=utf-8",
        """<!doctype html><html lang="en"><head>
        <title>M2 Home</title>
        <link rel="stylesheet" href="/assets/theme.css">
        </head><body>
        <h1>M2 Navigation</h1>
        <p class="ext-styled">External CSS applied</p>
        <p><a href="docs/page2.html">Go to Page 2</a></p>
        </body></html>"""
    ),
    "/assets/theme.css": (
        200, "text/css",
        ".ext-styled { color: #0077cc; }"
    ),
    "/docs/page2.html": (
        200, "text/html; charset=utf-8",
        "<!doctype html><html lang='en'><head><title>Page Two</title></head>"
        "<body><h1>Arrived at Page 2</h1><p><a href='../index.html'>Back Home</a></p></body></html>"
    ),
}


class Handler(http.server.BaseHTTPRequestHandler):
    userinfo_requested = threading.Event()
    request_targets: list[str] = []

    def log_message(self, fmt, *args):
        pass

    # The server rejects overlong request lines before calling parse_request.
    def send_error(self, code, message=None, explain=None):
        if code == 414 and not self.requestline:
            self.request_targets.append("[invalid request]")
        super().send_error(code, message, explain)

    # Count contact before method dispatch, even if the server responds 501.
    def parse_request(self):
        # A peer can disconnect while the parser sends its error response.
        parsed = False
        try:
            parsed = super().parse_request()
        finally:
            if not parsed:
                self.request_targets.append("[invalid request]")
        if not parsed:
            return False
        # self.path collapses leading slashes, hiding //redir as /redir.
        target = self.requestline.split()[1]
        # A rejected method must not count as the expected GET at that path.
        if self.command != "GET":
            target = f"{self.command} {target}"
        # Keep the forbidden target guarded even outside the denial cases.
        try:
            if urlsplit(self.path).path == "/userinfo-target":
                self.userinfo_requested.set()
        except ValueError:
            self.request_targets.append("[invalid request]")
            self.send_error(400)
            return False
        self.request_targets.append(target)
        return True

    # Stream both sides of the inclusive body limit in bounded chunks.
    def do_GET(self):
        if self.path in ("/at-limit", "/oversized"):
            self.send_response(200)
            self.send_header("Content-Type", "text/html")
            self.end_headers()
            # No Content-Length: enforce the cap on received bytes alone.
            chunk = b" " * (64 * 1024)
            for _ in range(16 * 1024 * 1024 // len(chunk) - 1):
                self.wfile.write(chunk)
            # EOF closes the title so truncating even one byte changes it.
            self.wfile.write(b"<title>limit".rjust(len(chunk)))
            if self.path == "/oversized":
                self.wfile.write(b"x")
            return
        if self.path in REDIRECTS:
            self.send_response(REDIRECT_STATUSES.get(self.path, 302))
            self.send_header("Location", REDIRECTS[self.path])
            self.end_headers()
            return
        if self.path in PAGES:
            code, ctype, body = PAGES[self.path]
            b = body.encode("utf-8")
            self.send_response(code)
            self.send_header("Content-Type", ctype)
            self.send_header("Content-Length", str(len(b)))
            self.end_headers()
            self.wfile.write(b)
            return
        # A distinct query path prevents a dropped query from matching /missing.
        if self.path not in ("/missing-query?token=query-marker", "/missing"):
            self.send_error(400)
            return
        self.send_response(404)
        self.end_headers()
        self.wfile.write(b"Not Found")


# Pass UTF-8 bytes on POSIX even under an ASCII locale; Windows uses wide argv.
def run(args: list[str], expect_rc: int = 0) -> subprocess.CompletedProcess[str]:
    arguments = args if sys.platform == "win32" else [arg.encode("utf-8", "surrogateescape") for arg in args]
    # Text mode silently turns a bare carriage return into a valid newline.
    try:
        res = subprocess.run([str(CLI), *arguments], capture_output=True, timeout=30)
    except subprocess.TimeoutExpired:
        # TimeoutExpired includes the full command, including sensitive URLs.
        raise AssertionError(f"hokka {args[0]} timed out") from None
    if res.returncode != expect_rc:
        raise AssertionError(f"hokka {args[0]} exited {res.returncode} (expected {expect_rc})")
    if expect_rc == 0 and res.stderr:
        raise AssertionError(f"unexpected stderr on successful {args[0]}")
    return subprocess.CompletedProcess(res.args, res.returncode, res.stdout.decode("utf-8"),
                                       res.stderr.decode("utf-8").replace("\r\n", "\n"))


# Compare exact targets without copying query strings into failure logs.
def check_requests(expected: list[str]):
    actual = Handler.request_targets
    if len(actual) != len(expected):
        raise AssertionError(f"loopback sequence mismatch: expected {len(expected)} requests, got {len(actual)}")
    for position, (received, required) in enumerate(zip(actual, expected), start=1):
        if received != required:
            raise AssertionError(f"loopback request {position} differs from expected method or target")


# Remove only the CLI line ending so unexpected URL whitespace fails comparison.
def read_url_result(arguments: list[str]) -> str:
    output = run(arguments).stdout
    if not output.endswith("\n"):
        raise AssertionError(f"missing line ending on {arguments[0]} result")
    return output[:-2] if output.endswith("\r\n") else output[:-1]


# Check relative references against their exact resolved URLs.
def test_url_resolution():
    cases = [
        ("https://example.org/a/b/c.html", "d.html", "https://example.org/a/b/d.html"),
        ("https://example.org/a/b/c.html", "../x.html", "https://example.org/a/x.html"),
        ("https://example.org/a/b/c.html", "/root.css", "https://example.org/root.css"),
        ("https://example.org/a/b/c.html", "//cdn.example.org/s.css", "https://cdn.example.org/s.css"),
        ("https://example.org/a/b/c.html", "#sec2", "https://example.org/a/b/c.html#sec2"),
        ("https://example.org/a/b/c.html", "?k=1", "https://example.org/a/b/c.html?k=1"),
        ("file:///tmp/dir/index.html", "../other.html", "file:///tmp/other.html"),
    ]
    for case_number, (base, rel, expect) in enumerate(cases, start=1):
        got = read_url_result(["--resolve", base, rel])
        if got != expect:
            raise AssertionError(f"URL resolution mismatch in case {case_number}")
    print(f"[PASS] M2-URL: {len(cases)} RFC 3986 relative URL resolution cases")


def main() -> int:
    if not CLI.exists():
        print(f"error: {CLI} not found", file=sys.stderr)
        return 1

    test_url_resolution()

    srv = http.server.ThreadingHTTPServer(("127.0.0.1", 0), Handler)
    port = srv.server_address[1]
    Handler.userinfo_requested.clear()
    userinfo_target = f"http://localhost:fixture-marker@127.0.0.1:{port}/userinfo-target"
    REDIRECTS["/redir-userinfo"] = userinfo_target
    REDIRECTS["/redir-relative-userinfo"] = userinfo_target.removeprefix("http:")
    t = threading.Thread(target=srv.serve_forever, daemon=True)
    t.start()
    base = f"http://127.0.0.1:{port}"

    try:
        # 1. HTTP 200 + external stylesheet fetched and applied
        home_targets = ["/index.html", "/assets/theme.css"]
        Handler.request_targets.clear()
        sc = json.loads(run(["--scene", f"{base}/index.html", "--width", "800"]).stdout)
        check_requests(home_targets)
        styled = [it for it in sc["items"] if it["kind"] == "text" and "External CSS" in it.get("text", "")]
        if not styled:
            raise AssertionError("external CSS paragraph missing")
        if styled[0]["color"] != 0xFF0077CC:
            raise AssertionError(f"external CSS color not applied: {styled[0]['color']:#x}")
        print("[PASS] M2-HTTP-1: HTTP 200 fetch + external <link rel=stylesheet> applied to Scene IR")

        # 2. The same title is reachable even if the broker skips hops.
        allowed_chain = [f"/redir-{remaining}" for remaining in range(11, 1, -1)] + ["/redir"]
        for hops in (1, 10):
            path = allowed_chain[-hops]
            expected_targets = allowed_chain[-hops:] + home_targets
            Handler.request_targets.clear()
            sem = json.loads(run(["--semantic", base + path]).stdout)
            check_requests(expected_targets)
            if sem["document"]["title"] != "M2 Home":
                raise AssertionError(f"expected M2 Home title after {hops} redirects")
        print("[PASS] M2-HTTP-2: one and ten HTTP 302 redirects followed cleanly")

        # 3. Link hit-testing + navigation to resolved page 2
        link_item = [it for it in sc["items"] if it["kind"] == "text" and "Go to Page 2" in it.get("text", "")][0]
        hx = link_item["x"] + 5
        hy = link_item["y"] + 5
        Handler.request_targets.clear()
        href = read_url_result(["--hit-test", f"{base}/index.html", str(hx), str(hy), "--width", "800"])
        check_requests(home_targets)
        if href != "docs/page2.html":
            raise AssertionError("hit-test did not return the Page Two link")
        Handler.request_targets.clear()
        next_url = read_url_result(["--resolve", f"{base}/index.html", href])
        check_requests([])
        if next_url != f"{base}/docs/page2.html":
            raise AssertionError("Page Two navigation URL mismatch")
        sem2 = json.loads(run(["--semantic", next_url]).stdout)
        check_requests(["/docs/page2.html"])
        if sem2["document"]["title"] != "Page Two":
            raise AssertionError("expected Page Two title after link navigation")
        print("[PASS] M2-HTTP-3: Scene IR link hit-testing -> URL resolve -> Page 2 navigation")

        # 4. Other fetch failures also exit 1; reject them and any partial document.
        missing_url = f"{base}/missing"
        # A failed redirect must report the original URL, not its sensitive Location.
        redirect_url = f"{base}/redir-missing"
        source_target = "/redir-missing?token=source-marker"
        # A query must not mask a fragment leak after a real HTTP exchange.
        query_target = "/missing-query?token=query-marker"
        for url, label, expected_targets in (
            (missing_url, missing_url, ["/missing"]),
            (redirect_url, redirect_url, ["/redir-missing", query_target]),
            # Only the first hop receives the source query; diagnostics receive neither query.
            (base + source_target, "[redacted]", [source_target, query_target]),
            # A fragment on the original URL must stay off the wire and out of diagnostics.
            (redirect_url + "#source-marker", "[redacted]", ["/redir-missing", query_target]),
            (base + query_target, "[redacted]", [query_target]),
            (missing_url + "#fragment-marker", "[redacted]", ["/missing"]),
        ):
            Handler.request_targets.clear()
            missing = run(["--semantic", url], expect_rc=1)
            expected_error = f"error: fetch failed for {label}: HTTP 404"
            if missing.stdout or missing.stderr != expected_error + "\n":
                raise AssertionError(f"expected only {expected_error!r} and no document output")
            # A correct final 404 must not hide an extra request or a skipped hop.
            check_requests(expected_targets)
        print("[PASS] M2-HTTP-4: HTTP 404 reported without query or fragment disclosure or document output")

        Handler.request_targets.clear()
        boundary = json.loads(run(["--semantic", f"{base}/at-limit"]).stdout)
        check_requests(["/at-limit"])
        if boundary["document"]["title"] != "limit":
            raise AssertionError("truncated response at the 16 MiB limit")
        print("[PASS] M2-HTTP-5: exactly 16 MiB received through the final byte")

        # Decode the filename, not the query or fragment that follows it.
        fixture_url = (ROOT / "tests" / "semantic_integration.html").as_uri()
        encoded_url = fixture_url.removesuffix(".html") + "%2Ehtml"
        Handler.request_targets.clear()
        for suffix in ("?ignored=%00", "#%00"):
            document = json.loads(run(["--semantic", encoded_url + suffix]).stdout)
            if document["document"]["title"] != "Accessible names":
                raise AssertionError("wrong document for encoded file URL")
        check_requests([])
        print("[PASS] M2-FILE-1: encoded file path ignores query and fragment")

        # 6. An unrelated fetch failure also exits 1; require each broker denial.
        blocked_hosts = (
            "https://example.com/",
            "https://example.com/\u200djoined\u2060text",
            "https://example.com/\u115e\u1161\u3163\u3165\uffa1",
            "https://example.com/\u00a0space",
            "https://example.com/\u0800\ud7ff\U00010000\U0010ffff",
            "https://example.com/".ljust(157, "x") + "\u20ac",
            "http://localhost.invalid/",
            "http://127.0.0.1.invalid/",
        )
        scheme_denial = "blocked URL scheme (only http, https, file allowed)"
        denials = [("javascript:alert(1)" + suffix, scheme_denial, [])
                   for suffix in ("", "?token=query-marker", "#fragment-marker")]
        denials.append(("ftp://user:marker@localhost/", scheme_denial, []))
        denials.extend((url, scheme_denial, []) for url in (
            "ftp://example.com/100%", "ftp://example.com/100",
            "ftp://example.invalid/open;token=private-marker", "ftp://example.invalid/open;token",
            "data:,private-marker", "DaTa:text/plain,private-marker", "  DATA:,private-marker",
            "  JaVaScRiPt:private-marker", "javascriptx:visible-marker",
            "BlOb:https://example.invalid/private-marker", "  blob:null/private-marker",
            "blobx:visible-marker", "  FiLe:///private-marker", "filex:visible-marker",
            "SmB://server.invalid/private-share", "smbx:visible-marker",
            "CiFs://server.invalid/private-share", "cifsx:visible-marker",
            "NfS://server.invalid/private-share", "nfsx:visible-marker",
            "AfP://server.invalid/private-share", "afpx:visible-marker",
            "DaV://server.invalid/private-share", "davx:visible-marker",
            "DaVs://server.invalid/private-share", "davsx:visible-marker",
            "WebDAV://server.invalid/private-share", "webdavx:visible-marker",
            "WebDAVs://server.invalid/private-share", "webdavsx:visible-marker",
            "ScP://server.invalid/private-path", "scpx:visible-marker",
            "SsH://server.invalid/private-path", "sshx:visible-marker",
            "RsYnC://server.invalid/private-module/path", "rsyncx:visible-marker",
            "Git+SSH://server.invalid/private-repo", "git+sshx:visible-marker",
            "Hg+SsH://server.invalid/private-repo", "hg+sshx:visible-marker",
            "SsH+GiT://server.invalid/private-repo", "ssh+gitx:visible-marker",
            "SsH+Hg://server.invalid/private-repo", "sshx+hg://server.invalid/public",
            "SvN+SsH://server.invalid/private-repo", "svn+sshx:visible-marker",
            "SfTp://server.invalid/private-path", "sftpx:visible-marker",
            "content://provider/private-marker", "  CoNtEnT://provider/private-marker",
            "contentx:visible-marker",
            "jar:file:///private-marker.jar!/index.html",
            "  JaR:file:///C:/private-marker.jar!/index.html", "jarx:visible-marker",
            "zip:file:///C:/private-marker.zip!/index.html",
            "  ZiP:d:private-marker.zip!/index.html", "zipx:visible-marker",
            "view-source:file:///private-marker", "  View-Source:data:,private-marker",
            "view-sourcex:visible-marker", "web+demo.2-x:visible-marker", "  de:visible-marker",
            "outer:\u2801visible-marker",
            "filesystem:file:///temporary/private-marker",
            "  FileSystem:https://example.invalid/persistent/private-marker",
            "filesystemx:visible-marker",
            "sip:private-marker", "  SiPs:private-marker", "sipsx:visible-marker",
            "xmpp:private-alias", "  XmPp:private-alias", "xmppx:visible-marker",
            "im:private-alias", "  PrEs:private-alias", "imx:visible-marker", "presx:visible-marker",
            "skype:private-alias", "  SkYpE:private-alias", "skypex:visible-marker",
            "  TeL:+12025550123", "telx:visible-marker",
            "callto:private-marker", "  CaLlTo:private-alias", "calltox:visible-marker",
            "TeLpRoMpT:12025550123", "telpromptx:visible-marker",
            "BiTcOiN:private-recipient", "bitcoinx:visible-marker",
            "EtHeReUm:private-recipient", "ethereumx:visible-marker",
            "LiGhTnInG:private-invoice", "lightningx:visible-marker",
            "MoNeRo:private-recipient", "monerox:visible-marker",
            "WtAi://wp/mc;12025550123", "wtaix:visible-marker",
            "fax:private-marker", "  FaX:private-marker", "faxx:visible-marker",
            "matrix:u/private-marker:example.org", "matrixx:visible-marker",
            "irc://example.invalid/private-channel", "ircx:visible-marker",
            "ircs://example.invalid/private-channel", "ircsx:visible-marker",
            "SmS:+12025550123", "smsx:visible-marker",
            "facetime:private-alias", "  FaceTime-Audio:123", "facetime-audiox:visible-marker",
            "mailto:private-alias", "  MaIlTo:user%40example.invalid", "mailtox:visible-marker",
            "MiD:private-message", "midpoint:visible-marker",
            "CiD:private-content", "cidx:visible-marker",
            "MaIlBoX://local/private-folder", "mailboxx:visible-marker",
            "LdAp://directory.invalid/private", "ldapx:visible-marker",
            "LdApS://directory.invalid/private", "ldapsx:visible-marker",
            "LdApI://local/private", "ldapix:visible-marker",
            "PostgreSQL://db.invalid/private-db", "postgresqlx:visible-marker",
            "Postgres://db.invalid/private-db", "postgresx:visible-marker",
            "MySQL://db.invalid/private-db", "mysql-test:visible-marker",
            "MySQLX://db.invalid/private-db", "mysqlxx:visible-marker",
            "PostgreSQL+Psycopg://db.invalid/private-db", "postgresqlx+driver://db.invalid/open",
            "MySQL+PyMySQL://db.invalid/private-db", "mysql+driver:visible-marker",
            "MSSQL://db.invalid/private-db", "mssqlx:visible-marker",
            "MSSQL+PyODBC://db.invalid/private-db", "mssql+driver:visible-marker",
            "SQLite:folder/private.db", "sqlitex:visible-marker",
            "DuckDB:///folder/private.db", "duckdbx:visible-marker",
            "DuckDB+Driver://folder/private.db", "duckdb+driver:visible-marker",
            "SQLite+PySQLite://private.db", "sqlite+driver:visible-marker",
            "Redis://cache.invalid/12", "redis-test:visible-marker",
            "ReDiSs://cache.invalid/13", "redissx:visible-marker",
            "MongoDB://db.invalid/private-db", "mongodbx:visible-marker",
            "MongoDB+SRV://db.invalid/private-db", "mongodb+srvx:visible-marker",
            "ImAp://mail.invalid/private-folder", "imapx:visible-marker",
            "IMAPS://mail.invalid/private-folder", "imapsx:visible-marker",
            "PoP3://mail.invalid/123", "pop3x:visible-marker",
            "POP3S://mail.invalid/456", "pop3sx:visible-marker",
            "SmTp:private-recipient", "smtpx:visible-marker",
            "SMTPS:private-recipient", "smtpsx:visible-marker",
            "NeWs:private-group", "newsx:visible-marker",
            "NnTp://host.invalid/private-group/1", "nntpx:visible-marker",
            "NNTPS://host.invalid/private-group/2", "nntpsx:visible-marker",
            "geo:0,0", "  GeO:1.25,-2.5;u=10", "geox:visible-marker",
            "  SmStO:123:private-message", "smstox:visible-marker",
            "mms:123", "mmsx:visible-marker", "MmStO:123:private-message", "mmstox:visible-marker",
            "otpauth://totp/private-label", "  OtPaUtH://hotp/private-label", "otpauthx:visible-marker",
            "otpauth-migration://offline/private-marker", "otpauth-migrationx:visible-marker",
            "outer://host.invalid/telx:visible-marker",
            "archive://example.invalid/list/public,otpauthx:visible-marker",
            "archive://example.invalid/open(otpauthx:visible-marker)",
            'archive://example.invalid/open"otpauthx:visible-marker"',
            "archive:open<otpauthx:visible-marker>",
            "archive:custom+otpauth:visible-marker",
        ))
        nested_private = ("archive:FiLe:///private-marker", "outer:inner: file:///private-marker",
                          "archive://example.invalid/open/target=otpauth:private-marker",
                          "archive://example.invalid/open;otpauth:private-marker",
                          "archive://example.invalid/list/public,otpauth:private-marker",
                          "archive://example.invalid/open(otpauth:private-marker)",
                          "archive://example.invalid/open[otpauth:private-marker]",
                          "archive://example.invalid/open{otpauth:private-marker}",
                          "archive://example.invalid/open'otpauth:private-marker'",
                          'archive://example.invalid/open"otpauth:private-marker"',
                          "archive://example.invalid/open`otpauth:private-marker`",
                          "archive:open<otpauth:private-marker>",
                          "archive:[target]mailto:private-marker",
                          "archive:public!tel:private-marker",
                          "outer:mid:private-message", "outer:cid:private-content",
                          "outer:mailbox://local/private-folder",
                          "outer:archive/ldap://directory.invalid/private",
                          "outer:archive/ldaps://directory.invalid/private",
                          "outer:archive/ldapi://local/private",
                          "outer:archive/postgresql://db.invalid/private-db",
                          "outer:archive/postgres://db.invalid/private-db",
                          "outer:archive/mysql://db.invalid/private-db",
                          "outer:archive/mysqlx://db.invalid/private-db",
                          "outer:archive/postgresql+asyncpg://db.invalid/private-db",
                          "outer:archive/postgres+driver://db.invalid/private-db",
                          "outer:archive/mysql+mysqldb://db.invalid/private-db",
                          "outer:archive/mssql://db.invalid/private-db",
                          "outer:archive/mssql+pymssql://db.invalid/private-db",
                          "outer:archive/sqlite:private.db",
                          "jdbc:duckdb:folder/private.db",
                          "outer:archive/duckdb+driver://folder/private.db",
                          "outer:archive/sqlite+aiosqlite://private.db",
                          "outer:archive/redis://cache.invalid/12",
                          "outer:archive/rediss://cache.invalid/13",
                          "outer:archive/mongodb://db.invalid/private-db",
                          "outer:archive/mongodb+srv://db.invalid/private-db",
                          "outer:imap://mail.invalid/private-folder",
                          "outer:imaps://mail.invalid/private-folder",
                          "outer:pop3://mail.invalid/123",
                          "outer:pop3s://mail.invalid/456",
                          "outer:smtp:private-recipient", "outer:smtps:private-recipient",
                          "outer:news:private-group", "outer:nntp://host.invalid/private-group/1",
                          "outer:nntps://host.invalid/private-group/2",
                          "outer:telprompt:12025550123",
                          "outer:bitcoin:private-recipient",
                          "outer:ethereum:private-recipient",
                          "outer:lightning:private-invoice",
                          "outer:monero:private-recipient",
                          "outer:WtAi://wp/mc;12025550123",
                          "wrap:FaX:private-marker",
                          "wrap:OtPaUtH-Migration://offline/private-marker",
                          "wrap:Im:private-alias", "wrap:pres:private-alias",
                          "wrap:MaTrIx:u/private-marker:example.org",
                          "wrap:IrC://example.invalid/private-channel",
                          "wrap:IrCs://example.invalid/private-channel",
                          # No leading slash: path redaction must not mask a missed file: scheme.
                          "archive:FiLe:private-marker",
                          "outer:archive/FiLe:private-marker",
                          "outer:smb://server.invalid/private-share",
                          "outer:archive/cifs://server.invalid/private-share",
                          "outer:nfs://server.invalid/private-share",
                          "outer:archive/afp://server.invalid/private-share",
                          "outer:dav://server.invalid/private-share",
                          "outer:archive/davs://server.invalid/private-share",
                          "outer:archive/webdav://server.invalid/private-share",
                          "outer:webdavs://server.invalid/private-share",
                          "outer:archive/scp://server.invalid/private-path",
                          "outer: ssh://server.invalid/private-path",
                          "outer:archive/rsync://server.invalid/private-module/path",
                          "outer:archive/git+ssh://server.invalid/private-repo",
                          "outer:archive/hg+ssh://server.invalid/private-repo",
                          "outer:archive/ssh+git://server.invalid/private-repo",
                          "outer:archive/ssh+svn://server.invalid/private-repo",
                          "outer:svn+ssh://server.invalid/private-repo",
                          "outer:sftp://server.invalid/private-path",
                          "archive://example.invalid/list/public&otpauth:private-marker",
                          "archive://example.invalid/list/public|otpauth:private-marker",
                          "outer://host.invalid/TeL:12025550123",
                          "outer://host.invalid/path/fi\u2800le:private-marker",
                          "archive:\u00a0file:private-marker",
                          "archive:file\u00a0:private-marker",
                          "archive:fi le:private-marker",
                          "outer:fi\u2800le:private-marker", "outer:\u2800mailto:private-alias",
                          "outer://d\u00a0a t\u3000a:,private-marker",
                          "outer://data \u3000:,private-marker",
                          "archive:// \u00a0/home/private-marker",
                          "outer:\u1680\u2000\u200a //\u202f\u205f\u3000data:,private-marker",
                          "archive://file:///private-marker", r"outer:inner:\\C:\private-marker",
                          r"archive:\\private-host\private-marker",
                          r"wrapper:\Users\private\note",
                          "outer:inner: /home/private-marker", "archive:///home/private-marker",
                          "archive:// /home/private-marker", "outer:inner://  /private-marker",
                          "archive:%2Fhome%2Fprivate-marker", "outer:inner:file%3a%2fprivate-marker",
                          "archive:./private-marker", "outer:inner: ../private-marker",
                          "archive:.\u200d/private-marker", "outer:inner://.\ufe0f. /private-marker",
                          "archive:~/private-marker", "outer:inner: ~/private-marker",
                          "archive:~alice/private-marker", "outer:inner: ~test-user/private-marker",
                          "archive://./private-marker", "outer:inner://../private-marker",
                          "archive://~/private-marker", "outer:inner://~alice/private-marker",
                          "archive:C:/private-marker", "outer:inner: d:private-marker",
                          "archive:folder/C:private-marker", "archive:public,d:private-marker",
                          "archive:public,~/private-marker", "archive:public;../private-marker",
                          "archive:public|/home/private-marker", "archive:public&./private-marker",
                          "archive:public,(/home/private-marker)", "archive:[~/private-marker]",
                          'archive:"../private-marker"', "archive:{./private-marker}",
                          "archive:'~/private-marker'", "archive:< /home/private-marker>",
                          "archive:public,`/home/private-marker`", "archive:`../private-marker`",
                          "archive:“/home/private-marker”", "archive:‘../private-marker’",
                          "archive:public,„ ~/private-marker“",
                          "archive:«/home/private-marker»", "archive:»../private-marker«",
                          "archive:‹~/private-marker›", "archive:public,›./private-marker‹",
                          "archive:「/home/private-marker」", "archive:『../private-marker』",
                          "archive:【~/private-marker】", "archive:〔 ./private-marker〕",
                          "archive:public /home/private-marker", "archive:public ../private-marker",
                          "archive:public、/private-marker", "archive:public､../private-marker",
                          "archive:｢~/private-marker｣", "archive:public｣./private-marker",
                          "archive:public\u00a0~/private-marker", "archive:public\u3000./private-marker",
                          "archive:ZiP:/private-marker", "outer:inner: DaTa:,private-marker",
                          "outer:ma\u200cilto:private-marker", "outer:da\u200dta:,private-marker",
                          "outer:ma\ufe0filto:private-marker", "outer:da\U000e0100ta:,private-marker",
                          "outer:ma\u180bilto:private-marker", "outer:\U000e01ef/private-marker",
                          "outer:\u2060/private-marker", "outer:mailto:private-alias")
        # Arabic comma/semicolon and ideographic full stops delimit paths, not ordinary labels.
        separators = "\u060c\u061b\u3002\uff61"
        nested_private += tuple(f"archive:public{separator}/private-marker" for separator in separators)
        denials.extend((url, scheme_denial, []) for url in nested_private)
        denials.extend((f"archive:public{separator}label", scheme_denial, []) for separator in separators)
        denials.append(("outer:datax:visible-marker", scheme_denial, []))
        denials.append(("archive://example.invalid/list/public&otpauthx:visible-marker", scheme_denial, []))
        denials.append(("archive://example.invalid/list/public|otpauthx:visible-marker", scheme_denial, []))
        denials.append(("archive:filex:visible-marker", scheme_denial, []))
        denials.append(("archive://filex:visible-marker", scheme_denial, []))
        denials.append(("archive:de:visible-marker", scheme_denial, []))
        denials.append(("archive:~visible-marker", scheme_denial, []))
        denials.append(("archive:visible marker", scheme_denial, []))
        denials.append(("archive:`visible-marker`", scheme_denial, []))
        denials.append(("archive:“visible-marker”", scheme_denial, []))
        denials.append(("archive:«visible-marker»", scheme_denial, []))
        denials.append(("archive:「visible-marker」", scheme_denial, []))
        denials.append(("archive:public、｢visible-marker｣", scheme_denial, []))
        # Embedded URL whitespace defeats literal scheme matching; never echo the payload.
        split_schemes = ("otpa\tuth://totp/private-label", "da\nta:,private-marker", "ma\rilto:private-alias")
        denials.extend((url, scheme_denial, []) for url in split_schemes)
        # A colon anywhere makes the CLI try the scheme path instead of file:.
        local_paths = ("README.md/private-marker", "/README.md/private:marker",
                       r"C:\private-marker", "d:/private-marker", "C:private-marker",
                       "  d:private-marker",
                       "private report:marker", "2026:private-marker", "my_file:private-marker")
        denials.append((local_paths[0], "cannot open local file", []))
        denials.extend((path, scheme_denial, []) for path in local_paths[1:])
        denials.append((FILE_TARGET + "/private-marker", "cannot open local file", []))
        denials.append((FILE_TARGET + "%00ignored", "invalid local file path", []))
        denials.append((FILE_TARGET + "/%0Aforged?marker", "cannot open local file", []))
        denials.append((FILE_TARGET + "/%0Dforged#fragment-marker", "cannot open local file", []))
        # Reject oversized local paths with and without a query.
        for suffix in ("", "?marker"):
            denials.append(("file:///" + "x" * 4095 + suffix, "invalid local file path", []))
        # WinHTTP checks the next scheme explicitly; libcurl rejects it in transit.
        file_denial = "network error: Unsupported protocol"
        limit_denial = "network error: Number of redirects hit maximum amount"
        userinfo_denial = "network error: Login denied"
        if sys.platform == "win32":
            userinfo_denial = "redirect escaped LOCAL_ONLY policy: [redacted]"
            file_denial = "blocked URL scheme (only http, https allowed): [redacted]"
            limit_denial = "too many redirects (max 10)"
        # Ten redirects reach /redir; following its Location would be hop eleven.
        denials.append((f"{base}/oversized", "response exceeded 16 MiB limit", ["/oversized"]))
        for route, reason in (("/redir-file", file_denial), ("/redir-userinfo", userinfo_denial),
                              ("/redir-relative-userinfo", userinfo_denial)):
            # Keep the original 302 routes for multi-hop checks.
            for status in (301, 302, 303, 307, 308):
                path = route if status == 302 else f"{route}-{status}"
                REDIRECTS[path] = REDIRECTS[route]
                REDIRECT_STATUSES[path] = status
                denials.append((base + path, reason, [path]))
        # A query must not mask a missing fragment redaction on denial.
        denials.append((f"{base}/redir-file#fragment-marker", file_denial, ["/redir-file"]))
        file_request = "/redir-file?token=source-marker"
        denials.append((base + file_request, file_denial, [file_request]))
        denials.append((base + file_request + "#fragment-marker", file_denial, [file_request]))
        denials.append((f"{base}/redir-via-local-file", file_denial,
                        ["/redir-via-local-file", "/redir-file"]))
        # Both routes deny file access, so check the wire even on the expected error.
        initial_request = "/redir-via-local-file?token=initial-marker"
        REDIRECTS[initial_request] = file_request + "#fragment-marker"
        denials.append((base + initial_request, file_denial, [initial_request, file_request]))
        denials.append((f"{base}/redir-11", limit_denial, allowed_chain))

        # A safe first hop must not exempt the next Location from policy.
        denials.append((base + "/redir-via-local", userinfo_denial,
                        ["/redir-via-local", "/redir-relative-userinfo"]))
        # Only the first request may contain the query, even when the next hop fails.
        source_request = "/redir-via-local?token=source-marker"
        denials.append((base + source_request, userinfo_denial,
                        [source_request, "/redir-relative-userinfo"]))
        denials.append((base + "/redir-via-local-absolute", userinfo_denial,
                        ["/redir-via-local-absolute", "/redir-userinfo"]))
        sensitive_urls = (userinfo_target, "https://example.com/?token=query-marker",
                          "https://example.invalid/open;token=private-marker",
                          "https://example.com/private%3ftoken=private-marker",
                          "https://example.com/".ljust(161, "x"),
                          # 159 characters but 161 UTF-8 bytes: count bytes, not characters.
                          "https://example.com/".ljust(158, "x") + "\u20ac",
                          "https://example.com/".ljust(179, "x") + "\u20ac",
                          "https://example.com/#fragment-marker",
                          # NUL cannot occur in argv; bracket the remaining C0 range.
                          "https://example.com/\x01first-control",
                          "https://example.com/\nline-marker",
                          "https://example.com/\rreturn-marker",
                          "https://example.com/\x1b[31mcolor-marker",
                          "https://example.com/\x1flast-control",
                          "https://example.com/\x7fdelete-marker",
                          "https://example.com/\u0080first-control",
                          "https://example.com/\u0085next-line",
                          "https://example.com/\u009b31mcolor-marker",
                          "https://example.com/\u009flast-control",
                          "https://example.com/\u00adsoft-hyphen",
                          "https://example.com/a\u034fb",
                          "https://example.com/a\u115fb",
                          "https://example.com/a\u1160b",
                          "https://example.com/a\u3164b",
                          "https://example.com/a\uffa0b",
                          "https://example.com/\u180emongolian-vowel-separator",
                          "https://example.com/\u200bzero-width-space",
                          "https://example.com/\ufeffzero-width-no-break-space",
                          "https://example.com/\u2028line-separator",
                          "https://example.com/\u2029paragraph-separator")
        # Test each control alone so one redaction cannot mask a missed control.
        bidi_controls = "\u061c\u200e\u200f\u202a\u202b\u202c\u202d\u202e\u2066\u2067\u2068\u2069"
        invisible_operators = "\u2061\u2062\u2063\u2064"
        legacy_controls = "\u206a\u206b\u206c\u206d\u206e\u206f"
        annotation_controls = "\ufff9\ufffa\ufffb"
        # Language tag, printable tags across the UTF-8 boundary, and cancel tag.
        tag_controls = "\U000e0001\U000e0020\U000e003f\U000e0040\U000e007e\U000e007f"
        blocked_hosts += ("https://example.com/\U000e0100variation",)
        sensitive_urls += tuple(f"https://example.com/{control}marker"
                                for control in bidi_controls + invisible_operators + legacy_controls
                                + annotation_controls + tag_controls)
        # POSIX argv permits stray bytes, overlong encodings, surrogates and truncated scalars.
        if sys.platform != "win32":
            malformed = (b"\x9b", b"\xff", b"\xc0\xaf", b"\xe0\x80\x80", b"\xed\xa0\x80",
                         b"\xf0\x80\x80\x80", b"\xf4\x90\x80\x80", b"\xe2x", b"\xf0\x90")
            sensitive_urls += tuple("https://example.com/" + suffix.decode("utf-8", "surrogateescape")
                                    for suffix in malformed)
        denials.extend((url, "blocked by LOCAL_ONLY security policy: [redacted]", [])
                       for url in sensitive_urls)
        denials.extend((url, f"blocked by LOCAL_ONLY security policy: {url}", [])
                       for url in blocked_hosts)
        for case_number, (url, reason, expected_targets) in enumerate(denials, start=1):
            Handler.request_targets.clear()
            result = run(["--semantic", url], expect_rc=1)
            if result.stdout:
                raise AssertionError(f"denial case {case_number}: unexpected stdout")
            redact = (url in sensitive_urls or url in split_schemes or url in local_paths
                      or url in nested_private
                      or url.lstrip().lower().startswith((
                          "data:", "javascript:", "blob:", "file:", "content:", "filesystem:",
                          "view-source:", "jar:", "zip:",
                          "tel:", "callto:", "telprompt:", "wtai:", "fax:",
                          "sip:", "sips:", "xmpp:", "skype:",
                          "im:", "matrix:", "irc:", "ircs:", "pres:", "sms:", "mailto:", "geo:",
                          "smb:", "cifs:", "nfs:", "afp:", "dav:", "davs:", "scp:", "sftp:",
                          "webdav:", "webdavs:", "ssh:", "rsync:",
                          "git+ssh:", "ssh+git:", "ssh+hg:", "svn+ssh:", "hg+ssh:",
                          "ldap:", "ldaps:", "ldapi:",
                          "postgresql:", "postgres:", "mysql:", "mysqlx:",
                          "postgresql+psycopg:", "mysql+pymysql:",
                          "mssql:", "mssql+pyodbc:",
                          "sqlite:", "sqlite+pysqlite:", "duckdb:", "duckdb+driver://",
                          "redis:", "rediss:", "mongodb:", "mongodb+srv:",
                          "mid:", "cid:", "mailbox:", "imap:", "imaps:", "pop3:", "pop3s:",
                          "smtp:", "smtps:",
                          "news:", "nntp:", "nntps:",
                          "smsto:", "mms:", "mmsto:", "otpauth:", "otpauth-migration:",
                          "facetime:", "facetime-audio:", "bitcoin:", "ethereum:", "lightning:",
                          "monero:"))
                      or "@" in url or "?" in url or "#" in url or "%" in url or "=" in url
                      or len(url.encode("utf-8")) > MAX_LABEL_BYTES)
            displayed_url = "[redacted]" if redact else url
            denial = f"error: fetch failed for {displayed_url}: {reason}"
            if result.stderr != denial + "\n":
                raise AssertionError(f"denial case {case_number}: unexpected stderr")
            try:
                check_requests(expected_targets)
            except AssertionError as mismatch:
                raise AssertionError(f"denial case {case_number}: {mismatch}") from None
        if Handler.userinfo_requested.is_set():
            raise AssertionError("LOCAL_ONLY contacted the userinfo target before denial")
        print("[PASS] M2-SEC-1: oversized body, eleventh redirect, javascript:, file redirect, public URL, loopback lookalikes and userinfo redirects blocked")
    finally:
        srv.shutdown()
        srv.server_close()

    print("ALL M2 NETWORK & NAVIGATION JUDGES PASSED")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
