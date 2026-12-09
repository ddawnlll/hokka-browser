#!/usr/bin/env python3
# ============================================================================
# merge_guard.py — merges a PR only on an independent PASS for its exact head (#71)
# ============================================================================
#
# WHY
#   A review is only evidence for the commit it read. Merging by PR number
#   lets the head move between review and merge, so the reviewed SHA must be
#   bound to the merge itself.
#
# WHAT
#   Verifies the detached SSH signature over the evidence manifest bytes
#   (release_coordinator.verify_signature), requires verdict PASS, a reviewer
#   other than the author, and a manifest head equal to the PR's current head.
#   Then runs `gh pr merge --match-head-commit <reviewed SHA>`, so GitHub
#   refuses the merge if the head moved after the check.
#
# WHERE
#   operator -> this file -> release_coordinator.verify_signature (trust file
#                            outside the checkout) -> gh pr view / gh pr merge
#
# INVARIANTS
#   - Fail-closed: any failed check exits 1 and performs no merge.
#   - Merges only into main, only OPEN PRs; never admin-bypasses protections.
#   - Dry-run (--dry-run) performs every read and check but no merge.
#
# MONOGRAPH   [M:I8] [M:I10]
# ============================================================================
from __future__ import annotations

import argparse
import json
import re
import subprocess
import sys
from pathlib import Path

import release_coordinator
from release_coordinator import ReleaseError

SHA = re.compile(r"[0-9a-f]{40}")


# Runs gh with argv; returns (returncode, stdout). Injected in tests.
def default_runner(argv: list[str]) -> tuple[int, str]:
    got = subprocess.run(argv, capture_output=True, text=True, timeout=60)
    return got.returncode, got.stdout


# Reads the PR's current state; refuses anything but an open PR into main.
def pr_state(number: int, runner) -> dict:
    code, out = runner(["gh", "pr", "view", str(number), "--json",
                        "state,baseRefName,headRefOid,author"])
    if code != 0:
        raise ReleaseError(f"cannot read PR #{number}")
    pr = json.loads(out)
    if pr.get("state") != "OPEN":
        raise ReleaseError(f"PR #{number} is not open")
    if pr.get("baseRefName") != "main":
        raise ReleaseError(f"PR #{number} does not target main")
    if not SHA.fullmatch(pr.get("headRefOid") or ""):
        raise ReleaseError(f"PR #{number} head SHA unreadable")
    return pr


# Checks the signed manifest's verdict and head binding; returns the reviewed SHA.
def check_review(manifest, pr: dict, reviewer: str, number: int) -> str:
    if not isinstance(manifest, dict):
        raise ReleaseError("review manifest must be a JSON object")
    if manifest.get("pr") != number:
        raise ReleaseError(f"review manifest is not bound to PR #{number}")
    if manifest.get("verdict") != "PASS":
        raise ReleaseError("review verdict is not PASS")
    reviewed = manifest.get("head")
    if not isinstance(reviewed, str) or not SHA.fullmatch(reviewed):
        raise ReleaseError("manifest head is not a full SHA")
    if reviewed != pr["headRefOid"]:
        raise ReleaseError(f"PR head {pr['headRefOid']} is not the reviewed head {reviewed}")
    # Binds the manifest to this PR's author and refuses self-review.
    author = (pr.get("author") or {}).get("login") or ""
    if not author or manifest.get("author") != author:
        raise ReleaseError("manifest author does not match the PR author")
    if reviewer.lower() == author.lower():
        raise ReleaseError("reviewer is the author; review must be independent")
    return reviewed


# Merges only the exact reviewed head; GitHub rejects the merge if it moved.
def merge(number: int, reviewed: str, runner) -> None:
    code, out = runner(["gh", "pr", "merge", str(number), "--squash",
                        "--match-head-commit", reviewed])
    if code != 0:
        raise ReleaseError(f"merge refused by GitHub for head {reviewed}: {out.strip()}")


def main(argv=None, runner=default_runner) -> int:
    parser = argparse.ArgumentParser(description="Merge a PR only on independent PASS (#71)")
    parser.add_argument("--pr", type=int, required=True)
    parser.add_argument("--manifest", type=Path, required=True, help="signed review manifest")
    parser.add_argument("--reviewer", required=True, help="trusted independent SSH principal")
    parser.add_argument("--allowed-signers", type=Path, required=True)
    parser.add_argument("--repo", type=Path, default=Path(__file__).resolve().parent.parent)
    parser.add_argument("--dry-run", action="store_true")
    args = parser.parse_args(argv)
    try:
        pr = pr_state(args.pr, runner)
        raw = args.manifest.read_bytes()
        release_coordinator.verify_signature(args.manifest, args.reviewer,
                                             args.allowed_signers, args.repo, raw)
        reviewed = check_review(json.loads(raw), pr, args.reviewer, args.pr)
        if args.dry_run:
            print(f"DRY-RUN: PR #{args.pr} would merge exact head {reviewed}")
            return 0
        merge(args.pr, reviewed, runner)
    except ReleaseError as exc:
        print(f"[FAIL] {exc}")
        return 1
    except (OSError, UnicodeDecodeError, ValueError, KeyError, TypeError, subprocess.TimeoutExpired) as exc:
        print(f"[FAIL] merge rejected ({type(exc).__name__}: {exc})")
        return 1
    print(f"MERGED: PR #{args.pr} at reviewed head {reviewed}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
