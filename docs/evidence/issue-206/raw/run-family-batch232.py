import pathlib, subprocess, sys
ROOT = pathlib.Path.cwd()
RAW = ROOT / "docs/evidence/issue-206/raw"
fams = ["owniddecb","ownidnatb","ownidcnt","ownidbothdb","ownidbothnb",
        "ownidbothc","bgidbothdb","bgidbothnb","bgidbothc","ownimgcnt",
        "ownnatb","owndecb","bgimgcnt","bgnatb","bgdecb","ownbothdb",
        "ownbothnb","ownbothc","bgbothc","bgbothnb","bgbothdb",
        "unfailedbgidbothc","ubgidbothnb","ubgidbothdb","uownidbothc",
        "uownidbothnb","uownidbothdb","fbgbothidc","fbgbothidnb","fbgbothidb",
        "fownbothidc","fownbothidnb","fownbothidb","unfailediddecb",
        "unfailedidnatb","bgidcnt","bgidnatb","bgiddecb","fbgidcnt",
        "fbgidnatb","fbgiddecb","fownidcnt","fownidnatb","fowniddecb",
        "uownidcnt"]
bad = []
for fam in fams:
    exe = ROOT / "build" / f"{fam}_route_doc_test"
    if not exe.exists():
        r = subprocess.run(["make", f"build/{fam}_route_doc_test"], cwd=ROOT, capture_output=True, text=True)
        if r.returncode != 0:
            bad.append(f"{fam}: BUILD FAIL"); print((r.stdout+r.stderr)[-500:]); continue
    r = subprocess.run([str(exe), "fixtures/welcome.html"], cwd=ROOT, capture_output=True, text=True)
    log = (r.stdout or "") + (r.stderr or "")
    (RAW / f"judges-batch232-fam-{fam}.log").write_text(log)
    ok = "PASS" in log and r.returncode == 0
    print(f"{fam} exit={r.returncode} {'RESULT PASS' if ok else 'FAIL'}")
    if not ok:
        bad.append(fam)
print("FAMILY bad:", bad if bad else "none", f"({len(fams)} binaries)")
(RAW / "judges-batch232-family.log").write_text(
    "".join(f"{f} {'PASS' if f not in bad else 'FAIL'}\n" for f in fams) +
    f"FAMILY bad: {bad if bad else 'none'} ({len(fams)} binaries)\n")
sys.exit(1 if bad else 0)
