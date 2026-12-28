#!/usr/bin/env python3
# ============================================================================
# tests/judges/evidence_contract.py — Evidence contract validator (#70, v0.6.3)
# ============================================================================
#
# WHY
#   A PR is only as trustworthy as the evidence attached to it. Before this
#   file, base/head SHAs, platform, screenshots, test changes and reviewer
#   verdicts were conventions a reader had to police by hand. This validator
#   turns the convention into a contract: missing or stale fields fail, a
#   stale screenshot fails, an unreviewed test change fails, and a review
#   only counts when it is bound to the same base, head, gate and evidence.
#
# WHAT
#   Loads docs/evidence/<issue>/manifest.json, verifies every artifact on
#   disk by SHA-256 and byte count, parses PNG dimensions and pixels, checks
#   original-resolution crops, recomputes the gate hash, and checks the
#   independent reviewer verdict. It never edits evidence and never calls
#   the network.
#
# WHERE
#   docs/evidence/CONTRACT.md   — the human-readable contract
#   docs/evidence/examples/     — one visual, one performance, one nonvisual
#   make evidence-validate      — self-test plus all committed examples
#
# INVARIANTS
#   - Exit code is 0 only when every requested manifest is accepted.
#   - A verdict is accepted only if it names the exact base, head, gate hash
#     and evidence digest it reviewed. A push invalidates it by construction.
#   - Visual evidence is PNG, non-interlaced, 8-bit; crops are never scaled.
#   - The author of the implementation can never be the accepting reviewer.
#
# MONOGRAPH   [M:I10] [M:0.5.2§12.1]
# ============================================================================
from __future__ import annotations

import argparse
import hashlib
import json
import struct
import subprocess
import sys
import tempfile
import zlib
from pathlib import Path

SCHEMA = "hokka.evidence/v1"
CHANGE_KINDS = {"visual", "performance", "nonvisual"}
STAGES = {"before", "after", "reference", "candidate"}
ROLES = {"full", "crop", "chart", "data", "log"}
HEX_SHA = set("0123456789abcdef")
PNG_SIG = b"\x89PNG\r\n\x1a\n"
PNG_CHANNELS = {0: 1, 2: 3, 3: 1, 4: 2, 6: 4}
CRITICAL_VISUAL_ROLES = {"full", "crop"}


class EvidenceError(Exception):
    """One contract violation, rendered as a single FAIL line."""


def sha256_file(path: Path) -> str:
    """Returns the lowercase hex SHA-256 of a file's bytes."""
    h = hashlib.sha256()
    with path.open("rb") as f:
        for chunk in iter(lambda: f.read(1 << 20), b""):
            h.update(chunk)
    return h.hexdigest()


def is_sha(value) -> bool:
    """True for a 40- or 64-character lowercase hex digest."""
    return (
        isinstance(value, str)
        and len(value) in (40, 64)
        and set(value) <= HEX_SHA
    )


def is_commit_sha(value) -> bool:
    """True for a 40-character lowercase hex commit identifier."""
    return isinstance(value, str) and len(value) == 40 and set(value) <= HEX_SHA


def canonical_hash(value) -> str:
    """Hashes JSON deterministically: sorted keys, no whitespace drift."""
    blob = json.dumps(value, sort_keys=True, separators=(",", ":")).encode()
    return hashlib.sha256(blob).hexdigest()


def gate_digest(inputs: list[dict]) -> str:
    """Binds the review to the exact gate/test files by path and SHA-256."""
    return canonical_hash(sorted([[i["path"], i["sha256"]] for i in inputs]))


def evidence_digest(artifacts: list[dict]) -> str:
    """Binds the review to the exact artifact set, not a mutable directory."""
    return canonical_hash(sorted([[a["path"], a["sha256"]] for a in artifacts]))


def read_png(path: Path) -> dict:
    """Parses a non-interlaced 8-bit PNG and returns dimensions and pixels.

    Raises EvidenceError for a non-PNG, a malformed chunk stream, an
    unsupported bit depth/colour type, or interlacing. The pixel bytes are
    unfiltered so the caller can reject flat placeholder frames.
    """
    data = path.read_bytes()
    if not data.startswith(PNG_SIG):
        raise EvidenceError(f"{path.name}: not a PNG (visual evidence must be PNG)")
    pos, idat, ihdr, saw_iend = len(PNG_SIG), bytearray(), None, False
    while pos + 8 <= len(data):
        length, kind = struct.unpack(">I4s", data[pos:pos + 8])
        body = data[pos + 8:pos + 8 + length]
        pos += 12 + length
        if len(body) != length:
            raise EvidenceError(f"{path.name}: truncated {kind!r} chunk")
        if kind == b"IHDR":
            ihdr = body
        elif kind == b"IDAT":
            idat += body
        elif kind == b"IEND":
            saw_iend = True
            break
    if ihdr is None or len(ihdr) != 13 or not idat or not saw_iend:
        raise EvidenceError(f"{path.name}: missing or malformed IHDR, IDAT or IEND")
    width, height, depth, color, _comp, _filter, interlace = struct.unpack(
        ">IIBBBBB", ihdr
    )
    if depth != 8 or color not in PNG_CHANNELS:
        raise EvidenceError(
            f"{path.name}: unsupported PNG depth={depth} colour={color}; need 8-bit RGB/RGBA"
        )
    if width == 0 or height == 0:
        raise EvidenceError(f"{path.name}: zero-sized image")
    if interlace != 0:
        raise EvidenceError(f"{path.name}: interlaced PNG is not accepted")
    channels = PNG_CHANNELS[color]
    stride = width * channels
    try:
        raw = zlib.decompress(bytes(idat))
    except zlib.error as exc:
        raise EvidenceError(f"{path.name}: corrupt IDAT ({exc})") from exc
    if len(raw) != height * (stride + 1):
        raise EvidenceError(f"{path.name}: IDAT size does not match dimensions")
    pixels = bytearray()
    prev = bytearray(stride)
    for y in range(height):
        start = y * (stride + 1)
        ftype = raw[start]
        line = bytearray(raw[start + 1:start + 1 + stride])
        for i in range(stride):
            a = line[i - channels] if i >= channels else 0
            b = prev[i]
            c = prev[i - channels] if i >= channels else 0
            if ftype == 1:
                line[i] = (line[i] + a) & 0xFF
            elif ftype == 2:
                line[i] = (line[i] + b) & 0xFF
            elif ftype == 3:
                line[i] = (line[i] + ((a + b) >> 1)) & 0xFF
            elif ftype == 4:
                p = a + b - c
                pa, pb, pc = abs(p - a), abs(p - b), abs(p - c)
                pred = a if (pa <= pb and pa <= pc) else (b if pb <= pc else c)
                line[i] = (line[i] + pred) & 0xFF
            elif ftype != 0:
                raise EvidenceError(f"{path.name}: unknown filter {ftype}")
        pixels += line
        prev = line
    return {
        "width": width,
        "height": height,
        "channels": channels,
        "color_type": color,
        "pixels": pixels,
        "colors": count_colors(pixels, channels),
    }


def count_colors(pixels: bytearray, channels: int) -> int:
    """Counts distinct pixel colours on a bounded sample (flat-frame check)."""
    total = len(pixels) // channels
    step = max(1, total // 20000)
    seen = set()
    for p in range(0, total, step):
        seen.add(bytes(pixels[p * channels:(p + 1) * channels]))
        if len(seen) > 1:
            return len(seen)
    return len(seen)


def check_artifact_entry(entry: dict, evidence_dir: Path) -> dict:
    """Validates one artifact record and returns its resolved path and info."""
    for key in ("path", "kind", "role", "stage", "sha256", "bytes"):
        if key not in entry:
            raise EvidenceError(f"artifact missing {key!r}: {entry.get('path', '?')}")
    path = Path(entry["path"])
    if path.is_absolute() or ".." in path.parts:
        raise EvidenceError(f"artifact path escapes evidence dir: {entry['path']}")
    if entry["kind"] not in ("image", "data"):
        raise EvidenceError(f"{entry['path']}: unknown kind {entry['kind']!r}")
    root = evidence_dir.resolve()
    full = (root / path).resolve()
    if not full.is_relative_to(root):
        raise EvidenceError(f"artifact path escapes evidence dir: {entry['path']}")
    if not full.is_file():
        raise EvidenceError(f"artifact not found: {entry['path']}")
    if entry["role"] not in ROLES:
        raise EvidenceError(f"{entry['path']}: unknown role {entry['role']!r}")
    if entry["stage"] not in STAGES:
        raise EvidenceError(f"{entry['path']}: unknown stage {entry['stage']!r}")
    size = full.stat().st_size
    if size != entry.get("bytes"):
        raise EvidenceError(f"{entry['path']}: size {size} != declared {entry['bytes']}")
    actual = sha256_file(full)
    if actual != entry["sha256"]:
        raise EvidenceError(f"{entry['path']}: sha256 {actual} != declared {entry['sha256']}")
    info = {"path": entry["path"], "entry": entry, "file": full, "png": None}
    if entry["kind"] == "image":
        png = read_png(full)
        if png["width"] != entry.get("width") or png["height"] != entry.get("height"):
            raise EvidenceError(
                f"{entry['path']}: dimensions {png['width']}x{png['height']} "
                f"!= declared {entry.get('width')}x{entry.get('height')}"
            )
        if png["colors"] < 2:
            raise EvidenceError(f"{entry['path']}: flat placeholder image rejected")
        info["png"] = png
    return info


def check_crop(entry: dict, info: dict, by_path: dict) -> None:
    """A crop must come from a declared full image at original resolution."""
    source = entry.get("source")
    crop = entry.get("crop")
    if not source or not isinstance(crop, dict):
        raise EvidenceError(f"{entry['path']}: crop needs 'source' and 'crop'")
    src = by_path.get(source)
    if not src or src["entry"]["role"] != "full":
        raise EvidenceError(f"{entry['path']}: source {source!r} is not a full artifact")
    if src["entry"]["stage"] != entry["stage"]:
        raise EvidenceError(f"{entry['path']}: crop stage differs from source stage")
    if src["png"] is None or info["png"] is None:
        raise EvidenceError(f"{entry['path']}: crop source must be an image")
    try:
        x, y, w, h = (int(crop[k]) for k in ("x", "y", "w", "h"))
    except (KeyError, TypeError, ValueError) as exc:
        raise EvidenceError(f"{entry['path']}: crop needs integer x,y,w,h") from exc
    if w <= 0 or h <= 0 or x < 0 or y < 0:
        raise EvidenceError(f"{entry['path']}: crop rectangle is not positive")
    if x + w > src["png"]["width"] or y + h > src["png"]["height"]:
        raise EvidenceError(f"{entry['path']}: crop exceeds source bounds")
    if info["png"]["width"] != w or info["png"]["height"] != h:
        raise EvidenceError(
            f"{entry['path']}: crop is {info['png']['width']}x{info['png']['height']}, "
            f"region is {w}x{h}; original-resolution crops must not be scaled"
        )
    src_png, crop_png = src["png"], info["png"]
    if src_png["channels"] != crop_png["channels"]:
        raise EvidenceError(f"{entry['path']}: crop channels differ from source")
    schn = src_png["channels"]
    for row in range(h):
        src_row = ((y + row) * src_png["width"] + x) * schn
        crop_row = row * w * schn
        if crop_png["pixels"][crop_row:crop_row + w * schn] != src_png["pixels"][src_row:src_row + w * schn]:
            raise EvidenceError(f"{entry['path']}: crop pixels do not match the source region")


def check_sources(doc: dict, infos: list[dict]) -> None:
    """Binds every full image to the commit it was captured from.

    A before image must come from base_sha, an after/candidate image from
    head_sha. Copying an old screenshot forward therefore stops working as
    soon as the head moves.
    """
    for info in infos:
        entry = info["entry"]
        if entry["role"] not in ("full", "chart"):
            continue
        source = entry.get("source_sha")
        if not is_commit_sha(source):
            raise EvidenceError(f"{entry['path']}: full image needs source_sha")
        expected = {
            "before": doc["base_sha"],
            "after": doc["head_sha"],
            "candidate": doc["head_sha"],
        }.get(entry["stage"])
        if expected and source != expected:
            raise EvidenceError(
                f"{entry['path']}: stale screenshot from {source}, expected {expected}"
            )


def check_platform(doc: dict) -> None:
    """Rejects missing or generic platform claims."""
    platform = doc.get("platform")
    if not isinstance(platform, dict):
        raise EvidenceError("missing platform object")
    for key in ("os", "arch", "runtime"):
        value = platform.get(key)
        if not isinstance(value, str) or not value.strip() or value.lower() in ("unknown", "any"):
            raise EvidenceError(f"platform.{key} missing or generic")
    if platform["runtime"] not in ("native", "headless"):
        raise EvidenceError("platform.runtime must be 'native' or 'headless'")


def check_gate(doc: dict, repo: Path) -> str:
    """Verifies the gate binding and returns its recomputed digest."""
    gate = doc.get("gate")
    if not isinstance(gate, dict) or not gate.get("inputs"):
        raise EvidenceError("missing gate.inputs; evidence must bind the test/gate files")
    root = repo.resolve()
    has_judges = False
    for item in gate["inputs"]:
        path = item.get("path")
        if not path or not is_sha(item.get("sha256")):
            raise EvidenceError("gate input needs path and sha256")
        rel = Path(path)
        if rel.is_absolute() or ".." in rel.parts:
            raise EvidenceError(f"gate input escapes repository: {path}")
        has_judges = has_judges or rel.parts[:1] == ("judges",) or rel.parts[:2] == ("tests", "judges")
        target = (root / rel).resolve()
        if not target.is_relative_to(root):
            raise EvidenceError(f"gate input escapes repository: {path}")
        if not target.is_file():
            raise EvidenceError(f"gate input not found: {path}")
        if sha256_file(target) != item["sha256"]:
            raise EvidenceError(f"gate input changed after review: {path}")
    if not has_judges:
        raise EvidenceError("gate.inputs must bind at least one tests/judges/ (or legacy judges/) file")
    digest = gate_digest(gate["inputs"])
    if gate.get("hash") != digest:
        raise EvidenceError("gate hash mismatch; test/gate inputs changed after review")
    return digest


def check_tests(doc: dict, author: str) -> None:
    """Unreviewed test changes are rejected; a reviewer must be named."""
    tests = doc.get("tests")
    if not isinstance(tests, dict) or not isinstance(tests.get("changed"), bool):
        raise EvidenceError("missing tests.changed flag")
    if tests["changed"]:
        if tests.get("reviewed") is not True:
            raise EvidenceError("test files changed but tests.reviewed is not true")
        reviewer = tests.get("reviewer")
        if not reviewer or reviewer == author:
            raise EvidenceError("changed tests need a reviewer independent of the author")


def check_review(
    doc: dict,
    author: str,
    gate_hash: str,
    ev_hash: str,
    visual_paths: set[str],
    require_review: bool,
) -> None:
    """A verdict counts only when bound to base, head, gate and evidence.

    The same object also proves reviewer independence and, for visual work,
    that full images and original-resolution crops were actually read.
    """
    review = doc.get("review")
    if not require_review and not review:
        return
    if not isinstance(review, dict):
        raise EvidenceError("missing independent review")
    if review.get("verdict") != "PASS":
        raise EvidenceError(f"review verdict is {review.get('verdict', 'missing')!r}, not PASS")
    reviewer = review.get("reviewer")
    if not reviewer or reviewer == author:
        raise EvidenceError("reviewer must be independent of the implementation author")
    if review.get("independent_of_author") is not True:
        raise EvidenceError("review.independent_of_author must be true")
    if not review.get("reviewer_session"):
        raise EvidenceError("review needs a clean reviewer_session id")
    if review.get("permissions") != "read-only":
        raise EvidenceError("review must run with read-only permissions")
    if review.get("base_sha") != doc.get("base_sha"):
        raise EvidenceError("review base_sha does not match the manifest")
    if review.get("head_sha") != doc.get("head_sha"):
        raise EvidenceError("stale review: head_sha changed after review")
    if review.get("gate_hash") != gate_hash:
        raise EvidenceError("stale review: gate hash changed after review")
    if review.get("evidence_sha256") != ev_hash:
        raise EvidenceError("stale review: evidence artifacts changed after review")
    if doc.get("change_kind") == "visual":
        read = review.get("vision_read")
        if not isinstance(read, list):
            raise EvidenceError("visual review must list vision_read artifacts")
        if len(read) != len(set(read)):
            raise EvidenceError("vision_read contains duplicate entries")
        unknown = set(read) - visual_paths
        if unknown:
            raise EvidenceError("vision_read names unseen artifacts: " + ", ".join(sorted(unknown)))
        missing = visual_paths - set(read)
        if missing:
            raise EvidenceError(
                "visual review did not read: " + ", ".join(sorted(missing))
            )


def check_kind(doc: dict, artifacts: list[dict]) -> None:
    """Applies the per-change-kind evidence minimum."""
    kind = doc.get("change_kind")
    if kind not in CHANGE_KINDS:
        raise EvidenceError(f"change_kind must be one of {sorted(CHANGE_KINDS)}")
    stages = {(a["stage"], a["role"]) for a in artifacts}
    if kind == "visual":
        if ("before", "full") not in stages or ("after", "full") not in stages:
            raise EvidenceError("visual change needs before and after full images")
        before = {a["sha256"] for a in artifacts if a["stage"] == "before" and a["role"] == "full"}
        after = {a["sha256"] for a in artifacts if a["stage"] == "after" and a["role"] == "full"}
        if before == after:
            raise EvidenceError("before and after images are identical; stale or fake visual evidence")
        if not any(a["role"] == "crop" for a in artifacts):
            raise EvidenceError("visual change needs original-resolution crops")
    elif kind == "performance":
        metrics = doc.get("metrics")
        if not isinstance(metrics, list) or not metrics:
            raise EvidenceError("performance change needs measured metrics")
        for m in metrics:
            if not all(k in m for k in ("name", "unit", "baseline", "candidate")):
                raise EvidenceError("each metric needs name, unit, baseline and candidate")
        if not any(a["role"] in ("data", "chart") for a in artifacts):
            raise EvidenceError("performance change needs raw data or a chart artifact")
    else:
        if not any(a["role"] in ("data", "log") for a in artifacts):
            raise EvidenceError("nonvisual change needs a trace, log or machine-readable data artifact")


def check_commits(base: str, head: str, repo: Path) -> None:
    """Requires base/head to be real commits in this repository.

    A manifest can declare any 40-hex string; only a commit object proves the
    named revision exists. That a PNG was truly rendered at that commit is
    capture provenance beyond this validator (the signed #160/#71 bundle is
    the strong path for releases); existence is the floor, not the ceiling.
    """
    for label, sha in (("base", base), ("head", head)):
        try:
            got = subprocess.run(
                ["git", "-C", str(repo), "cat-file", "-t", sha],
                capture_output=True, text=True, timeout=10,
            )
        except (OSError, subprocess.TimeoutExpired) as exc:
            raise EvidenceError(f"cannot verify {label}_sha: {exc}") from exc
        if got.returncode != 0 or got.stdout.strip() != "commit":
            raise EvidenceError(f"{label}_sha {sha} is not a commit in this repository")


def validate(
    doc: dict, evidence_dir: Path, repo: Path, require_review: bool = True, commit_repo=None
) -> None:
    """Runs every contract check for one manifest, raising the first failure.

    `commit_repo` defaults to `repo`; pass False only from the self-test
    fallback that runs outside a checkout (the CLI always verifies commits).
    """
    if not isinstance(doc, dict):
        raise EvidenceError("manifest must be a JSON object")
    if doc.get("schema") != SCHEMA:
        raise EvidenceError(f"schema must be {SCHEMA!r}")
    if not isinstance(doc.get("issue"), int) or doc["issue"] <= 0:
        raise EvidenceError("issue must be a positive integer")
    if not doc.get("title"):
        raise EvidenceError("missing title")
    base, head = doc.get("base_sha"), doc.get("head_sha")
    if not is_commit_sha(base) or not is_commit_sha(head):
        raise EvidenceError("missing or malformed base_sha/head_sha (40 lowercase hex)")
    if base == head:
        raise EvidenceError("base_sha and head_sha are identical")
    if commit_repo is not False:
        check_commits(base, head, repo if commit_repo is None else commit_repo)
    author = doc.get("author")
    if not isinstance(author, str) or not author.strip():
        raise EvidenceError("missing author")
    check_platform(doc)
    if not isinstance(doc.get("commands"), list) or not doc["commands"]:
        raise EvidenceError("missing reproduction commands")
    if not all(isinstance(c, str) and c.strip() for c in doc["commands"]):
        raise EvidenceError("every command must be a non-empty string")
    gate_hash = check_gate(doc, repo)
    check_tests(doc, author)

    artifacts = doc.get("artifacts")
    if not isinstance(artifacts, list) or not artifacts:
        raise EvidenceError("missing artifacts")
    by_path, infos = {}, []
    for entry in artifacts:
        if not isinstance(entry, dict):
            raise EvidenceError("artifact entries must be JSON objects")
        if entry.get("path") in by_path:
            raise EvidenceError(f"duplicate artifact path: {entry.get('path')}")
        info = check_artifact_entry(entry, evidence_dir)
        by_path[entry["path"]] = info
        infos.append(info)
    for info in infos:
        if info["entry"]["role"] == "crop":
            check_crop(info["entry"], info, by_path)
    check_sources(doc, infos)
    check_kind(doc, artifacts)
    visual_paths = {
        i["path"] for i in infos
        if i["entry"]["kind"] == "image" and i["entry"]["role"] in CRITICAL_VISUAL_ROLES
    }
    check_review(
        doc, author, gate_hash, evidence_digest(artifacts), visual_paths, require_review
    )


def validate_file(manifest: Path, repo: Path, require_review: bool) -> list[str]:
    """Validates one manifest file; returns a list of human-readable errors."""
    try:
        doc = json.loads(manifest.read_text())
    except (OSError, UnicodeDecodeError, json.JSONDecodeError) as exc:
        return [f"{manifest}: unreadable manifest ({exc})"]
    try:
        validate(doc, manifest.parent, repo, require_review)
    except EvidenceError as exc:
        return [f"{manifest}: {exc}"]
    except Exception as exc:  # malformed manifests fail closed, per file
        return [f"{manifest}: rejected ({type(exc).__name__}: {exc})"]
    return []


def discover(paths: list[Path]) -> list[Path]:
    """Finds manifest.json files under files or directories, sorted.

    A requested path that does not exist is an error, never silently skipped:
    validating a typo must not pass because other paths were valid.
    """
    found = []
    for path in paths:
        if path.is_dir():
            found.extend(sorted(path.rglob("manifest.json")))
        elif path.is_file():
            found.append(path)
        else:
            raise EvidenceError(f"requested path does not exist: {path}")
    return found


# ---------------------------------------------------------------------------
# Self-test: synthesises minimal evidence and checks that each defence fires.
# ---------------------------------------------------------------------------

def _synth_png(width: int, height: int, offset: int = 0, x0: int = 0, y0: int = 0) -> bytes:
    """Builds a deterministic non-flat 8-bit RGB PNG for the self-test.

    `x0`/`y0` shift the pixel field so a crop can be synthesised as an exact
    region of a larger frame (the crop case at (10, 10) relies on it).
    """
    rows = bytearray()
    for y in range(height):
        rows.append(0)  # filter: none
        for x in range(width):
            rows += bytes((((x0 + x) * 7 + offset) & 0xFF, ((y0 + y) * 5) & 0xFF,
                           ((x0 + x) + (y0 + y)) & 0xFF))
    def chunk(kind: bytes, body: bytes) -> bytes:
        crc = zlib.crc32(kind + body) & 0xFFFFFFFF
        return struct.pack(">I", len(body)) + kind + body + struct.pack(">I", crc)
    ihdr = struct.pack(">IIBBBBB", width, height, 8, 2, 0, 0, 0)
    return PNG_SIG + chunk(b"IHDR", ihdr) + chunk(b"IDAT", zlib.compress(bytes(rows), 9)) + chunk(b"IEND", b"")


def _real_shas() -> tuple[str, str, bool]:
    """Returns real (base, head) commits from this checkout for synthetics.

    Falls back to fake SHAs with commit verification skipped only when this
    file runs outside a git checkout (the CLI path always verifies commits).
    """
    try:
        root = Path(__file__).resolve().parent.parent.parent
        head = subprocess.check_output(
            ["git", "-C", str(root), "rev-parse", "HEAD"], text=True, timeout=10).strip()
        base = subprocess.check_output(
            ["git", "-C", str(root), "rev-parse", "HEAD~1"], text=True, timeout=10).strip()
        return base, head, False
    except Exception:
        return "a" * 40, "b" * 40, True


def _manifest(evidence_dir: Path, *, kind: str = "visual") -> dict:
    """Builds a valid manifest in `evidence_dir` with real files on disk."""
    base_sha, head_sha, _skip = _real_shas()
    def put(name: str, body: bytes, **extra) -> dict:
        (evidence_dir / name).parent.mkdir(parents=True, exist_ok=True)
        (evidence_dir / name).write_bytes(body)
        entry = {
            "path": name, "kind": extra.pop("kind", "image"), "role": extra.pop("role", "full"),
            "stage": extra.pop("stage", "before"), "sha256": hashlib.sha256(body).hexdigest(),
            "bytes": len(body), **extra,
        }
        return entry

    before = put("raw/before.png", _synth_png(200, 120, 0), stage="before", width=200,
                 height=120, source_sha=base_sha)
    after = put("raw/after.png", _synth_png(200, 120, 37), stage="after", width=200,
                height=120, source_sha=head_sha)
    crop_body = _synth_png(40, 30, 0, 10, 10)
    crop = put("crops/before.png", crop_body, role="crop", stage="before", width=40, height=30,
               source="raw/before.png", crop={"x": 10, "y": 10, "w": 40, "h": 30})
    data = put("raw/summary.json", b'{"result":"ok"}\n', kind="data", role="data",
               stage="candidate")
    gate_path = evidence_dir / "tests" / "judges" / "gate.txt"
    gate_path.parent.mkdir(parents=True, exist_ok=True)
    gate_path.write_text("gate\n")
    gate_hash = gate_digest([{"path": "tests/judges/gate.txt", "sha256": sha256_file(gate_path)}])
    artifacts = [before, after, crop, data]
    return {
        "schema": SCHEMA, "issue": 70, "title": "self-test", "change_kind": kind,
        "base_sha": base_sha, "head_sha": head_sha, "author": "impl-agent",
        "platform": {"os": "linux", "arch": "x86_64", "runtime": "native"},
        "commands": ["make evidence-validate"],
        "gate": {"inputs": [{"path": "tests/judges/gate.txt", "sha256": sha256_file(gate_path)}],
                 "hash": gate_hash},
        "artifacts": artifacts,
        "tests": {"changed": False, "reviewed": True},
        "review": {
            "verdict": "PASS", "reviewer": "independent-agent", "reviewer_session": "clean-1",
            "independent_of_author": True, "permissions": "read-only",
            "base_sha": base_sha, "head_sha": head_sha,
            "gate_hash": gate_hash, "evidence_sha256": evidence_digest(artifacts),
            "vision_read": [before["path"], after["path"], crop["path"]],
            "reviewed_at": "2026-12-07T00:00:00Z",
        },
    }


def run_self_test() -> int:
    """Injects every failure the contract promises to reject; all must fail."""
    cases = []
    with tempfile.TemporaryDirectory() as td:
        base_dir = Path(td)

        def fresh() -> Path:
            d = base_dir / f"case{len(cases)}"
            d.mkdir()
            return d

        def expect(label: str, mutate, kind: str = "visual", require_review: bool = True,
                   reject: bool = True):
            d = fresh()
            doc = _manifest(d, kind=kind)
            mutate(doc, d)
            try:
                validate(doc, d, d, require_review,
                         commit_repo=False if _real_shas()[2]
                         else Path(__file__).resolve().parent.parent.parent)
                cases.append((label, not reject))
            except EvidenceError:
                cases.append((label, reject))

        expect("valid visual manifest passes", lambda doc, d: None, reject=False)
        expect("missing base_sha rejected", lambda doc, d: doc.pop("base_sha"))
        expect("missing platform rejected", lambda doc, d: doc.pop("platform"))
        expect("generic platform rejected", lambda doc, d: doc.update(platform={"os": "any", "arch": "x64", "runtime": "native"}))
        expect("missing gate rejected", lambda doc, d: doc.pop("gate"))
        expect("stale gate sha rejected", lambda doc, d: (d / "tests" / "judges" / "gate.txt").write_text("changed\n"))
        expect("unreviewed test change rejected", lambda doc, d: doc.update(tests={"changed": True, "reviewed": False}))

        def stale_head(doc, d):
            doc["head_sha"] = "c" * 40
        expect("review bound to old head rejected", stale_head)

        def stale_screenshot(doc, d):
            doc["head_sha"] = "c" * 40
            doc["review"]["head_sha"] = "c" * 40
        expect("screenshot from old head rejected", stale_screenshot)

        def self_review(doc, d):
            doc["review"]["reviewer"] = doc["author"]
        expect("self review rejected", self_review)

        def missing_vision(doc, d):
            doc["review"]["vision_read"] = []
        expect("unread full image rejected", missing_vision)

        def stale_evidence(doc, d):
            doc["artifacts"][0]["sha256"] = "d" * 64
        expect("artifact hash mismatch rejected", stale_evidence)

        def changed_after_review(doc, d):
            (d / "raw/after.png").write_bytes(_synth_png(200, 120, 99))
            for a in doc["artifacts"]:
                if a["path"] == "raw/after.png":
                    body = (d / a["path"]).read_bytes()
                    a["sha256"], a["bytes"] = hashlib.sha256(body).hexdigest(), len(body)
        expect("review not bound to new evidence rejected", changed_after_review)

        def flat(doc, d):
            body = PNG_SIG + struct.pack(">I", 13) + b"IHDR" + struct.pack(">IIBBBBB", 10, 10, 8, 2, 0, 0, 0) \
                + struct.pack(">I", zlib.crc32(b"IHDR" + struct.pack(">IIBBBBB", 10, 10, 8, 2, 0, 0, 0)) & 0xFFFFFFFF)
            raw = b"".join(b"\x00" + b"\x00\x00\x00" * 10 for _ in range(10))
            flat_body = body + struct.pack(">I", len(zlib.compress(raw))) + b"IDAT" + zlib.compress(raw) \
                + struct.pack(">I", zlib.crc32(b"IDAT" + zlib.compress(raw)) & 0xFFFFFFFF) \
                + struct.pack(">I", 0) + b"IEND" + struct.pack(">I", zlib.crc32(b"IEND") & 0xFFFFFFFF)
            (d / "raw/before.png").write_bytes(flat_body)
            for a in doc["artifacts"]:
                if a["path"] == "raw/before.png":
                    a["sha256"], a["bytes"] = hashlib.sha256(flat_body).hexdigest(), len(flat_body)
                    a["width"], a["height"] = 10, 10
            doc["review"]["evidence_sha256"] = evidence_digest(doc["artifacts"])
        expect("flat placeholder image rejected", flat)

        def scaled_crop(doc, d):
            body = _synth_png(80, 60, 0)
            (d / "crops/before.png").write_bytes(body)
            for a in doc["artifacts"]:
                if a["path"] == "crops/before.png":
                    a["sha256"], a["bytes"] = hashlib.sha256(body).hexdigest(), len(body)
                    a["width"], a["height"] = 80, 60
            doc["review"]["evidence_sha256"] = evidence_digest(doc["artifacts"])
        expect("scaled crop rejected", scaled_crop)

        expect("performance without metrics rejected", lambda doc, d: None, kind="performance")

        def nonvisual_without_trace(doc, d):
            doc["change_kind"] = "nonvisual"
            doc["artifacts"] = [a for a in doc["artifacts"] if a["role"] not in ("data", "log")]
        expect("nonvisual without trace rejected", nonvisual_without_trace)

        def perf_ok(doc, d):
            doc["change_kind"] = "performance"
            doc["metrics"] = [{"name": "rss", "unit": "MiB", "baseline": 20.0, "candidate": 19.0}]
            doc["artifacts"].append({
                "path": "raw/chart.png", "kind": "image", "role": "chart", "stage": "candidate",
                "sha256": hashlib.sha256(_synth_png(100, 60, 5)).hexdigest(), "bytes": len(_synth_png(100, 60, 5)),
                "width": 100, "height": 60, "source_sha": doc["head_sha"],
            })
            (d / "raw/chart.png").write_bytes(_synth_png(100, 60, 5))
            doc["review"]["evidence_sha256"] = evidence_digest(doc["artifacts"])
        expect("performance with metrics passes", perf_ok, reject=False)

        def nonvisual_ok(doc, d):
            doc["change_kind"] = "nonvisual"
        expect("nonvisual with data passes", nonvisual_ok, reject=False)

        def pre_review_ok(doc, d):
            doc.pop("review")
        expect("pre-review evidence allowed with --no-review", pre_review_ok,
               require_review=False, reject=False)

        def symlink_escape(doc, d):
            outside = d.parent / "outside-after.png"
            outside.write_bytes((d / "raw/after.png").read_bytes())
            (d / "raw/after.png").unlink()
            (d / "raw/after.png").symlink_to(outside)
        expect("symlinked artifact escape rejected", symlink_escape)

        def gate_escape(doc, d):
            (d.parent / "outside-gate.txt").write_text("gate\n")
            item = {"path": "../outside-gate.txt",
                    "sha256": hashlib.sha256(b"gate\n").hexdigest()}
            doc["gate"] = {"inputs": [item], "hash": gate_digest([item])}
            doc["review"]["gate_hash"] = doc["gate"]["hash"]
        expect("gate input outside repository rejected", gate_escape)

        def gate_without_judges(doc, d):
            (d / "gate.txt").write_text("gate\n")
            item = {"path": "gate.txt", "sha256": hashlib.sha256(b"gate\n").hexdigest()}
            doc["gate"] = {"inputs": [item], "hash": gate_digest([item])}
            doc["review"]["gate_hash"] = doc["gate"]["hash"]
        expect("gate without judges file rejected", gate_without_judges)

        def wrong_crop_pixels(doc, d):
            body = _synth_png(40, 30, 99)
            (d / "crops/before.png").write_bytes(body)
            for a in doc["artifacts"]:
                if a["path"] == "crops/before.png":
                    a["sha256"], a["bytes"] = hashlib.sha256(body).hexdigest(), len(body)
            doc["review"]["evidence_sha256"] = evidence_digest(doc["artifacts"])
        expect("crop with unrelated pixels rejected", wrong_crop_pixels)

        if not _real_shas()[2]:
            def fake_commits(doc, d):
                doc["base_sha"], doc["head_sha"] = "a" * 40, "b" * 40
                for a in doc["artifacts"]:
                    if a["stage"] == "before" and a.get("source_sha"):
                        a["source_sha"] = "a" * 40
                    elif a.get("source_sha"):
                        a["source_sha"] = "b" * 40
                doc["review"]["base_sha"], doc["review"]["head_sha"] = "a" * 40, "b" * 40
            expect("base/head that are not commits rejected", fake_commits)

        try:
            discover([base_dir / "does-not-exist"])
            cases.append(("missing requested path rejected", False))
        except EvidenceError:
            cases.append(("missing requested path rejected", True))

    failed = [label for label, ok in cases if not ok]
    for label, ok in cases:
        print(("[PASS] " if ok else "[FAIL] ") + label)
    if failed:
        print(f"[FAIL] EVIDENCE-SELFTEST: {len(failed)} case(s) were not enforced")
        return 1
    print(f"[PASS] EVIDENCE-SELFTEST: {len(cases)} cases enforced")
    return 0


def main() -> int:
    """CLI entry: validate manifests or run the self-test."""
    parser = argparse.ArgumentParser(description="Validate Hokka evidence manifests (#70)")
    parser.add_argument("paths", nargs="*", help="manifest files or directories")
    parser.add_argument("--all", dest="all_paths", nargs="+", default=None,
                        help="directories to scan for manifest.json")
    parser.add_argument("--repo", default=str(Path(__file__).resolve().parent.parent.parent),
                        help="repository root used to resolve gate inputs")
    parser.add_argument("--no-review", action="store_true",
                        help="allow evidence captured before independent review")
    parser.add_argument("--self-test", action="store_true", help="run contract self-test")
    args = parser.parse_args()
    if args.self_test:
        return run_self_test()
    try:
        targets = discover([Path(p) for p in (args.all_paths or args.paths)])
    except EvidenceError as exc:
        print(f"[FAIL] {exc}")
        return 1
    if not targets:
        print("[FAIL] no manifests found")
        return 1
    errors = []
    for manifest in targets:
        errors.extend(validate_file(manifest, Path(args.repo), not args.no_review))
    for err in errors:
        print("[FAIL] " + err)
    if errors:
        return 1
    print(f"[PASS] EVIDENCE: {len(targets)} manifest(s) accepted")
    return 0


if __name__ == "__main__":
    sys.exit(main())
