#!/usr/bin/env python3
"""Batch-121 verification phase 2: multidoc + v8 + click/form/pointer + citations + rg + WPT url."""
import os
import subprocess
import sys

RAW = "docs/evidence/issue-206/raw"
fails = []


def run(argv, logname, env_extra=None, timeout=900, shell=False):
    env = dict(os.environ)
    if env_extra:
        env.update(env_extra)
    print(f"RUN {logname}: {argv if shell else ' '.join(argv[:4])}...", flush=True)
    try:
        r = subprocess.run(argv, stdout=subprocess.PIPE,
                           stderr=subprocess.STDOUT, text=True,
                           timeout=timeout, env=env, shell=shell)
        out, code = r.stdout, r.returncode
    except subprocess.TimeoutExpired as e:
        out = e.stdout.decode() if isinstance(e.stdout, bytes) else (e.stdout or "")
        out += "\nTIMEOUT\n"
        code = 124
    with open(f"{RAW}/{logname}", "w") as f:
        f.write(out)
    tail = out.strip().splitlines()[-1] if out.strip() else "(empty)"
    print(f"  exit={code} tail={tail[:160]}", flush=True)
    return code, out


# regression_gate --help + --self-test (prompt-required selftest path)
code, out = run(["python3", "judges/regression_gate.py", "--help"],
                "judges-batch121-rg-help.log", timeout=120)
if code != 0:
    fails.append(f"rg-help({code})")
code, out = run(["python3", "judges/regression_gate.py", "--self-test"],
                "judges-batch121-rg-selftest.log", timeout=300)
if code != 0 or "PASS" not in out:
    fails.append(f"rg-selftest({code})")

# citations
code, out = run(["make", "citations"], "judges-batch121-citations.log", timeout=600)
if code != 0:
    fails.append(f"citations({code})")

# multidoc-test (full suite incl. new judge + core_snapshot)
code, out = run(["make", "multidoc-test"], "judges-batch121-multidoc.log", timeout=1500)
passes = out.count("RESULT PASS")
print(f"  multidoc RESULT PASS legs={passes}", flush=True)
if code != 0:
    fails.append(f"multidoc({code})")

# v8 judge with own CARGO_TARGET_DIR (prior batches: build/cargo110)
code, out = run("cd host/v8-host && cargo run --release",
                "judges-batch121-v8.log", shell=True,
                env_extra={"CARGO_TARGET_DIR": os.path.abspath("build/cargo110")},
                timeout=1200)
with open(f"{RAW}/judges-batch121-v8.log") as f:
    body = f.read()
with open(f"{RAW}/judges-batch121-v8.log", "w") as f:
    f.write("cd host/v8-host && cargo run --release\n" + body)
if code != 0 or "ALL V0 REAL-V8 JUDGES PASSED" not in out:
    fails.append("v8")

# page-click
code, _ = run(["make", "page-click-test"], "judges-batch121-pageclick.log", timeout=900)
if code != 0:
    fails.append("pageclick")
# form-input
code, out = run(["make", "form-input-test"], "judges-batch121-forminput.log", timeout=600)
if code != 0 or "ALL PASS" not in out:
    fails.append(f"forminput({code})")
# pointer-selection
code, _ = run(["make", "pointer-selection-test"], "judges-batch121-pointersel.log", timeout=600)
if code != 0:
    fails.append("pointersel")

# WPT url subset
code, out = run(["python3", "judges/wpt_runner.py", "--hokka-only",
                 "--suite", "url",
                 "--out", f"{RAW}/judges-batch121-wpt.json"],
                "judges-batch121-wpt.log", timeout=900)
print(f"  wpt exit={code}", flush=True)

print(f"PHASE2 done fails={fails}", flush=True)
with open("/tmp/batch121-phase2.txt", "w") as f:
    f.write(repr(fails))
sys.exit(0 if not fails else 1)
