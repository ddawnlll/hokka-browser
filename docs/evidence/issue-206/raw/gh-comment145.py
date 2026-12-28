#!/usr/bin/env python3
"""Batch145 completion comment script (pattern of batch144)."""
import os, subprocess, pathlib, re
token = pathlib.Path.home().joinpath(".config/gh/hosts.yml").read_text()
m = re.search(r"oauth_token:\s*(\S+)", token)
env = dict(os.environ); env["GH_TOKEN"] = m.group(1) if m else ""
body = ("batch 145 (#206) complete on `integrate/hermes-336h` (not pushed to main): "
        "RED ee4273c + fix 1601dea — op 267 unfailed natural-gated natural bytes "
        "(failed==0 && nat nonzero, nat_w*nat_h*4), complement twin of op241; "
        "partition op267+op241==op249 holds on every stamp (no nat-zero denial). "
        "Verified: unfailednatnatb PASS; multidoc-test 131 RESULT PASS legs; "
        "family 52 PASS; v8 ALL V0; page-click/form-input/pointer PASS; "
        "citations 2132; regression_gate --help/--self-test PASS; "
        "WPT url 912/915 (identical to batch144 modulo duration). "
        "Evidence: docs/evidence/issue-206/raw/judges-batch145*.log + README batch 145. #206 stays OPEN.")
r = subprocess.run(["gh","issue","comment","206","--body",body], capture_output=True, text=True, env=env)
print(r.stdout); print(r.stderr); print("exit", r.returncode)
