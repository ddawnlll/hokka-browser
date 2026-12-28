#!/usr/bin/env python3
# ============================================================================
# message_channel_judge.py — MessageChannel delivers once, in order, with transfer (#108)
# ============================================================================
#
# WHY
#   MessageChannel is a host API the WPT encodeInto test needs. A duplicate or
#   reordered delivery, a detached buffer after a failed clone, or a handler
#   that never yields would silently break every page that uses it.
#
# WHAT
#   Runs tests/fixtures/message_channel.html with JavaScript enabled and reads the
#   rendered output as "|"-separated records (layout cannot split them). Checks:
#   the synchronous results come first (transfer detaches; a clone error keeps
#   the buffer), each message on a port arrives exactly once and in order, a
#   message queued before start() arrives once, and a 200-hop ping-pong
#   completes one message per task.
#
# WHERE
#   make test -> tests/judges/message_channel_judge.py -> build/hokka --scene --js
#
# MONOGRAPH   [M:I8] [M:I10]
# ============================================================================
import json
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
SYNC = ["detached:0", "clone-error:true:8"]
PORT1 = ["got:one", 'got:{"n":2}', 'got:[3,"x"]', "got:AB8"]
HELD = "held:queued-before-start"
PINGPONG = "pingpong:200"


# Returns the fixture's rendered records, split on "|" after joining the text runs.
def records() -> list[str]:
    got = subprocess.run([str(ROOT / "build/hokka"), "--scene",
                          str(ROOT / "tests/fixtures/message_channel.html"), "--js"],
                         capture_output=True, text=True, timeout=60)
    if got.returncode != 0:
        raise SystemExit(f"[FAIL] scene dump failed: {got.stderr.strip()}")
    runs = [i["text"] for i in json.loads(got.stdout)["items"] if i["kind"] == "text"]
    return [r for r in "".join(runs).split("|") if r]


def main() -> int:
    got = records()
    problems = []
    if got[:2] != SYNC:
        problems.append(f"synchronous results must come first, got {got[:2]!r}")
    port1 = [r for r in got if r.startswith("got:")]
    if port1 != PORT1:
        problems.append(f"port order {port1!r}, expected {PORT1!r}")
    for label in (HELD, PINGPONG):
        if got.count(label) != 1:
            problems.append(f"{label} delivered {got.count(label)} times, expected 1")
    if problems:
        print("[FAIL] MessageChannel: " + "; ".join(problems))
        return 1
    print("[PASS] MessageChannel: once, in order, transfer detaches, clone error keeps buffer, ping-pong completes")
    return 0


if __name__ == "__main__":
    sys.exit(main())
