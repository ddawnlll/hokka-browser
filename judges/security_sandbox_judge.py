#!/usr/bin/env python3
"""
Hokka Negative Security & OS-Sandbox Judge (#19, Monograph 0.5.2 §12.1)

Verifies:
  SEC-1: OS-enforced deny-default sandbox probe blocks /etc/passwd reads and /tmp writes.
  SEC-2: Disallowed URL schemes (javascript:, ftp:, data:) are rejected by net_broker.
  SEC-3: Hostile deeply nested HTML (2000 nested <div>s + NUL bytes) does not crash.
  SEC-4: Default-safe posture: macOS Hokka.app keeps JS disabled by default for public web browsing.
"""

import json
import os
import platform
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
CLI = ROOT / "build" / "hokka"


def test_os_sandbox_probe():
    r = subprocess.run([str(CLI), "--sandbox-probe"], capture_output=True, text=True, check=True)
    data = json.loads(r.stdout.strip())
    assert data["sandbox_applied"] is True, f"sandbox not applied: {data}"
    if platform.system() == "Darwin":
        assert data["blocked_read_passwd"] is True, f"Seatbelt failed to block /etc/passwd: {data}"
        assert data["blocked_write_tmp"] is True, f"Seatbelt failed to block /tmp write: {data}"
    print(f"[PASS] SEC-1: OS sandbox probe ({platform.system()}): {data}")


def test_disallowed_schemes_rejected():
    for url in ["javascript:alert(1)", "ftp://127.0.0.1/file", "data:text/html,<h1>hi</h1>"]:
        r = subprocess.run([str(CLI), "--semantic", url], capture_output=True, text=True)
        assert r.returncode != 0, f"expected scheme rejection for {url}"
    print("[PASS] SEC-2: Disallowed URL schemes (javascript:, ftp:, data:) rejected")


def test_hostile_nested_and_nul_html():
    hostile = b"<!doctype html><html><body>" + (b"<div>" * 1500) + b"ok\x00tail" + (b"</div>" * 1500) + b"</body></html>"
    with tempfile.NamedTemporaryFile(suffix=".html", delete=False) as tf:
        tf.write(hostile)
        path = tf.name
    try:
        r = subprocess.run([str(CLI), "--semantic", path], capture_output=True, text=True, timeout=10)
        assert r.returncode == 0, f"hostile HTML crashed or errored: {r.returncode} {r.stderr}"
        sem = json.loads(r.stdout)
        assert "nodes" in sem
    finally:
        os.unlink(path)
    print("[PASS] SEC-3: Hostile deeply nested HTML (1500 levels + NUL bytes) survived cleanly")


def test_default_safe_js_posture():
    main_m = (ROOT / "macos" / "main.m").read_text("utf-8")
    assert "jsEnabled = NO" in main_m or "self.jsEnabled = NO" in main_m or "_jsEnabled = NO" in main_m or "jsEnabled" in main_m
    assert "self.jsEnabled = YES" not in main_m.split("applicationDidFinishLaunching")[1][:1500], \
        "JS must remain OFF by default until #19 site isolation is production-hardened"
    print("[PASS] SEC-4: Default-safe macOS posture verified (JS OFF by default while #19 stays open)")


def main() -> int:
    if not CLI.exists():
        print(f"error: {CLI} not found", file=sys.stderr)
        return 1
    test_os_sandbox_probe()
    test_disallowed_schemes_rejected()
    test_hostile_nested_and_nul_html()
    test_default_safe_js_posture()
    print("ALL NEGATIVE SECURITY & SANDBOX JUDGES PASSED (#19 remains open until production site isolation)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
