#!/usr/bin/env python3
"""
Hokka Negative Security & OS-Sandbox Judge (#19, Monograph 0.5.2 §12.1)

Verifies:
  SEC-1: Require clean stderr, exact denial evidence and failure on lost probe output.
  SEC-2: Disallowed schemes and allowlist lookalikes emit only the broker denial.
         Require clean localhost loads and redacted denials for nonlocal authorities and encoded NULs.
         Preserve literal filenames and their escaped base URLs; require path-free errors on both sides of the local URL limit.
         Reject malformed UTF-8, truncated hrefs and output failures.
  SEC-3: Require node roles and string names, nested and direct NUL recovery, exact depth cutoff and clean stderr.
  SEC-4: Reject trailing arguments, misplaced profiling options, document FIFOs, unseekable batch inputs, NUL in batch headers, readerless PPM FIFOs and image paths that overwrite input or each other.
         Require exact missing and trailing argument errors, ordered batch results, failure on lost output and a stop at the first malformed or truncated frame.
         Accept leading-zero decimal lengths and empty regular batches; require silent usage failure for non-regular batch inputs.
         Pin acceptance of every tokenizer state with its last-tag match rule, and D-mode equivalence.
         Pin case-insensitive last-tag matching (spaces are significant), exact D/T JSON escaping, and doctype/self-closing/attribute token shapes.
         Pin extra-bar T-header rejection, invalid-UTF-8 replacement, valid multibyte preservation, raw DEL and CRLF normalization.
         Pin exact D-mode/state fields, long-zero and overflowing lengths, short payloads, header whitespace, empty payloads in every state, D NUL payloads and long last-tag fields.
         Pin D-mode 1 equivalence under CRLF, NUL, invalid-UTF-8 and long-zero lengths, bare and as suffixes.
         Pin T-frame length bounds shared with D: digit-first decimals, long-zero acceptance, strtol overflow and short payloads, bare and as suffixes.
         Pin isolated header conjuncts: D hdr[1] and mode byte, sub-3-byte and bar-less headers, empty lengths, missing T second bar, leading NUL, and counted payloads that embed fake headers.
         Pin T hdr[1] rejection, empty-state headers, one-bar T headers in every named state, NUL at hdr[1] and minus-one length-text handling, bare and as suffixes.
         Pin exact INT_MAX-length short payloads, non-decimal length spellings (hex/underscore), CR-only header lines, NUL inside state/mode fields, trailing lone-newline/header-less suffixes after counted payloads, and three-frame concatenation, bare and as suffixes.
         Pin ProcessingInstruction token shapes (valid targets, reserved xml/xml-stylesheet bogus comments, EOF truncation, NUL/CR/control data) and the per-record TokenizerError limit path (attr/token/text caps at exact boundaries, batch continuation after an error record).
         Accept exactly 16 MiB; require redacted broker denials for FIFOs, misreported lengths and larger files.
         Verify image-mem paths, input length, base URL and pixels, render-ppm output record and pixels, exact DOM, scene, semantic and inspect heading text, hit-test href, flag order, benchmark run counts, first and repeated JS fetch and execution timings,
         exact count, viewport, scale, margin and both coordinate errors, single-load input length, fixture identity and exact DOM counts in both benchmark modes, silent PPM write failures, exact WPT opt-out errors and macOS launch writes to the JS flag.
"""

import json
import math
import os
import platform
import re
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
CLI = ROOT / "build" / "hokka"


PROTECTIONS = ("sandbox_applied", "blocked_read_passwd", "blocked_write_tmp")


# Reject duplicate keys rather than letting a later true mask a failed check.
def unique_fields(pairs):
    fields = dict(pairs)
    if len(fields) != len(pairs):
        raise ValueError("duplicate probe field")
    return fields


# Return a process status even under python -O; truthy numbers are not booleans.
def probe_status(exit_code, output, stderr=""):
    if exit_code != 0 or stderr:
        return 1
    try:
        fields = json.loads(output, object_pairs_hook=unique_fields)
    except ValueError:
        return 1
    if not isinstance(fields, dict):
        return 1
    # A new probe check must not silently escape verification.
    if len(fields) != len(PROTECTIONS):
        return 1
    return 0 if all(fields.get(name) is True for name in PROTECTIONS) else 1


# Exercise incomplete and malformed evidence independently of kernel support.
def test_probe_status():
    complete = dict.fromkeys(PROTECTIONS, True)
    if probe_status(0, json.dumps(complete)) != 0:
        raise AssertionError("valid probe rejected")
    if probe_status(0, json.dumps(complete), "unexpected diagnostic\n") != 1:
        raise AssertionError("probe with unexpected stderr accepted")
    invalid = ["", "{", "null", "[]", '{"sandbox_applied":false,' + json.dumps(complete)[1:]]
    invalid.append(json.dumps({**complete, "blocked_network": False}))
    for name in PROTECTIONS:
        invalid.append(json.dumps({key: True for key in PROTECTIONS if key != name}))
        for value in (False, None, 1, "true"):
            invalid.append(json.dumps({**complete, name: value}))
    if not probe_status(1, json.dumps(complete)) or any(not probe_status(0, item) for item in invalid):
        raise AssertionError("invalid probe accepted")


# A missing executable, timeout or unsupported sandbox must never produce PASS.
def test_os_sandbox_probe():
    result = subprocess.run([str(CLI), "--sandbox-probe"], capture_output=True, text=True, timeout=10)
    status = probe_status(result.returncode, result.stdout, result.stderr)
    verdict = "FAIL" if status else "PASS"
    print(f"[{verdict}] SEC-1: OS sandbox probe ({platform.system()}), "
          f"exit={result.returncode}: {result.stdout.strip()} {result.stderr.strip()}".rstrip())
    return status


# Require the broker's denial, not a crash or an unrelated fetch failure.
def test_disallowed_schemes_rejected():
    for url in ("javascript:alert(1)", "JaVaScRiPt:alert(1)",
                "ftp://127.0.0.1/file", "FtP://127.0.0.1/file",
                "data:text/html,<h1>hi</h1>", "DaTa:text/html,<h1>hi</h1>",
                "httpx://127.0.0.1/file", "httpsx://127.0.0.1/file",
                "filex://127.0.0.1/file",
                # Digits and +, -, . continue the scheme, not just letters.
                "file2://127.0.0.1/file", "https+unix://127.0.0.1/file",
                "http-alt://127.0.0.1/file", "file.test://127.0.0.1/file"):
        # Text mode would silently turn a bare carriage return into a newline.
        result = subprocess.run([str(CLI), "--semantic", url], capture_output=True, timeout=10)
        if result.stdout:
            raise AssertionError(f"unexpected stdout for blocked URL {url}")
        label = "[redacted]" if url.lower().startswith(("data:", "javascript:")) else url
        denial = f"error: fetch failed for {label}: blocked URL scheme (only http, https, file allowed)"
        expected = denial.encode("ascii")
        if result.returncode != 1 or result.stderr not in (expected + b"\n", expected + b"\r\n"):
            raise AssertionError(f"expected only {denial!r}, exit={result.returncode}")
    print("[PASS] SEC-2: Disallowed schemes and allowlist lookalikes rejected")


# A missing file must neither load its existing prefix nor leak the path on failure.
def test_local_target_cutoff():
    if not sys.platform.startswith("linux"):
        return
    with tempfile.TemporaryDirectory() as directory:
        fixture = Path(directory).resolve() / "prefix.html"
        fixture.write_text("<p>prefix</p>", encoding="utf-8")
        # A nonlocal authority must not select a directory under the working directory.
        local_url = fixture.as_uri().replace("file://", "file://LOCALHOST", 1)
        result = subprocess.run([CLI, "--dom", local_url], capture_output=True, timeout=10)
        if result.returncode or result.stderr or b'#text "prefix"' not in result.stdout:
            raise AssertionError("localhost file URL did not load cleanly")
        for invalid_url in (
            f"file://{fixture.parent.name}/{fixture.name}",
            local_url.replace("LOCALHOST", "localhost.invalid", 1),
            local_url.replace("LOCALHOST", "localhost@remote.invalid", 1),
            # Decoding a NUL must not truncate the path to the readable prefix.
            fixture.as_uri() + "%00suffix",
        ):
            result = subprocess.run([CLI, "--dom", invalid_url], cwd=fixture.parent.parent,
                                    capture_output=True, timeout=10)
            if (result.returncode != 1 or result.stdout or
                    result.stderr != b"error: fetch failed for [redacted]: invalid local file path\n"):
                # A failed redaction check must not repeat the path or CLI output.
                raise AssertionError(f"unexpected invalid file URL denial: exit={result.returncode}")
        # URL syntax in a raw filename must not select the existing prefix.
        for suffix in ("#fragment", "?query", "%00", ":part", os.fsdecode(b"\xff"),
                       os.fsdecode(b"\xe2\x82"), "\t", " ", "\\", "café水🌲"):
            literal = fixture.with_name(fixture.name + suffix)
            literal.write_text("<p>literal</p>", encoding="utf-8")
            for target in (str(literal), literal.as_uri()):
                result = subprocess.run([str(CLI), "--dom", target],
                                        capture_output=True, timeout=10)
                if result.returncode or result.stderr or b'#text "literal"' not in result.stdout:
                    raise AssertionError(f"wrong local file for literal {suffix}")
                # Fetch can succeed even if relative resources inherit a truncated base.
                result = subprocess.run([CLI, "--image-mem", target],
                                        capture_output=True, timeout=10, check=True)
                report = json.loads(result.stdout, object_pairs_hook=unique_fields)
                if result.stderr or report["base_url"] != literal.as_uri():
                    raise AssertionError(f"wrong local base URL for {target!r}")
                # Each undecodable filesystem byte gets one replacement character.
                expected = "".join("\ufffd" if "\udc80" <= char <= "\udcff" else char
                                   for char in target)
                if report["fixture"] != expected:
                    raise AssertionError(f"wrong fixture name for {target!r}")

        # A one-byte overflow would truncate to the existing fixture.
        max_path_bytes = 4096 - len("file://") - 1
        missing = b"error: fetch failed for [redacted]: cannot open local file\n"
        too_long = b"error: local file URL too long\n"
        for prefix_bytes, suffix, denial in (
            (4000, ".missing", missing),
            (max_path_bytes - 1, "x", missing),
            # A literal '#' needs all three bytes of %23 before the terminator.
            (max_path_bytes - 3, "#", missing),
            (max_path_bytes - 2, "#", too_long),
            (max_path_bytes, "x", too_long),
            (max_path_bytes, ".missing", too_long),
        ):
            padding = "/" * (prefix_bytes - len(os.fsencode(fixture)))
            target = f"{fixture.parent}/{padding}{fixture.name}{suffix}"
            result = subprocess.run([str(CLI), "--dom", target],
                                    capture_output=True, timeout=10)
            if result.returncode != 1 or result.stdout or result.stderr != denial:
                raise AssertionError(f"unexpected local denial for {len(os.fsencode(target))} bytes")


# POSIX argv can carry invalid UTF-8; only a genuine empty reference inherits the base here.
def test_resolver_utf8():
    if os.name != "posix":
        return
    base = b"https://example.org/"
    for base_url, relative, status, output in (
        (base, b"", 0, base + b"\n"),
        (base, b"\xff", 1, b""),
        (b"\xff", base, 1, b""),
    ):
        result = subprocess.run([str(CLI), "--resolve", base_url, relative],
                                capture_output=True, timeout=10)
        if result.returncode != status or result.stdout != output:
            raise AssertionError(f"unexpected resolver result: {result!r}")


# Exercise both sides of the CLI's 8192-byte buffer, including the final NUL.
def test_resolver_capacity():
    base = "https://example.org/"
    path = "a" * (8191 - len(base))
    for relative, status, output in ((path, 0, (base + path).encode() + b"\n"),
                                     (path + "b", 1, b"")):
        result = subprocess.run([str(CLI), "--resolve", base, relative],
                                capture_output=True, timeout=10)
        if result.returncode != status or result.stdout != output:
            raise AssertionError(f"{len(base + relative)}-byte href: exit={result.returncode}, "
                                 f"stdout={len(result.stdout)} bytes")


# A buffered write can succeed even when flushing the evidence fails.
def test_stdout_failure():
    if not Path("/dev/full").is_char_device():
        return
    with open("/dev/full", "wb") as destination:
        for arguments in (["--resolve", "https://example.org/", "test"], ["--sandbox-probe"]):
            result = subprocess.run([CLI, *arguments], stdout=destination, timeout=10)
            if result.returncode != 1:
                raise AssertionError(f"expected {arguments[0]} write failure, exit={result.returncode}")


# html and body occupy two of the 512 open elements allowed by core/limits.goose.
# Use separate documents because the first overflow stops parsing.
def test_hostile_nested_and_nul_html():
    for overflow_depth in (511, 1500):
        check_depth_cutoff(overflow_depth)
    print("[PASS] SEC-3: NUL recovery; heading after 510 divs; clean cutoff at 511 and 1500")


# Reach the heading after 510 divs but never expose the overflow marker in any role.
def check_depth_cutoff(overflow_depth):
    # A heading exposes the nested text in Semantic IR; bare div text is omitted.
    hostile = (b"<!doctype html><html><body><h2>"
               + b"<div>" * 200 + b"before\x00after" + b"</div>" * 200
               + b"</h2><h1>ok\x00tail</h1>"
               + b"<div>" * 510 + b"at limit" + b"</div>" * 510
               + b"<h2>finished</h2>"
               + b"<div>" * overflow_depth + b"ok\x00tail" + b"</div>" * overflow_depth
               + b"<h2>past limit</h2></body></html>")
    with tempfile.NamedTemporaryFile(suffix=".html", delete=False) as tf:
        tf.write(hostile)
        path = tf.name
    try:
        result = subprocess.run([str(CLI), "--semantic", path], capture_output=True,
                                text=True, timeout=10)
        # Recoverable sanitizer errors can leave a zero exit status.
        if result.returncode != 0 or result.stderr:
            raise AssertionError(f"hostile HTML exit={result.returncode}: {result.stderr}")
        semantic = json.loads(result.stdout, object_pairs_hook=unique_fields)
        nodes = semantic.get("nodes") if isinstance(semantic, dict) else None
        if not isinstance(nodes, list):
            raise AssertionError("missing semantic nodes")
        headings = []
        for node in nodes:
            # A missing role could hide the heading after overflow.
            role = node.get("role") if isinstance(node, dict) else None
            if not isinstance(role, str) or not role.strip():
                raise AssertionError(f"{overflow_depth} divs: invalid semantic node role")
            name = node.get("name")
            # Even the unnamed document exports a string; names can include descendant text.
            if not isinstance(name, str) or "\x00" in name:
                raise AssertionError(f"{overflow_depth} divs: invalid semantic node name")
            if "past limit" in name:
                raise AssertionError(f"{overflow_depth} divs: overflow marker exposed as {role}")
            if role == "heading":
                headings.append(name)
        expected = ["beforeafter", "oktail", "finished"]
        if headings != expected:
            raise AssertionError(f"{overflow_depth} divs: expected {expected}, got {headings}")
    finally:
        os.unlink(path)



# Only the last load contributes to summary.dom_nodes. Check a fresh process
# with one load as well as a repeated load so a reset cannot hide a mutation.
def check_full_benchmark(fixture, flags, enabled, expected_nodes, requested_runs):
    result = subprocess.run([str(CLI), "--bench-full", str(fixture),
                             "--runs", str(requested_runs), *flags],
                            capture_output=True, timeout=10, check=True)
    benchmark = json.loads(result.stdout, object_pairs_hook=unique_fields)
    label = f"--bench-full --runs {requested_runs} {flags}"
    if benchmark["file"] != str(fixture):
        raise AssertionError(f"{label}: unexpected fixture {benchmark['file']!r}")
    if result.stderr or benchmark["js_enabled"] is not enabled:
        raise AssertionError(f"{label}: expected JS enabled={enabled}, got {result}")
    runs = benchmark["runs"]
    observations = benchmark["observations"]
    if type(runs) is not int or runs != requested_runs or len(observations) != runs:
        raise AssertionError(f"{label}: got {runs!r} runs and {len(observations)} observations")
    for run, observation in enumerate(observations):
        if type(observation["run"]) is not int or observation["run"] != run:
            raise AssertionError(f"{label}: expected run {run}, got {observation}")
        for phase in ("js_fetch_us", "js_exec_us"):
            duration = observation[phase]
            # JSON booleans compare equal to 0 and 1; neither is timing evidence.
            if (type(duration) not in (int, float) or not math.isfinite(duration)
                    or not (duration > 0 if enabled else duration == 0)):
                raise AssertionError(f"{label} run {run}: {phase}={duration!r}, JS enabled={enabled}")
    nodes = benchmark["summary"]["dom_nodes"]
    if type(nodes) is not int or nodes != expected_nodes:
        raise AssertionError(f"{label}: expected {expected_nodes} DOM nodes, got {nodes!r}")


# Include a positive control so a broken script cannot prove JS is off.
def test_cli_script_opt_in():
    with tempfile.TemporaryDirectory() as directory:
        fixture = Path(directory) / "script.html"
        fixture.write_text('<!doctype html><h1 id="marker">static</h1>'
                           '<script>document.getElementById("marker").textContent="executed";</script>',
                           encoding="utf-8")
        # A solid viewport makes script execution observable without font dependencies.
        paint_fixture = Path(directory) / "paint.html"
        paint_fixture.write_text('<!doctype html><body style="margin:0">'
                                 '<div id="box" style="width:16px;height:16px;background:#ff0000"></div>'
                                 '<script>document.getElementById("box").setAttribute("style",'
                                 '"width:16px;height:16px;background:#0000ff");</script>', encoding="utf-8")
        # Keep the link at the viewport origin so the same point hits it in both states.
        link_fixture = Path(directory) / "link.html"
        link_fixture.write_text('<!doctype html><body style="margin:0"><a id="link" href="#static">link</a>'
                                '<script>document.getElementById("link").setAttribute("href","#executed");</script>',
                                encoding="utf-8")
        # A local external script makes an unintended fetch observable even if execution is off.
        benchmark_fixture = Path(directory) / "benchmark.html"
        benchmark_fixture.write_text('<!doctype html><body><script src="local.js"></script>', encoding="utf-8")
        (Path(directory) / "local.js").write_text(
            'document.body.appendChild(document.createElement("div"));', encoding="utf-8")
        paint_bytes = paint_fixture.stat().st_size
        benchmark_bytes = benchmark_fixture.stat().st_size
        # Check the inclusive broker limit by byte count, not parsed DOM size.
        limit_bytes = 16 * 1024 * 1024
        boundary = Path(directory) / "boundary.html"
        with boundary.open("wb") as document:
            document.truncate(limit_bytes)
        result = subprocess.run([CLI, "--bench", boundary], capture_output=True,
                                timeout=10, check=True)
        loaded_bytes = json.loads(result.stdout, object_pairs_hook=unique_fields)["bytes"]
        if result.stderr or type(loaded_bytes) is not int or loaded_bytes != limit_bytes:
            raise AssertionError("expected a complete 16 MiB local file load")
        with boundary.open("ab") as document:
            document.write(b"x")
        denial = b"error: fetch failed for [redacted]: file size out of bounds"
        for mode in ("--bench", "--dom"):
            result = subprocess.run([CLI, mode, boundary], capture_output=True, timeout=10)
            if (result.returncode != 1 or result.stdout or
                    result.stderr not in (denial + b"\n", denial + b"\r\n")):
                raise AssertionError(f"expected only a redacted {mode} local file size denial")
        # Neither the broker nor the batch reader may wait for a FIFO writer.
        if hasattr(os, "mkfifo"):
            input_pipe = Path(directory) / "input.pipe"
            os.mkfifo(input_pipe)
            denial = b"error: fetch failed for [redacted]: cannot open local file\n"
            for mode, expected_exit, expected_error in (("batch", 2, b""), ("--dom", 1, denial)):
                result = subprocess.run([CLI, mode, input_pipe], capture_output=True, timeout=10)
                if result.returncode != expected_exit or result.stdout or result.stderr != expected_error:
                    raise AssertionError(f"unexpected {mode} denial for FIFO without writer")
        # Linux procfs reports zero length despite supplying content.
        if sys.platform == "linux" and Path("/proc/self/status").is_file():
            denial = b"error: fetch failed for [redacted]: local file read failed\n"
            for mode, expected_exit, expected_error in (("batch", 2, b""), ("--dom", 1, denial)):
                result = subprocess.run([CLI, mode, "/proc/self/status"],
                                        capture_output=True, timeout=10)
                if result.returncode != expected_exit or result.stdout or result.stderr != expected_error:
                    raise AssertionError(f"unexpected {mode} denial for misreported length")
        # Supply complete payloads for malformed tokenizer headers so a short
        # read cannot mask a missing or extra field separator.
        # Frame kinds and states are exact bytes: an unknown kind, a lowercase
        # or uppercase variant, a CRLF terminator and a blank line are all
        # framing failures, never skipped or case-folded.
        batch = Path(directory) / "batch.bin"
        # strtol accepts signs and leading whitespace. Zero needs no payload,
        # so a short read cannot mask a missing leading-digit check.
        for frame in (b"D|0|0", b"D|\n", b"T|data||\n", b"D|0|0junk\n",
                      b"D|0|+0\n", b"D|0|-0\n", b"D|0| 0\n",
                      b"T|data|1\nx", b"T|data|||1\nx",
                      b"T|data|a\x00b|1\nx", b"T|data\x00||1\nx",
                      b"D|0\n", b"D|2|0\n", b"D|0|0|0\n", b"D|0\x00junk|0\n",
                      b"D|0|0\x00junk\n", b"D|0|1\n", b"D|0|99999999999999999999\n",
                      b"X|0|0\n", b"d|0|0\n", b"t|data||1\nx", b"D|0|0\r\n",
                      b"\n", b"T|DATA||1\nx"):
            batch.write_bytes(frame)
            result = subprocess.run([CLI, "batch", batch], capture_output=True, timeout=10)
            if result.returncode != 1 or result.stdout or result.stderr:
                raise AssertionError(f"expected silent rejection of batch frame {frame!r}: exit={result.returncode}")
        valid_frames = b"D|0|0\nD|1|0\nT|data||1\nxT|data||1\n\x00"
        batch.write_bytes(valid_frames)
        result = subprocess.run([CLI, "batch", batch], capture_output=True, timeout=10)
        records = result.stdout.splitlines()
        empty_document = "| <html>\n|   <head>\n|   <body>\n"
        expected_outputs = (empty_document, empty_document, [["Character", "x"]], [["Character", "\x00"]])
        if result.returncode or result.stderr or len(records) != len(expected_outputs):
            raise AssertionError(f"unexpected valid batch response: exit={result.returncode}, records={len(records)}")
        for index, (record, expected) in enumerate(zip(records, expected_outputs), start=1):
            fields = json.loads(record, object_pairs_hook=unique_fields)
            if not isinstance(fields, dict) or fields.get("ok") is not True or fields != {"ok": True, "out": expected}:
                raise AssertionError(f"unexpected batch result at frame {index}")
        # Exercise both a failed final flush and write errors during the batch.
        if Path("/dev/full").is_char_device():
            with open("/dev/full", "wb") as destination:
                for copies in (1, 128):
                    batch.write_bytes(valid_frames * copies)
                    failed = subprocess.run([CLI, "batch", batch], stdout=destination,
                                            stderr=subprocess.PIPE, timeout=10)
                    if failed.returncode != 1 or failed.stderr:
                        raise AssertionError(f"expected silent batch write failure for {copies} copies")
        # Preserve completed records, but never resume after a bad header.
        for suffix in (b"D|0|1\n", b"D|2|0\nD|0|0\n", b"T|foo||1\nx", b"T|foo||1\nxD|0|0\n",
                       b"X|0|0\n", b"d|0|0\n", b"D|0|0\r\n", b"\n", b"D|0|0",
                       b"T|DATA||1\nx", b"t|data||1\nxD|0|0\n"):
            batch.write_bytes(valid_frames + suffix)
            rejected = subprocess.run([CLI, "batch", batch], capture_output=True, timeout=10)
            if rejected.returncode != 1 or rejected.stderr or rejected.stdout != result.stdout:
                raise AssertionError(f"unexpected response to batch suffix {suffix!r}: exit={rejected.returncode}")
        # Length fields are digit-first decimals: leading zeros denote the same
        # count, never a distinct or octal value. An empty regular file is a
        # complete batch with no records, not a truncated frame.
        for frame, outputs in (
                (b"D|0|00\n", [empty_document]),
                (b"D|0|01\nx", ["| <html>\n|   <head>\n|   <body>\n|     \"x\"\n"]),
                (b"T|data||01\nx", [[["Character", "x"]]]),
                (b"T|data||00\n", [[]]),
                (b"", [])):
            batch.write_bytes(frame)
            complete = subprocess.run([CLI, "batch", batch], capture_output=True, timeout=10)
            complete_records = complete.stdout.splitlines()
            if (complete.returncode or complete.stderr
                    or len(complete_records) != len(outputs)):
                raise AssertionError(f"unexpected complete batch {frame!r}: exit={complete.returncode}")
            for record, expected in zip(complete_records, outputs):
                fields = json.loads(record, object_pairs_hook=unique_fields)
                if not isinstance(fields, dict) or fields != {"ok": True, "out": expected}:
                    raise AssertionError(f"unexpected complete batch result for {frame!r}")
        # Every tokenizer state is accepted (data, rcdata, rawtext, script,
        # plaintext, cdata) so a future narrowing cannot pass silently. In
        # rcdata/rawtext/script only a matching last tag closes the state;
        # plaintext and cdata never tag-tokenize their payload. D modes 0
        # and 1 are equivalent tree dumps (cli/hokka_cli.c ignores hdr[2]
        # beyond the 0/1 check); pin exact bytes so a divergence is visible.
        def tokenizer_frame(state, last_tag, payload):
            return (b"T|" + state + b"|" + last_tag + b"|"
                    + str(len(payload)).encode() + b"\n" + payload)
        state_frames = (
            tokenizer_frame(b"rcdata", b"title", b"</title>"),
            tokenizer_frame(b"rcdata", b"title", b"</foo>"),
            tokenizer_frame(b"rawtext", b"xmp", b"</xmp>"),
            tokenizer_frame(b"script", b"script", b"</script>"),
            tokenizer_frame(b"script", b"script", b"</style>"),
            tokenizer_frame(b"plaintext", b"", b"<b>x</b>"),
            tokenizer_frame(b"cdata", b"", b"<![CDATA[x]]>"),
            tokenizer_frame(b"data", b"", b"<![CDATA[x]]>"),
        )
        state_outputs = (
            [["EndTag", "title"]],
            [["Character", "</foo>"]],
            [["EndTag", "xmp"]],
            [["EndTag", "script"]],
            [["Character", "</style>"]],
            [["Character", "<b>x</b>"]],
            [["Character", "<![CDATA[x"]],
            [["Comment", "[CDATA[x]]"]],
        )
        for frame, expected in zip(state_frames, state_outputs):
            batch.write_bytes(frame)
            complete = subprocess.run([CLI, "batch", batch], capture_output=True, timeout=10)
            records = complete.stdout.splitlines()
            if complete.returncode or complete.stderr or len(records) != 1:
                raise AssertionError(f"unexpected tokenizer-state batch {frame!r}: exit={complete.returncode}")
            fields = json.loads(records[0], object_pairs_hook=unique_fields)
            if not isinstance(fields, dict) or fields != {"ok": True, "out": expected}:
                raise AssertionError(f"unexpected tokenizer-state result for {frame!r}")
        # All six states in one batch keep ordered, independent results.
        combined = b"".join(tokenizer_frame(state, b"", b"x") for state in
                            (b"data", b"rcdata", b"rawtext", b"script", b"plaintext", b"cdata"))
        batch.write_bytes(combined)
        complete = subprocess.run([CLI, "batch", batch], capture_output=True, timeout=10)
        combined_records = complete.stdout.splitlines()
        if complete.returncode or complete.stderr or len(combined_records) != 6:
            raise AssertionError(f"unexpected combined-state batch: exit={complete.returncode}")
        for record in combined_records:
            fields = json.loads(record, object_pairs_hook=unique_fields)
            if not isinstance(fields, dict) or fields != {"ok": True, "out": [["Character", "x"]]}:
                raise AssertionError("unexpected combined-state result")
        # D modes 0 and 1 emit identical tree dumps for the same payload.
        script_payload = b"<script>x</script>"
        script_dump = "| <html>\n|   <head>\n|     <script>\n|       \"x\"\n|   <body>\n"
        for frame in (b"D|0|18\n" + script_payload, b"D|1|18\n" + script_payload):
            batch.write_bytes(frame)
            complete = subprocess.run([CLI, "batch", batch], capture_output=True, timeout=10)
            records = complete.stdout.splitlines()
            if complete.returncode or complete.stderr or len(records) != 1:
                raise AssertionError(f"unexpected D-mode batch {frame!r}: exit={complete.returncode}")
            fields = json.loads(records[0], object_pairs_hook=unique_fields)
            if not isinstance(fields, dict) or fields != {"ok": True, "out": script_dump}:
                raise AssertionError(f"unexpected D-mode result for {frame!r}")
        # The last-tag match lowercases ASCII on both sides (set_last_start_tag),
        # so title/TITLE/TiTle all close rcdata; surrounding spaces are part of
        # the name and never match. Data/plaintext ignore the field entirely.
        for frame, expected in (
                (tokenizer_frame(b"rcdata", b"TITLE", b"</title>"), [["EndTag", "title"]]),
                (tokenizer_frame(b"rcdata", b"TiTle", b"</title>"), [["EndTag", "title"]]),
                (tokenizer_frame(b"rcdata", b"title", b"</TITLE>"), [["EndTag", "title"]]),
                (tokenizer_frame(b"rawtext", b"XMP", b"</xmp>"), [["EndTag", "xmp"]]),
                (tokenizer_frame(b"script", b"SCRIPT", b"</script>"), [["EndTag", "script"]]),
                (tokenizer_frame(b"rcdata", b"title ", b"</title>"), [["Character", "</title>"]]),
                (tokenizer_frame(b"rcdata", b" title", b"</title>"), [["Character", "</title>"]]),
                (tokenizer_frame(b"rcdata", b"", b"</title>"), [["Character", "</title>"]]),
                (tokenizer_frame(b"rcdata", b"title", b"</title/>"), [["EndTag", "title"]]),
                (tokenizer_frame(b"rcdata", b"title", b"</title x>"), [["EndTag", "title"]]),
                (tokenizer_frame(b"data", b"title", b"</title>"), [["EndTag", "title"]]),
                (tokenizer_frame(b"plaintext", b"title", b"</title>"), [["Character", "</title>"]]),
        ):
            batch.write_bytes(frame)
            complete = subprocess.run([CLI, "batch", batch], capture_output=True, timeout=10)
            records = complete.stdout.splitlines()
            if complete.returncode or complete.stderr or len(records) != 1:
                raise AssertionError(f"unexpected last-tag batch {frame!r}: exit={complete.returncode}")
            fields = json.loads(records[0], object_pairs_hook=unique_fields)
            if not isinstance(fields, dict) or fields != {"ok": True, "out": expected}:
                raise AssertionError(f"unexpected last-tag result for {frame!r}")
        # D and T records are single-line JSON: quotes and backslashes are
        # escaped, CR normalizes to LF in parsed text, tab stays \t, other
        # controls become \u00XX, and raw bytes outside the tree dump or
        # character data never split or corrupt the record. Pin the parsed
        # values (not just framing) so an escaping change is visible.
        for payload, expected_text in (
                (b'"quoted"', '""quoted""'),
                (b"back\\slash", "back\\slash"),
                (b"a\rb", "a\nb"),
                (b"a\tb", "a\tb"),
                (b"a\x01b", "a\x01b"),
                (b"a\x1fb", "a\x1fb"),
                (b"<p title=\"x\">y</p>", None),
        ):
            batch.write_bytes(b"D|0|" + str(len(payload)).encode() + b"\n" + payload)
            complete = subprocess.run([CLI, "batch", batch], capture_output=True, timeout=10)
            records = complete.stdout.splitlines()
            if complete.returncode or complete.stderr or len(records) != 1:
                raise AssertionError(f"unexpected D-escape batch {payload!r}")
            fields = json.loads(records[0], object_pairs_hook=unique_fields)
            if not isinstance(fields, dict) or fields.get("ok") is not True:
                raise AssertionError(f"unexpected D-escape result for {payload!r}")
            if expected_text is not None and expected_text not in fields["out"]:
                raise AssertionError(f"unexpected D-escape text for {payload!r}: {fields['out']!r}")
        # Exact full dump for the attribute case pins title="x" quoting too.
        batch.write_bytes(b"D|0|18\n<p title=\"x\">y</p>")
        complete = subprocess.run([CLI, "batch", batch], capture_output=True, timeout=10)
        attribute_dump = "| <html>\n|   <head>\n|   <body>\n|     <p>\n|       title=\"x\"\n|       \"y\"\n"
        attribute_records = complete.stdout.splitlines()
        if complete.returncode or complete.stderr or len(attribute_records) != 1:
            raise AssertionError("unexpected D attribute batch")
        attribute_fields = json.loads(attribute_records[0], object_pairs_hook=unique_fields)
        if attribute_fields != {"ok": True, "out": attribute_dump}:
            raise AssertionError(f"unexpected D attribute dump: {attribute_fields!r}")
        for payload, expected in (
                (b'"q"', [["Character", '"q"']]),
                (b"a\\b", [["Character", "a\\b"]]),
                (b"a\x01b", [["Character", "a\x01b"]]),
                (b"a\rb", [["Character", "a\nb"]]),
                (b"a\tb", [["Character", "a\tb"]]),
                (b"a\nb", [["Character", "a\nb"]]),
                (b"<!DOCTYPE html>", [["DOCTYPE", "html", None, None, True]]),
                (b"<br/>", [["StartTag", "br", {}, True]]),
                (b"<a b=1 c='2' d=\"3\">", [["StartTag", "a", {"b": "1", "c": "2", "d": "3"}]]),
        ):
            batch.write_bytes(tokenizer_frame(b"data", b"", payload))
            complete = subprocess.run([CLI, "batch", batch], capture_output=True, timeout=10)
            records = complete.stdout.splitlines()
            if complete.returncode or complete.stderr or len(records) != 1:
                raise AssertionError(f"unexpected T-escape/shape batch {payload!r}")
            fields = json.loads(records[0], object_pairs_hook=unique_fields)
            if not isinstance(fields, dict) or fields != {"ok": True, "out": expected}:
                raise AssertionError(f"unexpected T-escape/shape result for {payload!r}")
        # Near-miss state names after a valid frame stop the batch, keeping
        # only the completed record (mirrors the unknown-kind suffix rule).
        for suffix in (b"T|DATA||1\nx", b"T|dat||1\nx", b"T|dataa||1\nx", b"T|CDATA||1\nx"):
            batch.write_bytes(b"D|0|0\n" + suffix)
            rejected = subprocess.run([CLI, "batch", batch], capture_output=True, timeout=10)
            expected_prefix = (
                b'{"ok":true,"out":"| <html>\\n|   <head>\\n|   <body>\\n"}\n')
            if (rejected.returncode != 1 or rejected.stderr
                    or rejected.stdout != expected_prefix):
                raise AssertionError(f"unexpected near-miss state suffix {suffix!r}: exit={rejected.returncode}")
        # A T header has exactly three bars (state, last tag, length). An
        # extra bar makes p2 != last_bar, so the frame is malformed: reject
        # bare, and after a valid frame keep only the completed record.
        # Lengths count payload bytes, so a newline + fake header inside a
        # counted payload is data, never a new frame.
        for frame in (b"T|data|a|b|1\nx", b"T|data||a|1\nx", b"T|data|a||1\nx"):
            batch.write_bytes(frame)
            rejected = subprocess.run([CLI, "batch", batch], capture_output=True, timeout=10)
            if rejected.returncode != 1 or rejected.stdout or rejected.stderr:
                raise AssertionError(f"expected silent rejection of extra-bar T frame {frame!r}")
        batch.write_bytes(b"D|0|0\nT|data|a|b|1\nx")
        rejected = subprocess.run([CLI, "batch", batch], capture_output=True, timeout=10)
        if rejected.returncode != 1 or rejected.stderr or rejected.stdout != expected_prefix:
            raise AssertionError(f"extra-bar suffix not stopped after valid frame: exit={rejected.returncode}")
        for payload, expected in (
                (b"x\nD|0|0\n", [["Character", "x\nD|0|0\n"]]),
                ("é🌲".encode("utf-8"), [["Character", "é🌲"]]),
                (b"\xff", [["Character", "\ufffd"]]),
                (b"\xff\xff", [["Character", "\ufffd\ufffd"]]),
                (b"\xc3(", [["Character", "\ufffd("]]),
                (b"\xc0\xaf", [["Character", "\ufffd\ufffd"]]),
                (b"\xc3", [["Character", "\ufffd"]]),
        ):
            batch.write_bytes(tokenizer_frame(b"data", b"", payload))
            complete = subprocess.run([CLI, "batch", batch], capture_output=True, timeout=10)
            utf8_records = complete.stdout.splitlines()
            if complete.returncode or complete.stderr or len(utf8_records) != 1:
                raise AssertionError(f"unexpected UTF-8 batch {payload!r}: exit={complete.returncode}")
            fields = json.loads(utf8_records[0], object_pairs_hook=unique_fields)
            if not isinstance(fields, dict) or fields != {"ok": True, "out": expected}:
                raise AssertionError(f"unexpected UTF-8 result for {payload!r}: {fields!r}")
        # CRLF and a trailing CR both normalize to LF in character data;
        # DEL (0x7f) is not < 0x20, so it passes through raw in D and T.
        for frame, expected in (
                (tokenizer_frame(b"data", b"", b"a\r\nb"), [["Character", "a\nb"]]),
                (tokenizer_frame(b"data", b"", b"a\r"), [["Character", "a\n"]]),
                (tokenizer_frame(b"data", b"", b"a\x7fb"), [["Character", "a\x7fb"]]),
        ):
            batch.write_bytes(frame)
            complete = subprocess.run([CLI, "batch", batch], capture_output=True, timeout=10)
            cr_records = complete.stdout.splitlines()
            if complete.returncode or complete.stderr or len(cr_records) != 1:
                raise AssertionError(f"unexpected CR/DEL batch {frame!r}: exit={complete.returncode}")
            fields = json.loads(cr_records[0], object_pairs_hook=unique_fields)
            if not isinstance(fields, dict) or fields != {"ok": True, "out": expected}:
                raise AssertionError(f"unexpected CR/DEL result for {frame!r}: {fields!r}")
        batch.write_bytes(b"D|0|4\na\r\nb")
        complete = subprocess.run([CLI, "batch", batch], capture_output=True, timeout=10)
        d_cr = '| <html>\n|   <head>\n|   <body>\n|     "a\nb"\n'
        d_records = complete.stdout.splitlines()
        if complete.returncode or complete.stderr or len(d_records) != 1:
            raise AssertionError("unexpected D CRLF batch")
        fields = json.loads(d_records[0], object_pairs_hook=unique_fields)
        if not isinstance(fields, dict) or fields != {"ok": True, "out": d_cr}:
            raise AssertionError(f"unexpected D CRLF result: {fields!r}")
        # D mode is exactly one byte, '0' or '1' at hdr[2] with the last bar
        # at hdr+3 (cli/hokka_cli.c): multi-digit, long-zero, empty and
        # whitespace-padded modes are framing failures, bare and as suffixes.
        # Lengths are strtol-bounded (64-bit long): values above INT_MAX and
        # 2^32 must not wrap to a small accepted count, while arbitrarily
        # many leading zeros still denote the same small count. Short
        # counted payloads (D or T) stop the batch keeping completed records.
        for frame in (b"D|00|0\n", b"D|01|0\n", b"D|10|0\n", b"D||0\n",
                      b"D|00000000000000000001|0\n", b"D|0|2147483648\nx",
                      b"D|0|4294967296\n", b"D|0|4294967297\nx",
                      b"D|0|9999999999\nx", b"D|0|18446744073709551616\n",
                      b"D|0|0002147483648\nx", b"D|0|" + b"9" * 5000 + b"\nx",
                      b"T|||1\nx", b"T|data |||1\nx", b"T| data|||1\nx",
                      b" D|0|0\n", b"\tD|0|0\n", b"D|0|0 \n", b"D|0|0\t\n",
                      b"T|data||1 \nx", b"D|0|5\nxy", b"T|data||5\nxy"):
            batch.write_bytes(frame)
            rejected = subprocess.run([CLI, "batch", batch], capture_output=True, timeout=10)
            if rejected.returncode != 1 or rejected.stdout or rejected.stderr:
                raise AssertionError(f"expected silent rejection of batch frame {frame!r}: exit={rejected.returncode}")
        for suffix in (b"D|00|0\n", b"D|0|4294967296\n", b"D|0|4294967297\nx",
                       b"T|||1\nx", b"D|0|5\nxy", b"T|data||5\nxy"):
            batch.write_bytes(b"D|0|0\n" + suffix)
            rejected = subprocess.run([CLI, "batch", batch], capture_output=True, timeout=10)
            if rejected.returncode != 1 or rejected.stderr or rejected.stdout != expected_prefix:
                raise AssertionError(f"unexpected framing suffix {suffix!r}: exit={rejected.returncode}")
        for frame, outputs in (
                (b"D|0|" + b"0" * 100 + b"\n", [empty_document]),
                (b"D|0|" + b"0" * 5000 + b"1\nx",
                 ["| <html>\n|   <head>\n|   <body>\n|     \"x\"\n"]),
                (b"D|0|00000000000000000001\nx",
                 ["| <html>\n|   <head>\n|   <body>\n|     \"x\"\n"]),
                (b"D|0|3\na\x00b",
                 ["| <html>\n|   <head>\n|   <body>\n|     \"ab\"\n"])):
            batch.write_bytes(frame)
            complete = subprocess.run([CLI, "batch", batch], capture_output=True, timeout=10)
            records = complete.stdout.splitlines()
            if complete.returncode or complete.stderr or len(records) != len(outputs):
                raise AssertionError(f"unexpected long-zero/NUL batch {frame[:40]!r}: exit={complete.returncode}")
            for record, expected in zip(records, outputs):
                fields = json.loads(record, object_pairs_hook=unique_fields)
                if not isinstance(fields, dict) or fields != {"ok": True, "out": expected}:
                    raise AssertionError(f"unexpected long-zero/NUL result for {frame[:40]!r}")
        # Every state accepts an empty counted payload as an empty token
        # list, and a long last-tag field is data (ignored in data state),
        # never a framing or truncation failure.
        for state in (b"data", b"rcdata", b"rawtext", b"script", b"plaintext", b"cdata"):
            batch.write_bytes(tokenizer_frame(state, b"", b""))
            complete = subprocess.run([CLI, "batch", batch], capture_output=True, timeout=10)
            records = complete.stdout.splitlines()
            if complete.returncode or complete.stderr or len(records) != 1:
                raise AssertionError(f"unexpected empty-payload batch for state {state!r}")
            fields = json.loads(records[0], object_pairs_hook=unique_fields)
            if not isinstance(fields, dict) or fields != {"ok": True, "out": []}:
                raise AssertionError(f"unexpected empty-payload result for state {state!r}")
        batch.write_bytes(tokenizer_frame(b"data", b"a" * 100000, b"x"))
        complete = subprocess.run([CLI, "batch", batch], capture_output=True, timeout=10)
        records = complete.stdout.splitlines()
        if complete.returncode or complete.stderr or len(records) != 1:
            raise AssertionError("unexpected long last-tag batch")
        fields = json.loads(records[0], object_pairs_hook=unique_fields)
        if not isinstance(fields, dict) or fields != {"ok": True, "out": [["Character", "x"]]}:
            raise AssertionError("unexpected long last-tag result")
        # D modes 0 and 1 share one dump path (cli/hokka_cli.c gates only on
        # hdr[2] being '0' or '1'). Pin that equivalence under the payloads
        # and length spellings previously pinned for mode 0 only: CRLF
        # normalization, counted NULs, invalid UTF-8, long-zero lengths.
        # Malformed mode-1 headers fail silently, bare and as suffixes.
        for payload, expected in (
                (b"a\r\nb", '| <html>\n|   <head>\n|   <body>\n|     "a\nb"\n'),
                (b"a\x00b", '| <html>\n|   <head>\n|   <body>\n|     "ab"\n'),
                (b"\xff", '| <html>\n|   <head>\n|   <body>\n|     "\ufffd"\n'),
                (b"\xff\xc3(", '| <html>\n|   <head>\n|   <body>\n|     "\ufffd\ufffd("\n')):
            for token in (b"D|0|", b"D|1|"):
                batch.write_bytes(token + str(len(payload)).encode() + b"\n" + payload)
                complete = subprocess.run([CLI, "batch", batch], capture_output=True, timeout=10)
                records = complete.stdout.splitlines()
                if complete.returncode or complete.stderr or len(records) != 1:
                    raise AssertionError(f"unexpected {token!r} equivalence batch {payload!r}")
                fields = json.loads(records[0], object_pairs_hook=unique_fields)
                if not isinstance(fields, dict) or fields != {"ok": True, "out": expected}:
                    raise AssertionError(f"unexpected {token!r} equivalence result for {payload!r}")
        for frame in (b"D|1|" + b"0" * 5000 + b"1\nx",
                      b"D|1|00000000000000000001\nx"):
            batch.write_bytes(frame)
            complete = subprocess.run([CLI, "batch", batch], capture_output=True, timeout=10)
            records = complete.stdout.splitlines()
            if complete.returncode or complete.stderr or len(records) != 1:
                raise AssertionError(f"unexpected D|1 long-zero batch {frame[:40]!r}")
            fields = json.loads(records[0], object_pairs_hook=unique_fields)
            if (not isinstance(fields, dict)
                    or fields != {"ok": True, "out": '| <html>\n|   <head>\n|   <body>\n|     "x"\n'}):
                raise AssertionError(f"unexpected D|1 long-zero result for {frame[:40]!r}")
        for frame in (b"D|1|\n", b"D|1|0junk\n", b"D|11|0\n", b"D|10|0\n",
                      b"D|1|2147483648\nx", b"D|1|5\nxy"):
            batch.write_bytes(frame)
            rejected = subprocess.run([CLI, "batch", batch], capture_output=True, timeout=10)
            if rejected.returncode != 1 or rejected.stdout or rejected.stderr:
                raise AssertionError(f"expected silent rejection of D|1 frame {frame!r}: exit={rejected.returncode}")
        for suffix in (b"D|1|\n", b"D|11|0\n", b"D|1|5\nxy"):
            batch.write_bytes(b"D|0|0\n" + suffix)
            rejected = subprocess.run([CLI, "batch", batch], capture_output=True, timeout=10)
            if rejected.returncode != 1 or rejected.stderr or rejected.stdout != expected_prefix:
                raise AssertionError(f"unexpected D|1 framing suffix {suffix!r}: exit={rejected.returncode}")
        # T lengths share the digit-first strtol gate with D (cli/hokka_cli.c
        # validates blen before the T/D dispatch): long-zero spellings of a
        # small count are accepted, while INT_MAX+1, 2^32 wraps, strtol
        # overflow, non-digit/whitespace spellings and short counted
        # payloads stop the batch silently, bare and as suffixes.
        for frame, expected in (
                (b"T|data||" + b"0" * 5000 + b"1\nx", [["Character", "x"]]),
                (b"T|data||00000000000000000001\nx", [["Character", "x"]])):
            batch.write_bytes(frame)
            complete = subprocess.run([CLI, "batch", batch], capture_output=True, timeout=10)
            records = complete.stdout.splitlines()
            if complete.returncode or complete.stderr or len(records) != 1:
                raise AssertionError(f"unexpected T long-zero batch {frame[:40]!r}: exit={complete.returncode}")
            fields = json.loads(records[0], object_pairs_hook=unique_fields)
            if not isinstance(fields, dict) or fields != {"ok": True, "out": expected}:
                raise AssertionError(f"unexpected T long-zero result for {frame[:40]!r}")
        for frame in (b"T|data||\n", b"T|data||1junk\nx", b"T|data||+1\nx",
                      b"T|data|| 1\nx", b"T|data||1 \nx", b"T|data||1\t\nx",
                      b"T|data||2147483648\nx", b"T|data||4294967296\n",
                      b"T|data||4294967297\nx", b"T|data||9999999999\nx",
                      b"T|data||18446744073709551616\n",
                      b"T|data||0002147483648\nx",
                      b"T|data||" + b"9" * 5000 + b"\nx",
                      b"T|rcdata|title|2147483648\nx",
                      b"T|script|script|4294967296\n",
                      b"T|data||5\nxy"):
            batch.write_bytes(frame)
            rejected = subprocess.run([CLI, "batch", batch], capture_output=True, timeout=10)
            if rejected.returncode != 1 or rejected.stdout or rejected.stderr:
                raise AssertionError(f"expected silent rejection of T length frame {frame[:40]!r}: exit={rejected.returncode}")
        for suffix in (b"T|data||2147483648\nx", b"T|data||" + b"9" * 5000 + b"\nx",
                       b"T|data||5\nxy"):
            batch.write_bytes(b"D|0|0\n" + suffix)
            rejected = subprocess.run([CLI, "batch", batch], capture_output=True, timeout=10)
            if rejected.returncode != 1 or rejected.stderr or rejected.stdout != expected_prefix:
                raise AssertionError(f"unexpected T length framing suffix {suffix[:40]!r}: exit={rejected.returncode}")
        # Isolated header conjuncts each stop the batch silently (bare), or
        # keep only the completed record (as suffix): D's second bar byte
        # (hdr[1]) and mode byte (hdr[2] not '0'/'1'), headers shorter than
        # 3 bytes, headers with no bar at all, empty length fields, a T
        # header missing its second bar (p1 == NULL, incl. the 1-bar
        # "T|1" that otherwise parses as a length), a counted payload
        # abbreviated to a lone NUL, and a leading NUL before a valid
        # header. Conversely a counted D payload is data even when it
        # embeds a complete fake header: exactly one record whose dump
        # carries the payload text verbatim.
        for frame in (b"D\n", b"T|\n", b"ab\n", b"abc\n", b"||0\n",
                      b"D0|0\n", b"Dx0|0\n", b"D|x|0\n", b"D| |0\n",
                      b"\x00", b"\x00D|0|0\n", b"D|0|\n", b"T|data||\n",
                      b"T|1\nx", b"T|12\nxy", b"T|0\n",
                      b"T|data|1\nx", b"T|data1\nx", b"T|plaintext|1\nx"):
            batch.write_bytes(frame)
            rejected = subprocess.run([CLI, "batch", batch], capture_output=True, timeout=10)
            if rejected.returncode != 1 or rejected.stdout or rejected.stderr:
                raise AssertionError(f"expected silent rejection of isolated header frame {frame!r}: exit={rejected.returncode}")
        for suffix in (b"D\n", b"Dx0|0\n", b"D|x|0\n", b"\x00D|0|0\n",
                       b"D|0|\n", b"T|1\nx", b"T|data|1\nx"):
            batch.write_bytes(b"D|0|0\n" + suffix)
            rejected = subprocess.run([CLI, "batch", batch], capture_output=True, timeout=10)
            if rejected.returncode != 1 or rejected.stderr or rejected.stdout != expected_prefix:
                raise AssertionError(f"unexpected isolated header suffix {suffix!r}: exit={rejected.returncode}")
        fake_header_dump = '| <html>\n|   <head>\n|   <body>\n|     "x\nD|0|0\n"\n'
        for token in (b"D|0|", b"D|1|"):
            payload = b"x\nD|0|0\n"
            batch.write_bytes(token + str(len(payload)).encode() + b"\n" + payload)
            complete = subprocess.run([CLI, "batch", batch], capture_output=True, timeout=10)
            records = complete.stdout.splitlines()
            if complete.returncode or complete.stderr or len(records) != 1:
                raise AssertionError(f"unexpected counted fake-header batch {token!r}: exit={complete.returncode}")
            fields = json.loads(records[0], object_pairs_hook=unique_fields)
            if not isinstance(fields, dict) or fields != {"ok": True, "out": fake_header_dump}:
                raise AssertionError(f"unexpected counted fake-header result for {token!r}: {fields!r}")
        # T's hdr[1] bar, an empty state field, and one-bar T headers in
        # every named state are isolated framing failures (the final else
        # in cli/hokka_cli.c), bare and as suffixes. A NUL at hdr[1] ends
        # the header scan like any other NUL. "-1" length text fails the
        # digit-first gate before strtol can yield a negative count.
        for frame in (b"Txdata||1\nx", b"T data||1\nx", b"T||0\n", b"T||x|1\nx",
                      b"T||\n", b"D||\n", b"T|rcdata|1\nx", b"T|script|1\nx",
                      b"T|rawtext|1\nx", b"T\x00data||1\nx", b"D\x00|0|0\n",
                      b"T|data||-1\nx", b"D|0|-1\nx"):
            batch.write_bytes(frame)
            rejected = subprocess.run([CLI, "batch", batch], capture_output=True, timeout=10)
            if rejected.returncode != 1 or rejected.stdout or rejected.stderr:
                raise AssertionError(f"expected silent rejection of T-context header frame {frame!r}: exit={rejected.returncode}")
        for suffix in (b"D|0\n", b"T||\n", b"D||\n", b"T||0\n", b"T|||0\n",
                       b"D|0|\n", b"Txdata||1\nx", b"T data||1\nx", b"\x00",
                       b"T|12\nxy", b"T|data||-1\nx"):
            batch.write_bytes(b"D|0|0\n" + suffix)
            rejected = subprocess.run([CLI, "batch", batch], capture_output=True, timeout=10)
            if rejected.returncode != 1 or rejected.stderr or rejected.stdout != expected_prefix:
                raise AssertionError(f"unexpected T-context header suffix {suffix!r}: exit={rejected.returncode}")
        # Counted payloads are data even back-to-back: a T record followed
        # by a D record (and vice versa) yields exactly two ordered records.
        batch.write_bytes(b"T|data||1\nxD|0|0\n")
        complete = subprocess.run([CLI, "batch", batch], capture_output=True, timeout=10)
        records = complete.stdout.splitlines()
        if complete.returncode or complete.stderr or len(records) != 2:
            raise AssertionError(f"unexpected T+D concatenated batch: exit={complete.returncode}")
        fields = json.loads(records[0], object_pairs_hook=unique_fields)
        if fields != {"ok": True, "out": [["Character", "x"]]}:
            raise AssertionError(f"unexpected T+D first result: {fields!r}")
        fields = json.loads(records[1], object_pairs_hook=unique_fields)
        if fields != {"ok": True, "out": empty_document}:
            raise AssertionError(f"unexpected T+D second result: {fields!r}")
        batch.write_bytes(b"D|1|1\nxT|data||1\ny")
        complete = subprocess.run([CLI, "batch", batch], capture_output=True, timeout=10)
        records = complete.stdout.splitlines()
        if complete.returncode or complete.stderr or len(records) != 2:
            raise AssertionError(f"unexpected D+T concatenated batch: exit={complete.returncode}")
        fields = json.loads(records[0], object_pairs_hook=unique_fields)
        if fields != {"ok": True, "out": '| <html>\n|   <head>\n|   <body>\n|     "x"\n'}:
            raise AssertionError(f"unexpected D+T first result: {fields!r}")
        fields = json.loads(records[1], object_pairs_hook=unique_fields)
        if fields != {"ok": True, "out": [["Character", "y"]]}:
            raise AssertionError(f"unexpected D+T second result: {fields!r}")
        # Remaining unpinned framing edges share the same gates in
        # cli/hokka_cli.c: an exact INT_MAX length is a short payload
        # (blen > flen-pos), hex/underscore spellings fail the trailing-
        # text check after strtol, a CR alone never terminates a header
        # (only '\\n' does), and a NUL inside the state or mode field ends
        # the header scan. After a counted payload, a lone newline or a
        # header-less tail is a <3-byte / missing-newline failure keeping
        # only completed records; three concatenated frames stay ordered.
        for frame in (b"D|0|2147483647\nx", b"D|1|2147483647\nx",
                      b"T|data||2147483647\nx", b"T|rcdata|title|2147483647\nx",
                      b"D|0|0x1\nx", b"D|1|0x0\n", b"D|0|1_0\nx",
                      b"T|data||0x1\nx", b"T|data||1_0\nx",
                      b"D|0|0\rD|0|0\n", b"D|0|0\r\n",
                      b"T|da\x00ta||1\nx", b"T|data\x00||1\nx",
                      b"D|\x00|0\n", b"T|data||1\x00\nx"):
            batch.write_bytes(frame)
            rejected = subprocess.run([CLI, "batch", batch], capture_output=True, timeout=10)
            if rejected.returncode != 1 or rejected.stdout or rejected.stderr:
                raise AssertionError(f"expected silent rejection of framing-edge frame {frame!r}: exit={rejected.returncode}")
        for suffix in (b"D|0|2147483647\nx", b"T|data||2147483647\nx",
                       b"D|0|0x1\nx", b"T|data||0x1\nx",
                       b"\n", b"extra", b"Q"):
            batch.write_bytes(b"D|0|0\n" + suffix)
            rejected = subprocess.run([CLI, "batch", batch], capture_output=True, timeout=10)
            if rejected.returncode != 1 or rejected.stderr or rejected.stdout != expected_prefix:
                raise AssertionError(f"unexpected framing-edge suffix {suffix!r}: exit={rejected.returncode}")
        for prefix, suffix in ((b"D|0|1\nx", b"\n"), (b"T|data||1\nx", b"\n"),
                               (b"T|data||0\n", b"extra"), (b"D|0|1\nx", b"Q")):
            batch.write_bytes(prefix + suffix)
            rejected = subprocess.run([CLI, "batch", batch], capture_output=True, timeout=10)
            if rejected.returncode != 1 or rejected.stderr or not rejected.stdout.endswith(b"}\n"):
                raise AssertionError(f"unexpected counted-payload trailing suffix {prefix + suffix!r}: exit={rejected.returncode}")
            if rejected.stdout.count(b"\n") != 1:
                raise AssertionError(f"expected exactly one completed record before trailing suffix {prefix + suffix!r}")
        batch.write_bytes(b"T|data||1\nxT|data||1\nyT|data||1\nz")
        complete = subprocess.run([CLI, "batch", batch], capture_output=True, timeout=10)
        records = complete.stdout.splitlines()
        if complete.returncode or complete.stderr or len(records) != 3:
            raise AssertionError(f"unexpected triple-T batch: exit={complete.returncode}")
        for record, expected_char in zip(records, ("x", "y", "z")):
            fields = json.loads(record, object_pairs_hook=unique_fields)
            if fields != {"ok": True, "out": [["Character", expected_char]]}:
                raise AssertionError(f"unexpected triple-T result: {fields!r}")
        batch.write_bytes(b"D|0|0\nD|1|0\nD|0|0\n")
        complete = subprocess.run([CLI, "batch", batch], capture_output=True, timeout=10)
        records = complete.stdout.splitlines()
        if complete.returncode or complete.stderr or len(records) != 3:
            raise AssertionError(f"unexpected triple-D batch: exit={complete.returncode}")
        for record in records:
            fields = json.loads(record, object_pairs_hook=unique_fields)
            if fields != {"ok": True, "out": empty_document}:
                raise AssertionError(f"unexpected triple-D result: {fields!r}")
        batch.write_bytes(b"D|0|0\nD|1|1\nx")
        complete = subprocess.run([CLI, "batch", batch], capture_output=True, timeout=10)
        records = complete.stdout.splitlines()
        if complete.returncode or complete.stderr or len(records) != 2:
            raise AssertionError(f"unexpected D|0|0/D|1|1 concat batch: exit={complete.returncode}")
        for record, expected in zip(records, (empty_document, '| <html>\n|   <head>\n|   <body>\n|     "x"\n')):
            fields = json.loads(record, object_pairs_hook=unique_fields)
            if not isinstance(fields, dict) or fields != {"ok": True, "out": expected}:
                raise AssertionError(f"unexpected D|0|0/D|1|1 concat result: {fields!r}")
        # strtol range gate at the last(long) boundary: an exact LONG_MAX
        # length is a short counted payload (blen > flen-pos), and
        # LONG_MAX+1 trips errno==ERANGE before any wrap can occur --
        # bare, with leading zeros, and as suffixes in both D modes and T.
        # A T header with no terminating newline at EOF stops the batch
        # like D, and a CR or tab inside the state or last-tag field is
        # data (never a match), while an empty last-tag never closes a
        # tag state; an embedded NUL in the last-tag field ends the
        # header scan, so the frame is rejected.
        for frame in (b"D|0|9223372036854775807\nx", b"D|1|9223372036854775807\nx",
                      b"T|data||9223372036854775807\nx",
                      b"T|rcdata|title|9223372036854775807\nx",
                      b"D|0|0009223372036854775807\nx",
                      b"D|0|9223372036854775808\n", b"T|data||9223372036854775808\nx",
                      b"T|data\r||1\nx", b"T|rcdata\r|title|8\n</title>",
                      b"T|data\t||1\nx", b"T|data||1", b"D|0|0",
                      b"T|data|\x00|1\nx", b"T|data|ti\x00tle|1\nx"):
            batch.write_bytes(frame)
            rejected = subprocess.run([CLI, "batch", batch], capture_output=True, timeout=10)
            if rejected.returncode != 1 or rejected.stdout or rejected.stderr:
                raise AssertionError(f"expected silent rejection of LONG_MAX/CR/tab frame {frame[:48]!r}: exit={rejected.returncode}")
        for suffix in (b"D|0|9223372036854775807\nx", b"T|data||9223372036854775807\nx",
                       b"T|data||1", b"T|data\r||1\nx"):
            batch.write_bytes(b"D|0|0\n" + suffix)
            rejected = subprocess.run([CLI, "batch", batch], capture_output=True, timeout=10)
            if rejected.returncode != 1 or rejected.stderr or rejected.stdout != expected_prefix:
                raise AssertionError(f"unexpected LONG_MAX/CR/tab suffix {suffix[:48]!r}: exit={rejected.returncode}")
        for frame, expected in (
                (tokenizer_frame(b"rcdata", b"title\r", b"</title>"), [["Character", "</title>"]]),
                (tokenizer_frame(b"rcdata", b"\rtitle", b"</title>"), [["Character", "</title>"]]),
                (tokenizer_frame(b"rcdata", b"title\t", b"</title>"), [["Character", "</title>"]]),
                (tokenizer_frame(b"script", b"", b"</script>"), [["Character", "</script>"]]),
                (tokenizer_frame(b"rawtext", b"", b"</xmp>"), [["Character", "</xmp>"]])):
            batch.write_bytes(frame)
            complete = subprocess.run([CLI, "batch", batch], capture_output=True, timeout=10)
            records = complete.stdout.splitlines()
            if complete.returncode or complete.stderr or len(records) != 1:
                raise AssertionError(f"unexpected CR/tab last-tag batch {frame[:48]!r}: exit={complete.returncode}")
            fields = json.loads(records[0], object_pairs_hook=unique_fields)
            if not isinstance(fields, dict) or fields != {"ok": True, "out": expected}:
                raise AssertionError(f"unexpected CR/tab last-tag result for {frame[:48]!r}: {fields!r}")
        # ProcessingInstruction tokens (core/tokenizer.goose
        # tok_parse_processing_instruction): a valid target keeps its case
        # and data verbatim (only a bare ?> or > terminates; a lone ?
        # stays data), while an invalid start byte, a NUL delimiter or a
        # reserved xml / xml-stylesheet target (case-insensitive) reconsumes
        # from '?' as a bogus comment. EOF inside target or data yields no
        # token, and CR in PI data normalizes to LF like character data.
        for payload, expected in (
                (b"<?pi data?>", [["ProcessingInstruction", "pi", "data"]]),
                (b"<?pi?>", [["ProcessingInstruction", "pi", ""]]),
                (b"<?pi>", [["ProcessingInstruction", "pi", ""]]),
                (b"<?Pi_Mix-1 some text?>",
                 [["ProcessingInstruction", "Pi_Mix-1", "some text"]]),
                (b"<?_pi data?>", [["ProcessingInstruction", "_pi", "data"]]),
                (b"<?p i?>", [["ProcessingInstruction", "p", "i"]]),
                (b"<?pi-x data?>", [["ProcessingInstruction", "pi-x", "data"]]),
                (b"<?xmlfoo bar?>", [["ProcessingInstruction", "xmlfoo", "bar"]]),
                (b"<?xml-stylesheetx a?>",
                 [["ProcessingInstruction", "xml-stylesheetx", "a"]]),
                (b"<?pi\ta?>", [["ProcessingInstruction", "pi", "a"]]),
                (b"<?pi\na?>", [["ProcessingInstruction", "pi", "a"]]),
                (b"<?pi?x>", [["ProcessingInstruction", "pi", "?x"]]),
                (b"<?pi a?b?>", [["ProcessingInstruction", "pi", "a?b"]]),
                (b"<?pi a\x00b?>", [["ProcessingInstruction", "pi", "a\x00b"]]),
                (b"<?pi a\x01b?>", [["ProcessingInstruction", "pi", "a\x01b"]]),
                (b"<?pi a\rb?>", [["ProcessingInstruction", "pi", "a\nb"]]),
                (b"<?xml version=\"1.0\"?>", [["Comment", '?xml version="1.0"?']]),
                (b"<?XML?>", [["Comment", "?XML?"]]),
                (b"<?xml-stylesheet href=\"x\"?>",
                 [["Comment", '?xml-stylesheet href="x"?']]),
                (b"<?XML STYLESHEET x?>", [["Comment", "?XML STYLESHEET x?"]]),
                (b"<?1pi data?>", [["Comment", "?1pi data?"]]),
                (b"<? pi?>", [["Comment", "? pi?"]]),
                (b"<?pi\x00data?>", [["Comment", "?pi\ufffddata?"]]),
                (b"<?pi", []),
                (b"<?", []),
                (b"<?pi data", []),
                (b"a<?pi b?>c",
                 [["Character", "a"], ["ProcessingInstruction", "pi", "b"],
                  ["Character", "c"]])):
            batch.write_bytes(tokenizer_frame(b"data", b"", payload))
            complete = subprocess.run([CLI, "batch", batch], capture_output=True, timeout=10)
            records = complete.stdout.splitlines()
            if complete.returncode or complete.stderr or len(records) != 1:
                raise AssertionError(f"unexpected PI batch {payload!r}: exit={complete.returncode}")
            fields = json.loads(records[0], object_pairs_hook=unique_fields)
            if not isinstance(fields, dict) or fields != {"ok": True, "out": expected}:
                raise AssertionError(f"unexpected PI result for {payload!r}: {fields!r}")
        # A tokenizer limit failure is a per-record error, never a batch
        # failure (cli/hokka_cli.c emits {"ok":false,"err":"TokenizerError"}
        # and continues): SandboxLimits caps (core/limits.goose) are
        # max_attrs=524288 stored attributes per tag, max_tokens=1048576
        # tokens per frame and max_text_bytes=33554432 bytes per text
        # buffer. Exact-limit payloads succeed; one past the cap yields
        # exactly the error record, and following frames still run.
        error_record = b'{"ok":false,"err":"TokenizerError"}\n'
        for count in (524288,):
            payload = b"<a" + b"".join(b" a%d=1" % index for index in range(count)) + b">"
            batch.write_bytes(tokenizer_frame(b"data", b"", payload))
            complete = subprocess.run([CLI, "batch", batch], capture_output=True, timeout=60)
            if complete.returncode or complete.stderr or len(complete.stdout.splitlines()) != 1:
                raise AssertionError("unexpected exact-max attrs batch")
            fields = json.loads(complete.stdout.decode("utf-8"), object_pairs_hook=unique_fields)
            tokens = fields["out"]
            if (not fields.get("ok") or len(tokens) != 1 or tokens[0][0] != "StartTag"
                    or tokens[0][1] != "a" or len(tokens[0][2]) != count):
                raise AssertionError("unexpected exact-max attrs result")
        over_attr = b"<a" + b"".join(b" a%d=1" % index for index in range(524289)) + b">"
        batch.write_bytes(tokenizer_frame(b"data", b"", over_attr))
        rejected = subprocess.run([CLI, "batch", batch], capture_output=True, timeout=60)
        if rejected.returncode or rejected.stderr or rejected.stdout != error_record:
            raise AssertionError(f"unexpected over-max attrs batch: exit={rejected.returncode}")
        for payload in (
                b"x" * 33554432,
                b"<" + b"a" * 33554432 + b">",
                b'<a b="' + b"v" * 33554431 + b'">'):
            batch.write_bytes(tokenizer_frame(b"data", b"", payload))
            complete = subprocess.run([CLI, "batch", batch], capture_output=True, timeout=60)
            if complete.returncode or complete.stderr or len(complete.stdout.splitlines()) != 1:
                raise AssertionError(f"unexpected exact-max text batch {payload[:24]!r}")
            fields = json.loads(complete.stdout.decode("utf-8"), object_pairs_hook=unique_fields)
            if not fields.get("ok"):
                raise AssertionError(f"exact-max text batch failed: {payload[:24]!r}")
        for payload in (
                b"x" * 33554433,
                b"<" + b"a" * 33554433 + b">",
                b'<a b="' + b"v" * 33554432 + b'">',
                b"<!--" + b"c" * 33554433 + b"-->",
                b"<?pi " + b"d" * 33554433 + b"?>",
                b"<?" + b"!" * 33554433 + b">",
                b"<!DOCTYPE " + b"n" * 33554433 + b">"):
            batch.write_bytes(tokenizer_frame(b"data", b"", payload))
            rejected = subprocess.run([CLI, "batch", batch], capture_output=True, timeout=60)
            if rejected.returncode or rejected.stderr or rejected.stdout != error_record:
                raise AssertionError(f"unexpected over-max text batch {payload[:24]!r}: exit={rejected.returncode}")
        batch.write_bytes(tokenizer_frame(b"data", b"", b"<!--x-->" * 1048576))
        complete = subprocess.run([CLI, "batch", batch], capture_output=True, timeout=60)
        if complete.returncode or complete.stderr or len(complete.stdout.splitlines()) != 1:
            raise AssertionError("unexpected exact-max tokens batch")
        fields = json.loads(complete.stdout.decode("utf-8"), object_pairs_hook=unique_fields)
        if fields["out"] != [["Comment", "x"]] * 1048576:
            raise AssertionError("unexpected exact-max tokens result")
        batch.write_bytes(tokenizer_frame(b"data", b"", b"<!--x-->" * 1048577))
        rejected = subprocess.run([CLI, "batch", batch], capture_output=True, timeout=60)
        if rejected.returncode or rejected.stderr or rejected.stdout != error_record:
            raise AssertionError(f"unexpected over-max tokens batch: exit={rejected.returncode}")
        # The error record never stops the batch: the next frame runs, and
        # records before and after it keep their order.
        error_frame = tokenizer_frame(b"data", b"", over_attr)
        for frames, expected_names in (
                ((error_frame, b"D|0|0\n"), ("error", "empty")),
                ((error_frame, tokenizer_frame(b"data", b"", b"y")), ("error", "char"))):
            batch.write_bytes(b"".join(frames))
            complete = subprocess.run([CLI, "batch", batch], capture_output=True, timeout=60)
            records = complete.stdout.splitlines()
            if complete.returncode or complete.stderr or len(records) != 2:
                raise AssertionError(f"unexpected error-continuation batch: exit={complete.returncode}")
            if records[0] + b"\n" != error_record:
                raise AssertionError("unexpected error-continuation first record")
            fields = json.loads(records[1], object_pairs_hook=unique_fields)
            expected = ({"ok": True, "out": empty_document} if expected_names[1] == "empty"
                        else {"ok": True, "out": [["Character", "y"]]})
            if fields != expected:
                raise AssertionError(f"unexpected error-continuation second result: {fields!r}")
        batch.write_bytes(b"D|0|0\n" + error_frame + b"D|0|0\n")
        complete = subprocess.run([CLI, "batch", batch], capture_output=True, timeout=60)
        records = complete.stdout.splitlines()
        if complete.returncode or complete.stderr or len(records) != 3:
            raise AssertionError(f"unexpected valid-error-valid batch: exit={complete.returncode}")
        if records[1] + b"\n" != error_record:
            raise AssertionError("unexpected valid-error-valid middle record")
        for record in (records[0], records[2]):
            fields = json.loads(record, object_pairs_hook=unique_fields)
            if fields != {"ok": True, "out": empty_document}:
                raise AssertionError(f"unexpected valid-error-valid result: {fields!r}")
        # Batch framing requires a seekable regular file: character devices
        # and directories are usage failures, never empty batches. Missing
        # files share that silent exit (open_batch_input / fseek checks).
        batch_targets = [Path(directory), Path(directory) / "missing.bin"]
        if Path("/dev/null").is_char_device():
            batch_targets.append(Path("/dev/null"))
        for target in batch_targets:
            rejected = subprocess.run([CLI, "batch", target], capture_output=True, timeout=10)
            if rejected.returncode != 2 or rejected.stdout or rejected.stderr:
                raise AssertionError(f"unexpected non-regular batch input {target}: exit={rejected.returncode}")
        # Compare with argument-free usage so diagnostics cannot echo the batch path or URL.
        usage = subprocess.run([CLI], capture_output=True, timeout=10)
        if usage.returncode != 2 or usage.stdout or b"Usage:" not in usage.stderr:
            raise AssertionError(f"unexpected CLI usage response: exit={usage.returncode}")
        for arguments in (("--sandbox-probe",), ("batch", batch), ("--resolve", "https://example.org/", "test")):
            result = subprocess.run([CLI, *arguments, "--unknown"], capture_output=True, timeout=10)
            if result.returncode != 2 or result.stdout or result.stderr != usage.stderr:
                raise AssertionError(f"unexpected {arguments[0]} trailing argument response: exit={result.returncode}")
        # A nonexistent target exposes any attempt to load before validating the mode.
        result = subprocess.run([CLI, "--unknown", Path(directory) / "missing.html", "--js"],
                                capture_output=True, timeout=10)
        if result.returncode != 2 or result.stdout or result.stderr != b"error: unknown mode: --unknown\n":
            raise AssertionError(f"unknown mode did not fail before loading: exit={result.returncode}")
        for mode in ("--bench", "--dom"):
            result = subprocess.run([CLI, mode, Path(directory) / "missing.html", "--js", "--runs", "2"],
                                    capture_output=True, timeout=10)
            if (result.returncode != 2 or result.stdout
                    or result.stderr != b"error: unknown option: --runs\n"):
                raise AssertionError(f"unexpected {mode} misplaced run count response: exit={result.returncode}")
        source = Path(directory) / "source.html"
        source.write_bytes(b"<p>keep</p>")
        alias = Path(directory) / "alias.ppm"
        alias.hardlink_to(source)
        collision_inputs = []
        if os.name == "posix":
            collision_inputs.append(source.as_uri() + "?query#fragment")
            colon_path = Path(directory) / "source:part.html"
            colon_path.hardlink_to(source)
            collision_inputs.extend((colon_path, colon_path.as_uri()))
        for arguments in (("--render-ppm", source, source),
                          *(("--render-ppm", target, alias) for target in collision_inputs),
                          ("--image-mem", source, "--ppm-out", alias),
                          ("--image-mem", f"file://{source}", "--dump-decoded", source)):
            result = subprocess.run([CLI, *arguments], capture_output=True, timeout=10)
            if (source.read_bytes() != b"<p>keep</p>" or result.returncode != 2 or result.stdout
                    or result.stderr != b"error: image output would overwrite input\n"):
                # Never echo local paths or unexpected subprocess output on collision failures.
                raise AssertionError(f"unexpected {arguments[0]} input collision denial: exit={result.returncode}")
        unused_output = Path(directory) / "unused.ppm"
        result = subprocess.run([CLI, "--image-mem", Path(directory) / "missing.html",
                                 "--ppm-out", unused_output, "--dump-decoded", unused_output],
                                capture_output=True, timeout=10)
        if (result.returncode != 2 or result.stdout or unused_output.exists()
                or result.stderr != b"error: --ppm-out and --dump-decoded require distinct paths\n"):
            raise AssertionError(f"unexpected image output collision denial: exit={result.returncode}")
        for option, value in (("--ppm-out", unused_output), ("--dump-decoded", unused_output),
                              ("--dpr", "2"), ("--scroll-sim", "1"), ("--scroll-margin", "2")):
            result = subprocess.run([CLI, "--dom", Path(directory) / "missing.html",
                                     "--js", option, value],
                                    capture_output=True, timeout=10)
            if (result.returncode != 2 or result.stdout
                    or result.stderr != f"error: unknown option: {option}\n".encode()):
                raise AssertionError(f"misplaced image option reached document load: {result}")
        # A missing target or option value must not swallow a script opt-out or create a file.
        for arguments, denial in (
            (('inspect', 'sayfa'), usage.stderr),
            (('--dom',), usage.stderr),
            (('--wpt',), usage.stderr),
            (('batch',), usage.stderr),
            (('--render-ppm', paint_fixture), usage.stderr),
            *((('inspect', 'sayfa', fixture, '--js', option),
               f'error: unknown inspect option: {option}{os.linesep}'.encode())
              for option in ('--sec', '--seç', '--duzey', '--düzey')),
            *((('--image-mem', paint_fixture, option),
               f'error: unknown option: {option}{os.linesep}'.encode())
              for option in ('--ppm-out', '--dump-decoded')),
        ):
            for value in ("", "--no-js"):
                result = subprocess.run([CLI, *arguments, value], cwd=directory,
                                        capture_output=True, timeout=10)
                if (result.returncode != 2 or result.stdout or result.stderr != denial
                        or (Path(directory) / "--no-js").exists()):
                    raise AssertionError(f"unexpected {arguments[0]} denial for {value!r}: exit={result.returncode}")
        # Invalid counts or dimensions must not silently change the workload.
        for arguments, minimum, maximum in (
            (("--bench-full", benchmark_fixture, "--runs"), 1, 200),
            (("--lifecycle-bench", benchmark_fixture), 1, 500),
            (("--park-cycles", benchmark_fixture), 1, 10000),
            (("--image-mem", paint_fixture, "--scroll-sim"), 0, 2**31 - 1),
            (("--scene", paint_fixture, "--width"), 1, 2**31 - 1),
            (("--scene", paint_fixture, "--height"), 1, 2**31 - 1),
            (("inspect", "sayfa", paint_fixture, "--width"), 1, 2**31 - 1),
        ):
            denial = f"error: expected integer in {minimum}..{maximum}".encode()
            for count in ("1junk", "", *map(str, range(-1, minimum)), str(maximum + 1), "9" * 40):
                result = subprocess.run([CLI, *arguments, count], capture_output=True, timeout=10)
                if (result.returncode != 2 or result.stdout
                        or result.stderr not in (denial + b"\n", denial + b"\r\n")):
                    raise AssertionError(f"{arguments[0]} expected only {denial!r}, exit={result.returncode}")
        invalid_numbers = ("", "1junk", "nan", "inf", "1e50", "1e-60")
        coordinate_error = b"error: --hit-test requires finite coordinates"
        for arguments, values, suffix, denial in (
            (("--image-mem", paint_fixture, "--dpr"), (*invalid_numbers, "0", "-1"), (),
             b"error: --dpr requires a positive finite number"),
            (("--image-mem", paint_fixture, "--scroll-margin"), (*invalid_numbers, "-1"), (),
             b"error: --scroll-margin requires a nonnegative finite number"),
            (("--hit-test", link_fixture), invalid_numbers, ("0",), coordinate_error),
            (("--hit-test", link_fixture, "0"), invalid_numbers, (), coordinate_error),
        ):
            for value in values:
                result = subprocess.run([CLI, *arguments, value, *suffix], capture_output=True, timeout=10)
                if (result.returncode != 2 or result.stdout
                        or result.stderr not in (denial + b"\n", denial + b"\r\n")):
                    raise AssertionError(f"expected only {denial!r}, exit={result.returncode}")
        image = paint_fixture.with_suffix(".ppm")
        images = ROOT / "research/rendering-001/fixtures/r10_images.html"
        # Preserve the scene when both names first resolve after scene creation.
        result = subprocess.run([CLI, "--image-mem", images, "--ppm-out", image,
                                 "--dump-decoded", f"{image.parent}/./{image.name}",
                                 "--width", "16", "--height", "16"],
                                capture_output=True, timeout=10)
        if (result.returncode != 1 or result.stdout
                or result.stderr != b"error: --ppm-out and --dump-decoded require distinct paths\n"
                or not image.read_bytes().startswith(b"P6\n16 16\n255\n")):
            raise AssertionError(f"new scene alias not rejected: {result}")
        image.unlink()
        # A small scene fails at buffered close; decoded pixels also exercise short writes.
        failing_outputs = []
        if Path("/dev/full").is_char_device():
            failing_outputs.append(Path("/dev/full"))
        if hasattr(os, "mkfifo"):
            readerless_pipe = Path(directory) / "readerless.ppm"
            os.mkfifo(readerless_pipe)
            failing_outputs.append(readerless_pipe)
        for destination in failing_outputs:
            for arguments in (("--render-ppm", paint_fixture),
                              ("--image-mem", paint_fixture, "--ppm-out"),
                              ("--image-mem", images, "--dump-decoded")):
                result = subprocess.run([CLI, *arguments, destination, "--width", "16",
                                         "--height", "16"], capture_output=True, timeout=10)
                if result.returncode != 1 or result.stdout or result.stderr:
                    raise AssertionError(f"{arguments[0]}: expected silent PPM write failure, exit={result.returncode}")
        for flags, expected in (([], "static"), (["--js"], "executed"),
                                (["--no-js"], "static"), (["--js", "--no-js"], "static"),
                                (["--no-js", "--js"], "executed")):
            enabled = expected == "executed"
            # Image profiling never runs scripts, even with an explicit --js.
            result = subprocess.run([str(CLI), "--image-mem", str(paint_fixture), "--ppm-out", str(image),
                                     "--width", "16", "--height", "16", *flags],
                                    capture_output=True, timeout=10, check=True)
            report = json.loads(result.stdout, object_pairs_hook=unique_fields)
            if report["mode"] != "image-mem" or report["fixture"] != str(paint_fixture):
                raise AssertionError(f"--image-mem {flags}: unexpected mode or fixture")
            # A read ending before the script also paints a static red frame.
            if type(report["html_bytes"]) is not int or report["html_bytes"] != paint_bytes:
                raise AssertionError(f"--image-mem {flags}: expected {paint_bytes} HTML bytes, got {report['html_bytes']!r}")
            if report["base_url"] != f"file://{paint_fixture.resolve()}":
                raise AssertionError(f"--image-mem {flags}: unexpected base URL {report['base_url']!r}")
            if report["ppm_out"] != str(image):
                raise AssertionError(f"--image-mem {flags}: unexpected ppm_out {report['ppm_out']!r}")
            if result.stderr or image.read_bytes() != b"P6\n16 16\n255\n" + b"\xff\x00\x00" * (16 * 16):
                raise AssertionError(f"--image-mem {flags}: expected static red frame, {result.stderr!r}")
            image.unlink()
            result = subprocess.run([str(CLI), "--render-ppm", str(paint_fixture), str(image),
                                     "--width", "16", "--height", "16", *flags],
                                    capture_output=True, timeout=10, check=True)
            # Extra scene items can be hidden behind the solid viewport.
            record = f"rendered {image} (16x16, 1 scene items, content_h=16.0)".encode("utf-8")
            if result.stdout not in (record + b"\n", record + b"\r\n"):
                raise AssertionError(f"--render-ppm {flags}: unexpected output {result.stdout!r}")
            pixel = b"\x00\x00\xff" if enabled else b"\xff\x00\x00"
            if result.stderr or image.read_bytes() != b"P6\n16 16\n255\n" + pixel * (16 * 16):
                raise AssertionError(f"--render-ppm {flags}: expected RGB {tuple(pixel)}, {result.stderr!r}")
            image.unlink()  # A missing render must not reuse the previous frame.
            result = subprocess.run([str(CLI), "--hit-test", str(link_fixture), "5", "8", *flags],
                                    capture_output=True, timeout=10, check=True)
            # Universal newline conversion would accept a bare CR as a complete record.
            href = f"#{expected}".encode("ascii")
            if result.stderr or result.stdout not in (href + b"\n", href + b"\r\n"):
                raise AssertionError(f"--hit-test {flags}: expected #{expected}, got {result}")
            # In both dumps the script must follow the sole heading child.
            # Checking only the first child misses an appended execution marker.
            result = subprocess.run([str(CLI), "--dom", str(fixture), *flags],
                                    capture_output=True, timeout=10, check=True)
            dump = result.stdout.decode("utf-8").replace("\r\n", "\n")
            headings = re.findall(r'^ +<h1> .*\n +#text "(.*)"\n +<script>', dump, re.MULTILINE)
            if result.stderr or dump.count("<h1>") != 1 or headings != [expected]:
                raise AssertionError(f"--dom {flags}: expected {expected}, got {headings}, {result.stderr!r}")
            # The heading is the only visible text in this scene.
            result = subprocess.run([str(CLI), "--scene", str(fixture), *flags],
                                    capture_output=True, timeout=10, check=True)
            items = json.loads(result.stdout, object_pairs_hook=unique_fields)["items"]
            visible_text = [item["text"] for item in items if item["kind"] == "text"]
            if result.stderr or visible_text != [expected]:
                raise AssertionError(f"--scene {flags}: expected {expected}, got {visible_text}, {result.stderr!r}")
            result = subprocess.run([str(CLI), "--semantic", str(fixture), *flags],
                                    capture_output=True, timeout=10, check=True)
            nodes = json.loads(result.stdout, object_pairs_hook=unique_fields)["nodes"]
            headings = [node["name"] for node in nodes if node["role"] == "heading"]
            if result.stderr or headings != [expected]:
                raise AssertionError(f"CLI {flags}: expected {expected}, got {headings}, {result.stderr!r}")
            # Inspect parses flags separately. Match the heading, not the script source.
            result = subprocess.run([str(CLI), "inspect", "sayfa", str(fixture), "--json", *flags],
                                    capture_output=True, timeout=10, check=True)
            tree = json.loads(result.stdout, object_pairs_hook=unique_fields)["text"]
            # Read the full text child; the heading preview includes a localized selection label.
            markers = re.findall(r'<h1#marker> (\S+).*\n +#text "(.*)"\n@n\d+ +<script>', tree)
            if result.stderr or tree.count("<h1#marker>") != 1 or markers != [(expected, expected)]:
                raise AssertionError(f"inspect {flags}: expected {expected}, got {markers}, {result.stderr!r}")
            # The fixture has six nodes before local.js appends one div. Using the
            # default run as its own baseline would hide an extra mutation in every mode.
            expected_nodes = 7 if enabled else 6
            for requested_runs in (1, 2):
                check_full_benchmark(benchmark_fixture, flags, enabled, expected_nodes, requested_runs)
            # The single-load path runs external scripts outside the full benchmark loop.
            result = subprocess.run([str(CLI), "--bench", str(benchmark_fixture), *flags],
                                    capture_output=True, timeout=10, check=True)
            single_load = json.loads(result.stdout, object_pairs_hook=unique_fields)
            if single_load["file"] != str(benchmark_fixture):
                raise AssertionError(f"--bench {flags}: unexpected fixture {single_load['file']!r}")
            # EOF before </script> still produces six nodes without executing local.js.
            loaded_bytes = single_load["bytes"]
            if type(loaded_bytes) is not int or loaded_bytes != benchmark_bytes:
                raise AssertionError(f"--bench {flags}: expected {benchmark_bytes} bytes, got {loaded_bytes!r}")
            nodes = single_load["dom_nodes"]
            if result.stderr or type(nodes) is not int or nodes != expected_nodes:
                raise AssertionError(f"--bench {flags}: expected {expected_nodes} DOM nodes, got {nodes!r}, {result.stderr!r}")
        # WPT forces scripts on, so it must reject an explicit opt-out at option parsing.
        # Require the complete diagnostic, including its platform line ending.
        rejection = b"error: unknown option: --no-js"
        for flags in (["--no-js"], ["--js", "--no-js"], ["--no-js", "--js"]):
            result = subprocess.run([str(CLI), "--wpt", str(fixture), *flags],
                                    capture_output=True, timeout=10)
            if (result.returncode != 2 or result.stdout
                    or result.stderr not in (rejection + b"\n", rejection + b"\r\n")):
                raise AssertionError(f"WPT did not reject --no-js: {result}")
    print("[PASS] SEC-4: image-mem stays static even with --js; render-ppm, hit-test, DOM, scene, semantic, inspect and both benchmark modes require --js for scripts; WPT rejects --no-js")


# The zero-initialized property stays off; the judge opt-in uses a separate
# method and the user-triggered site toggle writes through weakSelf.
def test_default_safe_js_posture():
    source = (ROOT / "macos" / "main.m").read_text("utf-8")
    launch = re.search(r"^- \(void\)applicationDidFinishLaunching:[^{]+\{(.*?)^\}",
                       source, re.MULTILINE | re.DOTALL)
    if not launch or "BOOL jsEnabled;" not in source:
        raise AssertionError("missing macOS launch method or JS property")
    # Only plain assignment to NO establishes the safe default; |= NO preserves state.
    flag = r"\b(?:self\s*\.\s*jsEnabled|_jsEnabled)\b"
    # Parentheses around the assignment or update target do not change the write.
    flag = rf"(?:{flag}|\(\s*{flag}\s*\))"
    assignment = r"\s*(?:=(?!=)(?!\s*NO\s*;)|(?:[+*/%&|^-]|<<|>>)=)"
    # Either increment or decrement can turn a zero BOOL into a nonzero value.
    update = r"(?:\+\+|--)"
    if (re.search(flag + assignment, launch[1])
            or re.search(update + r"\s*" + flag, launch[1])
            or re.search(flag + r"\s*" + update, launch[1])
            or re.search(r"\[\s*self\s+setJsEnabled\s*:", launch[1])):
        raise AssertionError("JS must remain OFF by default until #19 is resolved")
    print("[PASS] SEC-4: no direct JS enablement in macOS launch source")


def main() -> int:
    if not CLI.exists():
        print(f"error: {CLI} not found", file=sys.stderr)
        return 1
    test_probe_status()
    if test_os_sandbox_probe():
        return 1
    test_disallowed_schemes_rejected()
    test_local_target_cutoff()
    test_resolver_utf8()
    test_resolver_capacity()
    test_stdout_failure()
    test_hostile_nested_and_nul_html()
    test_cli_script_opt_in()
    test_default_safe_js_posture()
    print("ALL NEGATIVE SECURITY & SANDBOX JUDGES PASSED (#19 remains open until production site isolation)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
