#!/usr/bin/env python3
"""Batch147 completion comment script (pattern of batch146)."""
import os, subprocess, pathlib, re
token = pathlib.Path.home().joinpath(".config/gh/hosts.yml").read_text()
m = re.search(r"oauth_token:\s*(\S+)", token)
env = dict(os.environ); env["GH_TOKEN"] = m.group(1) if m else ""
body = ("batch 147 (#206) complete on `integrate/hermes-336h` (not pushed to main): "
        "RED 41af195 + fix b178894 — op 269 unfailed img_id-gated decoded bytes "
        "(failed==0 && img_id!=0, dec_w*dec_h*4), complement twin of op224; "
        "partition op269+op224==op245 holds on every stamp (no img_id-0/nat-zero denial). "
        "Verified: unfailediddecb PASS; multidoc-test 133 RESULT PASS legs; "
        "family 54 PASS; v8 ALL V0; page-click/form-input/pointer PASS; "
        "citations 2146; regression_gate --help/--self-test PASS; "
        "WPT url 912/915 (identical to batch146 modulo duration). "
        "Evidence: docs/evidence/issue-206/raw/judges-batch147*.log + README batch 147. #206 stays OPEN.")
r = subprocess.run(["gh","issue","comment","206","--body",body], capture_output=True, text=True, env=env)
print(r.stdout); print(r.stderr); print("exit", r.returncode)
