#!/usr/bin/env python3
"""Batch151 completion comment + evidence commit script (pattern of batch150)."""
import os, subprocess, pathlib, re
token = pathlib.Path.home().joinpath(".config/gh/hosts.yml").read_text()
m = re.search(r"oauth_token:\s*(\S+)", token)
env = dict(os.environ); env["GH_TOKEN"] = m.group(1) if m else ""
body = ("batch 151 (#206) complete on `integrate/hermes-336h` (not pushed to main): "
        "RED dd3dacf + fix dea8030 — op 273 unfailed img_id+decoded-gated decoded bytes "
        "(sum dec*4 over failed==0 && img_id!=0 && dec_w!=0 && dec_h!=0, NO nat terms), "
        "complement twin of op239; partition op273+op239==op248 holds on every stamp "
        "(160+0==160, 160+84==244, no img_id-0/nat-zero denial; dec-zero falls both sums). "
        "Verified: unfailediddecdecb PASS; multidoc-test 137 RESULT PASS legs; "
        "family 58 PASS; v8 ALL V0; page-click/form-input/pointer PASS; "
        "citations 2174; regression_gate --help/--self-test PASS; "
        "WPT url 912/915 (identical to batch150 modulo duration). "
        "Evidence: docs/evidence/issue-206/raw/judges-batch151*.log + README batch 151. #206 stays OPEN.")
r = subprocess.run(["gh","issue","comment","206","--body",body], capture_output=True, text=True, env=env, cwd="/home/quant/src/hokka-336h")
print(r.stdout); print(r.stderr); print("exit", r.returncode)
