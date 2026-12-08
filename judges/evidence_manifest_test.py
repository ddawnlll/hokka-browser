# ==========================================================================
# evidence_manifest_test.py — reject stale or incomplete evidence bundles
# Uses synthetic artifacts only, never publishes or approves a release.
# MONOGRAPH: [M:I10]
# ==========================================================================
import hashlib
import json
from pathlib import Path
import tempfile
import unittest

from evidence_manifest import validate


class EvidenceManifestTest(unittest.TestCase):
    """Exercises evidence rejection independently of native runtime availability."""

    def setUp(self):
        """Creates one complete synthetic Linux bundle."""
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        gate = self.record("gate.json", json.dumps({
            "git_sha": "head", "overall_pass": True, "native_scope": {"host_platform": "Linux"},
        }))
        self.manifest = {
            "base": "base", "head": "head", "verdict": "PASS", "issues": [70],
            "commands": ["test"], "visual": False, "platforms": {"Linux": {
                "status": "PASS", "environment": "synthetic", "gate": gate,
                "baseline": [self.record("before", "failed")],
                "candidate": [self.record("after", "passed")],
            }},
        }

    def record(self, name, text):
        """Produces an artifact and its digest."""
        data = text.encode()
        (self.root / name).write_bytes(data)
        return {"path": name, "sha256": hashlib.sha256(data).hexdigest()}

    def test_artifact_substitution_fails(self):
        """Only the exact reviewed bytes are accepted."""
        validate(self.root, self.manifest, "base", "head", ["Linux"], False)
        (self.root / "after").write_text("replacement")
        with self.assertRaisesRegex(ValueError, "artifact SHA mismatch"):
            validate(self.root, self.manifest, "base", "head", ["Linux"], False)

    def test_missing_platform_fails(self):
        """The candidate may not narrow the platform scope."""
        with self.assertRaises(KeyError):
            validate(self.root, self.manifest, "base", "head", ["Linux", "Darwin"], False)

    def test_unreviewed_fixture_changes_fail(self):
        """Changes to independent judges or fixtures need explicit review."""
        with self.assertRaisesRegex(ValueError, "not explicitly reviewed"):
            validate(self.root, self.manifest, "base", "head", ["Linux"], True)

    def test_new_head_invalidates_review(self):
        """A new commit cannot inherit the prior commit's verdict."""
        with self.assertRaisesRegex(ValueError, "stale or non-PASS"):
            validate(self.root, self.manifest, "base", "new-head", ["Linux"], False)


if __name__ == "__main__":
    unittest.main()
