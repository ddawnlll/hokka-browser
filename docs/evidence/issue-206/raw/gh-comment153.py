#!/usr/bin/env python3
"""Batch153 completion comment script (pattern of batch152)."""
import os, subprocess, pathlib, re, sys
token = pathlib.Path.home().joinpath(".config/gh/hosts.yml").read_text()
m = re.search(r"oauth_token:\s*(\S+)", token)
env = dict(os.environ); env["GH_TOKEN"] = m.group(1) if m else ""
body_file = pathlib.Path(sys.argv[1]) if len(sys.argv) > 1 else None
body = body_file.read_text() if body_file else ""
r = subprocess.run(["gh","issue","comment","206","--body",body], capture_output=True, text=True, env=env, cwd="/home/quant/src/hokka-336h")
print(r.stdout); print(r.stderr); print("exit", r.returncode)
