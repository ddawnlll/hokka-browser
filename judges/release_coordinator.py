#!/usr/bin/env python3
# ============================================================================
# release_coordinator.py — fail-closed dry-run release planner (#71, v0.6.3)
# ============================================================================
#
# WHY
#   A release must never be drafted from stale evidence, an existing tag, or
#   while a frozen issue — above all the #19 security gate for production —
#   is still open. This planner proves every gate against the exact frozen
#   SHA before emitting a plan, and emits nothing when any gate fails.
#
# WHAT
#   Loads a frozen release spec (version, issues, base/head, platforms,
#   promotion, previous good tag), verifies the independently signed
#   evidence bundle (detached SSH signature + judges/evidence_manifest.py
#   validation, i.e. gate freshness, checksums and visual evidence), resolves
#   issue states read-only, rejects duplicate tags, enforces the expected
#   head freeze, and writes a deterministic dry-run plan with a rollback
#   record. Re-running with the same tag+head is idempotent; a different
#   release in the same state file is refused.
#
# WHERE
#   operator CLI -> this file -> evidence_manifest.validate (bundle gates)
#                                -> git tag list / gh issue view (read-only)
#
# INVARIANTS
#   - Fail-closed: any gate error exits nonzero and writes no plan.
#   - Production promotion requires #19 CLOSED; otherwise prerelease only.
#   - Tags are never rewritten; rollback publishes a corrective version.
#   - SKIP: actual publish is not implemented — it needs the protected
#     release identity/secrets that do not exist in this local loop yet.
#     The verified dry-run plan is the deliverable; publishing stays a
#     reviewed manual step until that identity exists.
#
# MONOGRAPH   [M:I8] [M:I10]
# ============================================================================
from __future__ import annotations

import argparse
import json
import os
import subprocess
import sys
import tempfile
from pathlib import Path

import evidence_manifest

PLATFORMS = ("Linux", "Darwin", "Windows")
SECURITY_GATE_ISSUE = 19


class ReleaseError(Exception):
    """One release-gate violation, rendered as a single FAIL line."""


# Maps a version string to its immutable release tag.
def tag_for(version: str) -> str:
    """Returns the tag for a strict ASCII semver version, or raises.

    Canonical form only: three numeric components without leading zeroes,
    optional prerelease of dot-separated non-empty ASCII identifiers
    (numeric identifiers likewise without leading zeroes). Aliases such as
    "00.6.3" or a trailing newline are rejected so a spec can never smuggle
    a second spelling of an existing tag past the duplicate check.
    """
    if not isinstance(version, str) or not version or not version.isascii():
        raise ReleaseError(f"malformed version: {version!r}")
    core, dash, prerelease = version.partition("-")
    parts = core.split(".")
    if len(parts) != 3 or any(
        not p.isdigit() or (len(p) > 1 and p.startswith("0")) for p in parts
    ):
        raise ReleaseError(f"malformed version: {version!r}")
    if dash:
        for ident in prerelease.split("."):
            if (not ident or not any(c.isalnum() for c in ident)
                    or not all(c.isalnum() or c == "-" for c in ident)):
                raise ReleaseError(f"malformed version: {version!r}")
            if ident.isdigit() and len(ident) > 1 and ident.startswith("0"):
                raise ReleaseError(f"malformed version: {version!r}")
    return f"v{version}"


# Runs a read-only command and returns (returncode, stdout); never raises.
def default_runner(argv: list[str]) -> tuple[int, str]:
    """Executes one bounded read-only command for state resolution."""
    try:
        got = subprocess.run(argv, capture_output=True, text=True, timeout=30)
    except (OSError, subprocess.TimeoutExpired):
        return 1, ""
    return got.returncode, got.stdout


# Resolves GitHub issue states; any partial failure refuses the whole plan.
def resolve_issue_states(issue_ids: list[int], runner=default_runner) -> dict[int, str]:
    """Returns {issue: state} or raises ReleaseError on any API failure."""
    states = {}
    for issue in issue_ids:
        rc, out = runner(["gh", "issue", "view", str(issue), "--json", "state"])
        if rc != 0:
            raise ReleaseError(f"partial API failure resolving issue #{issue}; refusing to plan")
        try:
            states[issue] = json.loads(out)["state"]
        except (ValueError, KeyError, TypeError) as exc:
            raise ReleaseError(f"unparsable GitHub state for issue #{issue}") from exc
    return states


# Counts open issues on the GitHub milestone named after the version; no milestone fails closed.
def resolve_milestone(version: str, runner=default_runner) -> int:
    """Returns the milestone's open-issue count, or raises ReleaseError."""
    rc, out = runner(["gh", "api", "repos/{owner}/{repo}/milestones?state=all&per_page=100"])
    if rc != 0:
        raise ReleaseError("partial API failure resolving milestones; refusing to plan")
    try:
        milestones = json.loads(out)
    except ValueError as exc:
        raise ReleaseError("unparsable GitHub milestone list") from exc
    for milestone in milestones if isinstance(milestones, list) else []:
        if isinstance(milestone, dict) and milestone.get("title") == version:
            count = milestone.get("open_issues")
            if not isinstance(count, int) or isinstance(count, bool):
                raise ReleaseError(f"unparsable open count for milestone {version}")
            return count
    raise ReleaseError(f"no GitHub milestone named {version}; milestone wiring is required")


# Lists existing tags read-only so a duplicate can be refused before planning.
def existing_tags(runner=default_runner) -> set[str]:
    """Returns the repository tag set, or raises ReleaseError."""
    rc, out = runner(["git", "tag", "--list"])
    if rc != 0:
        raise ReleaseError("cannot list existing tags; refusing to plan")
    return {line.strip() for line in out.splitlines() if line.strip()}


# Verifies the detached SSH signature over the exact manifest bytes.
def verify_signature(
    manifest: Path, reviewer: str, allowed_signers: Path, repo: Path, raw: bytes | None = None
) -> None:
    """Trust anchor must live outside the candidate checkout and bundle.

    `raw` is the exact byte string the caller will validate: signature and
    validation must cover one read, never two (a swap between reads would
    verify one manifest and plan from another).
    """
    signers = allowed_signers.resolve()
    bundle = manifest.resolve().parent
    checkout = repo.resolve()
    if signers.is_relative_to(checkout) or signers.is_relative_to(bundle):
        raise ReleaseError("review trust file must be outside the checkout and evidence bundle")
    if not manifest.is_file():
        raise ReleaseError(f"evidence manifest not found: {manifest}")
    try:
        got = subprocess.run(
            ["ssh-keygen", "-Y", "verify", "-f", str(signers), "-I", reviewer,
             "-n", "hokka-evidence", "-s", f"{manifest}.sig"],
            input=raw if raw is not None else manifest.read_bytes(),
            capture_output=True, timeout=20,
        )
    except (OSError, subprocess.TimeoutExpired) as exc:
        raise ReleaseError(f"signature verification could not run: {exc}") from exc
    if got.returncode != 0:
        raise ReleaseError("evidence signature verification failed")


# Shape-checks a parsed release spec; shared by the loader and the planner.
def validate_spec(spec) -> None:
    """Enforces the frozen-spec shape; every deviation fails closed."""
    if not isinstance(spec, dict):
        raise ReleaseError("release spec must be a JSON object")
    for key in ("version", "issues", "base", "head", "platforms", "promotion",
                "previous_good_tag"):
        if key not in spec:
            raise ReleaseError(f"release spec missing {key!r}")
    tag_for(spec["version"])  # canonical spelling or ReleaseError
    if not isinstance(spec["issues"], list) or not spec["issues"] or not all(
        isinstance(i, int) and not isinstance(i, bool) and i > 0 for i in spec["issues"]
    ):
        raise ReleaseError("spec.issues must be a non-empty list of positive integers")
    if len(set(spec["issues"])) != len(spec["issues"]):
        raise ReleaseError("spec.issues contains duplicates")
    if len(spec["issues"]) > 32:
        raise ReleaseError("spec.issues exceeds the frozen-manifest bound (32)")
    for key in ("base", "head"):
        value = spec[key]
        if not (isinstance(value, str) and len(value) == 40
                and all(c in "0123456789abcdef" for c in value)):
            raise ReleaseError(f"spec.{key} must be a 40-char lowercase hex SHA")
    if spec["base"] == spec["head"]:
        raise ReleaseError("spec.base and spec.head are identical")
    if not isinstance(spec["platforms"], list) or not spec["platforms"] or any(
        p not in PLATFORMS for p in spec["platforms"]
    ):
        raise ReleaseError(f"spec.platforms must be a non-empty subset of {list(PLATFORMS)}")
    if len(set(spec["platforms"])) != len(spec["platforms"]):
        raise ReleaseError("spec.platforms contains duplicates")
    if spec["promotion"] not in ("prerelease", "production"):
        raise ReleaseError("spec.promotion must be 'prerelease' or 'production'")
    acceptance = spec.get("user_acceptance", {})
    if not isinstance(acceptance, dict):
        raise ReleaseError("spec.user_acceptance must be an object of issue -> status")
    for key, status in acceptance.items():
        if not (key.isascii() and key.isdecimal() and key == str(int(key)) and int(key) > 0):
            raise ReleaseError(f"spec.user_acceptance key {key!r} is not a positive issue number")
        if status not in ("accepted", "pending"):
            raise ReleaseError(f"spec.user_acceptance[{key}] must be 'accepted' or 'pending'")
    previous = spec["previous_good_tag"]
    if previous is not None:
        if not isinstance(previous, str) or not previous.startswith("v"):
            raise ReleaseError("spec.previous_good_tag must be null or a canonical v<semver> tag")
        try:
            canonical = tag_for(previous[1:])
        except ReleaseError as exc:
            raise ReleaseError(
                f"spec.previous_good_tag is not a canonical tag: {previous!r}") from exc
        if canonical != previous:
            raise ReleaseError("spec.previous_good_tag is not a canonical tag")


# Loads and shape-checks the frozen release spec.
def load_spec(path: Path) -> dict:
    """Parses the spec JSON; malformed specs fail closed before any gate."""
    try:
        spec = json.loads(path.read_text())
    except (OSError, UnicodeDecodeError, json.JSONDecodeError) as exc:
        raise ReleaseError(f"unreadable release spec ({exc})") from exc
    validate_spec(spec)
    return spec


# Evaluates every release gate and returns the deterministic dry-run plan.
def plan_release(
    spec: dict,
    *,
    issue_states: dict[int, str],
    tags: set[str],
    expected_head: str | None = None,
    evidence_check=None,
    milestone_open: int,
) -> dict:
    """Proves gates in order; raises ReleaseError on the first failure."""
    validate_spec(spec)
    tag = tag_for(spec["version"])
    passed = []
    if tag in tags:
        raise ReleaseError(f"duplicate tag {tag}; tags are never rewritten")
    passed.append("tag-free")

    open_issues = []
    for issue in spec["issues"]:
        if issue not in issue_states:
            raise ReleaseError(f"no resolved state for issue #{issue}; refusing to plan")
        if issue_states[issue] != "CLOSED":
            open_issues.append(issue)
    if open_issues:
        if spec["promotion"] == "production" and SECURITY_GATE_ISSUE in open_issues:
            raise ReleaseError(
                "production promotion blocked: security gate #19 is not CLOSED; "
                "prerelease is the only permitted action")
        raise ReleaseError(
            "frozen issues still open: " + ", ".join(f"#{i}" for i in open_issues))
    passed.append("issues-closed")

    if expected_head is not None:
        if expected_head != spec["head"]:
            raise ReleaseError("head freeze mismatch: candidate moved after the spec was frozen")
        passed.append("head-frozen")

    if not isinstance(milestone_open, int) or isinstance(milestone_open, bool):
        raise ReleaseError("milestone gate not evaluated; refusing to plan")
    if milestone_open:
        raise ReleaseError(
            f"open milestone blocker: {milestone_open} issue(s) still open on {spec['version']}")
    passed.append("milestone-clear")

    pending = sorted(int(i) for i, status in spec.get("user_acceptance", {}).items()
                     if status == "pending")
    if pending:
        raise ReleaseError("user-feature acceptance pending: " + ", ".join(f"#{i}" for i in pending))
    passed.append("user-acceptance-complete")

    if evidence_check is not None:
        try:
            evidence_check()
        except ReleaseError:
            raise
        except Exception as exc:  # bundle gates fail closed, whatever they raise
            raise ReleaseError(f"evidence gate failed: {exc}") from exc
        passed.append("evidence-verified")

    if spec["promotion"] == "production":
        if issue_states.get(SECURITY_GATE_ISSUE) != "CLOSED":
            raise ReleaseError(
                "production promotion blocked: security gate #19 is not CLOSED; "
                "prerelease is the only permitted action")
        passed.append("security-gate-19-closed")

    return {
        "action": "create-prerelease" if spec["promotion"] == "prerelease" else "create-production",
        "tag": tag,
        "version": spec["version"],
        "base": spec["base"],
        "head": spec["head"],
        "platforms": sorted(spec["platforms"]),
        "issues": list(spec["issues"]),
        "gates_passed": passed,
        "previous_good": {
            "tag": spec.get("previous_good_tag"),
            "rollback": "keep the previous good tag's artifacts; publish a new "
                        "corrective version — never rewrite a tag",
        },
        "dry_run": True,
        "publish": False,
    }


# Writes the plan idempotently: an identical prior plan replays, else refuses.
def write_plan(state_path: Path, plan: dict) -> None:
    """Persists the plan atomically; a conflicting state file fails closed.

    The temp file is unique (mkstemp) and publication is os.link, which
    refuses to clobber an existing state file — concurrent writers or a
    pre-planted symlink can never silently replace another frozen plan.
    Replay requires the whole prior plan to equal this one, not merely
    matching tag+head fields.
    """
    blob = json.dumps(plan, sort_keys=True, indent=2) + "\n"
    state_path.parent.mkdir(parents=True, exist_ok=True)
    fd, tmp_name = tempfile.mkstemp(dir=state_path.parent, suffix=".tmp")
    tmp = Path(tmp_name)
    try:
        with os.fdopen(fd, "w") as stream:
            stream.write(blob)
        try:
            os.link(tmp, state_path)
            return
        except FileExistsError:
            pass
        try:
            prior = json.loads(state_path.read_text())
        except (OSError, UnicodeDecodeError, json.JSONDecodeError) as exc:
            raise ReleaseError(f"unreadable release state ({exc})") from exc
        if not isinstance(prior, dict):
            raise ReleaseError("release state is not a plan object; refusing to overwrite")
        if prior == plan:
            return  # idempotent replay of the identical frozen plan
        raise ReleaseError(
            f"state file already plans {prior.get('tag')} at {prior.get('head')}; "
            "refusing to overwrite a frozen release")
    finally:
        tmp.unlink(missing_ok=True)


# Computes whether judge/fixture files changed between the frozen revisions.
def tests_changed(repo: Path, base: str, head: str) -> bool:
    """Mirrors the signed-bundle rule: changed judges/fixtures need review."""
    try:
        got = subprocess.run(
            ["git", "-C", str(repo), "diff", "--name-only", base, head, "--", "judges", "fixtures"],
            capture_output=True, text=True, timeout=30)
    except (OSError, subprocess.TimeoutExpired) as exc:
        raise ReleaseError(f"cannot diff frozen revisions for judge/fixture changes: {exc}") from exc
    if got.returncode != 0:
        raise ReleaseError("cannot diff frozen revisions for judge/fixture changes")
    return bool(got.stdout.strip())


# Binds the signed bundle to this spec: the same frozen issue set, nothing wider.
def check_bundle_binding(manifest, spec: dict) -> None:
    """Refuses evidence minted for a different issue set than the spec."""
    if not isinstance(manifest, dict):
        raise ReleaseError("evidence manifest must be a JSON object")
    if set(manifest.get("issues") or []) != set(spec["issues"]):
        raise ReleaseError("evidence manifest issues do not match the frozen spec")


# CLI entry: verify the signed bundle, then plan (never publish).
def main() -> int:
    """Wires signature + bundle validation into the dry-run planner."""
    parser = argparse.ArgumentParser(description="Fail-closed dry-run release planner (#71)")
    parser.add_argument("--spec", type=Path, required=True)
    parser.add_argument("--manifest", type=Path, required=True, help="signed evidence manifest")
    parser.add_argument("--base", required=True, help="expected base SHA (operator-supplied)")
    parser.add_argument("--head", required=True, help="expected head SHA (operator-supplied)")
    parser.add_argument("--platform", action="append", required=True,
                        choices=PLATFORMS, help="required platform (repeatable)")
    parser.add_argument("--reviewer", required=True, help="trusted independent SSH principal")
    parser.add_argument("--allowed-signers", type=Path, required=True,
                        help="operator-managed SSH allowed signers file (outside the checkout)")
    parser.add_argument("--state", type=Path, default=Path("build/release-plan.json"))
    parser.add_argument("--repo", type=Path, default=Path(__file__).resolve().parent.parent)
    args = parser.parse_args()
    try:
        spec = load_spec(args.spec)
        if (args.base, args.head) != (spec["base"], spec["head"]):
            raise ReleaseError("operator-supplied base/head do not match the frozen spec")
        if set(args.platform) != set(spec["platforms"]):
            raise ReleaseError("operator-supplied platforms do not match the frozen spec")
        raw = args.manifest.read_bytes()
        verify_signature(args.manifest, args.reviewer, args.allowed_signers, args.repo, raw)
        bundle = args.manifest.resolve().parent
        manifest = json.loads(raw)
        changed = tests_changed(args.repo, args.base, args.head)

        def evidence_check():
            """Runs the signed bundle's content gates for the frozen SHAs."""
            check_bundle_binding(manifest, spec)
            evidence_manifest.validate(bundle, manifest, args.base, args.head,
                                       list(args.platform), changed)

        wanted = list(spec["issues"])
        if spec["promotion"] == "production" and SECURITY_GATE_ISSUE not in wanted:
            wanted.append(SECURITY_GATE_ISSUE)
        plan = plan_release(
            spec,
            issue_states=resolve_issue_states(wanted),
            tags=existing_tags(),
            milestone_open=resolve_milestone(spec["version"]),
            expected_head=args.head,
            evidence_check=evidence_check,
        )
        write_plan(args.state, plan)
    except ReleaseError as exc:
        print(f"[FAIL] {exc}")
        return 1
    except (OSError, UnicodeDecodeError, ValueError, KeyError, TypeError) as exc:
        print(f"[FAIL] release planning rejected ({type(exc).__name__}: {exc})")
        return 1
    print(json.dumps(plan, sort_keys=True, indent=2))
    print(f"DRY-RUN: plan for {plan['tag']} written to {args.state}; "
          "no tag or release was created.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
