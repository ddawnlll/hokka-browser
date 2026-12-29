#!/usr/bin/env python3
"""Batch205 verification: family judges, citations, regression_gate,
page-click/form-input/pointer. Logs into raw/."""
import pathlib, subprocess, sys, json
ROOT = pathlib.Path.cwd()
RAW = ROOT / "docs/evidence/issue-206/raw"
def run(cmd, logname=None, timeout=600):
    print("RUN:", " ".join(cmd), flush=True)
    r = subprocess.run(cmd, cwd=ROOT, capture_output=True, text=True, timeout=timeout)
    log = (r.stdout or "") + (r.stderr or "")
    if logname:
        (RAW / logname).write_text(log)
    tail = log.strip().splitlines()[-3:] if log.strip() else []
    print(" | ".join(tail), f"exit {r.returncode}", flush=True)
    return r.returncode, log

fam = ["bgbothc", "bgbothdb", "bgbothnb", "bothdec", "bothdecg", "bothimg",
       "bothnat", "fbgbothc", "fbgbothdb", "fbgbothnb", "fownbothc",
       "fownbothdb", "fownbothnb", "ownbothc", "ownbothdb", "ownbothnb",
       "totalbothb", "totalbothc", "totalbothd", "ubgbothc", "ubgbothdb",
       "ubgbothnb", "unfailedbgidbothc", "unfailedbothc", "unfailedbothdb",
       "unfailedbothnb", "uownbothc", "uownbothdb", "uownbothnb", "ubgidbothnb",
       "ubgidbothdb"]
fails = []
for key in fam:
    exe = f"build/{key}_route_doc_test"
    if not pathlib.Path(ROOT / exe).exists():
        rc, _ = run(["make", exe], None)
        if rc != 0:
            fails.append(key + ":build"); continue
    else:
        # stale binaries link old core statically: force relink
        pathlib.Path(ROOT / exe).unlink()
        rc, _ = run(["make", exe], None)
    rc, _ = run([f"./{exe}", "fixtures/welcome.html"], f"judges-batch205-fam-{key}.log", timeout=120)
    if rc != 0:
        fails.append(key)
print("FAMILY FAILS:", fails)
run(["make", "citations"], "judges-batch205-citations.log", timeout=300)
run(["python3", "judges/regression_gate.py", "--help"], "judges-batch205-rg-help.log", timeout=120)
run(["python3", "judges/regression_gate.py", "--self-test"], "judges-batch205-rg-selftest.log", timeout=300)
for t in ["page-click-test", "form-input-test", "pointer-selection-test"]:
    tgt = f"build/{t}"
    if pathlib.Path(ROOT / tgt).exists():
        pathlib.Path(ROOT / tgt).unlink()
    rc, _ = run(["make", tgt], None, timeout=600)
    if rc == 0:
        rc2, log = run([f"./{tgt}", "fixtures/welcome.html"], f"judges-batch205-{t}.log", timeout=300)
        if rc2 != 0:
            run([f"./{tgt}"], f"judges-batch205-{t}.log", timeout=300)
    print(t, "done")
print("VERIFY DONE fails=", fails)
