import subprocess, sys, pathlib
libs = subprocess.run(["pkg-config", "--libs", "harfbuzz", "freetype2", "libpng", "libjpeg"], capture_output=True, text=True).stdout.split()
cmd = ["cc", "-O2", "-Wall", "-Wextra", "-Ibuild", "-Ihost", "-Icore", "docs/evidence/issue-206/raw/probe-batch158.c", "build/libhokka_core.a"] + libs + ["-lm", "-o", "build/probe158_bin"]
r = subprocess.run(cmd, capture_output=True, text=True)
print(r.stdout[-1000:]); print(r.stderr[-3000:]); print("link exit", r.returncode)
if r.returncode: sys.exit(r.returncode)
r = subprocess.run(["./build/probe158_bin", "fixtures/welcome.html"], capture_output=True, text=True)
print(r.stdout); print(r.stderr); print("run exit", r.returncode)
pathlib.Path("docs/evidence/issue-206/raw/probe-batch158.log").write_text(r.stdout + r.stderr)
