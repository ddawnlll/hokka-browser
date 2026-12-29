#!/usr/bin/env python3
"""Batch194 rest of verification: multidoc, v8, page-click, form-input,
pointer, citations, regression_gate, WPT url. Logs to judges-batch194-*.log."""
import pathlib, subprocess, sys
ROOT = pathlib.Path.cwd()
RAW = ROOT / "docs/evidence/issue-206/raw"
def run(name, cmd, timeout=1500):
    print(f"== {name}: {' '.join(cmd)}", flush=True)
    r = subprocess.run(cmd, cwd=ROOT, capture_output=True, text=True, timeout=timeout)
    log = (r.stdout or "") + (r.stderr or "")
    (RAW / f"judges-batch194-{name}.log").write_text(log)
    tail = "\n".join(log.strip().splitlines()[-3:]) if log.strip() else "(empty)"
    print(f"   exit={r.returncode} :: {tail}", flush=True)
    return r.returncode
fails = []
steps = [
    ("multidoc", ["make", "multidoc-test"]),
    ("v8-judge", ["make", "v8-judge"]),
    ("page-click-test", ["make", "page-click-test"]),
    ("form-input-test", ["make", "form-input-test"]),
    ("pointer-selection-test", ["make", "pointer-selection-test"]),
    ("citations", ["make", "citations"]),
    ("rg-help", ["python3", "judges/regression_gate.py", "--help"]),
    ("rg-selftest", ["python3", "judges/regression_gate.py", "--self-test"]),
    ("wpt", ["python3", "judges/wpt_runner.py", "--hokka-only", "--suite", "url",
             "--out", "docs/evidence/issue-206/raw/judges-batch194-wpt.json"]),
]
for name, cmd in steps:
    rc = run(name, cmd)
    if rc != 0:
        fails.append(name)
print("REST FAILS:", fails or "none", flush=True)
sys.exit(1 if fails else 0)
