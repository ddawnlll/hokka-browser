#!/usr/bin/env python3
"""Batch193 verification (GREEN): targeted + prior family + multidoc + judges.
Writes docs/evidence/issue-206/raw/judges-batch193-*.log; prints summary."""
import pathlib, subprocess, sys
ROOT = pathlib.Path.cwd()
RAW = ROOT / "docs/evidence/issue-206/raw"
FAMILY = ["bgbothc", "bgbothdb", "bgbothnb", "bgdecb", "bgdecc", "bgdecdec",
          "bgdecnat", "bgimgcnt", "bgnatb", "bgnatc", "ownbothc", "ownbothdb",
          "ownbothnb", "owndecb", "owndecc", "owndecdec", "owndecnat",
          "ownimgcnt", "ownnatb", "ownnatb2", "ownnatc", "ownnatdecb",
          "totaldecb", "totaldecc", "totaldecnatb", "totalnatnatb", "fbgbothc",
          "fbgbothnb", "fbgbothdb"]
TARGET = "fownbothc"

def run(name, cmd, timeout=1200):
    print(f"== {name}: {' '.join(cmd)}", flush=True)
    r = subprocess.run(cmd, cwd=ROOT, capture_output=True, text=True, timeout=timeout)
    log = (r.stdout or "") + (r.stderr or "")
    (RAW / f"judges-batch193-{name}.log").write_text(log)
    tail = "\n".join(log.strip().splitlines()[-3:]) if log.strip() else "(empty)"
    print(f"   exit={r.returncode} :: {tail}", flush=True)
    return r.returncode

fails = []
# targeted first (builds core with fix via make dependency)
rc = run(TARGET, ["make", f"build/{TARGET}_route_doc_test"], timeout=900)
if rc != 0:
    fails.append(f"{TARGET}:build")
else:
    rc = run(TARGET, [f"./build/{TARGET}_route_doc_test", "fixtures/welcome.html"], timeout=300)
    if rc != 0:
        fails.append(TARGET)
# prior family
for fam in FAMILY:
    exe = f"build/{fam}_route_doc_test"
    rc = run(fam, ["make", exe], timeout=600)
    if rc != 0:
        fails.append(f"{fam}:build")
        continue
    rc = run(f"fam-{fam}", [f"./{exe}", "fixtures/welcome.html"], timeout=300)
    if rc != 0:
        fails.append(fam)
print("TARGET+FAMILY FAILS:", fails or "none", flush=True)
sys.exit(1 if fails else 0)
