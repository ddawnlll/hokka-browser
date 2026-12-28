#!/usr/bin/env python3
"""Batch-143 completion comment for #206 (run after fix commit 58a1d72)."""
import os, subprocess, pathlib, re
token = pathlib.Path.home().joinpath(".config/gh/hosts.yml").read_text()
m = re.search(r"oauth_token:\s*(\S+)", token)
env = dict(os.environ); env["GH_TOKEN"] = m.group(1) if m else ""
body = """`antigravity` batch 143 complete on integrate/hermes-336h (local, not pushed to main):

- RED judge: d32d9b5 — unfaileddecdedb_route_doc_test (op 265 unfailed decoded-gated decoded bytes), RESULT FAIL exit 1, 7 legs (zero-figure legs pass by construction). Probe: raw/probe-batch143.c/.log.
- Fix: 58a1d72 — op 265 sums dec_w*dec_h*4 over failed==0 && dec nonzero (NO img_id term, NO nat terms; complement twin of op 236, partition op265+op236 vs op248 with pinned img_id-0 separation 160+24==184 vs 160). Ops 0-264 untouched, no __hk_* prim (#19 grep-verified), wired into multidoc-test.

Verified (Linux, base d32d9b5): unfaileddecdedb RESULT PASS; multidoc-test PASS (129 RESULT PASS legs incl. core_snapshot); prior image-family re-run PASS (50, incl. unfaileddecnatb); v8-judge ALL V0 (CARGO_TARGET_DIR=build/cargo143); page-click exit 0; form-input ALL PASS; pointer-selection all checks passed; citations 2118 PASS; regression_gate --help exit 0 + --self-test PASS; WPT url (--hokka-only) 912/915, 3 failed, 0 crashed/timed_out (JSON identical to batch 142 modulo duration/time keys). Full regression_gate not re-run (pre-existing m2_net denial failure since batch 51). Evidence: docs/evidence/issue-206/raw/judges-batch143*.log. #206 stays OPEN."""
r = subprocess.run(["gh","issue","comment","206","--body",body], capture_output=True, text=True, env=env)
print(r.stdout); print(r.stderr); print("exit", r.returncode)
