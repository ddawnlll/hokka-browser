#!/usr/bin/env python3
"""Compile+run probe-batch147.c against the current (pre-fix) core and
save the log. op269 is expected to answer 0 pre-fix (fallthrough);
op224/op245 pins carry the predicted op269 figures via the partition.
"""
import subprocess, sys

libs = subprocess.run(["pkg-config", "--libs", "harfbuzz", "freetype2", "libpng", "libjpeg"],
                      capture_output=True, text=True).stdout.split()
cmd = ["cc", "-O2", "-Wall", "-Wextra", "-Ibuild", "-Ihost", "-Icore",
       "docs/evidence/issue-206/raw/probe-batch147.c", "build/libhokka_core.a"] + libs + ["-lm", "-o", "build/probe147_bin"]
r = subprocess.run(cmd, capture_output=True, text=True)
print(r.stdout[-1000:]); print(r.stderr[-3000:]); print("link exit", r.returncode)
if r.returncode:
    sys.exit(r.returncode)
r = subprocess.run(["./build/probe147_bin", "fixtures/welcome.html"], capture_output=True, text=True)
print(r.stdout); print(r.stderr); print("run exit", r.returncode)
open("docs/evidence/issue-206/raw/probe-batch147.log", "w").write(r.stdout + r.stderr)
