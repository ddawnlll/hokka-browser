#!/usr/bin/env python3
"""Batch189 phase2: legs 6-10 transposition (pinning restamps, chrome
stamps, far-args, lifecycle, pure-read) for ownbothdb judge. Values from
probe-batch189.log: holds 244 (partition 268/244), owned dec0/nat0 -> 84
(partition 108, op299 holds 244 at nat0, op305 84), chrome 48+8==56,
far-args (244/48), reset page 0 / chrome 48; reload 0. Run after
gen-batch189.py. Run once; kept as generation record."""
import pathlib

p = pathlib.Path("judges/multidoc/ownbothdb_route_doc_test.c")
s = p.read_text()

def rep(old, new, cnt=1):
    global s
    assert old in s, "MISSING: " + old[:200]
    n = s.count(old)
    assert n == cnt, f"COUNT {n} != {cnt} for: " + old[:160]
    s = s.replace(old, new, cnt)

# ---- leg 6 comment header ----
rep("""    // 6. Pinning restamps: owned img0 (holds 900), bg adopted img77 (holds
    //    900), bg dec_w 0 (holds 900 beside op 254 falling to 900; op 307
    //    falls to 0, op 301 holds at 36), bg dec_h 0 (holds 900), bg nat_w 0
    //    (holds 900 beside op 254 falling), bg nat_h 0 (holds 900), bg
    //    restored (holds 900), owned dec_w 0 (falls to 100 beside op 254
    //    falling to 136 while op 309 falls to 1, op 307 holds at 36 — the
    //    dec separation; op 304 holds at 900, op 298 falls to 100), owned
    //    dec_h 0 (holds 100), owned restored (900), owned nat_w 0 (falls to
    //    100 beside op 254 falling to 136 while op 298 holds at 100 — the
    //    nat separation), owned nat_h 0 (holds 100), owned restored (900).""",
"""    // 6. Pinning restamps: owned img0 (holds 244), bg adopted img77 (holds
    //    244), bg dec_w 0 (holds 244 beside op 255 falling to 244; op 308
    //    falls to 0, op 301 holds at 36), bg dec_h 0 (holds 244), bg nat_w 0
    //    (holds 244 beside op 255 falling), bg nat_h 0 (holds 244), bg
    //    restored (holds 244), owned dec_w 0 (falls to 84 beside op 255
    //    falling to 108 while op 309 falls to 1, op 308 holds at 24 — the
    //    dec separation; op 305 falls to 84 beside it, op 304 holds at 900),
    //    owned dec_h 0 (holds 84), owned restored (244), owned nat_w 0
    //    (falls to 84 beside op 255 falling to 108 while op 299 holds at
    //    244 — the nat separation), owned nat_h 0 (holds 84), owned
    //    restored2 (244).""")

# ---- 6a: owned img0 restamp (holds 244; op255 268) ----
rep("""        stamp_image(DOC_PAGE, 1, 1, 0, 5, 5, 3, 7);
        check(hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 936 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) +
                  bg_both_decbytes_scan(DOC_PAGE) == 936,
              "page idx1 restamped img0: op 310 page 900 still (img_id stamps move nothing here), partition 900+36==936");""",
"""        stamp_image(DOC_PAGE, 1, 1, 0, 5, 5, 3, 7);
        check(hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 244 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 268 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) +
                  bg_both_decbytes_scan(DOC_PAGE) == 268,
              "page idx1 restamped img0: op 311 page 244 still (img_id stamps move nothing here), partition 244+24==268");""")

# ---- 6b: bg adopted img77 (holds 244) ----
rep("""        stamp_image(DOC_PAGE, 2, 0, 77, 9, 1, 2, 3);
        check(hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&""",
"""        stamp_image(DOC_PAGE, 2, 0, 77, 9, 1, 2, 3);
        check(hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 244 &&""")
rep("""              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 936 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) +
                  bg_both_decbytes_scan(DOC_PAGE) == 936,
              "page idx2 bg adopted img77 not-failed: op 310 page 900 still (adopted bg record never weighs here), partition 900+36==936");""",
"""              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 268 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) +
                  bg_both_decbytes_scan(DOC_PAGE) == 268,
              "page idx2 bg adopted img77 not-failed: op 311 page 244 still (adopted bg record never weighs here), partition 244+24==268");""")

# ---- 6c: bg dec_w 0 (holds 244; op255 244; op308 falls) ----
rep("""        stamp_image(DOC_PAGE, 2, 1, 0, 9, 1, 0, 3);
        check(hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&""",
"""        stamp_image(DOC_PAGE, 2, 1, 0, 9, 1, 0, 3);
        check(hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 244 &&""")
rep("""              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) +
                  bg_both_decbytes_scan(DOC_PAGE) == 900,
              "page idx2 bg failed img0 nat9x1 dec0x3: op 310 page 900 still (bg dec stamps move nothing here; op 307 falls to 0 beside it, op 301 holds at 36), partition 900+0==900");""",
"""              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 244 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) +
                  bg_both_decbytes_scan(DOC_PAGE) == 244,
              "page idx2 bg failed img0 nat9x1 dec0x3: op 311 page 244 still (bg dec stamps move nothing here; op 308 falls to 0 beside it, op 301 holds at 36), partition 244+0==244");""")

# ---- 6d: bg dec_h 0 (holds 244) ----
rep("""        stamp_image(DOC_PAGE, 2, 1, 0, 9, 1, 2, 0);
        check(hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&""",
"""        stamp_image(DOC_PAGE, 2, 1, 0, 9, 1, 2, 0);
        check(hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 244 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 244 &&""")
rep("""              "page idx2 bg failed img0 nat9x1 dec2x0: op 310 page 900 still (bg dec_h stamps move nothing here; op 301 holds at 36)");""",
"""              "page idx2 bg failed img0 nat9x1 dec2x0: op 311 page 244 still (bg dec_h stamps move nothing here; op 301 holds at 36)");""")

# ---- 6e: bg nat_w 0 (holds 244) ----
rep("""        stamp_image(DOC_PAGE, 2, 1, 0, 0, 1, 2, 3);
        check(hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&""",
"""        stamp_image(DOC_PAGE, 2, 1, 0, 0, 1, 2, 3);
        check(hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 244 &&""")
rep("""              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 24 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) +
                  bg_both_decbytes_scan(DOC_PAGE) == 900,
              "page idx2 bg failed img0 nat0x1 dec2x3: op 310 page 900 still (bg nat stamps move nothing here; op 288 holds at 1, op 296 holds at 24), partition 900+0==900");""",
"""              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 244 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 24 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) +
                  bg_both_decbytes_scan(DOC_PAGE) == 244,
              "page idx2 bg failed img0 nat0x1 dec2x3: op 311 page 244 still (bg nat stamps move nothing here; op 288 holds at 1, op 296 holds at 24), partition 244+0==244");""")

# ---- 6f: bg nat_h 0 (holds 244) ----
rep("""        stamp_image(DOC_PAGE, 2, 1, 0, 9, 0, 2, 3);
        check(hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&""",
"""        stamp_image(DOC_PAGE, 2, 1, 0, 9, 0, 2, 3);
        check(hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 244 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 244 &&""")
rep("""              "page idx2 bg failed img0 nat9x0 dec2x3: op 310 page 900 still (bg nat_h stamps move nothing here)");""",
"""              "page idx2 bg failed img0 nat9x0 dec2x3: op 311 page 244 still (bg nat_h stamps move nothing here)");""")

# ---- 6g: bg restored (holds 244; partition 268) ----
rep("""        stamp_image(DOC_PAGE, 2, 1, 0, 9, 1, 2, 3);
        check(hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 244 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 936 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) +
                  bg_both_decbytes_scan(DOC_PAGE) == 936,
              "page idx2 bg restored nat9x1 dec2x3: op 310 page 900 still, op 307 pinned 36 beside it, op 289 pinned 36");""",
"""        stamp_image(DOC_PAGE, 2, 1, 0, 9, 1, 2, 3);
        check(hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 244 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 24 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 268 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) +
                  bg_both_decbytes_scan(DOC_PAGE) == 268,
              "page idx2 bg restored nat9x1 dec2x3: op 311 page 244 still, op 308 pinned 24 beside it, op 307 pinned 36");""")

# ---- 6h: owned dec_w 0 (falls to 84; op255 108; op305 falls to 84; op309 falls) ----
rep("""        stamp_image(DOC_PAGE, 0, 1, 7, 20, 10, 0, 8);
        check(hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&""",
"""        stamp_image(DOC_PAGE, 0, 1, 7, 20, 10, 0, 8);
        check(hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84 &&""")
rep("""              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) +
                  bg_both_decbytes_scan(DOC_PAGE) == 136,
              "page idx0 owned img7 nat20x10 dec0x8: op 310 page 100 (dec gate drops the owned record here; op 304 holds at 900 beside it, op 307 holds at 36, op 309 falls to 1), partition 100+36==136");""",
"""              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) +
                  bg_both_decbytes_scan(DOC_PAGE) == 108,
              "page idx0 owned img7 nat20x10 dec0x8: op 311 page 84 (dec gate drops the owned record here; op 305 falls to 84 beside it, op 308 holds at 24, op 309 falls to 1), partition 84+24==108");""")

# ---- 6i: owned dec_h 0 (holds 84) ----
rep("""        stamp_image(DOC_PAGE, 0, 0, 7, 20, 10, 5, 0);
        check(hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 136 &&""",
"""        stamp_image(DOC_PAGE, 0, 0, 7, 20, 10, 5, 0);
        check(hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 108 &&""")
rep("""              "page idx0 owned img7 nat20x10 dec5x0: op 310 page 100 still (dec_h gate drops beside op 254; op 304 holds at 900)");""",
"""              "page idx0 owned img7 nat20x10 dec5x0: op 311 page 84 still (dec_h gate drops beside op 255; op 304 holds at 900)");""")

# ---- 6j: owned restored (244) ----
rep("""        stamp_image(DOC_PAGE, 0, 0, 7, 20, 10, 5, 8);
        check(hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 936 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_COUNT, DOC_PAGE, 0, 0, 0) == 2,
              "page idx0 owned restored nat20x10 dec5x8: op 310 page 900 restored");""",
"""        stamp_image(DOC_PAGE, 0, 0, 7, 20, 10, 5, 8);
        check(hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 244 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 268 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_COUNT, DOC_PAGE, 0, 0, 0) == 2,
              "page idx0 owned restored nat20x10 dec5x8: op 311 page 244 restored");""")

# ---- 6k: owned nat_w 0 (falls to 84; op255 108; op299 holds 244) ----
rep("""        check(hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 136 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) +
                  bg_both_decbytes_scan(DOC_PAGE) == 136,
              "page idx0 owned img7 nat0x10 dec5x8: op 310 page 100 (nat gate drops the owned record here; op 297 holds at 2 beside it), partition 100+36==136");""",
"""        check(hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 108 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 244 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) +
                  bg_both_decbytes_scan(DOC_PAGE) == 108,
              "page idx0 owned img7 nat0x10 dec5x8: op 311 page 84 (nat gate drops the owned record here; op 299 holds at 244 beside it), partition 84+24==108");""")

# ---- 6l: owned nat_h 0 (holds 84) ----
rep("""        stamp_image(DOC_PAGE, 0, 0, 7, 20, 0, 5, 8);
        check(hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 136 &&""",
"""        stamp_image(DOC_PAGE, 0, 0, 7, 20, 0, 5, 8);
        check(hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 108 &&""")
rep("""              "page idx0 owned img7 nat20x0 dec5x8: op 310 page 100 still (nat_h gate drops beside op 254; op 297 holds at 2)");""",
"""              "page idx0 owned img7 nat20x0 dec5x8: op 311 page 84 still (nat_h gate drops beside op 255; op 299 holds at 244)");""")

# ---- 6m: owned restored2 (244; op255 268) ----
rep("""        stamp_image(DOC_PAGE, 0, 0, 7, 20, 10, 5, 8);
        check(hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 936 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900,
              "page idx0 owned restored2 nat20x10 dec5x8: op 310 page 900 still, op 254 pinned 936");""",
"""        stamp_image(DOC_PAGE, 0, 0, 7, 20, 10, 5, 8);
        check(hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 244 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 268 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900,
              "page idx0 owned restored2 nat20x10 dec5x8: op 311 page 244 still, op 255 pinned 268");""")

# ---- leg 7: chrome stamps (48 / 244; partition 56 / 268) ----
rep("""        check(hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 64 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&""",
"""        check(hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 244 &&""")
rep("""              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) +
                  bg_both_decbytes_scan(DOC_CHROME) == 136 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) +
                  bg_both_decbytes_scan(DOC_PAGE) == 936,
              "chrome idx0 failed img11 nat4x4 dec2x6 + idx1 bg not-failed img0 nat6x3 dec2x1: op 310 chrome 64 / page 900 still, partition 64+72==136 chrome / 900+36==936 page");""",
"""              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) +
                  bg_both_decbytes_scan(DOC_CHROME) == 56 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) +
                  bg_both_decbytes_scan(DOC_PAGE) == 268,
              "chrome idx0 failed img11 nat4x4 dec2x6 + idx1 bg not-failed img0 nat6x3 dec2x1: op 311 chrome 48 / page 244 still, partition 48+8==56 chrome / 244+24==268 page");""")
rep("""        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 136 &&
              hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, DOC_CHROME, 1, 0, 0) == NONE_U32_WORD &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) ==
                  owned_both_decbytes_scan(DOC_CHROME),
              "chrome stamps: op 254 pinned 136, op 118 NONE_U32 on chrome idx1 still");""",
"""        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 56 &&
              hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, DOC_CHROME, 1, 0, 0) == NONE_U32_WORD &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) ==
                  owned_both_decbytes_scan(DOC_CHROME),
              "chrome stamps: op 255 pinned 56, op 118 NONE_U32 on chrome idx1 still");""")

# ---- leg 8: far args (244/48; op255 268) ----
rep("""        check(page_own_both == 900 && chrome_own_both == 64 &&""",
"""        check(page_own_both == 244 && chrome_own_both == 48 &&""")
rep("""              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_PAGE, 4242u, 7u, 99ULL) == 936,
              "out-of-range stamp moves nothing; op 310 ignores arg1/arg2/arg_bytes (900/64); unknown doc answers 0");""",
"""              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_PAGE, 4242u, 7u, 99ULL) == 268,
              "out-of-range stamp moves nothing; op 311 ignores arg1/arg2/arg_bytes (244/48); unknown doc answers 0");""")

# ---- leg 9: lifecycle (chrome 48) ----
rep("""              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 64 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&""",
"""              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&""")
rep("""              "page reset: op 310 page 0 (records cleared outright), chrome 64 still; closed-document op 118 answers 0 not NONE_U32");""",
"""              "page reset: op 311 page 0 (records cleared outright), chrome 48 still; closed-document op 118 answers 0 not NONE_U32");""")
rep("""        check(hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 64 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&""",
"""        check(hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&""")
rep("""              "page reload: op 310 page 0 restored (records re-registered unstamped at load), partition 0+0==0");""",
"""              "page reload: op 311 page 0 restored (records re-registered unstamped at load), partition 0+0==0");""")

# ---- leg 10: pure-read comment ----
rep("""              "pure-read control: repeated op 310 reads move nothing");""",
"""              "pure-read control: repeated op 311 reads move nothing");""")

p.write_text(s)
print("gen-batch189 phase2 written")
