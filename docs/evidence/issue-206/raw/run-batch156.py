#!/usr/bin/env python3
"""Batch-156 verification: targeted + prior image family (incl.
unfailedidbothdecb, unfailedidbothcntb) + multidoc-test + v8/page-click/form-input/pointer +
regression_gate help/selftest + citations + WPT url subset
(--hokka-only). Saves evidence logs under raw/judges-batch156*.
Derived from batch 155 runner with the batch number advanced and
unfailedidnatdecb targeted + unfailedidbothcntb added to the family."""
import os, subprocess, sys, json
RAW = "docs/evidence/issue-206/raw"
fails = []

def run(argv, logname, env_extra=None, timeout=1200):
    env = dict(os.environ)
    env.pop("CC", None); env.pop("CFLAGS", None)
    if env_extra: env.update(env_extra)
    print(f"RUN {logname}: {' '.join(argv[:4])}...", flush=True)
    try:
        r = subprocess.run(argv, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, timeout=timeout, env=env)
        out, code = r.stdout, r.returncode
    except subprocess.TimeoutExpired as e:
        out = (e.stdout or b"").decode() if isinstance(e.stdout, bytes) else (e.stdout or "")
        out += "\nTIMEOUT\n"; code = 124
    with open(f"{RAW}/{logname}", "w") as f: f.write(out)
    tail = out.strip().splitlines()[-1] if out.strip() else "(empty)"
    npass = out.count("RESULT PASS")
    print(f"  exit={code} RESULT-PASS={npass} tail={tail[:140]}", flush=True)
    return code, out

# 1. targeted judge
code, out = run(["./build/unfailedidnatdecb_route_doc_test", "fixtures/welcome.html"], "judges-batch156-unfailedidnatdecb.log", timeout=300)
if code != 0 or "RESULT PASS" not in out: fails.append("unfailedidnatdecb")

# 2. prior image-family judges (62 legs in batch 155, incl. unfailedidbothcntb)
family = ["decimg","failimg","faildec","failnat","bothimg","bothdec","bothnat",
          "bothdecg","fimgid","fdecid","fbdec","fnatb","fnatc","fnatd","fnate",
          "fnatf","adonatb","adodedb","fbothc","fbothn","fbothd","fdecnat",
          "fdecdec","fnatdec","fiddecnat","fiddecdec","fidnatdec","fnatnatb",
          "fidnatnatb","imgidcnt","idnatb","iddecb","iddecc","iddecnat","iddecdec","totalnatb","totaldecb","totaldecc","totalnatc","totalbothc","totalbothb","totalbothd","unfailedc","unfailednb","unfaileddecb","unfaileddecc","unfailednatc","unfailedbothc","unfailedbothnb","unfailedbothdb","unfaileddecnatb","unfaileddecdedb","unfailednatdecb","unfailednatnatb","unfailedidnatb","unfailediddecb","unfailedidcnt","unfailediddec","unfailedidnatdecb","unfailediddecdecb","unfailedidnatnatb","unfailedidbothnatb","unfailedidbothdecb","unfailedidbothcntb"]
fam_fail = []
for name in family:
    tgt = f"build/{name}_route_doc_test"
    code, out = run(["make", "-s", tgt], f"judges-batch156-{name}.log", timeout=600)
    if code != 0:
        fam_fail.append(name + ":build"); continue
    code, out = run([f"./{tgt}", "fixtures/welcome.html"], f"judges-batch156-{name}.log", timeout=300)
    if code != 0 or "RESULT PASS" not in out: fam_fail.append(name)
print(f"FAMILY fails={fam_fail}", flush=True)
if fam_fail: fails.append("family:" + ",".join(fam_fail))

# 3. full multidoc-test
code, out = run(["make", "multidoc-test"], "judges-batch156-multidoc.log", timeout=1800)
print(f"multidoc RESULT PASS legs={out.count('RESULT PASS')} FAILs={out.count('RESULT FAIL')}", flush=True)
if code != 0 or "RESULT FAIL" in out: fails.append("multidoc")

# 4. v8 judge (own CARGO_TARGET_DIR as batches 139-155)
code, out = run(["make", "v8-judge"], "judges-batch156-v8.log",
                env_extra={"CARGO_TARGET_DIR": "build/cargo156"}, timeout=1800)
if code != 0 or "ALL V0" not in out: fails.append("v8")

# 5. page-click / form-input / pointer-selection
code, out = run(["make", "page-click-test"], "judges-batch156-pageclick.log", timeout=900)
if code != 0: fails.append("pageclick")
code, out = run(["make", "form-input-test"], "judges-batch156-forminput.log", timeout=900)
if code != 0 or "ALL PASS" not in out: fails.append("forminput")
code, out = run(["make", "pointer-selection-test"], "judges-batch156-pointersel.log", timeout=900)
if code != 0: fails.append("pointersel")

# 6. regression_gate help + selftest, citations
code, out = run(["python3", "judges/regression_gate.py", "--help"], "judges-batch156-rg-help.log", timeout=120)
if code != 0: fails.append("rg-help")
code, out = run(["python3", "judges/regression_gate.py", "--self-test"], "judges-batch156-rg-selftest.log", timeout=600)
if code != 0 or "PASS" not in out: fails.append("rg-selftest")
code, out = run(["make", "citations"], "judges-batch156-citations.log", timeout=600)
if code != 0 or "passed" not in out: fails.append("citations")

# 7. WPT url subset
code, out = run(["python3", "judges/wpt_runner.py", "--hokka-only", "--suite", "url",
                 "--out", f"{RAW}/judges-batch156-wpt.json"],
                "judges-batch156-wpt.log", timeout=1200)
try:
    d = json.load(open(f"{RAW}/judges-batch156-wpt.json"))
    print("WPT:", json.dumps(d)[:1500], flush=True)
except Exception as e:
    print("WPT json read fail", e, flush=True); fails.append("wpt-json")

print(f"PHASE done fails={fails}", flush=True)
sys.exit(0 if not fails else 1)
