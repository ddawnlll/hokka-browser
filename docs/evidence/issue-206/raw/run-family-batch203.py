#!/usr/bin/env python3
"""Batch203 verification suite: prior family (29 binaries incl. new
ubgidbothnb) + page-click / form-input / pointer-selection.
Logs to judges-batch203-*.log."""
import pathlib, subprocess, sys
ROOT = pathlib.Path.cwd()
RAW = ROOT / "docs/evidence/issue-206/raw"
FAMILY = [
    "ubgbothdb", "ubgbothnb", "ubgbothc", "uownbothdb", "uownbothnb", "uownbothc",
    "fownbothdb", "fownbothnb", "fownbothc",
    "fbgbothdb", "fbgbothnb", "fbgbothc",
    "ownbothdb", "ownbothnb", "ownbothc",
    "bgbothdb", "bgbothnb", "bgbothc",
    "totalbothd", "totalbothb", "totalbothc",
    "bothdecg", "bothdec", "bothnat", "bothimg",
    "unfailedbothdb", "unfailedbothnb", "unfailedbothc",
]
def run(cmd, timeout=300):
    return subprocess.run(cmd, cwd=ROOT, capture_output=True, text=True, timeout=timeout)

fails = []
for name in FAMILY:
    target = f"build/{name}_route_doc_test"
    r = run(["make", target])
    if r.returncode != 0:
        print(f"{name}: BUILD FAIL\n{(r.stderr or '')[-1500:]}"); fails.append(name); continue
    r = run([f"./{target.lstrip('./')}", "fixtures/welcome.html"])
    log = (r.stdout or "") + (r.stderr or "")
    (RAW / f"judges-batch203-fam-{name}.log").write_text(log)
    ok = "RESULT PASS" in log
    print(f"{name}: {'PASS' if ok else 'FAIL'} exit={r.returncode}")
    if not ok: fails.append(name)

r = run(["make", "build/ubgidbothnb_route_doc_test"])
if r.returncode != 0:
    print(f"ubgidbothnb: BUILD FAIL"); fails.append("ubgidbothnb")
else:
    r = run(["./build/ubgidbothnb_route_doc_test", "fixtures/welcome.html"])
    log = (r.stdout or "") + (r.stderr or "")
    (RAW / "judges-batch203-ubgidbothnb.log").write_text(log)
    ok = "RESULT PASS" in log
    print(f"ubgidbothnb: {'PASS' if ok else 'FAIL'} exit={r.returncode}")
    if not ok: fails.append("ubgidbothnb")

# prior batch202 judge too (count twin regression)
r = run(["make", "build/unfailedbgidbothc_route_doc_test"])
if r.returncode == 0:
    r2 = run(["./build/unfailedbgidbothc_route_doc_test", "fixtures/welcome.html"])
    log = (r2.stdout or "") + (r2.stderr or "")
    (RAW / "judges-batch203-fam-unfailedbgidbothc.log").write_text(log)
    ok = "RESULT PASS" in log
    print(f"unfailedbgidbothc: {'PASS' if ok else 'FAIL'} exit={r2.returncode}")
    if not ok: fails.append("unfailedbgidbothc")
else:
    print("unfailedbgidbothc: BUILD FAIL"); fails.append("unfailedbgidbothc")

for target, logname in [
    ("build/page_click_test", "judges-batch203-page-click-test.log"),
    ("build/form_input_test", "judges-batch203-form-input-test.log"),
    ("build/pointer_selection_test", "judges-batch203-pointer-selection-test.log"),
]:
    r = run(["make", target])
    if r.returncode != 0:
        print(f"{target}: BUILD FAIL"); fails.append(target); continue
    r = run([f"./{target}"])
    log = (r.stdout or "") + (r.stderr or "")
    (RAW / logname).write_text(log)
    print(f"{logname}: exit={r.returncode} :: {log.strip().splitlines()[-1] if log.strip() else '(empty)'}")
    if r.returncode != 0: fails.append(target)

nfam = len(FAMILY) + 2
print(f"FAMILY {nfam-len([f for f in fails if f in FAMILY or f in ('ubgidbothnb','unfailedbgidbothc')])}/{nfam} PASS; fails={fails}")
sys.exit(1 if fails else 0)
