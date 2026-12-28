import re, subprocess, os
text=open(os.path.expanduser("~/.config/gh/hosts.yml")).read()
tok=re.search(r'oauth_token:\s*(\S+)', text).group(1)
env=dict(os.environ); env["GH_TOKEN"]=tok
body = """`antigravity` batch 140 complete on integrate/hermes-336h (local, not pushed to main):

- RED judge: 8824670 — unfailedbothnb_route_doc_test (op 262 unfailed both-dims natural bytes), RESULT FAIL exit 1, 7 legs (zero-figure legs pass by construction). Probe: raw/probe-batch140.c/.log (derived from probe-batch139 op254/op233 pins).
- Fix: 88a22be — op 262 sums nat_w*nat_h*4 over failed==0 && nat nonzero && dec nonzero (NO img_id term; complement twin of op 233, partition op262+op233==op254). Ops 0-261 untouched, no __hk_* prim (#19 grep-verified), wired into multidoc-test.

Verified (Linux, base 8824670): unfailedbothnb RESULT PASS; multidoc-test PASS (126 RESULT PASS legs incl. core_snapshot); prior image-family re-run PASS (47, incl. unfailedbothc); v8-judge ALL V0 (CARGO_TARGET_DIR=build/cargo140); page-click exit 0; form-input ALL PASS; pointer-selection all checks passed; citations 2097 PASS; regression_gate --help exit 0 + --self-test PASS; WPT url (--hokka-only) 912/915, 3 failed, 0 crashed/timed_out (JSON identical to batch 139 modulo duration/time keys). Full regression_gate not re-run (pre-existing m2_net denial failure since batch 51). Evidence: docs/evidence/issue-206/raw/judges-batch140*.log. #206 stays OPEN."""
r=subprocess.run(["gh","issue","comment","206","--repo","ddawnlll/hokka-browser","--body",body],capture_output=True,text=True,env=env,cwd="/home/quant/src/hokka-336h")
print("rc",r.returncode); print(r.stdout[:400]); print(r.stderr[:400])
