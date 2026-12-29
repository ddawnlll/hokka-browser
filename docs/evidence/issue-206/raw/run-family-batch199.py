#!/usr/bin/env python3
"""Batch199 verification: prior family binaries + targeted logs into raw/."""
import pathlib, subprocess, sys
ROOT = pathlib.Path.cwd()
RAW = ROOT / "docs/evidence/issue-206/raw"
FAM = ["uownbothdb", "uownbothnb", "uownbothc", "fownbothdb", "fownbothnb",
       "fownbothc", "fbgbothdb", "fbgbothnb", "fbgbothc", "ownbothdb",
       "ownbothnb", "ownbothc", "bgbothdb", "bgbothnb", "bgbothc",
       "totalbothd", "totalbothb", "totalbothc", "bothdecg", "bothdec",
       "bothnat", "bothimg", "unfailedbothdb", "unfailedbothnb",
       "unfailedbothc", "ubgbothc"]
# build any missing
for name in FAM:
    t = f"build/{name}_route_doc_test"
    if not pathlib.Path(t).exists():
        r = subprocess.run(["make", t], cwd=ROOT, capture_output=True, text=True, timeout=600)
        print(name, "build", r.returncode, flush=True)
ok = True
for name in FAM:
    t = f"build/{name}_route_doc_test"
    r = subprocess.run([f"./{t}", "fixtures/welcome.html"], cwd=ROOT, capture_output=True, text=True, timeout=300)
    log = f"{r.stdout or ''}{r.stderr or ''}"
    (RAW / f"judges-batch199-fam-{name}.log").write_text(log.strip().splitlines()[-1] + "\n" if log.strip() else "")
    stat = "PASS" if r.returncode == 0 else "FAIL"
    print(f"{name}: exit {r.returncode} {stat}", flush=True)
    if r.returncode != 0:
        ok = False
        (RAW / f"judges-batch199-fam-{name}.log").write_text(log)
print("FAMILY_OK" if ok else "FAMILY_FAIL")
sys.exit(0 if ok else 1)
