#!/usr/bin/env python3
"""Batch-127 verification phase 2 (redo with isolated cargo target):
rebuild libhokka_v8.a under build/cargo127, then multidoc-test, page-click,
cli build, WPT url subset. Saves evidence logs."""
import os, subprocess, sys, json

RAW = "docs/evidence/issue-206/raw"
fails = []
ENV = dict(os.environ, CARGO_TARGET_DIR="build/cargo127")

def run(argv, logname, timeout=1800, env=None):
    print(f"RUN {logname}: {' '.join(argv[:4])}...", flush=True)
    try:
        r = subprocess.run(argv, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                           text=True, timeout=timeout, env=env or ENV)
        out, code = r.stdout, r.returncode
    except subprocess.TimeoutExpired as e:
        out = (e.stdout or b"").decode() if isinstance(e.stdout, bytes) else (e.stdout or "")
        out += "\nTIMEOUT\n"; code = 124
    with open(f"{RAW}/{logname}", "w") as f: f.write(out)
    tail = out.strip().splitlines()[-1] if out.strip() else "(empty)"
    print(f"  exit={code} PASS={out.count('RESULT PASS')} tail={tail[:140]}", flush=True)
    return code, out

# fresh v8 lib (isolated target dir, mirrors batch126's cargo110)
if os.path.exists("build/libhokka_v8.a"):
    os.remove("build/libhokka_v8.a")
code, _ = run(["make", "v8-lib"], "judges-batch127-v8lib.log", timeout=1800)
if code != 0: fails.append("v8lib")

code, out = run(["make", "multidoc-test"], "judges-batch127-multidoc.log", timeout=1800)
print(f"multidoc legs={out.count('RESULT PASS')} FAILlines={out.count('FAIL ')}", flush=True)
if code != 0 or "totalnatb" not in open(f"{RAW}/judges-batch127-multidoc.log").read() and code != 0:
    fails.append("multidoc")

code, out = run(["make", "page-click-test"], "judges-batch127-pageclick.log", timeout=900)
if code != 0: fails.append("pageclick")

code, _ = run(["make", "cli"], "judges-batch127-cli.log", timeout=900)
if code != 0: fails.append("cli")

code, out = run(["python3", "judges/wpt_runner.py", "--hokka-only", "--suite", "url",
                 "--out", f"{RAW}/judges-batch127-wpt.json"],
                "judges-batch127-wpt.log", timeout=1200)
try:
    d = json.load(open(f"{RAW}/judges-batch127-wpt.json"))
    print("WPT:", json.dumps(d)[:1200], flush=True)
except Exception as e:
    print("WPT json read fail", e, flush=True); fails.append("wpt-json")

print(f"PHASE2 done fails={fails}", flush=True)
sys.exit(0 if not fails else 1)
