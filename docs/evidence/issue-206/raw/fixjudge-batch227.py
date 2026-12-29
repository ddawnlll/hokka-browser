#!/usr/bin/env python3
"""Fix judge227: companion define rename (348 must stay FAILED_BG_ID_COUNT),
parent count legs already remapped to 346 nat — verify partition texts say
36==36+0 / 72==72+0, and target page==36 count is exactly the 3 failed stamps."""
import pathlib
p = pathlib.Path("judges/multidoc/fbgidnatb_route_doc_test.c")
s = p.read_text()
old = "// Batch-226 failed background img_id-gated count (count companion).\n#define DOC_IMAGE_FAILED_BG_ID_NAT_BYTES 348u\n"
new = "// Batch-226 failed background img_id-gated count (count companion).\n#define DOC_IMAGE_FAILED_BG_ID_COUNT 348u\n"
assert s.count(old) == 1
s = s.replace(old, new)
fixes = [
 ("while op 345 counts 1, op 324 counts 1, op 314 falls to 0, op 326 weighs 24, op 330 holds at 0), partition 1==1+0",
  "while op 346 charges 36, op 325 charges 36, op 314 falls to 0, op 326 weighs 24, op 331 holds at 0), partition 36==36+0"),
 ("while op 345 counts 1, op 326 weighs 24, op 314 falls to 0, op 330 holds at 0), partition 1==1+0",
  "while op 346 charges 36, op 326 weighs 24, op 314 falls to 0, op 331 holds at 0), partition 36==36+0"),
 ("while op 345 chrome counts 1, op 324 counts 1, op 326 weighs 8, op 314 falls to 0), partition 1==1+0 chrome",
  "while op 346 chrome charges 72, op 325 chrome charges 72, op 326 weighs 8, op 331 falls to 0), partition 72==72+0 chrome"),
 ("op 345 identical from chrome selection (fresh figures)",
  "op 349 identical from chrome selection (fresh figures)"),
 ("op 345 identical from page selection (selection-independent)",
  "op 349 identical from page selection (selection-independent)"),
 ("    // 6. Pinning restamps: bg adopted img77 (op 348 holds at 0 -",
  "    // 6. Pinning restamps: bg adopted img77 (op 349 holds at 0 -"),
 ("    //    (op 345 chrome 1 - the failed bg record with img_id counts here;",
  "    //    (op 349 chrome 72 - the failed bg record with img_id charges here;"),
 ("    //    op 332 weighs 8 beside it), then bg adopted (op 345 holds at 1).",
  "    //    op 332 weighs 8 beside it), then bg adopted (op 349 falls to 0)."),
 ("    //    (op 348 page 0 / chrome 0).",
  "    //    (op 349 page 0 / chrome 0)."),
 ("    //    fresh (op 348 page 0 -> 0 -> 0; chrome 0).",
  "    //    fresh (op 349 page 0 -> 0 -> 0; chrome 0)."),
 ("    // 11. Pure-read control (op 348 reads move nothing).",
  "    // 11. Pure-read control (op 349 reads move nothing)."),
]
for a, b in fixes:
    if a in s:
        s = s.replace(a, b, 1)
    else:
        print("SKIP:", a[:90])
p.write_text(s)
print("defines 348/349:", "DOC_IMAGE_FAILED_BG_ID_COUNT 348u" in s, "DOC_IMAGE_FAILED_BG_ID_NAT_BYTES 349u" in s)
print("target page==36:", s.count("DOC_IMAGE_FAILED_BG_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36"))
print("target chrome==72:", s.count("DOC_IMAGE_FAILED_BG_ID_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 72"))
print("target ==1 leftovers:", s.count("DOC_IMAGE_FAILED_BG_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 1"),
      s.count("DOC_IMAGE_FAILED_BG_ID_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 1"))
print("nat scans:", s.count("failed_bg_id_nogate_nat_scan"), s.count("bg_id_nogate_nat_scan"))
