#!/usr/bin/env python3
# ============================================================================
# discovery.py — deterministic differential-discovery harness (#59, v0.6.3)
# ============================================================================
#
# WHY
#   Manual screenshot bug-hunting does not scale, and comparing Hokka only
#   to itself proves nothing. This harness consumes captures that already
#   exist (evidence manifests and before/after/reference triples), measures
#   pixel disagreement deterministically, and clusters the results into
#   structured findings that route to canonical issues. Same input bytes
#   always produce the same output bytes: replay is idempotent.
#
# WHAT
#   Two read-only input modes:
#     manifest  docs/evidence/**\/manifest.json with schema hokka.evidence/v1
#               and change_kind=visual (before/after fulls, reference if any)
#     pairs     <dir>/<case>/{before,after,reference?}.png triples
#   Verdicts: identical-to-reference = pass; >5% differing pixels vs the
#   reference = finding; any smaller diff, a before/after change with no
#   reference to judge against, or captures whose colour types cannot be
#   honestly compared (differing types, palette) = uncertain (queued,
#   never auto-filed); dimension mismatch within one colour type =
#   structural finding. Foreign manifests are counted as skipped;
#   unreadable directories fail the run instead of being omitted.
#   Output is one deterministic JSON report, written atomically only after
#   every case succeeded; any infrastructure error (corrupt PNG, missing
#   file, escaping path) exits nonzero and writes nothing.
#
# WHERE
#   operator CLI -> this file -> evidence_contract.read_png (PNG decoding)
#   No production runtime code is touched; no browser is launched.
#
# INVARIANTS
#   - Read-only analysis: --write is refused. Autonomous GitHub writes stay
#     disabled until a native worker + provider integration is verified.
#   - Fail-closed: infrastructure failure produces no report at all.
#   - SKIP: live site crawling and reference-browser capture are out of
#     scope for this slice; the harness judges captures that already exist.
#
# MONOGRAPH   [M:I8] [M:I9] [M:I10]
# ============================================================================
from __future__ import annotations

import argparse
import hashlib
import json
import os
import sys
import tempfile
from pathlib import Path

import evidence_contract

HARD_DIFF_FRACTION = 0.05


class DiscoveryError(Exception):
    """One infrastructure failure; the whole run fails closed with no report."""


# Compares two decoded PNGs of identical shape: differing-pixel fraction
# and mean absolute per-channel difference.
def diff_metrics(a: dict, b: dict) -> tuple[float, float]:
    """Returns (fraction of pixels differing, mean absolute channel diff)."""
    if a["width"] != b["width"] or a["height"] != b["height"] or a["channels"] != b["channels"]:
        raise DiscoveryError("shape mismatch")
    pa, pb = a["pixels"], b["pixels"]
    channels = a["channels"]
    differing = 0
    total_abs = 0
    for i in range(0, len(pa), channels):
        pixel_diff = 0
        for c in range(channels):
            d = pa[i + c] - pb[i + c]
            pixel_diff += d if d >= 0 else -d
        total_abs += pixel_diff
        if pixel_diff:
            differing += 1
    pixels = len(pa) // channels
    return differing / pixels, total_abs / len(pa)


# Resolves an artifact path confined to its evidence directory.
def confined(directory: Path, rel: str) -> Path:
    """Returns the resolved file path, refusing escapes outside `directory`."""
    if not isinstance(rel, str) or not rel:
        raise DiscoveryError(f"artifact path must be a non-empty string: {rel!r}")
    root = directory.resolve()
    target = (root / rel).resolve()
    if not target.is_relative_to(root):
        raise DiscoveryError(f"artifact escapes its directory: {rel}")
    if not target.is_file():
        raise DiscoveryError(f"artifact not found: {rel}")
    return target


# Extracts before/after/reference full images from one v1 visual manifest.
def manifest_case(manifest_path: Path, root: Path) -> dict | None:
    """Returns a case dict, or None when the manifest is not a v1 visual."""
    try:
        doc = json.loads(manifest_path.read_text())
    except (OSError, UnicodeDecodeError, json.JSONDecodeError) as exc:
        raise DiscoveryError(f"unreadable manifest {manifest_path}: {exc}") from exc
    if not isinstance(doc, dict) or doc.get("schema") != evidence_contract.SCHEMA:
        return None
    if doc.get("change_kind") != "visual":
        return None
    artifacts = doc.get("artifacts")
    if artifacts is None:
        artifacts = []
    if not isinstance(artifacts, list):
        raise DiscoveryError(f"manifest artifacts must be a list: {manifest_path}")
    chosen = {}
    for entry in artifacts:
        if not isinstance(entry, dict):
            continue
        if entry.get("kind") == "image" and entry.get("role") == "full":
            stage, path = entry.get("stage"), entry.get("path")
            if not isinstance(stage, str) or not isinstance(path, str):
                raise DiscoveryError(
                    f"manifest artifact stage/path must be strings: {manifest_path}")
            if stage in chosen:
                raise DiscoveryError(
                    f"duplicate {stage} full image in manifest: {manifest_path}")
            chosen[stage] = path
    if not chosen.get("before") or not chosen.get("after"):
        raise DiscoveryError(f"visual manifest lacks before/after fulls: {manifest_path}")
    case_id = manifest_path.parent.relative_to(root).as_posix()
    base = manifest_path.parent
    return {
        "id": case_id,
        "kind": "manifest",
        "before": confined(base, chosen["before"]),
        "after": confined(base, chosen["after"]),
        "reference": confined(base, chosen["reference"]) if chosen.get("reference") else None,
    }


# Finds every manifest.json under a root without silently skipping anything.
def walk_manifests(root: Path) -> list[Path]:
    """Discovers manifests via explicit stack walk (fail-closed traversal).

    pathlib's rglob suppresses permission errors, which would silently omit
    unreadable evidence — the worst failure mode for a judge. Here an
    unreadable directory or a symlink loop aborts the whole run instead.
    """
    found = []
    seen = {root.resolve()}
    stack = [root]
    while stack:
        directory = stack.pop()
        try:
            entries = sorted(directory.iterdir())
        except OSError as exc:
            raise DiscoveryError(f"unreadable evidence directory {directory}: {exc}") from exc
        for entry in entries:
            if entry.is_symlink():
                # Fail closed: a symlink may point outside the evidence root, so it is never followed.
                raise DiscoveryError(f"symlink refused in evidence tree: {entry}")
            if entry.is_dir():
                real = entry.resolve()
                if real in seen:
                    raise DiscoveryError(f"symlink loop in evidence tree: {entry}")
                seen.add(real)
                stack.append(entry)
            elif entry.name == "manifest.json" and entry.is_file():
                found.append(entry)
    return sorted(found)


# Collects manifest cases under a root, counting foreign manifests skipped.
def load_manifest_cases(root: Path) -> tuple[list[dict], int]:
    """Walks manifest.json files deterministically; foreign ones are skipped."""
    if not root.is_dir():
        raise DiscoveryError(f"evidence root does not exist: {root}")
    cases, skipped = [], 0
    for manifest in walk_manifests(root):
        case = manifest_case(manifest, root)
        if case is None:
            skipped += 1
        else:
            cases.append(case)
    return cases, skipped


# Collects before/after/reference triples from case subdirectories.
def load_pair_cases(root: Path) -> list[dict]:
    """Each subdirectory holding any of the triple names becomes one case.

    Case directories and capture files must resolve inside the pairs root —
    the same confinement as manifest mode — and unreadable directories
    fail the run instead of being silently skipped.
    """
    if not root.is_dir():
        raise DiscoveryError(f"pairs root does not exist: {root}")
    resolved_root = root.resolve()
    cases = []
    try:
        subdirs = sorted(p for p in root.iterdir() if p.is_dir())
    except OSError as exc:
        raise DiscoveryError(f"unreadable pairs root {root}: {exc}") from exc
    for subdir in subdirs:
        if not subdir.resolve().is_relative_to(resolved_root):
            raise DiscoveryError(f"pair case escapes pairs root: {subdir.name}")
        try:
            files = [p for p in subdir.iterdir() if p.is_file()]
        except OSError as exc:
            raise DiscoveryError(f"unreadable pair case {subdir.name}: {exc}") from exc
        names = {p.name for p in files}
        if not names & {"before.png", "after.png", "reference.png"}:
            continue
        if not {"before.png", "after.png"} <= names:
            raise DiscoveryError(f"pair case {subdir.name} lacks before.png/after.png")
        resolved_case = subdir.resolve()
        for capture in files:
            if capture.name in ("before.png", "after.png", "reference.png") and \
                    not capture.resolve().is_relative_to(resolved_case):
                raise DiscoveryError(
                    f"pair capture escapes its case directory: {subdir.name}/{capture.name}")
        cases.append({
            "id": subdir.name,
            "kind": "pair",
            "before": subdir / "before.png",
            "after": subdir / "after.png",
            "reference": subdir / "reference.png" if "reference.png" in names else None,
        })
    return cases


# Routes a finding to a known canonical issue by keyword, else unrouted.
def route(case_id: str, known_issues: list[dict]) -> int | None:
    """Returns the first known issue whose keywords appear in the case id.

    Input is validated by load_known_issues; the isinstance guard keeps a
    direct caller with malformed rows from crashing or misrouting.
    """
    lowered = case_id.lower()
    for issue in known_issues:
        keywords = issue.get("keywords")
        if not isinstance(keywords, list):
            continue
        if any(isinstance(kw, str) and kw.strip() and kw.lower() in lowered
               for kw in keywords):
            return issue["id"]
    return None


# Measures one case and assigns its verdict.
def analyze_case(case: dict, known_issues: list[dict]) -> dict:
    """Decodes the captures and classifies pass / finding / uncertain.

    Colour semantics guard every verdict: byte-identical captures pass;
    captures whose colour types differ — or palette captures, whose PLTE
    the decoder does not expand — are never pixel-compared (uncertain),
    because raw index/luminance bytes would silently lie. `before` is only
    decoded when no reference exists (it is not evidence for the verdict
    otherwise). Dimension mismatch within one comparable colour type is a
    structural finding even without a reference.
    """
    try:
        after = evidence_contract.read_png(case["after"])
        reference = evidence_contract.read_png(case["reference"]) if case["reference"] else None
        before = None if reference else evidence_contract.read_png(case["before"])
    except evidence_contract.EvidenceError as exc:
        raise DiscoveryError(f"case {case['id']}: {exc}") from exc
    result = {
        "id": case["id"],
        "kind": case["kind"],
        "has_reference": reference is not None,
        "diff_fraction": None,
        "mean_abs_diff": None,
        "verdict": None,
    }
    target = reference if reference else before
    target_path = case["reference"] if reference else case["before"]
    result["compared_against"] = "reference" if reference else "before"
    if evidence_contract.sha256_file(case["after"]) == evidence_contract.sha256_file(target_path):
        result["diff_fraction"] = 0.0
        result["mean_abs_diff"] = 0.0
        result["verdict"] = "pass"
        return result
    if after["color_type"] != target["color_type"] or after["channels"] != target["channels"] \
            or after["color_type"] == 3:
        result["verdict"] = "uncertain"
        result["reason"] = "incomparable-colour-types"
        return result
    if (after["width"], after["height"]) != (target["width"], target["height"]):
        result["verdict"] = "dimension-mismatch"
        result["finding_id"] = finding_id(case, after, target)
        result["routed_to"] = route(case["id"], known_issues)
        return result
    fraction, mean_abs = diff_metrics(after, target)
    result["diff_fraction"] = round(fraction, 6)
    result["mean_abs_diff"] = round(mean_abs, 4)
    if fraction == 0:
        result["verdict"] = "pass"
    elif reference is not None and fraction > HARD_DIFF_FRACTION:
        result["verdict"] = "finding"
        result["finding_id"] = finding_id(case, after, target)
        result["routed_to"] = route(case["id"], known_issues)
    else:
        result["verdict"] = "uncertain"
    return result


# Stable identity for one finding: case plus both captures' pixel digests.
def finding_id(case: dict, after: dict, target: dict) -> str:
    """Digests case id and pixel bytes so replays dedupe to one finding."""
    digest = hashlib.sha256()
    digest.update(case["id"].encode())
    digest.update(after["pixels"])
    digest.update(target["pixels"])
    return digest.hexdigest()[:16]


# Runs all cases into one deterministic report or raises DiscoveryError.
def run_discovery(cases: list[dict], skipped: int, known_issues: list[dict]) -> dict:
    """Analyses every case; the first infrastructure error aborts the run."""
    results = [analyze_case(case, known_issues) for case in cases]
    results.sort(key=lambda r: r["id"])
    summary = {"total": len(results), "pass": 0, "finding": 0, "uncertain": 0,
               "dimension-mismatch": 0, "skipped_manifests": skipped}
    for result in results:
        summary[result["verdict"]] = summary.get(result["verdict"], 0) + 1
    return {"tool": "hokka.discovery/v1", "cases": results, "summary": summary}


# Validates the optional known-issues routing table.
def load_known_issues(path: Path | None) -> list[dict]:
    """Parses [{id, keywords}] routing input; absent file means unrouted.

    Strict shape: positive non-bool int ids and a keywords list of
    non-empty strings — a string keyword would iterate characters and an
    empty keyword would match everything, silently misrouting findings.
    """
    if path is None:
        return []
    try:
        data = json.loads(path.read_text())
    except (OSError, UnicodeDecodeError, json.JSONDecodeError) as exc:
        raise DiscoveryError(f"unreadable known-issues file ({exc})") from exc
    if not isinstance(data, list):
        raise DiscoveryError("known-issues must be a list of {id, keywords} objects")
    for item in data:
        if not isinstance(item, dict) or not isinstance(item.get("id"), int) \
                or isinstance(item.get("id"), bool) or item["id"] <= 0:
            raise DiscoveryError("known-issues entries need a positive integer id")
        keywords = item.get("keywords")
        if not isinstance(keywords, list) or not all(
            isinstance(kw, str) and kw.strip() for kw in keywords
        ):
            raise DiscoveryError("known-issues keywords must be non-empty strings")
    return data


# Writes the report via a unique temp file: no predictable .tmp symlink race.
def write_report(out: Path, report: dict) -> None:
    """Serialises deterministically and atomically replaces the report."""
    out.parent.mkdir(parents=True, exist_ok=True)
    fd, tmp_name = tempfile.mkstemp(dir=out.parent, suffix=".tmp")
    tmp = Path(tmp_name)
    try:
        with os.fdopen(fd, "w") as stream:
            stream.write(json.dumps(report, sort_keys=True, indent=2) + "\n")
        os.replace(tmp, out)
    finally:
        tmp.unlink(missing_ok=True)


# CLI entry: analyse read-only, write the report atomically on full success.
def main(argv=None) -> int:
    """Parses roots, runs discovery, and prints summary counts."""
    parser = argparse.ArgumentParser(description="Differential discovery harness (#59)")
    parser.add_argument("--evidence-root", type=Path, default=Path("docs/evidence"))
    parser.add_argument("--pairs", type=Path, default=None,
                        help="directory of <case>/{before,after,reference?}.png triples")
    parser.add_argument("--known-issues", type=Path, default=None)
    parser.add_argument("--out", type=Path, default=Path("build/discovery-findings.json"))
    parser.add_argument("--write", action="store_true",
                        help="refused: autonomous GitHub writes are not enabled")
    args = parser.parse_args(argv)
    if args.write:
        print("[FAIL] autonomous writes are disabled until a native worker and "
              "provider integration are verified; refusing --write")
        return 1
    try:
        cases, skipped = load_manifest_cases(args.evidence_root)
        if args.pairs is not None:
            cases += load_pair_cases(args.pairs)
        if not cases:
            raise DiscoveryError(
                "no cases discovered under the given roots; refusing an empty report")
        report = run_discovery(cases, skipped, load_known_issues(args.known_issues))
        write_report(args.out, report)
    except DiscoveryError as exc:
        print(f"[FAIL] {exc}")
        return 1
    except (OSError, UnicodeDecodeError, ValueError, KeyError, TypeError) as exc:
        print(f"[FAIL] discovery rejected ({type(exc).__name__}: {exc})")
        return 1
    s = report["summary"]
    print(f"cases={s['total']} pass={s['pass']} finding={s['finding']} "
          f"uncertain={s['uncertain']} dimension-mismatch={s['dimension-mismatch']} "
          f"skipped={s['skipped_manifests']} report={args.out}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
