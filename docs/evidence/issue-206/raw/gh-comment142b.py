#!/usr/bin/env python3
"""Batch-142 completion comment for #206 (run after fix commit e024588)."""
import os, subprocess, pathlib, re
token = pathlib.Path.home().joinpath(".config/gh/hosts.yml").read_text()
m = re.search(r"oauth_token:\s*(\S+)", token)
env = dict(os.environ); env["GH_TOKEN"] = m.group(1) if m else ""
body = """`antigravity` batch 142 complete on integrate/hermes-336h (local, not pushed to main):

- RED judge: 5738962 — unfaileddecnatb_route_doc_test (op 264 unfailed decoded-gated natural bytes), RESULT FAIL exit 1, 7 legs (zero-figure legs pass by construction). Probe: raw/probe-batch142.c/.log.
- Fix: e024588 — op 264 sums nat_w*nat_h*4 over failed==0 && dec nonzero (NO img_id term, NO nat terms; complement twin of op 235, partition op264+op235 vs op247 with pinned img_id-0 separation 800+36==836 vs 800). Ops 0-263 untouched, no __hk_* prim (#19 grep-verified), wired into multidoc-test.

Verified (Linux, base 5738962): unfaileddecnatb RESULT PASS; multidoc-test PASS (128 RESULT PASS legs incl. core_snapshot); prior image-family re-run PASS (49, incl. unfailedbothdb); v8-judge ALL V0 (CARGO_TARGET_DIR=build/cargo142); page-click exit 0; form-input ALL PASS; pointer-selection all checks passed; citations 2111 PASS; regression_gate --help exit 0 + --self-test PASS; WPT url (--hokka-only) 912/915, 3 failed, 0 crashed/timed_out (JSON identical to batch 141 modulo duration/time keys). Full regression_gate not re-run (pre-existing m2_net denial failure since batch 51). Evidence: docs/evidence/issue-206/raw/judges-batch142*.log. #206 stays OPEN."""
r = subprocess.run(["gh","issue","comment","206","--body",body], capture_output=True, text=True, env=env)
print(r.stdout); print(r.stderr); print("exit", r.returncode)
