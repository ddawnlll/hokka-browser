#!/usr/bin/env python3
"""Batch-126 verification phase 2: regression_gate help/selftest, citations,
multidoc, wpt url subset, prior image family. Saves evidence logs."""
import os, subprocess, sys, json

RAW = "docs/evidence/issue-206/raw"
fails = []

def run(argv, logname, env_extra=None, timeout=1200):
    env = dict(os.environ)
    if env_extra: env.update(env_extra)
    print(f"RUN {logname}: {' '.join(argv[:5])}...", flush=True)
    try:
        r = subprocess.run(argv, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, timeout=timeout, env=env)
        out, code = r.stdout, r.returncode
    except subprocess.TimeoutExpired as e:
        out = (e.stdout or b"").decode() if isinstance(e.stdout, bytes) else (e.stdout or "")
        out += "\nTIMEOUT\n"; code = 124
    with open(f"{RAW}/{logname}", "w") as f: f.write(out)
    tail = out.strip().splitlines()[-1] if out.strip() else "(empty)"
    print(f"  exit={code} tail={tail[:160]}", flush=True)
    return code, out

code, _ = run(["python3", "judges/regression_gate.py", "--help"], "judges-batch126-rg-help.log", timeout=120)
if code != 0: fails.append("rg-help")
code, out = run(["python3", "judges/regression_gate.py", "--self-test"], "judges-batch126-rg-selftest.log", timeout=600)
if code != 0 or "PASS" not in out: fails.append("rg-selftest")
code, out = run(["make", "citations"], "judges-batch126-citations.log", timeout=600)
if code != 0 or "passed" not in out: fails.append("citations")

# WPT url subset
code, out = run(["python3", "judges/wpt_runner.py", "--hokka-only", "--suite", "url",
                 "--out", f"{RAW}/judges-batch126-wpt.json"],
                "judges-batch126-wpt.log", timeout=1200)
print(out[-2000:], flush=True)
try:
    d = json.load(open(f"{RAW}/judges-batch126-wpt.json"))
    print("WPT keys:", list(d.keys())[:10], flush=True)
    print(json.dumps(d, indent=1)[:3000], flush=True)
except Exception as e:
    print("WPT json read fail", e, flush=True); fails.append("wpt-json")

print(f"PHASE2 done fails={fails}", flush=True)
sys.exit(0 if not fails else 1)
