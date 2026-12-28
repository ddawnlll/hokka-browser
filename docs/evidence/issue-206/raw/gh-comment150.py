#!/usr/bin/env python3
"""Batch150 completion comment + evidence commit script (pattern of batch149)."""
import os, subprocess, pathlib, re
token = pathlib.Path.home().joinpath(".config/gh/hosts.yml").read_text()
m = re.search(r"oauth_token:\s*(\S+)", token)
env = dict(os.environ); env["GH_TOKEN"] = m.group(1) if m else ""
body = ("batch 150 (#206) complete on `integrate/hermes-336h` (not pushed to main): "
        "RED 77d9aa3 + fix 123dc81 — op 272 unfailed img_id+decoded-gated natural bytes "
        "(sum nat*4 over failed==0 && img_id!=0 && dec_w!=0 && dec_h!=0, NO nat terms), "
        "complement twin of op238; partition op272+op238==op247 holds on every stamp "
        "(800+0==800, 800+100==900, no img_id-0/nat-zero denial; dec-zero falls both sums). "
        "Verified: unfailedidnatdecb PASS; multidoc-test 136 RESULT PASS legs; "
        "family 57 PASS; v8 ALL V0; page-click/form-input/pointer PASS; "
        "citations 2167; regression_gate --help/--self-test PASS; "
        "WPT url 912/915 (identical to batch149 modulo duration). "
        "Evidence: docs/evidence/issue-206/raw/judges-batch150*.log + README batch 150. #206 stays OPEN.")
r = subprocess.run(["gh","issue","comment","206","--body",body], capture_output=True, text=True, env=env)
print(r.stdout); print(r.stderr); print("exit", r.returncode)
