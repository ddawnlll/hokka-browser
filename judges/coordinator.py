#!/usr/bin/env python3
# ============================================================================
# judges/coordinator.py — local-only, bounded judge queue for Pi-Bolt (#69)
# WHY: A restart must not duplicate work or let an expired worker mark it done.
# WHAT: Stores judge jobs, fenced leases, and result digests in SQLite.
# WHERE: Manual Pi-Bolt command or CLI -> pinned local judge. No model or GitHub
# calls are enabled by this fixture-only implementation.
# MONOGRAPH: [M:I8] [M:I10]
# ============================================================================
import argparse
import hashlib
from pathlib import Path
import shutil
import sqlite3
import subprocess
import sys
import time
import uuid

ROOT = Path(__file__).resolve().parents[1]
TIMEOUT = 15
LEASE = 30
ATTEMPTS = 2
JUDGES = {"gate-self-test": [sys.executable, "judges/regression_gate.py", "--self-test"]}
# Each judge runs in its own user cgroup with a hard memory cap; no cap, no run (#69).
MEMORY_MAX = "1G"
CGROUP = ["systemd-run", "--user", "--scope", "-q", f"-pMemoryMax={MEMORY_MAX}",
          "-pMemorySwapMax=0", f"-pRuntimeMaxSec={TIMEOUT}", "--"]


# Opens the local state store and initializes its schema without external writes.
def connect(path):
    path.parent.mkdir(parents=True, exist_ok=True)
    db = sqlite3.connect(path, isolation_level="IMMEDIATE", timeout=5)
    db.executescript("""
        CREATE TABLE IF NOT EXISTS jobs (
            id INTEGER PRIMARY KEY, sha TEXT NOT NULL, kind TEXT NOT NULL,
            state TEXT NOT NULL DEFAULT 'queued', attempts INTEGER NOT NULL DEFAULT 0,
            token TEXT, expiry INTEGER, returncode INTEGER, digest TEXT, peak_bytes INTEGER,
            UNIQUE(sha, kind)
        );
        CREATE TABLE IF NOT EXISTS control (paused INTEGER NOT NULL);
        INSERT INTO control SELECT 0 WHERE NOT EXISTS (SELECT 1 FROM control);
        CREATE TABLE IF NOT EXISTS artifacts (digest TEXT PRIMARY KEY, output BLOB NOT NULL);
    """)
    return db


# Enqueues one immutable judge input, or leaves its existing result untouched.
def enqueue(db, sha, kind):
    with db:
        db.execute("INSERT OR IGNORE INTO jobs (sha, kind) VALUES (?, ?)", (sha, kind))


# Atomically recovers expired work and starts at most one active lease.
def claim(db, sha, now):
    with db:
        db.execute("BEGIN IMMEDIATE")
        db.execute("""
            UPDATE jobs SET state=CASE WHEN attempts >= ? THEN 'failed' ELSE 'queued' END,
                            token=NULL, expiry=NULL
            WHERE state='running' AND expiry <= ?
        """, (ATTEMPTS, now))
        paused = db.execute("SELECT paused FROM control").fetchone()[0]
        if paused or db.execute("SELECT 1 FROM jobs WHERE state='running'").fetchone():
            return None
        job = db.execute("SELECT id, kind FROM jobs WHERE state='queued' AND sha=? ORDER BY id LIMIT 1", (sha,)).fetchone()
        if not job:
            return None
        job_id, kind = job
        token = uuid.uuid4().hex
        db.execute("""
            UPDATE jobs SET state='running', attempts=attempts+1, token=?, expiry=? WHERE id=?
        """, (token, now + LEASE, job_id))
        return job_id, kind, token


# Splits the wrapper's final peak marker from the judge output; no marker, no peak.
def split_peak(raw: bytes) -> tuple[bytes, int | None]:
    mark = b"@@HOKKA-PEAK@@ "
    idx = raw.rfind(mark)
    if idx == -1:
        return raw, None
    value = raw[idx + len(mark):].strip()
    body = raw[:idx]
    return body, (int(value) if value.isdigit() else None)


# Only the unexpired lease owner can record completion. Failures retry at most once.
def finish(db, job_id, token, now, rc, raw, peak=None):
    digest = hashlib.sha256(raw).hexdigest()
    with db:
        changed = db.execute("""
            UPDATE jobs SET state=CASE WHEN ?=0 THEN 'passed'
                                      WHEN attempts >= ? THEN 'failed' ELSE 'queued' END,
                 token=NULL, expiry=NULL, returncode=?, digest=?, peak_bytes=?
            WHERE id=? AND token=? AND state='running' AND expiry>?
        """, (rc, ATTEMPTS, rc, digest, peak, job_id, token, now)).rowcount
        if changed:
            db.execute("INSERT OR IGNORE INTO artifacts VALUES (?, ?)", (digest, raw))
            return digest
    return None


# Runs one allowlisted fixture judge and saves its exact output by content hash.
def run_one(db, sha):
    if not shutil.which(CGROUP[0]):
        print("Refusing to run: systemd-run is required for the memory cap.", file=sys.stderr)
        return 1
    lease = claim(db, sha, int(time.time()))
    if not lease:
        print("No queued job for this revision, or queue paused/busy.")
        return 0
    job_id, kind, token = lease
    unit = f"hokka-judge-{token}"
    wrapped = CGROUP[:-1] + [f"--unit={unit}", "--"] + [
        sys.executable, str(ROOT / "judges/cgroup_peak.py"), "--"] + JUDGES[kind]
    try:
        result = subprocess.run(wrapped, cwd=ROOT, stdout=subprocess.PIPE,
                                stderr=subprocess.STDOUT, timeout=TIMEOUT)
        raw, rc = result.stdout, result.returncode
    except subprocess.TimeoutExpired as error:
        # Killing the client is not enough: stop the scope so the judge cannot outlive its lease.
        subprocess.run(["systemctl", "--user", "stop", f"{unit}.scope"],
                       capture_output=True, timeout=20)
        raw, rc = (error.stdout or b"") + b"\njudge timed out\n", 124
    raw, peak = split_peak(raw)
    digest = finish(db, job_id, token, int(time.time()), rc, raw, peak)
    if not digest:
        print("Lease expired; no completion accepted.", file=sys.stderr)
        return 1
    print(f"job={job_id} exit={rc} artifact={digest}")
    return rc


# Dispatches manual queue commands. No arbitrary commands or automatic loops.
def main():
    parser = argparse.ArgumentParser(description="Local fixture judge queue")
    parser.add_argument("--db", type=Path, default=ROOT / "build/coordinator/jobs.sqlite")
    sub = parser.add_subparsers(dest="action", required=True)
    sub.add_parser("enqueue").add_argument("kind", choices=JUDGES)
    sub.add_parser("artifact").add_argument("digest")
    for action in ("run", "status", "pause", "resume"):
        sub.add_parser(action)
    args = parser.parse_args()
    db = connect(args.db)
    try:
        if args.action == "artifact":
            artifact = db.execute("SELECT output FROM artifacts WHERE digest=?", (args.digest,)).fetchone()
            if not artifact:
                parser.error("unknown artifact")
            sys.stdout.buffer.write(artifact[0])
            return 0
        if args.action == "status":
            print("paused" if db.execute("SELECT paused FROM control").fetchone()[0] else "ready")
            for row in db.execute("SELECT id, sha, kind, state, attempts, digest FROM jobs ORDER BY id"):
                print(*row)
            return 0
        if args.action in ("pause", "resume"):
            with db:
                db.execute("UPDATE control SET paused=?", (args.action == "pause",))
            return 0
        tracked = subprocess.check_output(["git", "status", "--porcelain", "--untracked-files=no"], cwd=ROOT)
        if tracked:
            parser.error("tracked files must match the candidate revision")
        sha = subprocess.check_output(["git", "rev-parse", "HEAD"], cwd=ROOT, text=True).strip()
        if args.action == "enqueue":
            enqueue(db, sha, args.kind)
            return 0
        return run_one(db, sha)
    finally:
        db.close()


if __name__ == "__main__":
    raise SystemExit(main())
