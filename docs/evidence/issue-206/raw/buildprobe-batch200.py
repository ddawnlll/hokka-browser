#!/usr/bin/env python3
"""Batch200 probe builder/runner: builds probe-batch200.c against the
pre-fix core and records the log. Predicted op322 = natural bytes of
unfailed ownerless both-gated records; partitions op307 with op313
(failed bg) and op262 with op319 (unfailed owned)."""
import pathlib, subprocess, sys
ROOT = pathlib.Path.cwd()
RAW = ROOT / "docs/evidence/issue-206/raw"

def pc_libs(*pkgs):
    r = subprocess.run(["pkg-config", "--libs", *pkgs], capture_output=True, text=True)
    return r.stdout.split() if r.returncode == 0 else []
libs = pc_libs("harfbuzz", "freetype2") + pc_libs("libpng") + pc_libs("libjpeg")
cmd = ["cc", "-O2", "-Wall", "-Wextra", "-Ibuild", "-Ihost", "-Icore",
       "docs/evidence/issue-206/raw/probe-batch200.c", "build/libhokka_core.a"] + libs + ["-lm", "-o", "build/probe-batch200"]
print("CC:", " ".join(cmd), flush=True)
r = subprocess.run(cmd, cwd=ROOT, capture_output=True, text=True, timeout=300)
print(r.stdout); print(r.stderr, file=sys.stderr)
if r.returncode != 0:
    print("BUILD FAIL", r.returncode); sys.exit(r.returncode)
r = subprocess.run(["./build/probe-batch200", "fixtures/welcome.html"], cwd=ROOT, capture_output=True, text=True, timeout=300)
log = (r.stdout or "") + (r.stderr or "")
(RAW / "probe-batch200.log").write_text(log)
print(f"probe exit {r.returncode} MISMATCH={log.count('MISMATCH')}")
for line in log.splitlines():
    if "UBGBOTHNB" in line or line.startswith("after-") or "unknown" in line:
        print(line)
