#!/usr/bin/env python3
"""Batch149 completion comment + evidence commit script (pattern of batch148)."""
import os, subprocess, pathlib, re
token = pathlib.Path.home().joinpath(".config/gh/hosts.yml").read_text()
m = re.search(r"oauth_token:\s*(\S+)", token)
env = dict(os.environ); env["GH_TOKEN"] = m.group(1) if m else ""
body = ("batch 149 (#206) complete on `integrate/hermes-336h` (not pushed to main): "
        "RED 79c5b6f + fix 22c3415 — op 271 unfailed img_id+decoded-gated count "
        "(failed==0 && img_id!=0 && dec_w!=0 && dec_h!=0), complement twin of op223; "
        "partition op271+op223==op246 holds on every stamp (no img_id-0/nat-zero denial; dec-zero falls both counts). "
        "Verified: unfailediddec PASS; multidoc-test 135 RESULT PASS legs; "
        "family 56 PASS; v8 ALL V0; page-click/form-input/pointer PASS; "
        "citations 2160; regression_gate --help/--self-test PASS; "
        "WPT url 912/915 (identical to batch148 modulo duration). "
        "Evidence: docs/evidence/issue-206/raw/judges-batch149*.log + README batch 149. #206 stays OPEN.")
r = subprocess.run(["gh","issue","comment","206","--body",body], capture_output=True, text=True, env=env)
print(r.stdout); print(r.stderr); print("exit", r.returncode)
