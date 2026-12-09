#!/usr/bin/env python3
# ============================================================================
# merge_guard_test.py — merges happen only on independent PASS for the exact
# reviewed head (#71). GitHub is stubbed by a fake runner; no merge is run.
# A real throwaway SSH key signs each manifest inside a temp directory.
# MONOGRAPH: [M:I8] [M:I10]
# ============================================================================
import json
import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path

import merge_guard as mg

HEAD = "b" * 40
OTHER = "c" * 40


# Builds a fake gh runner that records every call and serves a fixed PR.
def fake_gh(pr_fields):
    calls = []

    def runner(argv):
        calls.append(argv)
        if argv[:3] == ["gh", "pr", "view"]:
            return 0, json.dumps(pr_fields)
        return 0, "merged"
    return runner, calls


def merges(calls):
    return [c for c in calls if c[:3] == ["gh", "pr", "merge"]]


class MergeGuardTest(unittest.TestCase):
    """Each gate fails closed; only the exact reviewed head reaches gh pr merge."""

    def setUp(self):
        """Creates a signing key, trust file and the PR fixture for HEAD."""
        if not shutil.which("ssh-keygen"):
            self.skipTest("ssh-keygen unavailable")
        self.tmp = Path(tempfile.mkdtemp())
        self.addCleanup(shutil.rmtree, self.tmp, True)
        self.key = self.tmp / "key"
        subprocess.run(["ssh-keygen", "-t", "ed25519", "-N", "", "-f", str(self.key)],
                       check=True, capture_output=True)
        self.signers = self.tmp / "allowed-signers"
        self.signers.write_text(f"reviewer {self.key.with_suffix('.pub').read_text().strip()}\n")
        self.repo = self.tmp / "repo"
        self.repo.mkdir()
        self.pr = {"state": "OPEN", "baseRefName": "main", "headRefOid": HEAD,
                   "author": {"login": "impl"}}

    def manifest(self, doc=None, sign=True):
        """Writes a manifest, signs it when asked, and returns its path."""
        doc = doc if doc is not None else {"pr": 180, "verdict": "PASS", "head": HEAD, "author": "impl"}
        bundle = self.tmp / "bundle"
        bundle.mkdir(exist_ok=True)
        path = bundle / "manifest.json"
        path.write_text(json.dumps(doc) + "\n")
        if sign:
            subprocess.run(["ssh-keygen", "-Y", "sign", "-f", str(self.key), "-n",
                            "hokka-evidence", str(path)], check=True, capture_output=True, stdin=subprocess.DEVNULL, timeout=20)
        return path

    def run_guard(self, runner, manifest, dry_run=False):
        """Runs the guard CLI with the trust file and the given gh runner."""
        argv = ["--pr", "180", "--manifest", str(manifest), "--reviewer", "reviewer",
                "--allowed-signers", str(self.signers), "--repo", str(self.repo)]
        if dry_run:
            argv.append("--dry-run")
        return mg.main(argv, runner=runner)

    def test_pass_merges_exact_reviewed_head(self):
        """A signed PASS for the current head merges with --match-head-commit."""
        runner, calls = fake_gh(self.pr)
        self.assertEqual(self.run_guard(runner, self.manifest()), 0)
        self.assertEqual(merges(calls), [["gh", "pr", "merge", "180", "--squash",
                                          "--match-head-commit", HEAD]])

    def test_moved_head_refuses_without_merge(self):
        """A PR head that moved after review is refused before any merge."""
        runner, calls = fake_gh(dict(self.pr, headRefOid=OTHER))
        self.assertEqual(self.run_guard(runner, self.manifest()), 1)
        self.assertEqual(merges(calls), [])

    def test_non_pass_verdict_refused(self):
        """A FAIL verdict never merges, even with a valid signature."""
        runner, calls = fake_gh(self.pr)
        doc = {"pr": 180, "verdict": "FAIL", "head": HEAD, "author": "impl"}
        self.assertEqual(self.run_guard(runner, self.manifest(doc)), 1)
        self.assertEqual(merges(calls), [])

    def test_unsigned_manifest_refused(self):
        """A manifest without a valid detached signature never merges."""
        runner, calls = fake_gh(self.pr)
        self.assertEqual(self.run_guard(runner, self.manifest(sign=False)), 1)
        self.assertEqual(merges(calls), [])

    def test_self_review_refused(self):
        """The author cannot be the accepting reviewer."""
        runner, calls = fake_gh(self.pr)
        doc = {"pr": 180, "verdict": "PASS", "head": HEAD, "author": "reviewer"}
        self.assertEqual(self.run_guard(runner, self.manifest(doc)), 1)
        self.assertEqual(merges(calls), [])

    def test_manifest_author_must_match_pr_author(self):
        """A manifest naming a different author than the PR is refused."""
        runner, calls = fake_gh(self.pr)
        doc = {"pr": 180, "verdict": "PASS", "head": HEAD, "author": "someone-else"}
        self.assertEqual(self.run_guard(runner, self.manifest(doc)), 1)
        self.assertEqual(merges(calls), [])

    def test_reviewer_equal_to_pr_author_refused(self):
        """A reviewer whose principal equals the PR author login is refused."""
        runner, calls = fake_gh(dict(self.pr, author={"login": "reviewer"}))
        doc = {"pr": 180, "verdict": "PASS", "head": HEAD, "author": "reviewer"}
        self.assertEqual(self.run_guard(runner, self.manifest(doc)), 1)
        self.assertEqual(merges(calls), [])

    def test_manifest_bound_to_other_pr_refused(self):
        """A PASS signed for PR #99 cannot merge PR #180 even with the same head."""
        runner, calls = fake_gh(self.pr)
        doc = {"pr": 99, "verdict": "PASS", "head": HEAD, "author": "impl"}
        self.assertEqual(self.run_guard(runner, self.manifest(doc)), 1)
        self.assertEqual(merges(calls), [])

    def test_non_object_manifest_fails_closed(self):
        """A JSON list instead of an object is refused, not a traceback."""
        runner, calls = fake_gh(self.pr)
        self.assertEqual(self.run_guard(runner, self.manifest(["PASS"])), 1)
        self.assertEqual(merges(calls), [])

    def test_reviewer_matching_author_case_insensitively_refused(self):
        """A principal differing only in case from the PR author is still self-review."""
        runner, calls = fake_gh(dict(self.pr, author={"login": "Reviewer"}))
        doc = {"pr": 180, "verdict": "PASS", "head": HEAD, "author": "Reviewer"}
        self.assertEqual(self.run_guard(runner, self.manifest(doc)), 1)
        self.assertEqual(merges(calls), [])

    def test_closed_or_non_main_pr_refused(self):
        """Closed PRs and PRs into other branches are refused."""
        for fields in (dict(self.pr, state="MERGED"), dict(self.pr, baseRefName="dev")):
            runner, calls = fake_gh(fields)
            self.assertEqual(self.run_guard(runner, self.manifest()), 1)
            self.assertEqual(merges(calls), [])

    def test_github_refusal_is_reported_as_failure(self):
        """If GitHub rejects the head match at merge time, the guard fails."""
        def runner(argv):
            if argv[:3] == ["gh", "pr", "view"]:
                return 0, json.dumps(self.pr)
            return 1, "head commit mismatch"
        self.assertEqual(self.run_guard(runner, self.manifest()), 1)

    def test_dry_run_never_merges(self):
        """--dry-run performs every check but no merge."""
        runner, calls = fake_gh(self.pr)
        self.assertEqual(self.run_guard(runner, self.manifest(), dry_run=True), 0)
        self.assertEqual(merges(calls), [])


if __name__ == "__main__":
    unittest.main()
