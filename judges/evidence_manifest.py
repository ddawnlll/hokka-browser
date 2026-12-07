#!/usr/bin/env python3
# ============================================================================
# evidence_manifest.py — validates a local release evidence bundle (#70)
# WHY: A review must not survive changes to the candidate or its evidence.
# WHAT: Verifies the independently signed manifest, then checks the exact files.
# WHERE: local release operator -> detached SSH signature + hashed artifacts.
# INVARIANTS: The operator supplies expected revisions, platforms and trusted
# reviewer keys from outside the candidate checkout. A signature attests visual
# inspection. File validation alone cannot prove screenshot provenance.
# MONOGRAPH: [M:I8] [M:I10]
# ============================================================================
import argparse
import hashlib
import json
from pathlib import Path
import re
import subprocess


# Requires a real commit object, not a short SHA or another mutable revision.
def commit(value):
    if not re.fullmatch(r"[0-9a-f]{40}", value):
        raise ValueError(f"not a full commit SHA: {value!r}")
    if subprocess.check_output(["git", "cat-file", "-t", value], text=True).strip() != "commit":
        raise ValueError(f"not a commit object: {value}")
    return value


# Resolves a digest-checked artifact inside the bundle, including symlink checks.
def artifact(root, record):
    path = (root / record["path"]).resolve(strict=True)
    if not path.is_relative_to(root) or not path.is_file():
        raise ValueError(f"artifact outside evidence directory: {path}")
    with path.open("rb") as stream:
        digest = hashlib.file_digest(stream, "sha256").hexdigest()
    if digest != record["sha256"]:
        raise ValueError(f"artifact SHA mismatch: {path.name}")
    return path


# Checks screenshots can be decoded, match the declared backing dimensions, and
# contain visible variation. The independent reviewer must still inspect them.
def image(root, record, size):
    path = artifact(root, record)
    dims = subprocess.check_output(
        ["magick", "identify", "-format", "%w %h", str(path)], text=True, timeout=20
    )
    if dims != f"{size[0]} {size[1]}":
        raise ValueError(f"unexpected image dimensions: {path.name}")
    spread = subprocess.check_output(
        ["magick", str(path), "-alpha", "off", "-colorspace", "gray", "-format", "%[fx:maxima-minima]", "info:"],
        text=True, timeout=20,
    )
    if float(spread) <= 0:
        raise ValueError(f"blank image: {path.name}")


# Verifies paired originals and native-pixel crops at a shared viewport and DPR.
def visuals(root, entry, base, head):
    if entry.get("visual_reviewed") is not True or not entry.get("crops"):
        raise ValueError("visual evidence requires independent inspection and crops")
    width, height = entry["backing_size"]
    if not all(entry.get(key) for key in ("viewport", "dpr", "locale", "theme", "fonts", "reference_version")):
        raise ValueError("visual comparison conditions are missing")
    for key, sha in (("before", base), ("after", head), ("reference", None)):
        record = entry[key]
        if sha and record["revision"] != sha:
            raise ValueError(f"stale {key} image")
        image(root, record, (width, height))
    for crop in entry["crops"]:
        x, y, w, h = crop["rect_px"]
        if min(x, y) < 0 or min(w, h) <= 0 or x + w > width or y + h > height:
            raise ValueError("crop rectangle outside original")
        for key in ("before", "after", "reference"):
            image(root, crop[key], (w, h))


# Requires evidence for every externally specified release platform.
def validate(root, manifest, base, head, platforms, tests_changed):
    if (manifest["base"], manifest["head"]) != (base, head) or manifest["verdict"] != "PASS":
        raise ValueError("stale or non-PASS review")
    if not manifest.get("issues") or not manifest.get("commands"):
        raise ValueError("missing issue links or reproducible commands")
    if tests_changed and manifest.get("test_changes_reviewed") is not True:
        raise ValueError("changed tests or fixtures were not explicitly reviewed")
    for name in platforms:
        entry = manifest["platforms"][name]
        if entry["status"] != "PASS" or not entry.get("environment"):
            raise ValueError(f"{name} evidence is blocked, failed or unidentified")
        gate = json.loads(artifact(root, entry["gate"]).read_text())
        if gate["git_sha"] != head or gate["overall_pass"] is not True or gate["native_scope"]["host_platform"] != name:
            raise ValueError(f"stale, failing or wrong-platform gate: {name}")
        for role in ("baseline", "candidate"):
            if not entry[role]:
                raise ValueError(f"missing {role} evidence: {name}")
            for record in entry[role]:
                artifact(root, record)
        if manifest["visual"]:
            visuals(root, entry["visual"], base, head)


# Verifies the exact manifest bytes before trusting any review assertion.
def main():
    parser = argparse.ArgumentParser(description="Verify independently signed local evidence")
    parser.add_argument("manifest", type=Path)
    parser.add_argument("--base", required=True)
    parser.add_argument("--head", required=True)
    parser.add_argument("--platform", action="append", required=True, choices=("Linux", "Darwin", "Windows"))
    parser.add_argument("--reviewer", required=True, help="Trusted independent SSH principal")
    parser.add_argument("--allowed-signers", type=Path, required=True, help="Operator-managed SSH allowed signers file")
    args = parser.parse_args()
    try:
        base, head = commit(args.base), commit(args.head)
        checkout = Path(subprocess.check_output(["git", "rev-parse", "--show-toplevel"], text=True).strip()).resolve()
        signers = args.allowed_signers.resolve(strict=True)
        bundle = args.manifest.resolve().parent
        if signers.is_relative_to(checkout) or signers.is_relative_to(bundle):
            raise ValueError("review trust file must be outside the checkout and evidence bundle")
        raw = args.manifest.read_bytes()
        subprocess.run([
            "ssh-keygen", "-Y", "verify", "-f", str(signers), "-I", args.reviewer,
            "-n", "hokka-evidence", "-s", f"{args.manifest}.sig",
        ], input=raw, check=True, timeout=20)
        changed = subprocess.check_output(["git", "diff", "--name-only", base, head, "--", "judges", "fixtures"])
        validate(bundle, json.loads(raw), base, head, args.platform, bool(changed))
    except (OSError, ValueError, KeyError, TypeError, subprocess.SubprocessError) as error:
        parser.exit(1, f"evidence rejected: {error}\n")
    print("Evidence verified for the requested revisions and platforms.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
