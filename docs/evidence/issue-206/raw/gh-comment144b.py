#!/usr/bin/env python3
"""Batch-144 completion comment for #206 (run after fix commit 318a2ba)."""
import os, subprocess, pathlib, re
token = pathlib.Path.home().joinpath(".config/gh/hosts.yml").read_text()
m = re.search(r"oauth_token:\s*(\S+)", token)
env = dict(os.environ); env["GH_TOKEN"] = m.group(1) if m else ""
body = """`antigravity` batch 144 complete on integrate/hermes-336h (local, not pushed to main):

- RED judge: e508f28 — unfailednatdecb_route_doc_test (op 266 unfailed natural-gated decoded bytes), RESULT FAIL exit 1, 7 legs (zero-figure legs pass by construction). Probe: raw/probe-batch144.c/.log.
- Fix: 318a2ba — op 266 sums dec_w*dec_h*4 over failed==0 && nat nonzero (NO img_id term, NO dec terms; complement twin of op 237, partition op266+op237 vs op250 with pinned nat-zero denial 160+0==160 vs 250 at 244). Ops 0-265 untouched, no __hk_* prim (#19 grep-verified), wired into multidoc-test.

Verified (Linux, base e508f28): unfailednatdecb RESULT PASS; multidoc-test PASS (130 RESULT PASS legs incl. core_snapshot); prior image-family re-run PASS (51, incl. unfaileddecdedb); v8-judge ALL V0 (CARGO_TARGET_DIR=build/cargo144); page-click exit 0; form-input ALL PASS; pointer-selection all checks passed; citations 2125 PASS; regression_gate --help exit 0 + --self-test PASS; WPT url (--hokka-only) 912/915, 3 failed, 0 crashed/timed_out (JSON identical to batch 143 modulo duration/time keys). Full regression_gate not re-run (pre-existing m2_net denial failure since batch 51). Evidence: docs/evidence/issue-206/raw/judges-batch144*.log. #206 stays OPEN."""
r = subprocess.run(["gh","issue","comment","206","--body",body], capture_output=True, text=True, env=env)
print(r.stdout); print(r.stderr); print("exit", r.returncode)
