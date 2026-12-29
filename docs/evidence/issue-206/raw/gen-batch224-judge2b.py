#!/usr/bin/env python3
"""Batch224 judge stage 2b: fix leftovers missed by stage2 generic subs."""
import pathlib
ROOT = pathlib.Path.cwd()
p = ROOT / "judges/multidoc/bgidnatb_route_doc_test.c"
s = p.read_text()
fixes = [
 ('"op 345 identical from chrome selection (fresh figures)"',
  '"op 346 identical from chrome selection (fresh figures)"'),
 ('"op 345 identical from page selection (selection-independent)"',
  '"op 346 identical from page selection (selection-independent)"'),
 ("    // 6. Pinning restamps: bg adopted img77 (op 345 climbs to 1 -",
  "    // 6. Pinning restamps: bg adopted img77 (op 346 climbs to 36 -"),
 ("    //    (op 345 chrome 1 - the failed bg record with img_id counts here;",
  "    //    (op 346 chrome 72 - the failed bg record with img_id weighs here;"),
 ("    //    op 332 weighs 8 beside it), then bg adopted (op 345 holds at 1).",
  "    //    op 332 weighs 8 beside it), then bg adopted (op 346 holds at 72)."),
 ("    //    (op 345 page 0 / chrome 1).",
  "    //    (op 346 page 0 / chrome 72)."),
 ("    //    fresh (op 345 page 0 -> 0 -> 0; chrome 1).",
  "    //    fresh (op 346 page 0 -> 0 -> 0; chrome 72)."),
 ("    // 11. Pure-read control (op 345 reads move nothing).",
  "    // 11. Pure-read control (op 346 reads move nothing)."),
 ("op 346 <= op 288 still", "op 346 <= op 289 still"),
]
for a, b in fixes:
    assert a in s, "MISSING: " + a[:110]
    s = s.replace(a, b, 1)
p.write_text(s)
# bare scan refs (bg_id_nogate_scan -> _nat_) + fixture 223->224 tokens
s = s.replace("bg_id_nogate_scan(", "bg_id_nogate_nat_scan(")
s = s.replace("own_id_nogate_scan(", "own_id_nogate_nat_scan(")
for a, b in [("page223.png", "page224.png"), ("page2-223.png", "page2-224.png"), ("chrome223.png", "chrome224.png")]:
    assert a in s, a
    s = s.replace(a, b)
p.write_text(s)
a = "chrome 1 still; closed-document op 118"
assert a in s
s = s.replace(a, "chrome 72 still; closed-document op 118")
p.write_text(s)
print("stage2b scan/fixture fix done")
