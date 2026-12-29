#!/usr/bin/env python3
"""Batch189 driver: core + multidoc + prior family + citations/rg/v8/pageclick/form/pointer/wpt."""
import subprocess, pathlib, os
ROOT = pathlib.Path.cwd()
RAW = ROOT / "docs/evidence/issue-206/raw"
def run(name, cmd, timeout=1200, env_extra=None):
    log = RAW / f"judges-batch189-{name}.log"
    print(f"== {name}: {' '.join(cmd)}", flush=True)
    try:
        env = dict(os.environ)
        if env_extra: env.update(env_extra)
        r = subprocess.run(cmd, cwd=ROOT, capture_output=True, text=True, timeout=timeout, env=env)
        out = (r.stdout or "") + (r.stderr or "")
        log.write_text(out[-8000:] if name!="multidoc" else out)
        print(f"   exit={r.returncode} lines={len(out.splitlines())}", flush=True)
        if name=="multidoc":
            print("   PASSlegs=", out.count("RESULT PASS"), "FAILs=", out.count("RESULT FAIL"), flush=True)
        return r.returncode, out
    except subprocess.TimeoutExpired:
        print(f"   TIMEOUT {name}", flush=True)
        return 124, ""

run("core", ["make","core"], timeout=600)
rc1,_ = run("multidoc", ["make","multidoc-test"], timeout=1500)
fam = ["ownbothnb","ownbothc","bgbothdb","bgbothnb","bgbothc","ownnatdecb","ownnatb2","bgnatb","bgnatc","bgdecb","bgdecnat","bgdecdec","bgdecc","ownnatc","owndecdec","owndecnat","owndecc","owndecb","ownnatb","ownimgcnt","bgimgcnt","totaldecc","totaldecb","totaldecnatb","totalnatnatb"]
for f in fam:
    run(f, [f"./build/{f}_route_doc_test","fixtures/welcome.html"], timeout=120)
run("ownbothdb", ["./build/ownbothdb_route_doc_test","fixtures/welcome.html"], timeout=120)
run("citations", ["make","citations"], timeout=300)
run("rg-help", ["python3","judges/regression_gate.py","--help"], timeout=120)
run("rg-selftest", ["python3","judges/regression_gate.py","--self-test"], timeout=300)
run("v8", ["make","v8-judge"], timeout=1500, env_extra={"CARGO_TARGET_DIR": str(ROOT/"build/cargo-local")})
run("pageclick", ["make","page-click-test"], timeout=600)
run("forminput", ["make","form-input-test"], timeout=600)
run("pointersel", ["make","pointer-selection-test"], timeout=600)
rcw,outw = run("wpt", ["python3","judges/wpt_runner.py","--hokka-only","--suite","url"], timeout=1500)
(RAW/"judges-batch189-wpt.json").write_text(outw[-200000:])
print("DONE multidoc_rc=", rc1, "wpt_rc=", rcw, flush=True)
