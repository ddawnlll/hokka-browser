#!/usr/bin/env python3
# ============================================================================
# issue_dedupe.py — plans one issue action per discovery finding, read-only (#59)
# ============================================================================
#
# WHY
#   A finding must not create a second issue when the same defect already has
#   one, open or closed. Reopening is allowed only for a matching closed issue.
#
# WHAT
#   Reads a discovery report and a snapshot of issues (gh issue list JSON).
#   Each finding carries a stable finding_id; issues carry it in a marker line.
#   Emits update (open match), reopen (closed match), or create (no match).
#   Uncertain results are queued and never filed. Writes nothing.
#
# WHERE
#   judges/discovery.py -> report JSON -> this file -> action plan JSON
#   operator -> gh issue list --state all --json number,state,title,body
#
# INVARIANTS
#   - Pure function: same report and issues always give the same plan.
#   - Malformed input fails closed with DedupeError; no partial plan is printed.
#   - No GitHub write is possible from this file. Autonomous writes stay off
#     until the native worker and provider are verified (#59).
#
# MONOGRAPH   [M:I8] [M:I10]
# ============================================================================
from __future__ import annotations

import argparse
import json
import re
import sys
from pathlib import Path

MARKER = re.compile(r"<!--\s*hokka-finding:\s*([0-9a-fA-F]{16,64})\s*-->")
FILED = {"finding", "dimension-mismatch"}


class DedupeError(Exception):
    """Malformed report or issue snapshot; nothing is planned."""


# Indexes issues by the finding ids in their body markers, lowest number first.
def index_issues(issues: list) -> dict[str, list[dict]]:
    if not isinstance(issues, list):
        raise DedupeError("issue snapshot must be a JSON list")
    found: dict[str, list[dict]] = {}
    for issue in issues:
        if not isinstance(issue, dict) or not isinstance(issue.get("number"), int):
            raise DedupeError("issue entries need an integer number")
        state = issue.get("state")
        if state not in ("OPEN", "CLOSED"):
            raise DedupeError(f"issue #{issue['number']} has an unknown state")
        text = []
        for field in ("title", "body"):
            value = issue.get(field) or ""
            if not isinstance(value, str):
                raise DedupeError(f"issue #{issue['number']} {field} must be text")
            text.append(value)
        for fid in {m.lower() for m in MARKER.findall("\n".join(text))}:
            found.setdefault(fid, []).append(issue)
    for matches in found.values():
        matches.sort(key=lambda item: item["number"])
    return found


# Picks the one action for a finding from its matching issues.
def decide(finding_id: str, matches: list[dict]) -> tuple[str, int | None]:
    open_matches = [m for m in matches if m["state"] == "OPEN"]
    if open_matches:
        return "update", open_matches[0]["number"]
    if matches:
        return "reopen", matches[0]["number"]
    return "create", None


# Plans one action per filed finding and queues every uncertain case; writes nothing.
def plan(report, issues) -> list[dict]:
    if not isinstance(report, dict) or not isinstance(report.get("cases"), list):
        raise DedupeError("report must be an object with a cases list")
    index = index_issues(issues)
    actions = []
    for case in report["cases"]:
        if not isinstance(case, dict):
            raise DedupeError("each case must be an object")
    for case in sorted(report["cases"], key=lambda c: str(c.get("id"))):
        verdict = case.get("verdict")
        if verdict == "uncertain":
            actions.append({"case": case.get("id"), "action": "queue", "issue": None})
            continue
        if verdict not in FILED:
            continue
        fid = case.get("finding_id")
        if not isinstance(fid, str) or not re.fullmatch(r"[0-9a-f]{16,64}", fid):
            raise DedupeError(f"finding for {case.get('id')} has no valid finding_id")
        action, number = decide(fid, index.get(fid, []))
        actions.append({"case": case.get("id"), "action": action, "issue": number,
                        "finding_id": fid, "routed_to": case.get("routed_to")})
    return actions


# Reads a report and an issue snapshot, prints the plan; no write flag exists.
def main(argv=None) -> int:
    parser = argparse.ArgumentParser(description="Plan issue actions for discovery findings (#59)")
    parser.add_argument("--report", type=Path, required=True)
    parser.add_argument("--issues", type=Path, required=True)
    args = parser.parse_args(argv)
    try:
        report = json.loads(args.report.read_text())
        issues = json.loads(args.issues.read_text())
        actions = plan(report, issues)
    except (OSError, ValueError, DedupeError) as exc:
        print(f"[FAIL] dedupe refused ({exc})", file=sys.stderr)
        return 1
    print(json.dumps(actions, sort_keys=True, indent=1))
    return 0


if __name__ == "__main__":
    sys.exit(main())
