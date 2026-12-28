#!/usr/bin/env python3
"""Batch146 completion comment script (pattern of batch145)."""
import os, subprocess, pathlib, re
token = pathlib.Path.home().joinpath(".config/gh/hosts.yml").read_text()
m = re.search(r"oauth_token:\s*(\S+)", token)
env = dict(os.environ); env["GH_TOKEN"] = m.group(1) if m else ""
body = ("batch 146 (#206) complete on `integrate/hermes-336h` (not pushed to main): "
        "RED 066b6cf + fix 64cd489 — op 268 unfailed img_id-gated natural bytes "
        "(failed==0 && img_id!=0, nat_w*nat_h*4), complement twin of op225; "
        "partition op268+op225==op244 holds on every stamp (no img_id-0 denial). "
        "Verified: unfailedidnatb PASS; multidoc-test 132 RESULT PASS legs; "
        "family 53 PASS; v8 ALL V0; page-click/form-input/pointer PASS; "
        "citations 2139; regression_gate --help/--self-test PASS; "
        "WPT url 912/915 (identical to batch145 modulo duration). "
        "Evidence: docs/evidence/issue-206/raw/judges-batch146*.log + README batch 146. #206 stays OPEN.")
r = subprocess.run(["gh","issue","comment","206","--body",body], capture_output=True, text=True, env=env)
print(r.stdout); print(r.stderr); print("exit", r.returncode)
