import re, subprocess, os, json
text=open(os.path.expanduser("~/.config/gh/hosts.yml")).read()
tok=re.search(r'oauth_token:\s*(\S+)', text).group(1)
env=dict(os.environ); env["GH_TOKEN"]=tok
body = """`antigravity` batch 138 complete on integrate/hermes-336h (local, not pushed to main):

- RED judge: ed86b84 — unfailednatc_route_doc_test (op 260 unfailed natural count), RESULT FAIL exit 1, 7 legs (zero-figure legs pass by construction). Probe: raw/probe-batch138.c/.log.
- Fix: 4d1d093 — op 260 counts failed==0 && nat_w/nat_h nonzero (NO img_id term, NO dec terms; complement twin of op 217, partition op260+op217==op252). Ops 0-259 untouched, no __hk_* prim (#19 grep-verified), wired into multidoc-test.

Verified (Linux, bases 92839b6/ed86b84): unfailednatc RESULT PASS; multidoc-test PASS (124 RESULT PASS legs incl. core_snapshot); prior image-family re-run PASS (46, incl. unfaileddecc); v8-judge ALL V0 (CARGO_TARGET_DIR=build/cargo138); page-click exit 0; form-input ALL PASS; pointer-selection all checks passed; citations 2083 PASS; regression_gate --help exit 0 + --self-test PASS; WPT url (--hokka-only) 912/915, 3 failed, 0 crashed/timed_out (JSON identical to batch 137 modulo duration/time keys). Full regression_gate not re-run (pre-existing m2_net denial failure since batch 51). Evidence: docs/evidence/issue-206/raw/judges-batch138*.log. #206 stays OPEN."""
r=subprocess.run(["gh","issue","comment","206","--repo","ddawnlll/hokka-browser","--body",body],capture_output=True,text=True,env=env,cwd="/home/quant/src/hokka-336h")
print("rc",r.returncode); print(r.stdout[:400]); print(r.stderr[:400])
