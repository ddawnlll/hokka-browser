#!/usr/bin/env python3
"""Build+run probe-batch180 and save log."""
import subprocess, pathlib, sys
ROOT = pathlib.Path.cwd()
# Extract flags the way Makefile does, via make --no-print-directory -n for an existing target.
# Simpler: invoke make to print variables through a temp makefile including Makefile is messy;
# instead parse `make -n build/bgnatb_route_doc_test` dry-run? That target is up to date -> no output.
# Use pkg-config fallback identical to Makefile's Linux branch.
import shutil
def pc_libs(*pkgs):
    r = subprocess.run(["pkg-config","--libs",*pkgs], capture_output=True, text=True)
    return r.stdout.strip() if r.returncode==0 else ""
def pc_cflags(*pkgs):
    r = subprocess.run(["pkg-config","--cflags",*pkgs], capture_output=True, text=True)
    return r.stdout.strip() if r.returncode==0 else ""
shaper = pc_libs("harfbuzz","freetype2")
png = pc_libs("libpng")
jpeg = pc_libs("libjpeg")
libs = [x for x in (shaper, png, jpeg) if x]
cflags = ["-O2","-Wall","-Wextra","-Ibuild","-Ihost","-Icore"]
src = ROOT/"docs/evidence/issue-206/raw/probe-batch180.c"
out = ROOT/"build/probe-batch180"
cmd = ["cc"]+cflags+[str(src.relative_to(ROOT)), "build/libhokka_core.a"]+libs+["-lm","-o",str(out.relative_to(ROOT))]
print("CC:", " ".join(cmd), flush=True)
r = subprocess.run(cmd, cwd=ROOT, capture_output=True, text=True, timeout=300)
print(r.stdout); print(r.stderr, file=sys.stderr)
if r.returncode!=0:
    print("BUILD FAIL", r.returncode); sys.exit(r.returncode)
r = subprocess.run([str(out), "fixtures/welcome.html"], cwd=ROOT, capture_output=True, text=True, timeout=300)
log = (r.stdout or "")+(r.stderr or "")
(ROOT/"docs/evidence/issue-206/raw/probe-batch180.log").write_text(log)
print(log)
print("probe exit", r.returncode)
