#!/usr/bin/env python3
# ============================================================================
# coordinator_test.py — coordinator state transitions under crash/failure (#69)
# Uses a temporary SQLite store and synthetic instants; no GitHub, model or
# network calls. The one integration case runs a real subprocess that times out.
# MONOGRAPH: [M:I8] [M:I10]
# ============================================================================
import shutil
import subprocess
import sys
import tempfile
import threading
import unittest
import uuid
from unittest import mock
from pathlib import Path

import coordinator

SHA = "a" * 40


# One coordinator test sharing a fresh temporary store per case.
class CoordinatorTest(unittest.TestCase):
    """Exercises lease fencing, expiry recovery, bounded retry and pause."""

    def setUp(self):
        """Creates an isolated state store."""
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.path = Path(tmp.name) / "jobs.sqlite"
        self.db = coordinator.connect(self.path)
        self.addCleanup(self.db.close)

    def rows(self):
        """Returns all job rows in insertion order."""
        return self.db.execute(
            "SELECT kind, state, attempts, token, expiry, returncode, digest FROM jobs ORDER BY id"
        ).fetchall()

    def test_duplicate_enqueue_is_idempotent(self):
        """The same (sha, kind) enqueued twice stays one queued job."""
        coordinator.enqueue(self.db, SHA, "gate-self-test")
        coordinator.enqueue(self.db, SHA, "gate-self-test")
        rows = self.rows()
        self.assertEqual(len(rows), 1)
        self.assertEqual(rows[0][1], "queued")

    def test_crash_mid_run_restart_recovers_once(self):
        """A worker that dies holding a lease is recovered once after restart, not duplicated."""
        coordinator.enqueue(self.db, SHA, "gate-self-test")
        lease = coordinator.claim(self.db, SHA, 1000)
        self.assertIsNotNone(lease)
        self.db.close()  # simulated crash: the lease is never finished
        db = coordinator.connect(self.path)
        self.addCleanup(db.close)
        # Restart after expiry: the job returns to queued and is claimed once more.
        second = coordinator.claim(db, SHA, 1000 + coordinator.LEASE + 1)
        self.assertIsNotNone(second)
        self.assertEqual(second[0], lease[0])
        self.assertIsNone(coordinator.claim(db, SHA, 1000 + coordinator.LEASE + 1))
        self.assertEqual(db.execute("SELECT attempts FROM jobs").fetchone()[0], 2)
        # The crashed holder's token can no longer complete the job.
        self.assertIsNone(coordinator.finish(db, lease[0], lease[2], 1001, 0, b"late"))

    def test_single_active_lease(self):
        """A running lease blocks every other claim for the revision."""
        coordinator.enqueue(self.db, SHA, "gate-self-test")
        coordinator.enqueue(self.db, SHA, "other-kind")
        first = coordinator.claim(self.db, SHA, 100)
        self.assertIsNotNone(first)
        self.assertIsNone(coordinator.claim(self.db, SHA, 100))

    def test_concurrent_duplicate_claim_one_winner(self):
        """Two racing claims on one store produce exactly one lease."""
        coordinator.enqueue(self.db, SHA, "gate-self-test")
        results = []

        def grab():
            """Claims once on its own connection and records the outcome."""
            db = coordinator.connect(self.path)
            results.append(coordinator.claim(db, SHA, 100))
            db.close()

        threads = [threading.Thread(target=grab) for _ in range(2)]
        for thread in threads:
            thread.start()
        for thread in threads:
            thread.join()
        self.assertEqual(sum(result is not None for result in results), 1)

    def test_wrong_token_cannot_finish(self):
        """Only the lease owner token can record completion."""
        coordinator.enqueue(self.db, SHA, "gate-self-test")
        job_id, _, token = coordinator.claim(self.db, SHA, 100)
        self.assertIsNone(coordinator.finish(self.db, job_id, "bogus", 100, 0, b"out"))
        self.assertEqual(self.rows()[0][1], "running")

    def test_stale_lease_rejected_then_recovered(self):
        """An expired lease cannot finish; the next claim recovers the job."""
        coordinator.enqueue(self.db, SHA, "gate-self-test")
        job_id, _, token = coordinator.claim(self.db, SHA, 100)
        self.assertIsNone(coordinator.finish(self.db, job_id, token, 100 + coordinator.LEASE + 1, 0, b"out"))
        recovered = coordinator.claim(self.db, SHA, 100 + coordinator.LEASE + 2)
        self.assertIsNotNone(recovered)
        self.assertEqual(self.rows()[0][2], 2)

    def test_expired_attempts_fail_bounded(self):
        """Work abandoned twice is failed, never retried forever."""
        coordinator.enqueue(self.db, SHA, "gate-self-test")
        coordinator.claim(self.db, SHA, 0)
        coordinator.claim(self.db, SHA, coordinator.LEASE + 1)
        self.assertIsNone(coordinator.claim(self.db, SHA, 2 * coordinator.LEASE + 2))
        self.assertEqual(self.rows()[0][1], "failed")

    def test_failed_judge_retries_once_then_fails(self):
        """A nonzero judge gets exactly one retry before failing."""
        coordinator.enqueue(self.db, SHA, "gate-self-test")
        job_id, _, token = coordinator.claim(self.db, SHA, 0)
        self.assertIsNotNone(coordinator.finish(self.db, job_id, token, 1, 1, b"bad"))
        self.assertEqual(self.rows()[0][1], "queued")
        job_id, _, token = coordinator.claim(self.db, SHA, 2)
        self.assertIsNotNone(coordinator.finish(self.db, job_id, token, 3, 1, b"bad"))
        self.assertEqual(self.rows()[0][1], "failed")

    def test_pass_stores_artifact_and_never_reruns(self):
        """A pass is content-addressed and terminal for that revision."""
        coordinator.enqueue(self.db, SHA, "gate-self-test")
        job_id, _, token = coordinator.claim(self.db, SHA, 0)
        digest = coordinator.finish(self.db, job_id, token, 1, 0, b"evidence")
        self.assertIsNotNone(digest)
        self.assertEqual(self.db.execute("SELECT output FROM artifacts WHERE digest=?", (digest,)).fetchone()[0], b"evidence")
        self.assertIsNone(coordinator.claim(self.db, SHA, 2))

    def test_pause_is_a_kill_switch(self):
        """While paused nothing is claimed; resuming re-enables work."""
        coordinator.enqueue(self.db, SHA, "gate-self-test")
        with self.db:
            self.db.execute("UPDATE control SET paused=1")
        self.assertIsNone(coordinator.claim(self.db, SHA, 0))
        with self.db:
            self.db.execute("UPDATE control SET paused=0")
        self.assertIsNotNone(coordinator.claim(self.db, SHA, 0))

    def test_memory_cap_kills_judge_and_bounds_retries(self):
        """A judge over its cgroup cap fails; the peak is recorded only when measured."""
        coordinator.JUDGES["hog"] = [sys.executable, "-c", "x = b\"x\" * (200 * 1024 * 1024)"]
        self.addCleanup(coordinator.JUDGES.pop, "hog", None)
        old_cgroup = coordinator.CGROUP
        coordinator.CGROUP = [arg.replace("MemoryMax=1G", "MemoryMax=64M") for arg in old_cgroup]
        self.addCleanup(setattr, coordinator, "CGROUP", old_cgroup)
        coordinator.enqueue(self.db, SHA, "hog")
        self.assertNotEqual(coordinator.run_one(self.db, SHA), 0)
        self.assertEqual(self.rows()[0][1], "queued")
        self.assertNotEqual(coordinator.run_one(self.db, SHA), 0)
        self.assertEqual(self.rows()[0][1], "failed")

    def test_peak_recorded_for_a_real_judge(self):
        """A small measured run stores a positive cgroup peak in the job row."""
        coordinator.JUDGES["small"] = [sys.executable, "-c", "x = b\"x\" * (30 * 1024 * 1024)"]
        self.addCleanup(coordinator.JUDGES.pop, "small", None)
        coordinator.enqueue(self.db, SHA, "small")
        self.assertEqual(coordinator.run_one(self.db, SHA), 0)
        peak = self.db.execute("SELECT peak_bytes FROM jobs").fetchone()[0]
        self.assertIsNotNone(peak)
        self.assertGreater(peak, 20 * 1024 * 1024)

    def test_judge_cannot_forge_peak(self):
        """A judge printing a fake peak marker does not set the recorded peak."""
        coordinator.JUDGES["forger"] = [sys.executable, "-c",
            "print('@@HOKKA-PEAK@@ 1'); x = b'x' * (30 * 1024 * 1024)"]
        self.addCleanup(coordinator.JUDGES.pop, "forger", None)
        coordinator.enqueue(self.db, SHA, "forger")
        self.assertEqual(coordinator.run_one(self.db, SHA), 0)
        peak = self.db.execute("SELECT peak_bytes FROM jobs").fetchone()[0]
        self.assertGreater(peak, 20 * 1024 * 1024)

    def test_timeout_stops_the_judge_scope(self):
        """A timed-out judge is killed with its scope; no process survives its lease."""
        probe = f"hokka-orphan-probe-{uuid.uuid4().hex}"
        coordinator.JUDGES["orphan"] = [sys.executable, "-c",
            f"import time; time.sleep(60); print('{probe}')"]
        self.addCleanup(coordinator.JUDGES.pop, "orphan", None)
        old_timeout = coordinator.TIMEOUT
        coordinator.TIMEOUT = 1
        self.addCleanup(setattr, coordinator, "TIMEOUT", old_timeout)
        coordinator.enqueue(self.db, SHA, "orphan")
        self.assertEqual(coordinator.run_one(self.db, SHA), 124)
        leftover = subprocess.run(["pgrep", "-f", probe], capture_output=True).returncode
        self.assertEqual(leftover, 1, "judge process survived its timeout")

    @unittest.skipUnless(shutil.which("opencode"), "opencode provider CLI unavailable")
    def test_real_provider_outage_is_bounded(self):
        """A real provider call to an unavailable model fails, retries once, then stays failed."""
        coordinator.JUDGES["provider-outage"] = [
            "opencode", "run", "-m", "opencode/hokka-no-such-model", "Reply OK"]
        self.addCleanup(coordinator.JUDGES.pop, "provider-outage", None)
        coordinator.enqueue(self.db, SHA, "provider-outage")
        self.assertNotEqual(coordinator.run_one(self.db, SHA), 0)
        self.assertEqual(self.rows()[0][1], "queued")
        self.assertNotEqual(coordinator.run_one(self.db, SHA), 0)
        self.assertEqual(self.rows()[0][1], "failed")
        self.assertIsNone(coordinator.claim(self.db, SHA, 10**9))

    def test_refuses_to_run_without_systemd_run(self):
        """Without systemd-run the queue refuses before claiming any job."""
        coordinator.enqueue(self.db, SHA, "gate-self-test")
        with mock.patch("coordinator.shutil.which", return_value=None):
            self.assertEqual(coordinator.run_one(self.db, SHA), 1)
        self.assertEqual(self.rows()[0][1], "queued")

    def test_timeout_retries_once_then_fails(self):
        """A hanging judge is bounded by timeout and the attempt budget."""
        coordinator.JUDGES["slow-fixture"] = [sys.executable, "-c", "import time; time.sleep(5)"]
        old_timeout = coordinator.TIMEOUT
        coordinator.TIMEOUT = 1
        self.addCleanup(setattr, coordinator, "TIMEOUT", old_timeout)
        coordinator.enqueue(self.db, SHA, "slow-fixture")
        self.assertEqual(coordinator.run_one(self.db, SHA), 124)
        self.assertEqual(self.rows()[0][1], "queued")
        self.assertEqual(coordinator.run_one(self.db, SHA), 124)
        self.assertEqual(self.rows()[0][1], "failed")


if __name__ == "__main__":
    unittest.main()
