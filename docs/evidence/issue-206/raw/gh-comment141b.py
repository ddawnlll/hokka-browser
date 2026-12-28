#!/usr/bin/env python3
"""Batch-141 completion comment for #206 (run after fix commit 3cf3983)."""
import os, subprocess, pathlib
token = pathlib.Path.home().joinpath(".config/gh/hosts.yml").read_text()
import re
m = re.search(r"oauth_token:\s*(\S+)", token)
env = dict(os.environ); env["GH_TOKEN"] = m.group(1) if m else ""
body = """`antigravity` batch 141 complete on integrate/hermes-336h (local, not pushed to main):

- RED judge: 6f02155 — unfailedbothdb_route_doc_test (op 263 unfailed both-dims decoded bytes), RESULT FAIL exit 1, 7 legs (zero-figure legs pass by construction). Probe: raw/probe-batch141.c/.log.
- Fix: 3cf3983 — op 263 sums dec_w*dec_h*4 over failed==0 && nat nonzero && dec nonzero (NO img_id term; complement twin of op 234, partition op263+op234==op255). Ops 0-262 untouched, no __hk_* prim (#19 grep-verified), wired into multidoc-test.

Verified (Linux, base 6f02155): unfailedbothdb RESULT PASS; multidoc-test PASS (127 RESULT PASS legs incl. core_snapshot); prior image-family re-run PASS (48, incl. unfailedbothnb); v8-judge ALL V0 (CARGO_TARGET_DIR=build/cargo141); page-click exit 0; form-input ALL PASS; pointer-selection all checks passed; citations 2104 PASS; regression_gate --help exit 0 + --self-test PASS; WPT url (--hokka-only) 912/915, 3 failed, 0 crashed/timed_out (JSON identical to batch 140 modulo duration/time keys). Full regression_gate not re-run (pre-existing m2_net denial failure since batch 51). Evidence: docs/evidence/issue-206/raw/judges-batch141*.log. #206 stays OPEN."""
r = subprocess.run(["gh","issue","comment","206","--body",body], capture_output=True, text=True, env=env)
print(r.stdout); print(r.stderr); print("exit", r.returncode)
