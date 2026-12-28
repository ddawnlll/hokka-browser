#!/usr/bin/env python3
"""Batch-127 verification: targeted + prior image family + multidoc-test +
v8/page-click/form-input/pointer + regression_gate help/selftest + citations
+ WPT url subset (--hokka-only). Saves evidence logs under raw/judges-batch127*."""
import os, subprocess, sys, json

RAW = "docs/evidence/issue-206/raw"
fails = []

def run(argv, logname, env_extra=None, timeout=1200):
    env = dict(os.environ)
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

# 1. targeted judge already built; rerun for the record
code, out = run(["./build/totalnatb_route_doc_test", "fixtures/welcome.html"], "judges-batch127-totalnatb.log", timeout=300)
if code != 0 or "RESULT PASS" not in out: fails.append("totalnatb")

# 2. prior image-family judges (34 legs in batch 126): build+run each
family = ["decimg","failimg","faildec","failnat","bothimg","bothdec","bothnat",
          "bothdecg","fimgid","fdecid","fbdec","fnatb","fnatc","fnatd","fnate",
          "fnatf","adonatb","adodedb","fbothc","fbothn","fbothd","fdecnat",
          "fdecdec","fnatdec","fiddecnat","fiddecdec","fidnatdec","fnatnatb",
          "fidnatnatb","imgidcnt","idnatb","iddecb","iddecc","iddecnat","iddecdec"]
fam_fail = []
for name in family:
    tgt = f"build/{name}_route_doc_test"
    code, out = run(["make", "-s", tgt], f"judges-batch127-{name}.log", timeout=600)
    if code != 0:
        fam_fail.append(name + ":build"); continue
    code, out = run([f"./{tgt}", "fixtures/welcome.html"], f"judges-batch127-{name}.log", timeout=300)
    if code != 0 or "RESULT PASS" not in out: fam_fail.append(name)
print(f"FAMILY fails={fam_fail}", flush=True)
if fam_fail: fails.append("family:" + ",".join(fam_fail))

# 3. full multidoc-test
code, out = run(["make", "multidoc-test"], "judges-batch127-multidoc.log", timeout=1800)
print(f"multidoc RESULT PASS legs={out.count('RESULT PASS')} FAILs={out.count('RESULT FAIL')}", flush=True)
if code != 0 or "RESULT FAIL" in out: fails.append("multidoc")

# 4. v8 judge (own CARGO_TARGET_DIR as batch 126)
code, out = run(["make", "v8-judge"], "judges-batch127-v8.log",
                env_extra={"CARGO_TARGET_DIR": "build/cargo110"}, timeout=1800)
if code != 0 or "ALL V0" not in out: fails.append("v8")

# 5. page-click / form-input / pointer-selection
code, out = run(["make", "page-click-test"], "judges-batch127-pageclick.log", timeout=900)
if code != 0: fails.append("pageclick")
code, out = run(["make", "form-input-test"], "judges-batch127-forminput.log", timeout=900)
if code != 0 or "ALL PASS" not in out: fails.append("forminput")
code, out = run(["make", "pointer-selection-test"], "judges-batch127-pointersel.log", timeout=900)
if code != 0: fails.append("pointersel")

# 6. regression_gate help + selftest, citations
code, out = run(["python3", "judges/regression_gate.py", "--help"], "judges-batch127-rg-help.log", timeout=120)
if code != 0: fails.append("rg-help")
code, out = run(["python3", "judges/regression_gate.py", "--self-test"], "judges-batch127-rg-selftest.log", timeout=600)
if code != 0 or "PASS" not in out: fails.append("rg-selftest")
code, out = run(["make", "citations"], "judges-batch127-citations.log", timeout=600)
if code != 0 or "passed" not in out: fails.append("citations")

# 7. WPT url subset
code, out = run(["python3", "judges/wpt_runner.py", "--hokka-only", "--suite", "url",
                 "--out", f"{RAW}/judges-batch127-wpt.json"],
                "judges-batch127-wpt.log", timeout=1200)
try:
    d = json.load(open(f"{RAW}/judges-batch127-wpt.json"))
    print("WPT:", json.dumps(d)[:1500], flush=True)
except Exception as e:
    print("WPT json read fail", e, flush=True); fails.append("wpt-json")

print(f"PHASE done fails={fails}", flush=True)
sys.exit(0 if not fails else 1)
