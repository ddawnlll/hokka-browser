#!/usr/bin/env python3
# ============================================================================
# issue_dedupe_test.py — one action per finding; no duplicate issues (#59)
# Fixture reports and issue snapshots only. No GitHub access.
# MONOGRAPH: [M:I8] [M:I10]
# ============================================================================
import unittest

import issue_dedupe as dd

FID = "a1b2c3d4e5f60718"
OTHER = "0f1e2d3c4b5a6978"


def issue(number, state, fid=None):
    """Builds one issue snapshot, carrying the finding marker when given."""
    body = f"<!-- hokka-finding:{fid} -->" if fid else "no marker"
    return {"number": number, "state": state, "title": f"issue {number}", "body": body}


def report(*cases):
    """Builds a discovery-shaped report from (id, verdict, fid) tuples."""
    out = []
    for case_id, verdict, fid in cases:
        entry = {"id": case_id, "verdict": verdict}
        if fid:
            entry["finding_id"] = fid
            entry["routed_to"] = None
        out.append(entry)
    return {"tool": "hokka.discovery/v1", "cases": out}


class IssueDedupeTest(unittest.TestCase):
    """Each finding maps to exactly one action; uncertain results are only queued."""

    def test_open_match_updates_existing_issue(self):
        """A finding matching an open issue updates it, never creates a second."""
        plan = dd.plan(report(("c1", "finding", FID)), [issue(10, "OPEN", FID)])
        self.assertEqual(plan, [{"case": "c1", "action": "update", "issue": 10,
                                 "finding_id": FID, "routed_to": None}])

    def test_closed_match_reopens_not_duplicates(self):
        """A finding matching only a closed issue reopens it."""
        plan = dd.plan(report(("c1", "finding", FID)), [issue(7, "CLOSED", FID)])
        self.assertEqual(plan[0]["action"], "reopen")
        self.assertEqual(plan[0]["issue"], 7)

    def test_no_match_creates_once(self):
        """A new finding with no matching issue plans a single create."""
        plan = dd.plan(report(("c1", "dimension-mismatch", OTHER)), [issue(3, "OPEN", FID)])
        self.assertEqual([p["action"] for p in plan], ["create"])

    def test_open_beats_closed_and_lowest_number_wins(self):
        """With both open and closed matches, the open one is updated (lowest number)."""
        issues = [issue(9, "CLOSED", FID), issue(12, "OPEN", FID), issue(11, "OPEN", FID)]
        plan = dd.plan(report(("c1", "finding", FID)), issues)
        self.assertEqual((plan[0]["action"], plan[0]["issue"]), ("update", 11))

    def test_uncertain_is_queued_never_filed(self):
        """Uncertain cases are queued and produce no issue action."""
        plan = dd.plan(report(("c1", "uncertain", None)), [])
        self.assertEqual(plan, [{"case": "c1", "action": "queue", "issue": None}])

    def test_pass_produces_no_action(self):
        """A passing case plans nothing."""
        self.assertEqual(dd.plan(report(("c1", "pass", None)), []), [])

    def test_replay_is_identical(self):
        """The same report and snapshot always produce the same plan."""
        rep = report(("b", "finding", FID), ("a", "uncertain", None))
        iss = [issue(4, "OPEN", FID)]
        self.assertEqual(dd.plan(rep, iss), dd.plan(rep, iss))

    def test_marker_variants_still_match(self):
        """Uppercase hex, no-space markers and title-only markers all match, so no duplicate."""
        variants = [
            {"number": 5, "state": "OPEN", "title": "x", "body": f"<!--hokka-finding:{FID.upper()}-->"},
            {"number": 6, "state": "OPEN", "title": f"<!-- hokka-finding:{FID} --> title", "body": ""},
        ]
        plan = dd.plan(report(("c1", "finding", FID)), variants)
        self.assertEqual(plan[0]["action"], "update")
        self.assertEqual(plan[0]["issue"], 5)

    def test_non_dict_case_and_non_text_body_fail_with_dedupe_error(self):
        """Malformed case or body types raise DedupeError, never AttributeError or TypeError."""
        with self.assertRaises(dd.DedupeError):
            dd.plan({"cases": ["oops"]}, [])
        with self.assertRaises(dd.DedupeError):
            dd.plan(report(("c1", "finding", FID)), [{"number": 1, "state": "OPEN", "body": 5}])

    def test_malformed_inputs_fail_closed(self):
        """Bad report or snapshot shapes raise DedupeError; nothing is planned."""
        with self.assertRaises(dd.DedupeError):
            dd.plan({"cases": "x"}, [])
        with self.assertRaises(dd.DedupeError):
            dd.plan(report(("c1", "finding", FID)), {"not": "a list"})
        with self.assertRaises(dd.DedupeError):
            dd.plan(report(("c1", "finding", FID)), [issue(1, "MAYBE", FID)])
        with self.assertRaises(dd.DedupeError):
            dd.plan(report(("c1", "finding", "NOT-HEX")), [])


if __name__ == "__main__":
    unittest.main()
