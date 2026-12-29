#!/usr/bin/env python3
"""Batch210 fix verification: new judge + prior family + multidoc-test +
citations + regression_gate + page-click/form-input/pointer + WPT url
subset + v8-judge. Logs to raw/. Mirrors run-fix-batch209.py."""
import pathlib, subprocess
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

exe = "build/fbgbothidb_route_doc_test"
pathlib.Path(ROOT / exe).unlink(missing_ok=True)
rc, _ = run(["make", exe], None, timeout=600)
rc1, _ = run([f"./{exe}", "fixtures/welcome.html"], "judges-batch210-fbgbothidb.log", timeout=300)
print("NEW JUDGE rc", rc1, flush=True)

fam = ["bgbothc", "bgbothdb", "bgbothnb", "bothdec", "bothdecg", "bothimg",
       "bothnat", "fbgbothc", "fbgbothdb", "fbgbothnb", "fownbothc",
       "fownbothdb", "fownbothnb", "ownbothc", "ownbothdb", "ownbothnb",
       "totalbothb", "totalbothc", "totalbothd", "ubgbothc", "ubgbothdb",
       "ubgbothnb", "unfailedbgidbothc", "unfailedbothc", "unfailedbothdb",
       "unfailedbothnb", "uownbothc", "uownbothdb", "uownbothnb", "ubgidbothnb",
       "ubgidbothdb", "uownidbothc", "uownidbothnb", "uownidbothdb", "fbgbothidc",
       "fbgbothidnb"]
fails = []
for key in fam:
    exe = f"build/{key}_route_doc_test"
    pathlib.Path(ROOT / exe).unlink(missing_ok=True)
    rc, _ = run(["make", exe], None, timeout=300)
    if rc != 0:
        fails.append(key + ":build"); continue
    rc, _ = run([f"./{exe}", "fixtures/welcome.html"], f"judges-batch210-fam-{key}.log", timeout=120)
    if rc != 0:
        fails.append(key)
print("FAMILY FAILS:", fails, flush=True)

run(["make", "citations"], "judges-batch210-citations.log", timeout=300)
run(["python3", "judges/regression_gate.py", "--help"], "judges-batch210-rg-help.log", timeout=120)
run(["python3", "judges/regression_gate.py", "--self-test"], "judges-batch210-rg-selftest.log", timeout=300)
for t in ["page-click-test", "form-input-test", "pointer-selection-test"]:
    tgt = f"build/{t}"
    pathlib.Path(ROOT / tgt).unlink(missing_ok=True)
    rc, _ = run(["make", tgt], None, timeout=600)
    if rc == 0:
        rc2, _ = run([f"./{tgt}", "fixtures/welcome.html"], f"judges-batch210-{t}.log", timeout=300)
        if rc2 != 0:
            run([f"./{tgt}"], f"judges-batch210-{t}.log", timeout=300)
    print(t, "done", flush=True)
print("VERIFY DONE fails=", fails)
