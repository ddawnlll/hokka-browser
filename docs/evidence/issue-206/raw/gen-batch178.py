#!/usr/bin/env python3
"""Generate bgnatc judge (batch 178) from bgdecc judge (batch 172) by gate-swap.

Op 300 = background natural-gated COUNT: count twin of op 288 on the nat gate,
exactly as op 294 twins op 288 on the dec gate. Partitions op 252 with the
owned natural-gated scan -- mirroring batch 175 (owndec cnt 297 + bgdec cnt
294 == total-dec-gated count 251).
Values probe-verified in probe-batch178.c/.log (bgnatC + ownnatC == op252 on
every stamp: 0+0 fresh, 1+2==3 bg stamp, 0+2==2 at bg nat_w0/nat_h0,
1+1==2 chrome; holds through bg dec_w0/dec_h0, owned dec_w0/dec_h0/nat_w0).
Run once; kept in raw as the generation record. Output is committed and
hand-checked before the RED commit.
"""
import pathlib

src = pathlib.Path("judges/multidoc/bgdecc_route_doc_test.c").read_text()
s = src

def rep(old, new):
    global s
    assert old in s, "MISSING: " + old[:90]
    s = s.replace(old, new)

out = pathlib.Path("judges/multidoc/bgnatc_route_doc_test.c")
body = s

# stage1 header/WHAT/defines/fixtures/scans -- replaced wholesale below via write
out.write_text(body)
print("stage1 copied bgdecc ->", out)
