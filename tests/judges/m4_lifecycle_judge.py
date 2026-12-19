#!/usr/bin/env python3
# ============================================================================
# tests/judges/m4_lifecycle_judge.py — M4 Tab Lifecycle & Hokka Resource Ledger Judge
# ============================================================================
#
# WHY
#   Verifies M4's Active -> Frozen -> Discarded lifecycle transitions and
#   HOKKA_LEDGER accounting: freezing drops GPU surface bytes while preserving
#   Scene IR [M:I9]; discarding clears core arenas and invokes trim_memory() [M:I1].
#
# MONOGRAPH   [M:I1] [M:I3] [M:I9] [M:M4] [M:HOKKA_LEDGER] [M:I10]
# ============================================================================
import json
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent.parent
CLI = ROOT / "build" / "hokka"
WIKI = ROOT / "tests" / "fixtures" / "wikipedia_wu_wei.html"


def main() -> int:
    if not CLI.exists():
        print(f"error: {CLI} not found", file=sys.stderr)
        return 1

    res = subprocess.run([str(CLI), "--ledger", str(WIKI)], capture_output=True, text=True)
    if res.returncode != 0:
        print(f"error: --ledger failed: {res.stderr}", file=sys.stderr)
        return 1

    d = json.loads(res.stdout)
    assert d["active_accounted_bytes"] > 8 * 1024 * 1024, "Active state must account for GPU + core bytes"
    assert d["frozen_accounted_bytes"] < d["active_accounted_bytes"] - 7 * 1024 * 1024, (
        "Frozen state must release GPU surface bytes"
    )
    assert d["scene_items_after_freeze"] > 20, "Scene IR must persist across Freeze [M:I9]"
    assert d["discarded_accounted_bytes"] < d["frozen_accounted_bytes"], (
        "Discarded state must release core DOM/text/IR arenas"
    )
    assert d["ledger"]["budget_bytes"] == 1073741824, "Default Hokka budget must be 1 GiB"
    assert d["ledger"]["tabs"][0]["state"] == "Discarded"

    print(
        f"[PASS] M4-1: Active({d['active_accounted_bytes']}B) -> Frozen({d['frozen_accounted_bytes']}B, "
        f"scene={d['scene_items_after_freeze']} persisted) -> Discarded({d['discarded_accounted_bytes']}B, "
        f"rss={d['rss_active_kib']}->{d['rss_discarded_kib']}KiB)"
    )
    print("ALL M4 LIFECYCLE & LEDGER JUDGES PASSED")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
