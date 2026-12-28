#!/usr/bin/env python3
"""Batch-118 verification: run family judges + gates, save evidence logs."""
import os
import subprocess
import sys

RAW = "docs/evidence/issue-206/raw"
FAMILY = [
    "adodedb", "adonatb", "bothdec", "bothdecg", "bothimg", "bothnat",
    "decimg", "faildec", "failimg", "failnat", "fbdec", "fbothc",
    "fbothd", "fbothn", "fdecdec", "fdecid", "fdecnat", "fiddecdec",
    "fiddecnat", "fidnatdec", "fimgid", "fnatb", "fnatc", "fnatd", "fnatdec",
    "fnate", "fnatf",
]
# binary name mapping: log stem -> build/<stem>_route_doc_test
fails = []


def run(argv, logname, env_extra=None, timeout=600):
    env = dict(os.environ)
    if env_extra:
        env.update(env_extra)
    print(f"RUN {logname}: {' '.join(argv[:4])}...", flush=True)
    try:
        r = subprocess.run(argv, stdout=subprocess.PIPE,
                           stderr=subprocess.STDOUT, text=True,
                           timeout=timeout, env=env)
        out, code = r.stdout, r.returncode
    except subprocess.TimeoutExpired as e:
        out, code = (e.stdout or b"").decode() if isinstance(e.stdout, bytes) else (e.stdout or ""), 124
        out += "\nTIMEOUT\n"
    with open(f"{RAW}/{logname}", "w") as f:
        f.write(out)
    tail = out.strip().splitlines()[-1] if out.strip() else "(empty)"
    print(f"  exit={code} tail={tail[:120]}", flush=True)
    return code, out


# 1. Targeted new judge (already built; rebuild to be safe via make rule)
code, _ = run(["make", "build/fnatnatb_route_doc_test"],
              "judges-batch119-build-fnatnatb.log", timeout=900)
if code != 0:
    fails.append("build-fnatnatb")
code, out = run(["./build/fnatnatb_route_doc_test", "fixtures/welcome.html"],
                "judges-batch119-fnatnatb.log")
if code != 0 or "RESULT PASS" not in out:
    fails.append("fnatnatb")

# 2. Prior image-family judges (27 stems incl. fiddecdec/fiddecnat/fidnatdec)
for stem in FAMILY:
    target = f"build/{stem}_route_doc_test"
    code, _ = run(["make", target], f"judges-batch119-build-{stem}.log", timeout=900)
    if code != 0:
        fails.append(f"build-{stem}")
        continue
    code, out = run([f"./{target}", "fixtures/welcome.html"],
                    f"judges-batch119-{stem}.log")
    if code != 0 or "RESULT PASS" not in out:
        fails.append(stem)

print(f"FAMILY done fails={fails}", flush=True)

# 3. Citations
code, out = run(["python3", "scripts/check-citations.py"],
                "judges-batch119-citations.log", timeout=300)
# prepend command line like prior batches
try:
    with open(f"{RAW}/judges-batch119-citations.log") as f:
        body = f.read()
    with open(f"{RAW}/judges-batch119-citations.log", "w") as f:
        f.write("python3 scripts/check-citations.py\n" + body)
except OSError:
    pass
if code != 0:
    fails.append("citations")

# 4. regression_gate help + self-test
code, _ = run(["python3", "judges/regression_gate.py", "--help"],
              "judges-batch119-rg-help.log", timeout=120)
if code != 0:
    fails.append("rg-help")
code, _ = run(["python3", "judges/regression_gate.py", "--self-test"],
              "judges-batch119-rg-selftest.log", timeout=300)
if code != 0:
    fails.append("rg-selftest")

print(f"PHASE1 done fails={fails}", flush=True)
with open("/tmp/batch119-phase1.txt", "w") as f:
    f.write(repr(fails))
sys.exit(0 if not fails else 1)
