#!/usr/bin/env python3
"""Batch212 family re-runs: 37 prior family binaries + fownbothidc, each logged."""
import pathlib, subprocess, sys
ROOT = pathlib.Path.cwd()
RAW = ROOT / "docs/evidence/issue-206/raw"
fams = ["bgbothc","bgbothdb","bgbothnb","bothdecg","bothdec","bothimg","bothnat",
        "fbgbothc","fbgbothdb","fbgbothidb","fbgbothidc","fbgbothidnb","fbgbothnb",
        "fownbothc","fownbothdb","fownbothnb","ownbothc","ownbothdb","ownbothnb",
        "totalbothb","totalbothc","totalbothd","ubgbothc","ubgbothdb","ubgbothnb",
        "ubgidbothdb","ubgidbothnb","unfailedbgidbothc","unfailedbothc",
        "unfailedbothdb","unfailedbothnb","uownbothc","uownbothdb","uownbothnb",
        "uownidbothc","uownidbothdb","uownidbothnb","fownbothidc"]
bad = []
for fam in fams:
    exe = ROOT / "build" / f"{fam}_route_doc_test"
    if not exe.exists():
        r = subprocess.run(["make", f"build/{fam}_route_doc_test"], cwd=ROOT, capture_output=True, text=True)
        if r.returncode != 0:
            bad.append(f"{fam}: BUILD FAIL"); continue
    r = subprocess.run([str(exe), "fixtures/welcome.html"], cwd=ROOT, capture_output=True, text=True)
    log = (r.stdout or "") + (r.stderr or "")
    (RAW / f"judges-batch212-fam-{fam}.log").write_text(log)
    ok = "PASS" in log and r.returncode == 0
    print(f"{fam}: exit={r.returncode} {'PASS' if ok else 'FAIL'}")
    if not ok:
        bad.append(fam)
print("FAMILY bad:", bad if bad else "none", f"({len(fams)} binaries)")
sys.exit(1 if bad else 0)
