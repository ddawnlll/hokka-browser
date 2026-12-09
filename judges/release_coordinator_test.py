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
        call = {"issue_states": self.closed, "tags": set(), "milestone_open": 0}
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

    def test_version_is_canonical_semver(self):
        """Only canonical ASCII semver spells a tag; aliases are rejected."""
        for bad in ("0.6", "0.6.3\n", "00.6.3", "0.06.3", "0.6.3--", "0.6.3-...",
                    "0.6.3-01", "v0.6.3", "0.6.3+", "٠.6.3"):
            with self.assertRaises(rc.ReleaseError, msg=repr(bad)):
                rc.tag_for(bad)
        self.assertEqual(rc.tag_for("0.6.3"), "v0.6.3")
        self.assertEqual(rc.tag_for("0.6.3-rc.1"), "v0.6.3-rc.1")
        self.assertEqual(rc.tag_for("0.6.3-0"), "v0.6.3-0")

    def test_plan_release_validates_spec_shape(self):
        """The planner itself refuses malformed specs, not only the loader."""
        for mutate in (
            lambda s: s.update(promotion="Production"),
            lambda s: s.update(promotion="bogus"),
            lambda s: s.update(platforms=["linux"]),
            lambda s: s.update(issues=[70, 70]),
            lambda s: s.update(previous_good_tag=12345),
        ):
            spec = dict(self.spec)
            mutate(spec)
            with self.assertRaises(rc.ReleaseError):
                rc.plan_release(spec, issue_states=self.closed, tags=set(), milestone_open=0)

    def test_load_spec_shape(self):
        """Loader rejects duplicates/garbage and accepts a digit-only SHA."""
        def load(mutated):
            with tempfile.TemporaryDirectory() as td:
                path = Path(td) / "spec.json"
                spec = dict(self.spec)
                spec.update(mutated)
                path.write_text(json.dumps(spec))
                return rc.load_spec(path)
        with self.assertRaises(rc.ReleaseError):
            load({"platforms": ["Linux", "Linux"]})
        with self.assertRaises(rc.ReleaseError):
            load({"previous_good_tag": 12345})
        mutated = dict(self.spec)
        del mutated["previous_good_tag"]
        with tempfile.TemporaryDirectory() as td:
            path = Path(td) / "spec.json"
            path.write_text(json.dumps(mutated))
            with self.assertRaises(rc.ReleaseError):
                rc.load_spec(path)
        with self.assertRaises(rc.ReleaseError):
            load({"issues": 71})
        loaded = load({"base": "1" * 40})
        self.assertEqual(loaded["base"], "1" * 40)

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

    def test_open_milestone_blocker_rejected(self):
        """Any open issue on the release milestone blocks planning."""
        with self.assertRaisesRegex(rc.ReleaseError, "open milestone blocker"):
            self.plan(milestone_open=1)

    def test_user_acceptance_pending_rejected(self):
        """A required user-feature acceptance still pending blocks planning."""
        self.spec["user_acceptance"] = {"70": "accepted", "69": "pending"}
        with self.assertRaisesRegex(rc.ReleaseError, "user-feature acceptance pending: #69"):
            self.plan()

    def test_malformed_user_acceptance_rejected(self):
        """Null status, list shape and non-numeric keys fail closed, never pass."""
        for bad in ({"70": None}, ["70"], {"abc": "pending"}, {"70": "maybe"}, {"\u00b2": "accepted"}):
            self.spec["user_acceptance"] = bad
            with self.assertRaises(rc.ReleaseError):
                rc.validate_spec(self.spec)

    def test_unevaluated_milestone_gate_rejected(self):
        """A missing or non-integer milestone count is never treated as clear."""
        for bad in (None, "0", False):
            with self.assertRaisesRegex(rc.ReleaseError, "milestone gate not evaluated"):
                self.plan(milestone_open=bad)

    def test_milestone_resolution_fails_closed(self):
        """No milestone for the version, a failed lookup, or a bad count refuse planning."""
        def no_match(argv):
            return 0, '[{"title": "0.1.0", "open_issues": 0}]'
        with self.assertRaisesRegex(rc.ReleaseError, "no GitHub milestone named 0.6.3"):
            rc.resolve_milestone("0.6.3", runner=no_match)
        with self.assertRaisesRegex(rc.ReleaseError, "partial API failure resolving milestones"):
            rc.resolve_milestone("0.6.3", runner=lambda argv: (1, "boom"))
        def bad(argv):
            return 0, '[{"title": "0.6.3", "open_issues": "2"}]'
        with self.assertRaisesRegex(rc.ReleaseError, "unparsable open count"):
            rc.resolve_milestone("0.6.3", runner=bad)
        def clear(argv):
            return 0, '[{"title": "0.6.3", "open_issues": 0}]'
        self.assertEqual(rc.resolve_milestone("0.6.3", runner=clear), 0)

    def test_checksum_mismatch_rejected(self):
        """An artifact whose bytes no longer match the manifest digest is refused."""
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            manifest = self.bundle(root, "b" * 40)
            (root / "after").write_bytes(b"tampered")
            def check():
                evidence_manifest.validate(root, manifest, "a" * 40, "b" * 40, ["Linux"], False)
            with self.assertRaisesRegex(rc.ReleaseError, "evidence gate failed"):
                self.plan(evidence_check=check)

    def test_missing_screenshot_rejected(self):
        """A manifest that names an artifact absent from the bundle is refused."""
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            manifest = self.bundle(root, "b" * 40)
            (root / "after").unlink()
            def check():
                evidence_manifest.validate(root, manifest, "a" * 40, "b" * 40, ["Linux"], False)
            with self.assertRaisesRegex(rc.ReleaseError, "evidence gate failed"):
                self.plan(evidence_check=check)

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
            other = rc.plan_release(moved, issue_states=self.closed, tags=set(), milestone_open=0)
            with self.assertRaisesRegex(rc.ReleaseError, "refusing to overwrite"):
                rc.write_plan(state, other)

    def test_write_plan_tampered_prior_rejected(self):
        """A prior plan with forged body fields is refused, never replayed."""
        with tempfile.TemporaryDirectory() as td:
            state = Path(td) / "plan.json"
            plan = self.plan()
            rc.write_plan(state, plan)
            forged = json.loads(state.read_text())
            forged["publish"] = True
            forged["action"] = "create-production"
            state.write_text(json.dumps(forged))
            with self.assertRaises(rc.ReleaseError):
                rc.write_plan(state, plan)
            state.write_text("[]\n")
            with self.assertRaises(rc.ReleaseError):
                rc.write_plan(state, plan)

    def test_bundle_binding(self):
        """Evidence minted for another issue set cannot bind this spec."""
        rc.check_bundle_binding({"issues": [70, 69, 71, 59]}, self.spec)
        with self.assertRaisesRegex(rc.ReleaseError, "do not match the frozen spec"):
            rc.check_bundle_binding({"issues": [999]}, self.spec)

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
            with self.assertRaisesRegex(rc.ReleaseError, "signature verification failed"):
                rc.verify_signature(manifest, "reviewer", signers, repo, b'{"head": "c"}\n')
            manifest.write_bytes(b'{"head": "c"}\n')
            with self.assertRaisesRegex(rc.ReleaseError, "signature verification failed"):
                rc.verify_signature(manifest, "reviewer", signers, repo)


if __name__ == "__main__":
    unittest.main()
