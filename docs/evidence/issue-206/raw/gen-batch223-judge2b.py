#!/usr/bin/env python3
"""Batch223 judge stage 2b: fix leftovers missed by stage2 generic subs."""
import pathlib
ROOT = pathlib.Path.cwd()
p = ROOT / "judges/multidoc/bgidcnt_route_doc_test.c"
s = p.read_text()
fixes = [
 ('"page idx1 owned failed restored4 nat5x5 dec3x7: op 345 page 2 still, op 253 pinned 3, partition 2==1+1"',
  '"page idx1 owned failed restored4 nat5x5 dec3x7: op 345 page 0 still, op 253 pinned 3, partition 0==0+0"'),
 ('"op 342 identical from chrome selection (fresh figures)"',
  '"op 345 identical from chrome selection (fresh figures)"'),
 ('"op 342 identical from page selection (selection-independent)"',
  '"op 345 identical from page selection (selection-independent)"'),
 ("    // 6. Pinning restamps: bg adopted img77 (op 342 holds at 2 -",
  "    // 6. Pinning restamps: bg adopted img77 (op 345 climbs to 1 -"),
 ("    //    (op 342 chrome 1 - the failed owned record with img_id weighs here;\n    //    op 332 weighs 8 beside it), then bg adopted (op 342 holds at 64).",
  "    //    (op 345 chrome 1 - the failed bg record with img_id counts here;\n    //    op 332 weighs 8 beside it), then bg adopted (op 345 holds at 1)."),
 ("    //    (op 342 page 2 / chrome 48).",
  "    //    (op 345 page 0 / chrome 1)."),
 ("    //    fresh (op 342 page 0 -> 0 -> 0; chrome 1).",
  "    //    fresh (op 345 page 0 -> 0 -> 0; chrome 1)."),
 ("    // 11. Pure-read control (op 342 reads move nothing).",
  "    // 11. Pure-read control (op 345 reads move nothing)."),
]
for a, b in fixes:
    assert a in s, "MISSING: " + a[:110]
    s = s.replace(a, b, 1)
p.write_text(s)
print("stage2b done")
