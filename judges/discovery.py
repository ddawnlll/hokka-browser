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
#   reference = finding; any smaller diff, or a before/after change with no
#   reference to judge against = uncertain (queued, never auto-filed);
#   dimension mismatch = finding. Foreign manifests are counted as skipped.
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
import sys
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
    chosen = {}
    for entry in doc.get("artifacts") or []:
        if not isinstance(entry, dict):
            continue
        if entry.get("kind") == "image" and entry.get("role") == "full":
            chosen.setdefault(entry.get("stage"), entry.get("path"))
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


# Collects manifest cases under a root, counting foreign manifests skipped.
def load_manifest_cases(root: Path) -> tuple[list[dict], int]:
    """Walks manifest.json files deterministically; foreign ones are skipped."""
    if not root.is_dir():
        raise DiscoveryError(f"evidence root does not exist: {root}")
    cases, skipped = [], 0
    for manifest in sorted(root.rglob("manifest.json")):
        case = manifest_case(manifest, root)
        if case is None:
            skipped += 1
        else:
            cases.append(case)
    return cases, skipped


# Collects before/after/reference triples from case subdirectories.
def load_pair_cases(root: Path) -> list[dict]:
    """Each subdirectory holding any of the triple names becomes one case."""
    if not root.is_dir():
        raise DiscoveryError(f"pairs root does not exist: {root}")
    cases = []
    for subdir in sorted(p for p in root.iterdir() if p.is_dir()):
        names = {p.name for p in subdir.iterdir() if p.is_file()}
        if not names & {"before.png", "after.png", "reference.png"}:
            continue
        if not {"before.png", "after.png"} <= names:
            raise DiscoveryError(f"pair case {subdir.name} lacks before.png/after.png")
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
    """Returns the first known issue whose keywords appear in the case id."""
    lowered = case_id.lower()
    for issue in known_issues:
        if any(str(kw).lower() in lowered for kw in issue.get("keywords") or []):
            return issue["id"]
    return None


# Measures one case and assigns its verdict.
def analyze_case(case: dict, known_issues: list[dict]) -> dict:
    """Decodes the captures and classifies pass / finding / uncertain."""
    try:
        before = evidence_contract.read_png(case["before"])
        after = evidence_contract.read_png(case["after"])
        reference = evidence_contract.read_png(case["reference"]) if case["reference"] else None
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
    target, basis = (reference, "reference") if reference else (before, "before")
    result["compared_against"] = basis
    if (after["width"], after["height"], after["channels"]) != (
            target["width"], target["height"], target["channels"]):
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
    """Parses [{id, keywords}] routing input; absent file means unrouted."""
    if path is None:
        return []
    try:
        data = json.loads(path.read_text())
    except (OSError, UnicodeDecodeError, json.JSONDecodeError) as exc:
        raise DiscoveryError(f"unreadable known-issues file ({exc})") from exc
    if not isinstance(data, list) or not all(
        isinstance(i, dict) and isinstance(i.get("id"), int) for i in data
    ):
        raise DiscoveryError("known-issues must be a list of {id, keywords} objects")
    return data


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
        report = run_discovery(cases, skipped, load_known_issues(args.known_issues))
    except DiscoveryError as exc:
        print(f"[FAIL] {exc}")
        return 1
    args.out.parent.mkdir(parents=True, exist_ok=True)
    tmp = args.out.with_suffix(".tmp")
    tmp.write_text(json.dumps(report, sort_keys=True, indent=2) + "\n")
    tmp.replace(args.out)
    s = report["summary"]
    print(f"cases={s['total']} pass={s['pass']} finding={s['finding']} "
          f"uncertain={s['uncertain']} dimension-mismatch={s['dimension-mismatch']} "
          f"skipped={s['skipped_manifests']} report={args.out}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
