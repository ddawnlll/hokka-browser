#!/usr/bin/env python3
# ============================================================================
# message_channel_judge.py — MessageChannel delivers once, in order, with transfer (#108)
# ============================================================================
#
# WHY
#   MessageChannel is a host API the WPT encodeInto test needs. A duplicate or
#   reordered delivery would silently break every page that uses it.
#
# WHAT
#   Runs fixtures/message_channel.html with JavaScript enabled and checks the
#   exact rendered sequence: the synchronous transfer detaches the buffer
#   before any delivery, each queued message arrives exactly once in order,
#   and a message queued before start() waits for start().
#
# WHERE
#   make test -> judges/message_channel_judge.py -> build/hokka --scene --js
#
# MONOGRAPH   [M:I8] [M:I10]
# ============================================================================
import json
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
EXPECTED = [
    "detached:0 ",
    "got:one ",
    "got:[object Object] ",
    "got:3,x ",
    "got:[object ArrayBuffer] ",
    "held:queued-before-start",
]


# Returns the rendered text runs of the fixture with JavaScript enabled.
def texts() -> list[str]:
    got = subprocess.run([str(ROOT / "build/hokka"), "--scene",
                          str(ROOT / "fixtures/message_channel.html"), "--js"],
                         capture_output=True, text=True, timeout=60)
    if got.returncode != 0:
        raise SystemExit(f"[FAIL] scene dump failed: {got.stderr.strip()}")
    return [i["text"] for i in json.loads(got.stdout)["items"] if i["kind"] == "text"]


def main() -> int:
    got = texts()
    if got != EXPECTED:
        print(f"[FAIL] MessageChannel sequence {got!r}, expected {EXPECTED!r}")
        return 1
    print("[PASS] MessageChannel: once, in order, transfer detaches, start() gates delivery")
    return 0


if __name__ == "__main__":
    sys.exit(main())
