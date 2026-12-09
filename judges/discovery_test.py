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

    def test_write_flag_refused(self):
        """Autonomous writes stay disabled: --write refuses and writes nothing."""
        self.assertEqual(self.run_main(extra=("--write",)), 1)
        self.assertFalse(self.out.exists())


if __name__ == "__main__":
    unittest.main()
