#!/usr/bin/env python3
"""Batch-144 assignment comment for #206."""
import os, subprocess, pathlib, re
token = pathlib.Path.home().joinpath(".config/gh/hosts.yml").read_text()
m = re.search(r"oauth_token:\s*(\S+)", token)
env = dict(os.environ); env["GH_TOKEN"] = m.group(1) if m else ""
body = "`antigravity` assigned — batch 144 (#206): unfailed natural-gated decoded bytes (op 266) resolve in named document, complement twin of op 237, continuing batch 134-143 image-ledger family on integrate/hermes-336h."
r = subprocess.run(["gh","issue","comment","206","--body",body], capture_output=True, text=True, env=env)
print(r.stdout); print(r.stderr); print("exit", r.returncode)
