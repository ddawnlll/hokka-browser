#!/usr/bin/env python3
# ============================================================================
# discovery_test.py — differential verdicts, replay idempotency, fail-closed
# Synthetic PNG triples only; no network, browser or GitHub calls.
# MONOGRAPH: [M:I9] [M:I10]
# ============================================================================
import json
import struct
import tempfile
import unittest
import zlib
from pathlib import Path

import discovery


# Encodes a filter-0 8-bit RGB PNG from a pixel function.
def png_bytes(width, height, pixel):
    """Builds deterministic PNG bytes for synthetic capture triples."""
    rows = bytearray()
    for y in range(height):
        rows.append(0)
        for x in range(width):
            rows += bytes(pixel(x, y))

    def chunk(kind, body):
        """Frames one PNG chunk with its CRC."""
        return struct.pack(">I", len(body)) + kind + body + struct.pack(
            ">I", zlib.crc32(kind + body) & 0xFFFFFFFF)

    ihdr = struct.pack(">IIBBBBB", width, height, 8, 2, 0, 0, 0)
    return (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", ihdr)
            + chunk(b"IDAT", zlib.compress(bytes(rows), 9)) + chunk(b"IEND", b""))


# Encodes a typed PNG (gray/palette) from raw scanlines plus extra chunks.
def typed_png(width, height, color_type, rows, extra=()):
    """Builds PNG bytes for colour-type probes (PLTE passed via extra)."""
    def chunk(kind, body):
        """Frames one PNG chunk with its CRC."""
        return struct.pack(">I", len(body)) + kind + body + struct.pack(
            ">I", zlib.crc32(kind + body) & 0xFFFFFFFF)

    ihdr = struct.pack(">IIBBBBB", width, height, 8, color_type, 0, 0, 0)
    raw = b"".join(b"\x00" + row for row in rows)
    parts = [b"\x89PNG\r\n\x1a\n", chunk(b"IHDR", ihdr)]
    parts += [chunk(kind, body) for kind, body in extra]
    parts += [chunk(b"IDAT", zlib.compress(raw, 9)), chunk(b"IEND", b"")]
    return b"".join(parts)


GRADIENT = lambda x, y: ((x * 7) & 0xFF, (y * 5) & 0xFF, (x + y) & 0xFF)
BIG_DIFF = lambda x, y: (  # noqa: E731 - left half inverted vs GRADIENT
    (255 - (x * 7) & 0xFF) if x < 20 else (x * 7) & 0xFF, (y * 5) & 0xFF, (x + y) & 0xFF)
ONE_PIXEL = lambda x, y: (1, 2, 3) if (x, y) == (0, 0) else GRADIENT(x, y)  # noqa: E731


# One discovery test with synthetic pairs and manifest fixtures on disk.
class DiscoveryTest(unittest.TestCase):
    """Exercises verdicts, routing, idempotent replay and fail-closed runs."""

    def setUp(self):
        """Builds five pair cases, one foreign manifest and a routing table."""
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        self.evidence = self.root / "evidence"
        foreign = self.evidence / "foreign"
        foreign.mkdir(parents=True)
        (foreign / "manifest.json").write_text('{"hello": "world"}\n')
        self.pairs = self.root / "pairs"
        self.case("identical", GRADIENT, GRADIENT, GRADIENT)
        self.case("search-logo-hero", GRADIENT, BIG_DIFF, GRADIENT)
        self.case("one-pixel", GRADIENT, ONE_PIXEL, GRADIENT)
        self.case("change-only", GRADIENT, BIG_DIFF, None)
        self.case("wrong-size", GRADIENT, GRADIENT, GRADIENT, after_size=(20, 30))
        self.known = self.root / "known.json"
        self.known.write_text(json.dumps([{"id": 59, "keywords": ["search-logo"]}]))
        self.out = self.root / "findings.json"

    def case(self, name, before, after, reference, after_size=(40, 30)):
        """Writes one before/after/reference triple from pixel functions."""
        subdir = self.pairs / name
        subdir.mkdir(parents=True)
        (subdir / "before.png").write_bytes(png_bytes(40, 30, before))
        (subdir / "after.png").write_bytes(png_bytes(*after_size, after))
        if reference is not None:
            (subdir / "reference.png").write_bytes(png_bytes(40, 30, reference))

    def run_main(self, extra=()):
        """Runs the CLI against the pair fixtures and returns its exit code."""
        return discovery.main([
            "--evidence-root", str(self.evidence), "--pairs", str(self.pairs),
            "--known-issues", str(self.known), "--out", str(self.out), *extra])

    def report(self):
        """Loads the written findings report."""
        return json.loads(self.out.read_text())

    def test_verdicts_routing_and_summary(self):
        """Identical passes; big reference diffs file-route; small diffs queue."""
        self.assertEqual(self.run_main(), 0)
        report = self.report()
        by_id = {c["id"]: c for c in report["cases"]}
        self.assertEqual(by_id["identical"]["verdict"], "pass")
        self.assertEqual(by_id["search-logo-hero"]["verdict"], "finding")
        self.assertEqual(by_id["search-logo-hero"]["routed_to"], 59)
        self.assertTrue(by_id["search-logo-hero"]["finding_id"])
        self.assertEqual(by_id["one-pixel"]["verdict"], "uncertain")
        self.assertEqual(by_id["change-only"]["verdict"], "uncertain")
        self.assertFalse(by_id["change-only"]["has_reference"])
        self.assertEqual(by_id["wrong-size"]["verdict"], "dimension-mismatch")
        self.assertEqual(report["summary"], {
            "total": 5, "pass": 1, "finding": 1, "uncertain": 2,
            "dimension-mismatch": 1, "skipped_manifests": 1})

    def test_replay_is_byte_identical(self):
        """Running twice over the same captures yields identical report bytes."""
        self.assertEqual(self.run_main(), 0)
        first = self.out.read_bytes()
        self.assertEqual(self.run_main(), 0)
        self.assertEqual(self.out.read_bytes(), first)

    def test_manifest_mode_case(self):
        """A v1 visual manifest contributes its before/after/reference case."""
        case_dir = self.evidence / "issue-9999"
        (case_dir / "raw").mkdir(parents=True)
        body = png_bytes(40, 30, GRADIENT)
        artifacts = []
        for stage in ("before", "after", "reference"):
            (case_dir / "raw" / f"{stage}.png").write_bytes(body)
            artifacts.append({"path": f"raw/{stage}.png", "kind": "image",
                              "role": "full", "stage": stage})
        (case_dir / "manifest.json").write_text(json.dumps({
            "schema": "hokka.evidence/v1", "change_kind": "visual",
            "artifacts": artifacts}) + "\n")
        self.assertEqual(discovery.main([
            "--evidence-root", str(self.evidence), "--out", str(self.out)]), 0)
        by_id = {c["id"]: c for c in self.report()["cases"]}
        self.assertEqual(by_id["issue-9999"]["verdict"], "pass")
        self.assertEqual(by_id["issue-9999"]["kind"], "manifest")

    def test_corrupt_png_fails_closed_without_writing(self):
        """Infrastructure failure exits nonzero and leaves the report untouched."""
        bad = self.pairs / "corrupt"
        bad.mkdir()
        (bad / "before.png").write_bytes(png_bytes(40, 30, GRADIENT))
        (bad / "after.png").write_bytes(b"not a png")
        self.out.write_text("sentinel\n")
        self.assertEqual(self.run_main(), 1)
        self.assertEqual(self.out.read_text(), "sentinel\n")

    def test_missing_manifest_artifact_fails_closed(self):
        """A manifest naming a missing capture is an infrastructure error."""
        case_dir = self.evidence / "issue-9998"
        case_dir.mkdir(parents=True)
        (case_dir / "manifest.json").write_text(json.dumps({
            "schema": "hokka.evidence/v1", "change_kind": "visual",
            "artifacts": [
                {"path": "raw/before.png", "kind": "image", "role": "full", "stage": "before"},
                {"path": "raw/after.png", "kind": "image", "role": "full", "stage": "after"},
            ]}) + "\n")
        self.assertEqual(discovery.main([
            "--evidence-root", str(self.evidence), "--out", str(self.out)]), 1)
        self.assertFalse(self.out.exists())

    def test_unreadable_subdir_fails_run(self):
        """An unreadable evidence subdir aborts the run instead of vanishing."""
        import os
        if hasattr(os, "geteuid") and os.geteuid() == 0:
            self.skipTest("permission bits do not apply to root")
        locked = self.evidence / "locked"
        inner = locked / "inner"
        inner.mkdir(parents=True)
        (inner / "manifest.json").write_text('{"x": 1}\n')
        locked.chmod(0o000)
        self.addCleanup(locked.chmod, 0o755)
        self.assertEqual(discovery.main([
            "--evidence-root", str(self.evidence), "--out", str(self.out)]), 1)
        self.assertFalse(self.out.exists())

    def test_write_flag_refused(self):
        """Autonomous writes stay disabled: --write refuses and writes nothing."""
        self.assertEqual(self.run_main(extra=("--write",)), 1)
        self.assertFalse(self.out.exists())

    def test_malformed_manifest_types_fail_clean(self):
        """Non-list artifacts and non-string paths are [FAIL], not tracebacks."""
        for name, artifacts in (
            ("int-artifacts", 5),
            ("int-path", [{"path": 123, "kind": "image", "role": "full", "stage": "after"},
                          {"path": "raw/before.png", "kind": "image", "role": "full",
                           "stage": "before"}]),
        ):
            case_dir = self.evidence / name
            case_dir.mkdir(parents=True)
            (case_dir / "manifest.json").write_text(json.dumps({
                "schema": "hokka.evidence/v1", "change_kind": "visual",
                "artifacts": artifacts}) + "\n")
            self.assertEqual(discovery.main([
                "--evidence-root", str(self.evidence), "--out", str(self.out)]), 1, name)
            self.assertFalse(self.out.exists(), name)

    def test_duplicate_stage_rejected(self):
        """Two full images for one stage make the verdict order-dependent: refuse."""
        case_dir = self.evidence / "dup-stage"
        (case_dir / "raw").mkdir(parents=True)
        body = png_bytes(4, 2, GRADIENT)
        (case_dir / "raw" / "before.png").write_bytes(body)
        (case_dir / "raw" / "after.png").write_bytes(body)
        artifacts = [
            {"path": "raw/before.png", "kind": "image", "role": "full", "stage": "before"},
            {"path": "raw/after.png", "kind": "image", "role": "full", "stage": "after"},
            {"path": "raw/after.png", "kind": "image", "role": "full", "stage": "after"},
        ]
        (case_dir / "manifest.json").write_text(json.dumps({
            "schema": "hokka.evidence/v1", "change_kind": "visual",
            "artifacts": artifacts}) + "\n")
        self.assertEqual(discovery.main([
            "--evidence-root", str(self.evidence), "--out", str(self.out)]), 1)
        self.assertFalse(self.out.exists())

    def test_palette_and_mixed_colour_are_uncertain(self):
        """Palette/gray-vs-RGB captures must never silently pass or mismatch."""
        palette_rows = [bytes([0, 1]), bytes([1, 0])]
        red_green = [(b"PLTE", bytes([255, 0, 0, 0, 255, 0]))]
        blue_yellow = [(b"PLTE", bytes([0, 0, 255, 255, 255, 0]))]
        subdir = self.pairs / "palette-case"
        subdir.mkdir(parents=True)
        (subdir / "before.png").write_bytes(typed_png(2, 2, 3, palette_rows, red_green))
        (subdir / "reference.png").write_bytes(typed_png(2, 2, 3, palette_rows, red_green))
        (subdir / "after.png").write_bytes(typed_png(2, 2, 3, palette_rows, blue_yellow))
        gray_rows = [bytes([0, 128]), bytes([255, 64])]
        subdir = self.pairs / "gray-vs-rgb"
        subdir.mkdir(parents=True)
        (subdir / "before.png").write_bytes(typed_png(2, 2, 0, gray_rows))
        (subdir / "reference.png").write_bytes(typed_png(2, 2, 0, gray_rows))
        (subdir / "after.png").write_bytes(png_bytes(2, 2, GRADIENT))
        self.assertEqual(self.run_main(), 0)
        by_id = {c["id"]: c for c in self.report()["cases"]}
        for name in ("palette-case", "gray-vs-rgb"):
            self.assertEqual(by_id[name]["verdict"], "uncertain", name)
            self.assertEqual(by_id[name]["reason"], "incomparable-colour-types", name)

    def test_corrupt_before_ignored_when_reference_present(self):
        """`before` is not decoded when a reference carries the verdict."""
        subdir = self.pairs / "ref-carries"
        subdir.mkdir(parents=True)
        (subdir / "before.png").write_bytes(b"not a png")
        body = png_bytes(40, 30, GRADIENT)
        (subdir / "after.png").write_bytes(body)
        (subdir / "reference.png").write_bytes(body)
        self.assertEqual(self.run_main(), 0)
        by_id = {c["id"]: c for c in self.report()["cases"]}
        self.assertEqual(by_id["ref-carries"]["verdict"], "pass")

    def test_known_issues_strict_shape(self):
        """Bool ids, string keywords and empty keywords are all refused."""
        for payload in ('[{"id": true, "keywords": ["x"]}]',
                        '[{"id": 59, "keywords": "search"}]',
                        '[{"id": 59, "keywords": [""]}]',
                        '[{"id": 59, "keywords": 5}]'):
            path = self.root / "known-bad.json"
            path.write_text(payload)
            with self.assertRaises(discovery.DiscoveryError, msg=payload):
                discovery.load_known_issues(path)

    def test_empty_root_refused(self):
        """Zero discovered cases is a failure, not an empty success report."""
        empty = self.root / "empty-evidence"
        empty.mkdir()
        self.assertEqual(discovery.main([
            "--evidence-root", str(empty), "--out", str(self.out)]), 1)
        self.assertFalse(self.out.exists())

    def test_pair_symlink_escape_refused(self):
        """A symlinked pair case pointing outside the pairs root is refused."""
        outside = self.root / "outside-case"
        outside.mkdir()
        body = png_bytes(40, 30, GRADIENT)
        for name in ("before.png", "after.png", "reference.png"):
            (outside / name).write_bytes(body)
        link_root = self.root / "linked-pairs"
        link_root.mkdir()
        (link_root / "linked-case").symlink_to(outside, target_is_directory=True)
        self.assertEqual(discovery.main([
            "--evidence-root", str(self.evidence), "--pairs", str(link_root),
            "--out", str(self.out)]), 1)
        self.assertFalse(self.out.exists())

    def test_manifest_mode_symlink_dir_refused(self):
        """A symlinked directory under the evidence root is refused, not followed."""
        root = self.root / "walk-evidence"
        outside = self.root / "walk-outside"
        (outside / "case").mkdir(parents=True)
        (outside / "case" / "manifest.json").write_text("{}")
        root.mkdir()
        (root / "linked").symlink_to(outside, target_is_directory=True)
        with self.assertRaisesRegex(discovery.DiscoveryError, "symlink refused"):
            discovery.walk_manifests(root)

    def test_tmp_symlink_not_followed(self):
        """A pre-planted .tmp symlink cannot redirect the report write."""
        victim = self.root / "victim.txt"
        victim.write_text("victim\n")
        self.out.with_suffix(".tmp").symlink_to(victim)
        self.assertEqual(self.run_main(), 0)
        self.assertEqual(victim.read_text(), "victim\n")
        self.assertTrue(self.out.is_file() and not self.out.is_symlink())


if __name__ == "__main__":
    unittest.main()
