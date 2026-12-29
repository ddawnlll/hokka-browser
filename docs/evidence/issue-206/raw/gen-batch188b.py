#!/usr/bin/env python3
"""Batch188b: transpose the leg bodies of ownbothnb judge (count -> nat bytes).

Target op is now DOC_IMAGE_OWNED_BOTH_NAT_BYTES (310). The judge previously
targeted DOC_IMAGE_OWNED_BOTH_COUNT (309) with count figures. This script:
  - renames the target identifier in leg bodies to the 310 define (keeping
    309 pins where the count twin is read as a companion),
  - replaces count figures with probe-verified natural-bytes figures
    (probe-batch188.log): fresh 0/0, adopted 800, owned-failed 900,
    bg stamp holds 900, restamps hold 900/800, owned dec_w0/dec_h0 -> 100,
    owned restored 900, owned nat_w0/nat_h0 -> 100, chrome 64/page 900,
    far-args (900/64), reset 0/chrome 64, reload 0,
  - replaces partition parent op253 figures with op254 figures and the
    bg partition scan with bg_both_natbytes_scan (op307 twin),
  - rewrites leg comments/strings to the natural-bytes flavour.
Each rep is anchored and asserted unique/count-checked. Run once.
"""
import pathlib

p = pathlib.Path("judges/multidoc/ownbothnb_route_doc_test.c")
s = p.read_text()

def rep(old, new, cnt=1):
    global s
    assert old in s, "MISSING: " + old[:200]
    n = s.count(old)
    assert n == cnt, f"COUNT {n} != {cnt} for: " + old[:160]
    s = s.replace(old, new, cnt)

def repall(old, new):
    global s
    assert old in s, "MISSING(all): " + old[:200]
    n = s.count(old)
    s = s.replace(old, new)
    return n

OB = "DOC_IMAGE_OWNED_BOTH_COUNT"
OBN = "DOC_IMAGE_OWNED_BOTH_NAT_BYTES"
TB = "DOC_IMAGE_TOTAL_BOTH_COUNT"
TNB = "DOC_IMAGE_TOTAL_BOTH_NAT_BYTES"
BG = "DOC_IMAGE_BG_BOTH_COUNT"
BGNB = "DOC_IMAGE_BG_BOTH_NAT_BYTES"

# =========================================================================
# Leg 1 (fresh): target 0/0 stays 0/0; parent 253 0/0 -> 254 0/0; partition
# scan -> natbytes scan vs op254. Add op309 fresh 0 pin.
# =========================================================================
rep("""    // 1. Fresh loads: op 310 0/0 (no record at both dims), op 254 0/0,
    //    op 288 1/1, op 291 2/1, op 118 NONE on bg only, fused cores 3083/1494.
    {
        check(hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&""",
"""    // 1. Fresh loads: op 310 0/0 (no record at both dims), op 254 0/0,
    //    op 309 0/0 (count twin, fresh behind zero dims), op 288 1/1,
    //    op 291 2/1, op 118 NONE on bg only, fused cores 3083/1494.
    {
        check(hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&""")

rep("""              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) +
                  bg_both_natbytes_scan(DOC_PAGE) ==
                  hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) ==
                  owned_both_natbytes_scan(DOC_PAGE),
              "fresh loads: op 309 page 0 / chrome 0 (no both dims yet), op 253 pinned 0/0, partition 0+0==0");""",
"""              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) +
                  bg_both_natbytes_scan(DOC_PAGE) ==
                  hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) ==
                  owned_both_natbytes_scan(DOC_PAGE),
              "fresh loads: op 310 page 0 / chrome 0 (no both dims yet), op 254 pinned 0/0, partition 0+0==0");""")

# =========================================================================
# Leg 2 (selection independence): target fresh 0/0 figures.
# =========================================================================
repall("""              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 0,
              "op 309 identical from chrome selection (fresh figures)");""",
"""              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "op 310 identical from chrome selection (fresh figures)");""")
repall("""              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 0,
              "op 309 identical from page selection (selection-independent)");""",
"""              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "op 310 identical from page selection (selection-independent)");""")

# =========================================================================
# Leg 3 (owned adopted): op309 count 1 -> op310 bytes 800; parent 253 1 ->
# 254 800; op309 count pin added (=1); partition 800+0==800.
# =========================================================================
rep("""    // 3. Owned adopted stamp: op 309 climbs to 1, op 253 climbs to 1.
    {
        stamp_image(DOC_PAGE, 0, 0, 7, 20, 10, 5, 8);
        check(hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) +
                  bg_both_natbytes_scan(DOC_PAGE) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) ==
                  owned_both_natbytes_scan(DOC_PAGE),
              "page idx0 owned adopted img7 nat20x10 dec5x8: op 309 page 1 (adopted owned record counts here; op 306 holds 0 beside it), op 253 pinned 1, partition 1+0==1");""",
"""    // 3. Owned adopted stamp: op 310 climbs to 800, op 254 climbs to 800.
    {
        stamp_image(DOC_PAGE, 0, 0, 7, 20, 10, 5, 8);
        check(hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) +
                  bg_both_natbytes_scan(DOC_PAGE) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) ==
                  owned_both_natbytes_scan(DOC_PAGE),
              "page idx0 owned adopted img7 nat20x10 dec5x8: op 310 page 800 (adopted owned record weighs here; op 307 holds 0 beside it, op 309 counts 1 there), op 254 pinned 800, partition 800+0==800");""")

# =========================================================================
# Leg 4 (owned failed): count 2 -> bytes 900; parent 253 2 -> 254 900;
# partition 900+0==900; op309 pin 2; op304 pin 900 (charge twin on nat gate).
# =========================================================================
rep("""    // 4. Owned failed stamp: op 309 climbs to 2, op 253 climbs to 2 (NO failed term on parent).
    {
        stamp_image(DOC_PAGE, 1, 1, 9, 5, 5, 3, 7);
        check(hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) ==
                  owned_both_natbytes_scan(DOC_PAGE) &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) +
                  bg_both_natbytes_scan(DOC_PAGE) == 2,
              "page idx1 owned failed img9 nat5x5 dec3x7: op 309 page 2 (failed owned record still counts here; no failed term), op 253 pinned 2, op 211 pinned 1, partition 2+0==2");""",
"""    // 4. Owned failed stamp: op 310 climbs to 900, op 254 climbs to 900 (NO failed term on parent).
    {
        stamp_image(DOC_PAGE, 1, 1, 9, 5, 5, 3, 7);
        check(hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) ==
                  owned_both_natbytes_scan(DOC_PAGE) &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) +
                  bg_both_natbytes_scan(DOC_PAGE) == 900,
              "page idx1 owned failed img9 nat5x5 dec3x7: op 310 page 900 (failed owned record still weighs here; no failed term), op 254 pinned 900, op 211 pinned 1, partition 900+0==900");""")

# =========================================================================
# Leg 5 (bg stamp): op310 holds 900 (was count 2); parent 254 936 already;
# partition 900+36==936; op309 holds 2 pin added; strings updated.
# =========================================================================
rep("""    // 5. Background stamp (failed, img 0): op 309 holds 2 (bg record never
    //    counts here), op 253 to 3, op 306/307/308/289/290/294/300 climb beside it.
    {
        stamp_image(DOC_PAGE, 2, 1, 0, 9, 1, 2, 3);
        check(hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 24 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 3 &&""",
"""    // 5. Background stamp (failed, img 0): op 310 holds 900 (bg record never
    //    weighs here), op 254 to 936, op 306/307/308/289/290/294/300 climb beside it.
    {
        stamp_image(DOC_PAGE, 2, 1, 0, 9, 1, 2, 3);
        check(hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 24 &&""")

rep("""              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) +
                  bg_both_natbytes_scan(DOC_PAGE) ==
                  hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) ==
                  owned_both_natbytes_scan(DOC_PAGE) &&
              hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, DOC_PAGE, 2, 0, 0) == NONE_U32_WORD,
              "page idx2 bg failed img0 nat9x1 dec2x3: op 309 page 2 still (bg record never counts here; op 306 climbs to 1 beside it), op 253 pinned 3, partition 2+1==3");""",
"""              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) +
                  bg_both_natbytes_scan(DOC_PAGE) ==
                  hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) ==
                  owned_both_natbytes_scan(DOC_PAGE) &&
              hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, DOC_PAGE, 2, 0, 0) == NONE_U32_WORD,
              "page idx2 bg failed img0 nat9x1 dec2x3: op 310 page 900 still (bg record never weighs here; op 307 climbs to 36 beside it), op 254 pinned 936, partition 900+36==936");""")

p.write_text(s)
print("gen-batch188b phase A done")
