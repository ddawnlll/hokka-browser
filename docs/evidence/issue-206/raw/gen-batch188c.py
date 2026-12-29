#!/usr/bin/env python3
"""Batch188c: leg 6-10 transposition (restamps, chrome, far-args, lifecycle,
pure-read) for ownbothnb judge. Run after gen-batch188b.py. Values from
probe-batch188.log."""
import pathlib

p = pathlib.Path("judges/multidoc/ownbothnb_route_doc_test.c")
s = p.read_text()

def rep(old, new, cnt=1):
    global s
    assert old in s, "MISSING: " + old[:200]
    n = s.count(old)
    assert n == cnt, f"COUNT {n} != {cnt} for: " + old[:160]
    s = s.replace(old, new, cnt)

# =========================================================================
# Leg 6 header comment
# =========================================================================
rep("""    // 6. Pinning restamps: owned img0 (holds 2), bg adopted img77 (holds 2),
    //    bg dec_w 0 (holds 2 beside op 253 falling to 2; op 306 falls to 0),
    //    bg dec_h 0 (holds 2), bg nat_w 0 (holds 2 beside op 253 falling),
    //    bg nat_h 0 (holds 2), bg restored (holds 2), owned dec_w 0 (falls
    //    to 1 beside op 253 falling to 2 while op 306 holds at 1 — the dec
    //    separation; op 297 falls to 1), owned dec_h 0 (holds 1), owned
    //    restored (2), owned nat_w 0 (falls to 1 beside op 253 falling to 2
    //    while op 297 holds at 2 — the nat separation), owned nat_h 0
    //    (holds 1), owned restored (2).""",
"""    // 6. Pinning restamps: owned img0 (holds 900), bg adopted img77 (holds
    //    900), bg dec_w 0 (holds 900 beside op 254 falling to 900; op 307
    //    falls to 0, op 301 holds at 36), bg dec_h 0 (holds 900), bg nat_w 0
    //    (holds 900 beside op 254 falling), bg nat_h 0 (holds 900), bg
    //    restored (holds 900), owned dec_w 0 (falls to 100 beside op 254
    //    falling to 136 while op 309 falls to 1, op 307 holds at 36 — the
    //    dec separation; op 304 holds at 900, op 298 falls to 100), owned
    //    dec_h 0 (holds 100), owned restored (900), owned nat_w 0 (falls to
    //    100 beside op 254 falling to 136 while op 298 holds at 100 — the
    //    nat separation), owned nat_h 0 (holds 100), owned restored (900).""")

# ---- 6a owned img0 restamp: holds count 2 -> bytes 900; parent 254 936.
rep("""        stamp_image(DOC_PAGE, 1, 1, 0, 5, 5, 3, 7);
        check(hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 3 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) +
                  bg_both_natbytes_scan(DOC_PAGE) == 3,
              "page idx1 restamped img0: op 309 page 2 still (img_id stamps move nothing here), partition 2+1==3");""",
"""        stamp_image(DOC_PAGE, 1, 1, 0, 5, 5, 3, 7);
        check(hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 936 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) +
                  bg_both_natbytes_scan(DOC_PAGE) == 936,
              "page idx1 restamped img0: op 310 page 900 still (img_id stamps move nothing here), partition 900+36==936");""")

# ---- 6b bg adopted img77: holds 900; parent 254 936.
rep("""        stamp_image(DOC_PAGE, 2, 0, 77, 9, 1, 2, 3);
        check(hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 3 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) +
                  bg_both_natbytes_scan(DOC_PAGE) == 3,
              "page idx2 bg adopted img77 not-failed: op 309 page 2 still (adopted bg record never counts here), partition 2+1==3");""",
"""        stamp_image(DOC_PAGE, 2, 0, 77, 9, 1, 2, 3);
        check(hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 936 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) +
                  bg_both_natbytes_scan(DOC_PAGE) == 936,
              "page idx2 bg adopted img77 not-failed: op 310 page 900 still (adopted bg record never weighs here), partition 900+36==936");""")

# ---- 6c bg dec_w0: holds 900 beside op254 falling to 900; op307 falls 36->0
# (already pinned? original pins BG_BOTH_COUNT==0; add BG_BOTH_NAT_BYTES==0 and
# BG_NAT_NAT_BYTES (301) holds 36 — dec separation rides the gate).
rep("""        stamp_image(DOC_PAGE, 2, 1, 0, 9, 1, 0, 3);
        check(hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) +
                  bg_both_natbytes_scan(DOC_PAGE) == 2,
              "page idx2 bg failed img0 nat9x1 dec0x3: op 309 page 2 still (bg dec stamps move nothing here; op 306 falls to 0 beside it, op 300 holds at 1), partition 2+0==2");""",
"""        stamp_image(DOC_PAGE, 2, 1, 0, 9, 1, 0, 3);
        check(hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) +
                  bg_both_natbytes_scan(DOC_PAGE) == 900,
              "page idx2 bg failed img0 nat9x1 dec0x3: op 310 page 900 still (bg dec stamps move nothing here; op 307 falls to 0 beside it, op 301 holds at 36), partition 900+0==900");""")

# ---- 6d bg dec_h0: holds 900.
rep("""        stamp_image(DOC_PAGE, 2, 1, 0, 9, 1, 2, 0);
        check(hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) ==
                  owned_both_natbytes_scan(DOC_PAGE),
              "page idx2 bg failed img0 nat9x1 dec2x0: op 309 page 2 still (bg dec_h stamps move nothing here; op 300 holds at 1)");""",
"""        stamp_image(DOC_PAGE, 2, 1, 0, 9, 1, 2, 0);
        check(hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) ==
                  owned_both_natbytes_scan(DOC_PAGE) &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1,
              "page idx2 bg failed img0 nat9x1 dec2x0: op 310 page 900 still (bg dec_h stamps move nothing here; op 301 holds at 36)");""")

# ---- 6e bg nat_w0: holds 900 beside op254 falling to 900; op296 holds 24 (nat sep).
rep("""        stamp_image(DOC_PAGE, 2, 1, 0, 0, 1, 2, 3);
        check(hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) +
                  bg_both_natbytes_scan(DOC_PAGE) == 2,
              "page idx2 bg failed img0 nat0x1 dec2x3: op 309 page 2 still (bg nat stamps move nothing here; op 288 holds at 1, op 294 holds at 1), partition 2+0==2");""",
"""        stamp_image(DOC_PAGE, 2, 1, 0, 0, 1, 2, 3);
        check(hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 24 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) +
                  bg_both_natbytes_scan(DOC_PAGE) == 900,
              "page idx2 bg failed img0 nat0x1 dec2x3: op 310 page 900 still (bg nat stamps move nothing here; op 288 holds at 1, op 296 holds at 24), partition 900+0==900");""")

# ---- 6f bg nat_h0: holds 900.
rep("""        stamp_image(DOC_PAGE, 2, 1, 0, 9, 0, 2, 3);
        check(hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) ==
                  owned_both_natbytes_scan(DOC_PAGE),
              "page idx2 bg failed img0 nat9x0 dec2x3: op 309 page 2 still (bg nat_h stamps move nothing here)");""",
"""        stamp_image(DOC_PAGE, 2, 1, 0, 9, 0, 2, 3);
        check(hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) ==
                  owned_both_natbytes_scan(DOC_PAGE),
              "page idx2 bg failed img0 nat9x0 dec2x3: op 310 page 900 still (bg nat_h stamps move nothing here)");""")

# ---- 6g bg restored: holds 900; op289 36 already pinned.
rep("""        stamp_image(DOC_PAGE, 2, 1, 0, 9, 1, 2, 3);
        check(hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 3 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 936 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) +
                  bg_both_natbytes_scan(DOC_PAGE) == 3,
              "page idx2 bg restored nat9x1 dec2x3: op 309 page 2 still, op 306 pinned 1 beside it, op 289 pinned 36");""",
"""        stamp_image(DOC_PAGE, 2, 1, 0, 9, 1, 2, 3);
        check(hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 936 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) +
                  bg_both_natbytes_scan(DOC_PAGE) == 936,
              "page idx2 bg restored nat9x1 dec2x3: op 310 page 900 still, op 307 pinned 36 beside it, op 289 pinned 36");""")

# ---- 6h owned dec_w0: falls count 1 -> bytes 100; parent 254 136; op309 pin 1;
# op304 holds 900 (dec sep rides gate not nat-gate sum); op298 falls to 100.
rep("""        stamp_image(DOC_PAGE, 0, 1, 7, 20, 10, 0, 8);
        check(hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 136 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 108 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) +
                  bg_both_natbytes_scan(DOC_PAGE) == 2,
              "page idx0 owned img7 nat20x10 dec0x8: op 309 page 1 (dec gate drops the owned record here; op 303 holds at 2 beside it, op 306 holds at 1), partition 1+1==2");""",
"""        stamp_image(DOC_PAGE, 0, 1, 7, 20, 10, 0, 8);
        check(hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 136 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 108 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) +
                  bg_both_natbytes_scan(DOC_PAGE) == 136,
              "page idx0 owned img7 nat20x10 dec0x8: op 310 page 100 (dec gate drops the owned record here; op 304 holds at 900 beside it, op 307 holds at 36, op 309 falls to 1), partition 100+36==136");""")

# ---- 6i owned dec_h0: holds 100.
rep("""        stamp_image(DOC_PAGE, 0, 0, 7, 20, 10, 5, 0);
        check(hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) ==
                  owned_both_natbytes_scan(DOC_PAGE),
              "page idx0 owned img7 nat20x10 dec5x0: op 309 page 1 still (dec_h gate drops beside op 253; op 303 holds at 2)");""",
"""        stamp_image(DOC_PAGE, 0, 0, 7, 20, 10, 5, 0);
        check(hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 136 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) ==
                  owned_both_natbytes_scan(DOC_PAGE) &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900,
              "page idx0 owned img7 nat20x10 dec5x0: op 310 page 100 still (dec_h gate drops beside op 254; op 304 holds at 900)");""")

# ---- 6j owned restored: back to 900.
rep("""        stamp_image(DOC_PAGE, 0, 0, 7, 20, 10, 5, 8);
        check(hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 3 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_COUNT, DOC_PAGE, 0, 0, 0) == 2,
              "page idx0 owned restored nat20x10 dec5x8: op 309 page 2 restored");""",
"""        stamp_image(DOC_PAGE, 0, 0, 7, 20, 10, 5, 8);
        check(hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 936 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_COUNT, DOC_PAGE, 0, 0, 0) == 2,
              "page idx0 owned restored nat20x10 dec5x8: op 310 page 900 restored");""")

# ---- 6k owned nat_w0: falls to 100; parent 254 136; op298 holds 100 (nat sep
# inverted: dec-gated nat bytes hold because dec nonzero — charge is nat*4,
# record contributes 0 there too? probe: op298=100 at nat_w0. op298 sums
# nat bytes over dec-gated owned records: rec0 nat 0x10 -> 0, rec1 5x5 -> 100.
# So op298 also 100. The nat separation for op310 is vs op304/op292? At nat_w0
# op304 drops to 100 as well (nat gate). Keep pins: op298==100, partition.
rep("""        stamp_image(DOC_PAGE, 0, 1, 7, 0, 10, 5, 8);
        check(hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) +
                  bg_both_natbytes_scan(DOC_PAGE) == 2,
              "page idx0 owned img7 nat0x10 dec5x8: op 309 page 1 (nat gate drops the owned record here; op 297 holds at 2 beside it), partition 1+1==2");""",
"""        stamp_image(DOC_PAGE, 0, 1, 7, 0, 10, 5, 8);
        check(hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 136 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) +
                  bg_both_natbytes_scan(DOC_PAGE) == 136,
              "page idx0 owned img7 nat0x10 dec5x8: op 310 page 100 (nat gate drops the owned record here; op 297 holds at 2 beside it), partition 100+36==136");""")

# ---- 6l owned nat_h0: holds 100.
rep("""        stamp_image(DOC_PAGE, 0, 0, 7, 20, 0, 5, 8);
        check(hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) ==
                  owned_both_natbytes_scan(DOC_PAGE),
              "page idx0 owned img7 nat20x0 dec5x8: op 309 page 1 still (nat_h gate drops beside op 253; op 297 holds at 2)");""",
"""        stamp_image(DOC_PAGE, 0, 0, 7, 20, 0, 5, 8);
        check(hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 136 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) ==
                  owned_both_natbytes_scan(DOC_PAGE) &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 2,
              "page idx0 owned img7 nat20x0 dec5x8: op 310 page 100 still (nat_h gate drops beside op 254; op 297 holds at 2)");""")

# ---- 6m owned restored2: back to 900.
rep("""        stamp_image(DOC_PAGE, 0, 0, 7, 20, 10, 5, 8);
        check(hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 3 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900,
              "page idx0 owned restored2 nat20x10 dec5x8: op 309 page 2 still, op 253 pinned 3");""",
"""        stamp_image(DOC_PAGE, 0, 0, 7, 20, 10, 5, 8);
        check(hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 936 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900,
              "page idx0 owned restored2 nat20x10 dec5x8: op 310 page 900 still, op 254 pinned 936");""")

p.write_text(s)
print("gen-batch188c phase B done")
