#!/usr/bin/env python3
"""Batch202 verification suite: prior family (28 binaries incl. new
unfailedbgidbothc) + page-click / form-input / pointer-selection.
Logs to judges-batch202-*.log."""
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
    (RAW / f"judges-batch202-fam-{name}.log").write_text(log)
    ok = "RESULT PASS" in log
    print(f"{name}: {'PASS' if ok else 'FAIL'} exit={r.returncode}")
    if not ok: fails.append(name)

r = run(["make", "build/unfailedbgidbothc_route_doc_test"])
if r.returncode != 0:
    print(f"unfailedbgidbothc: BUILD FAIL"); fails.append("unfailedbgidbothc")
else:
    r = run(["./build/unfailedbgidbothc_route_doc_test", "fixtures/welcome.html"])
    log = (r.stdout or "") + (r.stderr or "")
    (RAW / "judges-batch202-unfailedbgidbothc.log").write_text(log)
    ok = "RESULT PASS" in log
    print(f"unfailedbgidbothc: {'PASS' if ok else 'FAIL'} exit={r.returncode}")
    if not ok: fails.append("unfailedbgidbothc")

for target, logname in [
    ("build/page_click_test", "judges-batch202-page-click-test.log"),
    ("build/form_input_test", "judges-batch202-form-input-test.log"),
    ("build/pointer_selection_test", "judges-batch202-pointer-selection-test.log"),
]:
    r = run(["make", target])
    if r.returncode != 0:
        print(f"{target}: BUILD FAIL"); fails.append(target); continue
    r = run([f"./{target}"])
    log = (r.stdout or "") + (r.stderr or "")
    (RAW / logname).write_text(log)
    print(f"{logname}: exit={r.returncode} :: {log.strip().splitlines()[-1] if log.strip() else '(empty)'}")
    if r.returncode != 0: fails.append(target)

print(f"FAMILY {len(FAMILY)+1-len([f for f in fails if f in FAMILY or f=='unfailedbgidbothc'])}/{len(FAMILY)+1} PASS; fails={fails}")
sys.exit(1 if fails else 0)
