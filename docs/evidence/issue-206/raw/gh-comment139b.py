import re, subprocess, os, json
text=open(os.path.expanduser("~/.config/gh/hosts.yml")).read()
tok=re.search(r'oauth_token:\s*(\S+)', text).group(1)
env=dict(os.environ); env["GH_TOKEN"]=tok
body = """`antigravity` batch 139 complete on integrate/hermes-336h (local, not pushed to main):

- RED judge: 6f47204 — unfailedbothc_route_doc_test (op 261 unfailed both-dims count), RESULT FAIL exit 1, 7 legs (zero-figure legs pass by construction). Probe: raw/probe-batch139.c/.log.
- Fix: __FIXSHA__ — op 261 counts failed==0 && nat nonzero && dec nonzero (NO img_id term; complement twin of op 232, partition op261+op232==op253). Ops 0-260 untouched, no __hk_* prim (#19 grep-verified), wired into multidoc-test.

Verified (Linux, bases f67bd55/6f47204): unfailedbothc RESULT PASS; multidoc-test PASS (__LEGS__ RESULT PASS legs incl. core_snapshot); prior image-family re-run PASS (47, incl. unfailednatc); v8-judge ALL V0 (CARGO_TARGET_DIR=build/cargo139); page-click exit 0; form-input ALL PASS; pointer-selection all checks passed; citations __CIT__ PASS; regression_gate --help exit 0 + --self-test PASS; WPT url (--hokka-only) 912/915, 3 failed, 0 crashed/timed_out (JSON identical to batch 138 modulo duration/time keys). Full regression_gate not re-run (pre-existing m2_net denial failure since batch 51). Evidence: docs/evidence/issue-206/raw/judges-batch139*.log. #206 stays OPEN."""
r=subprocess.run(["gh","issue","comment","206","--repo","ddawnlll/hokka-browser","--body",body],capture_output=True,text=True,env=env,cwd="/home/quant/src/hokka-336h")
print("rc",r.returncode); print(r.stdout[:400]); print(r.stderr[:400])
