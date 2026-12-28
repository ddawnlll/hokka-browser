#!/usr/bin/env python3
"""Batch148 completion comment script (pattern of batch147)."""
import os, subprocess, pathlib, re
token = pathlib.Path.home().joinpath(".config/gh/hosts.yml").read_text()
m = re.search(r"oauth_token:\s*(\S+)", token)
env = dict(os.environ); env["GH_TOKEN"] = m.group(1) if m else ""
body = ("batch 148 (#206) complete on `integrate/hermes-336h` (not pushed to main): "
        "RED 477d0fb + fix 77af12d — op 270 unfailed img_id-gated count "
        "(failed==0 && img_id!=0), complement twin of op222; "
        "partition op270+op222==op243 holds on every stamp (no img_id-0/nat-zero/dec-zero denial). "
        "Verified: unfailedidcnt PASS; multidoc-test 134 RESULT PASS legs; "
        "family 55 PASS; v8 ALL V0; page-click/form-input/pointer PASS; "
        "citations 2153; regression_gate --help/--self-test PASS; "
        "WPT url 912/915 (identical to batch147 modulo duration). "
        "Evidence: docs/evidence/issue-206/raw/judges-batch148*.log + README batch 148. #206 stays OPEN.")
r = subprocess.run(["gh","issue","comment","206","--body",body], capture_output=True, text=True, env=env)
print(r.stdout); print(r.stderr); print("exit", r.returncode)
