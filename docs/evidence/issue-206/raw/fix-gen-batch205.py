#!/usr/bin/env python3
"""Surgical fixes v2 to generated uownidbothc judge (batch205 transpose).
Strategy: operate on check-blocks. Within sec6, for each stamp block the
headline figure is the FIRST '== N' after UNFAILED_OWNED_ID_BOTH_COUNT in that
check; set it from the probe table. Scan twins: partition '+' lines use BG
scan, cross-check '==' lines use OWNED scan. Brain-check op277 figures fixed.
All figures from probe-batch205.log (0 MISMATCH)."""
import pathlib, re
ROOT = pathlib.Path.cwd()
p = ROOT / "judges/multidoc/uownidbothc_route_doc_test.c"
s = p.read_text()
orig = s

HEAD = "DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_COUNT"
CNT277 = "DOC_IMAGE_UNFAILED_ID_BOTH_COUNT"

# 1) op277 brain-checks: ==160 -> ==1 (sec3), ==184 -> ==2 (sec6a), ==160 -> ==1 (sec6b), ==8 -> ==1 (sec7)
s = s.replace(f"hokka_doc_state_op({CNT277}, DOC_PAGE, 0, 0, 0) == 160 &&",
              f"hokka_doc_state_op({CNT277}, DOC_PAGE, 0, 0, 0) == 1 &&")
s = s.replace(f"hokka_doc_state_op({CNT277}, DOC_PAGE, 0, 0, 0) == 184 &&",
              f"hokka_doc_state_op({CNT277}, DOC_PAGE, 0, 0, 0) == 2 &&")
s = s.replace(f"hokka_doc_state_op({CNT277}, DOC_CHROME, 0, 0, 0) == 8 &&",
              f"hokka_doc_state_op({CNT277}, DOC_CHROME, 0, 0, 0) == 1 &&")

# 2) sec3/sec4/sec5 headline page figures already 1 (gen fixed). Verify counts:
# sec6 blocks: set headline by anchored stamp context. Each check block in sec6
# begins with stamp_image(...) then check(HEAD... == N). Map by stamp line.
blocks = [
    # (stamp args, expected page figure)
    ("stamp_image(DOC_PAGE, 2, 0, 77, 9, 1, 2, 3);\n        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == ",
     ("stamp_image(DOC_PAGE, 2, 0, 77, 9, 1, 2, 3);\n        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&",
      "stamp_image(DOC_PAGE, 2, 0, 0, 9, 1, 2, 3);\n        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&")),
]
# simpler: regex per stamp occurrence in order. List sec6 stamps in file order with expected:
sec6_expect = [
    ("DOC_PAGE, 2, 0, 77, 9, 1, 2, 3", "1"),   # bg adopted img77 -> owned holds 1
    ("DOC_PAGE, 2, 0, 0, 9, 1, 2, 3", "1"),    # bg adopted img0 -> 1
    ("DOC_PAGE, 2, 0, 77, 9, 1, 2, 3", "1"),   # bg adopted img77 again -> 1 (second occurrence)
    ("DOC_PAGE, 2, 1, 77, 9, 1, 2, 3", "1"),   # bg failed img77 -> 1
    ("DOC_PAGE, 2, 1, 0, 9, 1, 0, 3", "1"),    # bg decw0 -> 1
    ("DOC_PAGE, 2, 1, 0, 9, 1, 2, 0", "1"),    # bg dech0 -> 1
    ("DOC_PAGE, 2, 1, 0, 0, 1, 2, 3", "1"),    # bg natw0 -> 1
    ("DOC_PAGE, 2, 1, 0, 9, 0, 2, 3", "1"),    # bg nath0 -> 1
    ("DOC_PAGE, 2, 1, 0, 9, 1, 2, 3", "1"),    # bg restored-failed -> 1
    ("DOC_PAGE, 0, 1, 7, 20, 10, 0, 8", "0"),  # owned decw0 failed -> 0
    ("DOC_PAGE, 0, 0, 7, 20, 10, 5, 0", "0"),  # owned dech0 -> 0
    ("DOC_PAGE, 0, 0, 7, 20, 10, 5, 8", "1"),  # owned restored -> 1 (first restored)
    ("DOC_PAGE, 0, 1, 7, 0, 10, 5, 8", "0"),   # owned natw0 -> 0
    ("DOC_PAGE, 0, 0, 7, 20, 0, 5, 8", "0"),   # owned nath0 -> 0
    ("DOC_PAGE, 0, 0, 7, 20, 10, 5, 8", "1"),  # owned restored2 -> 1 (second)
    ("DOC_PAGE, 1, 1, 9, 5, 5, 0, 7", "1"),    # idx1 decw0 failed -> owned idx0 holds 1
    ("DOC_PAGE, 1, 1, 9, 5, 5, 3, 7", "1"),    # idx1 restored -> 1
    ("DOC_PAGE, 1, 1, 9, 0, 5, 3, 7", "1"),    # idx1 natw0 -> 1
    ("DOC_PAGE, 1, 1, 9, 5, 5, 3, 7", "1"),    # idx1 restored2 -> 1
]
# find sec6 region
i6 = s.index("// 6. Pinning restamps:")
j6 = s.index("// 7. Chrome stamps:")
region = s[i6:j6]
# split region into per-stamp chunks at 'stamp_image('
parts = re.split(r"(?=stamp_image\()", region)
assert len(parts) - 1 == len(sec6_expect), (len(parts) - 1, len(sec6_expect))
out = [parts[0]]
for idx, (chunk, (args, expect)) in enumerate(zip(parts[1:], sec6_expect)):
    assert args in chunk[:80], (idx, args, chunk[:120])
    # first headline figure in chunk: HEAD, DOC_PAGE ... == N
    pat = re.compile(r"(DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0\) == )\d+")
    chunk2, n = pat.subn(r"\g<1>" + expect, chunk, count=1)
    assert n == 1, (idx, args)
    out.append(chunk2)
region2 = "".join(out)
s = s[:i6] + region2 + s[j6:]

# 3) sec7 headline: chrome ==8 -> ==0, page ==0 -> ==1 (first two HEAD figures in sec7 check)
i7 = s.index("// 7. Chrome stamps:")
j7 = s.index("// 8. Out-of-range")
r7 = s[i7:j7]
r7 = r7.replace("hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 8 &&",
                "hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&", 1)
r7 = r7.replace("hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&",
                "hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&", 1)
# inside-parent in sec7? none. cross-check chrome scan fix handled in step 4.
s = s[:i7] + r7 + s[j7:]

# 4) sec9 chrome ==8 -> ==0 (remaining occurrences)
s = s.replace("hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 8 &&",
              "hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&")

# 5) inside-parent (6c): headline <= BG_BOTH_DEC_BYTES -> <= OWNED_BOTH_COUNT op318
s = s.replace("hokka_doc_state_op(DOC_IMAGE_UNFAILED_BG_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) &&",
              "hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) &&", 1)

# 6) scan twins: partition '+' uses BG scan; cross-check '==' uses OWNED scan.
# Partition lines: HEAD... +\n ...scan == op277. Replace owned scan in those contexts:
s = s.replace("unfailed_owned_id_both_cnt_scan(DOC_PAGE) ==\n                  hokka_doc_state_op(DOC_IMAGE_UNFAILED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0)",
              "unfailed_bg_id_both_cnt_scan(DOC_PAGE) ==\n                  hokka_doc_state_op(DOC_IMAGE_UNFAILED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0)")
s = s.replace("unfailed_owned_id_both_cnt_scan(DOC_CHROME) ==\n                  hokka_doc_state_op(DOC_IMAGE_UNFAILED_ID_BOTH_COUNT, DOC_CHROME, 0, 0, 0)",
              "unfailed_bg_id_both_cnt_scan(DOC_CHROME) ==\n                  hokka_doc_state_op(DOC_IMAGE_UNFAILED_ID_BOTH_COUNT, DOC_CHROME, 0, 0, 0)")
# Cross-checks: HEAD == \n bg_scan -> owned scan
s = s.replace("unfailed_bg_id_both_cnt_scan(DOC_PAGE),\n              \"page idx",
              "unfailed_owned_id_both_cnt_scan(DOC_PAGE),\n              \"page idx")
# generic: any '==\n                  unfailed_bg_id_both_cnt_scan' remaining is a cross-check (partition uses '+')
s = s.replace("==\n                  unfailed_bg_id_both_cnt_scan(DOC_PAGE)",
              "==\n                  unfailed_owned_id_both_cnt_scan(DOC_PAGE)")
s = s.replace("==\n                  unfailed_bg_id_both_cnt_scan(DOC_CHROME)",
              "==\n                  unfailed_owned_id_both_cnt_scan(DOC_CHROME)")

# 7) message prose leftovers
s = s.replace("op 325 page 0 still (dec gate drops the re-stamp here; op 306 falls to 0)",
              "op 327 page 1 still (bg zero-decl stamp moves nothing here; op 306 falls to 0)")
s = s.replace("op 325 page 0 still (dec_h gate drops the re-stamp here)",
              "op 327 page 1 still (bg dec_h zero stamp moves nothing here)")
s = s.replace("op 325 page 0 still (nat gate drops the re-stamp here)",
              "op 327 page 1 still (bg nat zero stamp moves nothing here)")
s = s.replace("op 325 page 0 still (nat_h gate drops the re-stamp here)",
              "op 327 page 1 still (bg nat_h zero stamp moves nothing here)")
s = s.replace("op 325 page 0 still (failed stamp stands; op 312 back to 1, op 289 pinned 36), partition 1+0==1",
              "op 327 page 1 still (bg restored-failed moves nothing here; op 312 back to 1, op 289 pinned 36), partition 1+0==1")
s = s.replace("op 325 page 0 still (owned stamps move nothing here; op 277 falls to 0 beside it)",
              "op 327 page 0 (owned record at dec_w 0 drops here; op 277 falls to 0 beside it)")
s = s.replace("op 325 page 0 still (owned stamps move nothing here; op 227 falls to 0 beside it)",
              "op 327 page 1 still (owned failed record never counts here; op 227 falls to 0 beside it)")
s = s.replace("op 325 page 0 still (owned restored counts in op 277, not here), op 253 pinned 3",
              "op 327 page 1 (owned restored counts here again), op 253 pinned 3")
s = s.replace("op 325 page 0 still (owned stamps move nothing here)",
              "op 327 page 0 still (owned zero-dims stamp holds here at 0)")
s = s.replace("op 326 page 0 still, partition 1+0==1", "op 327 page 1 still, partition 1+0==1")
# sec6 header comment refresh (figures)
s = s.replace("// 6. Pinning restamps: bg adopted img77 (climbs to 36 — the unfailed\n    //    bg record with identity weighs here; op 312 falls to 0),\n    //    bg adopted img0 (falls to 0 — the img_id gate drops it while\n    //    op 321 still counts it: the img_id separation), bg adopted\n    //    img77 again (climbs to 1), bg failed img77 (falls to 0 —\n    //    the failed gate), bg dec_w 0 / dec_h 0 / nat_w 0 / nat_h 0\n    //    failed restamps (hold at 0), bg restored-failed (holds at\n    //    0), owned idx0 dec/nat zero restamps + restores (hold at 0 —\n    //    owned stamps move nothing here), owned idx1 dec/nat zero\n    //    restamps + restores (hold at 0).",
              "// 6. Pinning restamps: bg adopted img77 (op 327 holds at 1 — the\n    //    owner gate holds the bg record out here; op 312 falls to 0,\n    //    op 324 counts 1), bg adopted img0 (op 327 holds at 1 while\n    //    op 324 falls to 0 and op 321 still counts the bg record),\n    //    bg adopted img77 again (holds at 1), bg failed img77 (holds\n    //    at 1 — the failed gate drops the bg record from op 324),\n    //    bg dec_w 0 / dec_h 0 / nat_w 0 / nat_h 0 failed restamps\n    //    (hold at 1), bg restored-failed (holds at 1), owned idx0\n    //    dec/nat zero restamps (fall to 0) + restores (back to 1),\n    //    owned idx1 dec/nat zero restamps (hold at 1 — idx0 holds).")
s = s.replace("// 1. Fresh loads: op 325 0/0 (no record at both dims), op 277 0/0,",
              "// 1. Fresh loads: op 327 0/0 (no record at both dims), op 277 0/0,")

p.write_text(s)
print(f"OK changed={s!=orig} bytes={len(s)}")
# residual old-op prose scan
for tok in ("op 325 page", "op 326 page", "op 326 chrome", "op 325 identical", "op 326 identical"):
    if tok in s:
        print("RESIDUAL:", tok, s.count(tok))
