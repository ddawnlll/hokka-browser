#!/usr/bin/env python3
import pathlib
p = pathlib.Path("docs/evidence/issue-206/raw/probe-batch146.c")
s = p.read_text()
idx = s.index("#include <stdint.h>")
hdr = ("// probe-batch146.c -- unfailed-img_id-gated-natural-bytes discriminator (batch 146)\n"
"// (throwaway, preserved as evidence; not a judge).\n"
"// Question: with page+chrome loaded and stamps ONLY via routed hokka_image_op op 4\n"
"// (nat != dec on purpose) -- what do ops 225/244/268 answer?\n"
"// Predicted op268 = sum nat_w*nat_h*4 over records with failed == 0 && img_id != 0\n"
"// (NO nat/dec-nonzero terms -- complement twin of failed_id_natural_image_bytes\n"
"// op 225; partition op268+op225==op244 on EVERY stamp):\n"
"// fresh (268 0, 225 0, 244 0); idx0 adopted img7 nat20x10 dec5x8 (268 800, 225 0, 244 800);\n"
"// idx1 failed img9 nat5x5 dec3x7 (268 800, 225 100, 244 900);\n"
"// img0 failed nat9x1 dec2x3 (268 800, 225 0, 244 800 -- NO denial);\n"
"// nat0x5 failed img4 (268 800, 225 0, 244 800); nat5x0 failed img4 (268 800, 225 0, 244 800);\n"
"// dec0x9 failed img4 (268 800, 225 100, 244 900); dec3x0 failed img4 (268 800, 225 100, 244 900);\n"
"// idx0 restamped failed (268 0, 225 800, 244 900);\n"
"// chrome failed img11 nat4x4 dec2x6 (268 0, 225 64, 244 64);\n"
"// OOR no move; after page reset (0,0); after page reload (0,0) with op256 back to 2.\n"
"// Same stamps as probe-batch145 (titles/srcs renumbered 146/268); op225/244 columns added.\n")
p.write_text(hdr + s[idx:])
print("hdr fixed", p.read_text().startswith("// probe-batch146"))
# fix stale comment in gen script is fine; now compile/run
import subprocess, sys
libs = subprocess.run(["pkg-config","--libs","harfbuzz","freetype2","libpng","libjpeg"], capture_output=True, text=True).stdout.split()
cmd = ["cc","-O2","-Wall","-Wextra","-Ibuild","-Ihost","-Icore",
       "docs/evidence/issue-206/raw/probe-batch146.c","build/libhokka_core.a"]+libs+["-lm","-o","build/probe146_bin"]
r = subprocess.run(cmd, capture_output=True, text=True)
print(r.stdout[-1000:]); print(r.stderr[-3000:]); print("link exit", r.returncode)
if r.returncode: sys.exit(r.returncode)
r = subprocess.run(["./build/probe146_bin","fixtures/welcome.html"], capture_output=True, text=True)
print(r.stdout); print(r.stderr); print("run exit", r.returncode)
open("docs/evidence/issue-206/raw/probe-batch146.log","w").write(r.stdout + r.stderr)
