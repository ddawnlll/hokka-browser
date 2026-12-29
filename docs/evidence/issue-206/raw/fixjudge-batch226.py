#!/usr/bin/env python3
"""Fix scan legs + stale texts in fbgidcnt judge (batch226).
Rule: op345 == unfailed scan + failed scan; op348 == failed scan.
Transposed body duplicated the op345 partition leg under op348 and checked
op348 == plain scan. Replace the duplicated second leg with op348 == failed
scan, and the plain-scan legs with (op345 == plain scan && op348 == failed scan).
Also fix remaining tautology in sec9 owned leg and stale comments."""
import pathlib, re
p = pathlib.Path("judges/multidoc/fbgidcnt_route_doc_test.c")
s = p.read_text()

# 1) duplicated partition leg: second occurrence pattern
pat = ("                hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_COUNT, DOC_PAGE, 0, 0, 0) ==\n"
       "                  unfailed_bg_id_nogate_scan(DOC_PAGE) + failed_bg_id_nogate_scan(DOC_PAGE)")
rep = ("                hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_COUNT, DOC_PAGE, 0, 0, 0) ==\n"
       "                  failed_bg_id_nogate_scan(DOC_PAGE)")
n = s.count(pat)
s = s.replace(pat, rep)
print("dup partition legs fixed:", n)

patc = ("                hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_COUNT, DOC_CHROME, 0, 0, 0) ==\n"
        "                  unfailed_bg_id_nogate_scan(DOC_CHROME) + failed_bg_id_nogate_scan(DOC_CHROME)")
repc = ("                hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_COUNT, DOC_CHROME, 0, 0, 0) ==\n"
        "                  failed_bg_id_nogate_scan(DOC_CHROME)")
nc = s.count(patc)
s = s.replace(patc, repc)
print("dup chrome legs fixed:", nc)

# 2) sec9 tautology
old = """              hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_COUNT, DOC_PAGE, 0, 0, 0) ==
                  unfailed_bg_id_nogate_scan(DOC_PAGE) + hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_COUNT, DOC_PAGE, 0, 0, 0) - unfailed_bg_id_nogate_scan(DOC_PAGE),"""
new = """              hokka_doc_state_op(DOC_IMAGE_BG_ID_COUNT, DOC_PAGE, 0, 0, 0) ==
                  unfailed_bg_id_nogate_scan(DOC_PAGE) + failed_bg_id_nogate_scan(DOC_PAGE),"""
assert old in s
s = s.replace(old, new)
print("sec9 tautology fixed")

# 3) chrome adopted leg: op348 == bg_id_nogate_scan(CHROME) (plain) -> failed scan
old3 = """              hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_COUNT, DOC_CHROME, 0, 0, 0) ==
                  bg_id_nogate_scan(DOC_CHROME),"""
new3 = """              hokka_doc_state_op(DOC_IMAGE_BG_ID_COUNT, DOC_CHROME, 0, 0, 0) ==
                  bg_id_nogate_scan(DOC_CHROME) &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_COUNT, DOC_CHROME, 0, 0, 0) ==
                  failed_bg_id_nogate_scan(DOC_CHROME),"""
assert old3 in s
s = s.replace(old3, new3)
print("chrome plain-scan leg fixed")

# 4) stale texts
fixes = [
 ("(no adopted background record yet)", "(no failed background record with img_id yet)"),
 ("op 348 page 0 still (no failed term - the failed owned record with img_id never counted here",
  "op 348 page 0 still (owner gate drops the failed owned record here - it never counts here"),
 ("    // 6. Pinning restamps: bg adopted img77 (op 345 climbs to 1 -",
  "    // 6. Pinning restamps: bg adopted img77 (op 348 holds at 0 -"),
 ("    //    (op 345 page 0 / chrome 1).", "    //    (op 348 page 0 / chrome 0)."),
 ("    //    fresh (op 345 page 0 -> 0 -> 0; chrome 1).", "    //    fresh (op 348 page 0 -> 0 -> 0; chrome 0)."),
 ("    // 11. Pure-read control (op 345 reads move nothing).", "    // 11. Pure-read control (op 348 reads move nothing)."),
]
for a, b in fixes:
    if a in s:
        s = s.replace(a, b, 1)
    else:
        print("SKIP text:", a[:80])

p.write_text(s)
print("judge fix done")
print("remaining op348==unfailed+failed:", s.count("DOC_IMAGE_FAILED_BG_ID_COUNT, DOC_PAGE, 0, 0, 0) ==\n                  unfailed"))
print("defines:", "DOC_IMAGE_BG_ID_COUNT 345u" in s, "348u" in s)
