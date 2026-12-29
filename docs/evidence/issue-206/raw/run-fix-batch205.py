#!/usr/bin/env python3
"""Batch205 fix verification: incremental core build, new judge.
Logs to raw/."""
import pathlib, subprocess, sys
ROOT = pathlib.Path.cwd()
RAW = ROOT / "docs/evidence/issue-206/raw"
def run(cmd, logname, timeout=600):
    print("RUN:", " ".join(cmd), flush=True)
    r = subprocess.run(cmd, cwd=ROOT, capture_output=True, text=True, timeout=timeout)
    log = (r.stdout or "") + (r.stderr or "")
    if logname:
        (RAW / logname).write_text(log)
    print(log[-3000:])
    print(f"exit {r.returncode}")
    return r.returncode

rc = run(["make", "core"], None, timeout=900)
if rc != 0:
    sys.exit(rc)
subprocess.run(["rm", "-f", "build/uownidbothc_route_doc_test"], cwd=ROOT)
rc = run(["make", "build/uownidbothc_route_doc_test"], None)
print("build judge rc", rc)
rc1 = run(["./build/uownidbothc_route_doc_test", "fixtures/welcome.html"], "judges-batch205-uownidbothc.log")
print("NEW JUDGE rc", rc1)
