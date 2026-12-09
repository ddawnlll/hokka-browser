#!/usr/bin/env python3
# ============================================================================
# release_coordinator_test.py — dry-run release gates must fail closed (#71)
# Synthetic bundles and stubbed GitHub/tag resolution only: no network, no
# tags created, no releases published. The signature case uses a real
# throwaway SSH key generated inside the temporary directory.
# MONOGRAPH: [M:I8] [M:I10]
# ============================================================================
import hashlib
import json
import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path

import evidence_manifest
import release_coordinator as rc


# One release-planner test sharing a frozen spec builder.
class ReleaseCoordinatorTest(unittest.TestCase):
    """Exercises duplicate-tag, open-issue, freeze, evidence and #19 gates."""

    def setUp(self):
        """Builds the frozen v0.6.3 spec and its all-closed state snapshot."""
        self.spec = {
            "version": "0.6.3", "issues": [70, 69, 71, 59],
            "base": "a" * 40, "head": "b" * 40, "platforms": ["Linux"],
            "promotion": "prerelease", "previous_good_tag": "v0.6.2",
        }
        self.closed = {i: "CLOSED" for i in self.spec["issues"]}
        self.closed[19] = "OPEN"

    def plan(self, **overrides):
        """Plans with closed states and no tags unless overridden."""
        call = {"issue_states": self.closed, "tags": set()}
        call.update(overrides)
        return rc.plan_release(self.spec, **call)

    def test_prerelease_plan_ok(self):
        """A clean frozen spec yields a dry-run prerelease plan, never publish."""
        plan = self.plan()
        self.assertEqual(plan["action"], "create-prerelease")
        self.assertEqual(plan["tag"], "v0.6.3")
        self.assertFalse(plan["publish"])
        self.assertTrue(plan["dry_run"])
        self.assertEqual(plan["previous_good"]["tag"], "v0.6.2")
        self.assertIn("never rewrite a tag", plan["previous_good"]["rollback"])

    def test_malformed_version_rejected(self):
        """A non-semver version cannot become a tag."""
        self.spec["version"] = "0.6"
        with self.assertRaisesRegex(rc.ReleaseError, "malformed version"):
            self.plan()

    def test_duplicate_tag_rejected(self):
        """An existing tag refuses the plan instead of being rewritten."""
        with self.assertRaisesRegex(rc.ReleaseError, "duplicate tag"):
            self.plan(tags={"v0.6.3"})

    def test_open_issue_rejected(self):
        """Any still-open frozen issue blocks the release."""
        self.closed[59] = "OPEN"
        with self.assertRaisesRegex(rc.ReleaseError, "#59"):
            self.plan()

    def test_missing_issue_state_rejected(self):
        """An unresolved issue is a partial failure, not a silent pass."""
        del self.closed[71]
        with self.assertRaisesRegex(rc.ReleaseError, "no resolved state"):
            self.plan()

    def test_production_blocked_while_19_open(self):
        """Production promotion is fail-closed while the security gate is open."""
        self.spec["promotion"] = "production"
        self.spec["issues"].append(19)
        with self.assertRaisesRegex(rc.ReleaseError, "security gate #19"):
            self.plan()

    def test_production_plan_when_19_closed(self):
        """With #19 closed the plan may target production (still dry-run)."""
        self.spec["promotion"] = "production"
        self.spec["issues"].append(19)
        self.closed[19] = "CLOSED"
        plan = self.plan()
        self.assertEqual(plan["action"], "create-production")
        self.assertIn("security-gate-19-closed", plan["gates_passed"])

    def test_evidence_failure_rejected(self):
        """A failing evidence bundle blocks planning whatever it raises."""
        def broken():
            raise ValueError("stale gate")
        with self.assertRaisesRegex(rc.ReleaseError, "evidence gate failed"):
            self.plan(evidence_check=broken)

    def test_expected_head_mismatch_rejected(self):
        """A candidate that moved after freezing cannot inherit the plan."""
        with self.assertRaisesRegex(rc.ReleaseError, "head freeze mismatch"):
            self.plan(expected_head="c" * 40)

    def test_resolver_partial_failure_rejected(self):
        """One failed GitHub lookup refuses the entire resolution."""
        def flaky(argv):
            return (0, '{"state": "CLOSED"}') if argv[2] == "1" else (1, "boom")
        with self.assertRaisesRegex(rc.ReleaseError, "partial API failure"):
            rc.resolve_issue_states([1, 2], runner=flaky)

    def test_write_plan_idempotent_and_conflict_refused(self):
        """Same tag+head replays byte-identical; a different head is refused."""
        with tempfile.TemporaryDirectory() as td:
            state = Path(td) / "plan.json"
            rc.write_plan(state, self.plan())
            first = state.read_bytes()
            rc.write_plan(state, self.plan())
            self.assertEqual(state.read_bytes(), first)
            moved = dict(self.spec, head="c" * 40)
            other = rc.plan_release(moved, issue_states=self.closed, tags=set())
            with self.assertRaisesRegex(rc.ReleaseError, "refusing to overwrite"):
                rc.write_plan(state, other)

    def bundle(self, root: Path, gate_sha: str) -> dict:
        """Builds one synthetic signed-bundle-shaped manifest on disk."""
        def record(name, text):
            data = text.encode()
            (root / name).write_bytes(data)
            return {"path": name, "sha256": hashlib.sha256(data).hexdigest()}
        gate = record("gate.json", json.dumps({
            "git_sha": gate_sha, "overall_pass": True,
            "native_scope": {"host_platform": "Linux"}}))
        return {
            "base": "a" * 40, "head": "b" * 40, "verdict": "PASS", "issues": [71],
            "commands": ["test"], "visual": False,
            "platforms": {"Linux": {
                "status": "PASS", "environment": "synthetic", "gate": gate,
                "baseline": [record("before", "failed")],
                "candidate": [record("after", "passed")]}},
        }

    def test_real_evidence_bundle_passes(self):
        """The actual #160 validator accepts the synthetic bundle as evidence."""
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            manifest = self.bundle(root, "b" * 40)
            def check():
                evidence_manifest.validate(root, manifest, "a" * 40, "b" * 40, ["Linux"], False)
            plan = self.plan(evidence_check=check)
            self.assertIn("evidence-verified", plan["gates_passed"])

    def test_stale_gate_evidence_rejected(self):
        """A gate recorded for another head is stale CI evidence: refuse."""
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            manifest = self.bundle(root, "c" * 40)
            def check():
                evidence_manifest.validate(root, manifest, "a" * 40, "b" * 40, ["Linux"], False)
            with self.assertRaisesRegex(rc.ReleaseError, "evidence gate failed"):
                self.plan(evidence_check=check)

    @unittest.skipUnless(shutil.which("ssh-keygen"), "ssh-keygen unavailable")
    def test_signature_roundtrip_and_tamper(self):
        """A real signature verifies; tampered manifest bytes are rejected."""
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            repo, bundle = root / "repo", root / "bundle"
            repo.mkdir()
            bundle.mkdir()
            key = root / "reviewer-key"
            subprocess.run(["ssh-keygen", "-t", "ed25519", "-N", "", "-f", str(key),
                            "-C", "reviewer"], check=True, capture_output=True)
            signers = root / "allowed-signers"
            signers.write_text(f"reviewer {key.with_suffix('.pub').read_text().strip()}\n")
            manifest = bundle / "manifest.json"
            manifest.write_bytes(b'{"head": "b"}\n')
            subprocess.run(["ssh-keygen", "-Y", "sign", "-f", str(key),
                            "-n", "hokka-evidence", str(manifest)],
                           check=True, capture_output=True)
            rc.verify_signature(manifest, "reviewer", signers, repo)
            manifest.write_bytes(b'{"head": "c"}\n')
            with self.assertRaisesRegex(rc.ReleaseError, "signature verification failed"):
                rc.verify_signature(manifest, "reviewer", signers, repo)


if __name__ == "__main__":
    unittest.main()
