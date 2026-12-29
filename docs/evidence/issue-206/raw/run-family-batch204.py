#!/usr/bin/env python3
"""Batch204 verification: family judges, citations, regression_gate,
page-click/form-input/pointer, WPT url subset. Logs into raw/."""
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
       "unfailedbothnb", "uownbothc", "uownbothdb", "uownbothnb", "ubgidbothnb"]
name_map = {
 "bgbothc": "build/bgbothc_route_doc_test", "bgbothdb": "build/bgbothdb_route_doc_test",
 "bgbothnb": "build/bgbothnb_route_doc_test", "bothdec": "build/bothdec_route_doc_test",
 "bothdecg": "build/bothdecg_route_doc_test", "bothimg": "build/bothimg_route_doc_test",
 "bothnat": "build/bothnat_route_doc_test", "fbgbothc": "build/fbgbothc_route_doc_test",
 "fbgbothdb": "build/fbgbothdb_route_doc_test", "fbgbothnb": "build/fbgbothnb_route_doc_test",
 "fownbothc": "build/fownbothc_route_doc_test", "fownbothdb": "build/fownbothdb_route_doc_test",
 "fownbothnb": "build/fownbothnb_route_doc_test", "ownbothc": "build/ownbothc_route_doc_test",
 "ownbothdb": "build/ownbothdb_route_doc_test", "ownbothnb": "build/ownbothnb_route_doc_test",
 "totalbothb": "build/totalbothb_route_doc_test", "totalbothc": "build/totalbothc_route_doc_test",
 "totalbothd": "build/totalbothd_route_doc_test", "ubgbothc": "build/ubgbothc_route_doc_test",
 "ubgbothdb": "build/ubgbothdb_route_doc_test", "ubgbothnb": "build/ubgbothnb_route_doc_test",
 "unfailedbgidbothc": "build/unfailedbgidbothc_route_doc_test",
 "unfailedbothc": "build/unfailedbothc_route_doc_test",
 "unfailedbothdb": "build/unfailedbothdb_route_doc_test",
 "unfailedbothnb": "build/unfailedbothnb_route_doc_test",
 "uownbothc": "build/uownbothc_route_doc_test", "uownbothdb": "build/uownbothdb_route_doc_test",
 "uownbothnb": "build/uownbothnb_route_doc_test", "ubgidbothnb": "build/ubgidbothnb_route_doc_test",
}
fails = []
for key in fam:
    exe = name_map[key]
    if not pathlib.Path(ROOT / exe).exists():
        rc, _ = run(["make", exe], None)
        if rc != 0:
            fails.append(key + ":build"); continue
    rc, _ = run([f"./{exe}", "fixtures/welcome.html"], f"judges-batch204-fam-{key}.log", timeout=120)
    if rc != 0:
        fails.append(key)
print("FAMILY FAILS:", fails)
run(["make", "citations"], "judges-batch204-citations.log", timeout=300)
run(["python3", "judges/regression_gate.py", "--help"], "judges-batch204-rg-help.log", timeout=120)
run(["python3", "judges/regression_gate.py", "--self-test"], "judges-batch204-rg-selftest.log", timeout=300)
# rebuild linked judges against new core first (stale binaries link old core statically)
for t in ["page-click-test", "form-input-test", "pointer-selection-test"]:
    tgt = f"build/{t}"
    if pathlib.Path(ROOT / tgt).exists():
        pathlib.Path(ROOT / tgt).unlink()
    rc, _ = run(["make", tgt], None, timeout=600)
    if rc == 0:
        # these tests take no fixture arg typically; try with welcome then bare
        rc2, log = run([f"./{tgt}", "fixtures/welcome.html"], f"judges-batch204-{t}.log", timeout=300)
        if rc2 != 0:
            run([f"./{tgt}"], f"judges-batch204-{t}.log", timeout=300)
    print(t, "done")
print("VERIFY DONE fails=", fails)
