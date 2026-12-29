#!/usr/bin/env python3
"""Batch222 judge stage 2b: fix leftover strings (dec/nat zero + img0 + chrome-adopted comment)."""
import pathlib
ROOT = pathlib.Path.cwd()
p = ROOT / "judges/multidoc/owniddecb_route_doc_test.c"
s = p.read_text()
fixes = [
 ('"page idx0 owned img7 nat20x10 dec0x8: op 344 page 244 (no dims gate here - the dec-zero stamp charges nothing; op 335 holds at 84 beside it), partition 244==160+84"',
  '"page idx0 owned img7 nat20x10 dec0x8: op 344 page 84 (dec_w zero charges a zero term here - the charge rides the product; op 335 holds at 84 beside it), partition 84==0+84"'),
 ('"page idx1 owned failed img9 nat0x5 dec3x7: op 344 page 160 (nat_w zero charges a zero term here)"',
  '"page idx1 owned failed img9 nat0x5 dec3x7: op 344 page 244 (nat_w zero moves nothing here - no nat dims term)"'),
 ('"page idx1 owned failed img9 nat5x0 dec3x7: op 344 page 160 (nat_h zero charges a zero term here; op 344 <= op 293/op 245 still)"',
  '"page idx1 owned failed img9 nat5x0 dec3x7: op 344 page 244 (nat_h zero moves nothing here; op 344 <= op 293/op 245 still)"'),
]
for a,b in fixes:
    assert a in s, "MISSING: "+a[:110]
    s = s.replace(a,b,1)
# img0 string: inspect actual
import re
m = re.search(r'"page idx0 owned failed img0[^"]*"', s)
print("IMG0:", m.group(0) if m else None)
if m:
    old = m.group(0)
    new = '"page idx0 owned failed img0 nat20x10 dec5x8: op 344 page 84 (img_id gate drops rec0 here while op 293 still weighs 244 and op 317 still weighs 244; op 229 weighs 84), partition 84==0+84"'
    s = s.replace(old, new, 1)
m2 = re.search(r'"chrome idx0 failed[^"]*"', s)
print("CHROME:", m2.group(0)[:300] if m2 else None)
if m2 and "natural bytes" in m2.group(0):
    s = s.replace(m2.group(0), m2.group(0).replace("by natural bytes", "by decoded bytes").replace("op 344 chrome 64", "op 344 chrome 48"), 1)
# chrome adopted comment/string check
for pat in ["still counts here", "still weighs here"]:
    print(pat, s.count(pat))
m3 = re.search(r'"chrome idx1 bg adopted[^"]*"', s)
print("CHROMEADOPT:", m3.group(0)[:400] if m3 else None)
# idx1 decw0 string in sec6 (line ~733) already correct; verify idx0-failed-img7 string
m4 = re.search(r'"page idx0 owned failed img7[^"]*"', s)
print("IMG7:", m4.group(0)[:400] if m4 else None)
p.write_text(s)
print("stage2b done")
