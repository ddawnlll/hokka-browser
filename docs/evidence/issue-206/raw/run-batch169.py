#!/usr/bin/env python3
"""Batch169 driver: multidoc + prior family + v8/pageclick/form/pointer/citations/rg/wpt."""
import subprocess, sys, os, json, pathlib
ROOT = pathlib.Path.cwd()
RAW = ROOT / "docs/evidence/issue-206/raw"
def run(name, cmd, timeout=1200):
    log = RAW / f"judges-batch169-{name}.log"
    print(f"== {name}: {' '.join(cmd)}", flush=True)
    try:
        r = subprocess.run(cmd, cwd=ROOT, capture_output=True, text=True, timeout=timeout)
        out = (r.stdout or "") + (r.stderr or "")
        log.write_text(out[-8000:] if name!="multidoc" else out)
        print(f"   exit={r.returncode} lines={len(out.splitlines())}", flush=True)
        if name=="multidoc":
            print("   PASSlegs=", out.count("RESULT PASS"), "FAILs=", out.count("RESULT FAIL"), flush=True)
        return r.returncode, out
    except subprocess.TimeoutExpired as e:
        print(f"   TIMEOUT {name}", flush=True)
        return 124, ""

rc1,_ = run("multidoc", ["make","multidoc-test"], timeout=1500)
# prior family sample: bg routes + total routes (fast targeted)
fam = ["bgimgcnt","bgnatb","bgdecb","totalimgcntb","totalnatb","totaldecb","unfailedc"]
for f in fam:
    run(f, [f"./build/{f}_route_doc_test","fixtures/welcome.html"], timeout=120)
run("citations", ["make","citations"], timeout=300)
run("rg-help", ["python3","judges/regression_gate.py","--help"], timeout=120)
run("rg-selftest", ["python3","judges/regression_gate.py","--self-test"], timeout=300)
run("v8", ["make","v8-judge"], timeout=1500)
run("pageclick", ["make","page-click-test"], timeout=600)
run("forminput", ["make","form-input-test"], timeout=600)
run("pointersel", ["make","pointer-selection-test"], timeout=600)
rcw,outw = run("wpt", ["python3","judges/wpt_runner.py","--hokka-only","--suite","url"], timeout=1500)
print("DONE multidoc_rc=", rc1, "wpt_rc=", rcw, flush=True)
