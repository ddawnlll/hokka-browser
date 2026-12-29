#!/usr/bin/env python3
"""Batch198 verification (GREEN family): prior both-gated family + targeted
uownbothdb (already PASS) recorded individually. Writes judges-batch198-fam-*.log."""
import pathlib, subprocess, sys
ROOT = pathlib.Path.cwd()
RAW = ROOT / "docs/evidence/issue-206/raw"
FAMILY = ["uownbothnb", "uownbothc", "fownbothdb", "fownbothnb", "fownbothc", "fbgbothdb",
          "fbgbothnb", "fbgbothc", "ownbothdb", "ownbothnb", "ownbothc",
          "bgbothdb", "bgbothnb", "bgbothc", "totalbothd", "totalbothb",
          "totalbothc", "bothdecg", "bothdec", "bothnat", "bothimg",
          "unfailedbothdb", "unfailedbothnb", "unfailedbothc"]

def run(name, cmd, timeout=600):
    print(f"== {name}", flush=True)
    r = subprocess.run(cmd, cwd=ROOT, capture_output=True, text=True, timeout=timeout)
    log = (r.stdout or "") + (r.stderr or "")
    (RAW / f"judges-batch198-{name}.log").write_text(log)
    print(f"   exit={r.returncode} :: {' | '.join(log.strip().splitlines()[-2:])}", flush=True)
    return r.returncode

fails = []
for fam in FAMILY:
    exe = f"build/{fam}_route_doc_test"
    rc = run(fam, ["make", exe], timeout=600)
    if rc != 0:
        fails.append(f"{fam}:build"); continue
    rc = run(f"fam-{fam}", [f"./{exe}", "fixtures/welcome.html"], timeout=300)
    if rc != 0:
        fails.append(fam)
print("FAMILY FAILS:", fails or "none", flush=True)
sys.exit(1 if fails else 0)
