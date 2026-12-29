#!/usr/bin/env python3
"""Stage 2 (batch 185): rewrite bgbothnb legs from bgbothc (op 306 -> op 307).

Op 307 = background both-gated NATURAL bytes:
  sum(nat_w*nat_h*4 for records dom_dense==NONE && nat!=0 && dec!=0);
natural-bytes twin of op 254 on the ownerless gate. Partitions op 254
with owned-both-natural-bytes scan, mirroring batch 184 (op306 + owned
scan == op253) and batch 179 (op301 + owned scan == op282).
Probe-verified (probe-batch185.log, 0 MISMATCH):
  fresh 0+0==0; adopted-owned 0 latest page 0 (op254=800);
  owned-failed 0 (op254=900); bg stamp-failed 36+900==936 (op254=936,
  op306=1, op301=36, op289=36, bgbothDBscan=24 future op308);
  bg dec_w0/dec_h0: 0+900==900 beside op301 holding 36 (both-gate sep);
  bg nat_w0/nat_h0: 0 beside op289 charging 0 (nat sep rides gate);
  owned dec_w0/dec_h0: 36 held beside op254 falling 936->136, op253->2;
  owned nat_w0/nat_h0: 36 held beside op254 falling to 136;
  chrome bg 72+64==136 (op254=136, op306=1, op301=72).
Run once; kept in raw as the generation record.
"""
import pathlib

P = pathlib.Path("judges/multidoc/bgbothnb_route_doc_test.c")
s = P.read_text()

def rep(old, new, cnt=1):
    global s
    assert old in s, "MISSING: " + old[:160]
    s = s.replace(old, new, cnt)

# Global identifier swaps for the target op + scans (legs rewritten below
# where expected values differ; these renames are value-neutral).
s = s.replace("DOC_IMAGE_BG_BOTH_COUNT", "DOC_IMAGE_BG_BOTH_NAT_BYTES")
s = s.replace("owned_both_count_scan", "owned_both_nat_bytes_scan")
s = s.replace("bg_both_count_scan", "bg_both_nat_bytes_scan")
# The define line just created must stay 306 for op306 companion:
s = s.replace("#define DOC_IMAGE_BG_BOTH_NAT_BYTES 306u\n\n// Batch-185 background both-gated natural bytes.\n#define DOC_IMAGE_BG_BOTH_NAT_BYTES 307u",
              "#define DOC_IMAGE_BG_BOTH_COUNT 306u\n\n// Batch-185 background both-gated natural bytes.\n#define DOC_IMAGE_BG_BOTH_NAT_BYTES 307u")
# Now target-op uses were all renamed to _NAT_BYTES (define for 306 restored
# above); companion reads of op306 inserted explicitly in legs below use
# DOC_IMAGE_BG_BOTH_COUNT.

# ---- Leg 1: fresh ----
rep("""    // 1. Fresh loads: op 306 0/0 (no record at both dims), op 253 0/0,
    //    op 288 1/1, op 291 2/1, op 118 NONE on bg only, fused cores 3083/1494.""",
"""    // 1. Fresh loads: op 307 0/0 (no record at both dims), op 254 0/0,
    //    op 288 1/1, op 291 2/1, op 118 NONE on bg only, fused cores 3083/1494.""")

rep("""        check(hokka_doc_state_op(DOC_IMAGE_BG_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&""",
"""        check(hokka_doc_state_op(DOC_IMAGE_BG_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0_BOTH_COUNT_PLACEHOLDER &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&""")
# fix placeholder (kept literal below replaced immediately)
s = s.replace("== 0_BOTH_COUNT_PLACEHOLDER", "== 0")

rep("""              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) +
                  owned_both_nat_bytes_scan(DOC_PAGE) ==
                  hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) ==
                  bg_both_nat_bytes_scan(DOC_PAGE),
              "fresh loads: op 306 page 0 / chrome 0 (no both dims yet), op 253 pinned 0/0, partition 0+0==0");""",
"""              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) +
                  owned_both_nat_bytes_scan(DOC_PAGE) ==
                  hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) ==
                  bg_both_nat_bytes_scan(DOC_PAGE),
              "fresh loads: op 307 page 0 / chrome 0 (no both dims yet), op 254 pinned 0/0, partition 0+0==0");""")

# ---- Leg 2: selection independence (two checks, fresh figures 0/0) ----
s = s.replace('"op 306 identical from chrome selection (fresh figures)"',
              '"op 307 identical from chrome selection (fresh figures)"')
s = s.replace('"op 306 identical from page selection (selection-independent)"',
              '"op 307 identical from page selection (selection-independent)"')

# ---- Leg 3: owned adopted ----
rep("""    // 3. Owned adopted stamp: op 306 holds 0, op 253 climbs to 1.""",
"""    // 3. Owned adopted stamp: op 307 holds 0, op 254 climbs to 800.""")

rep("""        check(hokka_doc_state_op(DOC_IMAGE_BG_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) +
                  owned_both_nat_bytes_scan(DOC_PAGE) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) ==
                  bg_both_nat_bytes_scan(DOC_PAGE),
              "page idx0 owned adopted img7 nat20x10 dec5x8: op 306 page 0 still (owned record never counts here), op 253 pinned 1, partition 0+1==1");""",
"""        check(hokka_doc_state_op(DOC_IMAGE_BG_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) +
                  owned_both_nat_bytes_scan(DOC_PAGE) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) ==
                  bg_both_nat_bytes_scan(DOC_PAGE),
              "page idx0 owned adopted img7 nat20x10 dec5x8: op 307 page 0 still (owned record never weighs here), op 254 pinned 800, partition 0+800==800");""")

# ---- Leg 4: owned failed ----
rep("""    // 4. Owned failed stamp: op 306 holds 0, op 253 climbs to 2 (NO failed term on parent).""",
"""    // 4. Owned failed stamp: op 307 holds 0, op 254 climbs to 900 (NO failed term on parent).""")

rep("""        check(hokka_doc_state_op(DOC_IMAGE_BG_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) ==
                  bg_both_nat_bytes_scan(DOC_PAGE),
              "page idx1 owned failed img9 nat5x5 dec3x7: op 306 page 0 still, op 253 pinned 2, op 211 pinned 1");""",
"""        check(hokka_doc_state_op(DOC_IMAGE_BG_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) +
                  owned_both_nat_bytes_scan(DOC_PAGE) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) ==
                  bg_both_nat_bytes_scan(DOC_PAGE),
              "page idx1 owned failed img9 nat5x5 dec3x7: op 307 page 0 still, op 254 pinned 900, partition 0+900==900, op 211 pinned 1");""")

# ---- Leg 5: background stamp full ----
rep("""    // 5. Background stamp (failed, img 0): op 306 climbs to 1 (NO failed term
    //    here), op 253 to 3, op 289/290/294/295/296/300 climb beside it.""",
"""    // 5. Background stamp (failed, img 0): op 307 climbs to 36 (NO failed term
    //    here), op 254 to 936, op 306/289/290/294/295/296/300/301 climb beside it.""")

rep("""        check(hokka_doc_state_op(DOC_IMAGE_BG_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 3 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 936 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 268 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) +
                  owned_both_nat_bytes_scan(DOC_PAGE) ==
                  hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) &&
              hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, DOC_PAGE, 2, 0, 0) == NONE_U32_WORD,
              "page idx2 bg failed img0 nat9x1 dec2x3: op 306 page 1 (failed record still counts here; no failed term), op 253 pinned 3, partition 1+2==3");""",
"""        check(hokka_doc_state_op(DOC_IMAGE_BG_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 3 &&
              h_DOC_IMAGE_TOTAL_BOTH_NAT_BYTES_PLACEHOLDER &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) +
                  owned_both_nat_bytes_scan(DOC_PAGE) ==
                  hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) ==
                  bg_both_nat_bytes_scan(DOC_PAGE) &&
              hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, DOC_PAGE, 2, 0, 0) == NONE_U32_WORD,
              "page idx2 bg failed img0 nat9x1 dec2x3: op 307 page 36 (failed record still weighs here; no failed term), op 306/op 301 pinned 1/36 beside it, partition 36+900==936");""")
s = s.replace("h_DOC_IMAGE_TOTAL_BOTH_NAT_BYTES_PLACEHOLDER &&",
              "hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 936 &&\n              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 268 &&")

# ---- Leg 6 header comment ----
rep("""    // 6. Pinning restamps: owned img0 (holds), bg adopted img77 (holds),
    //    bg dec_w 0 (falls to 0 beside op 253; op 300 holds at 1 — both-gate
    //    separation, op 294 falls), bg dec_h 0 (holds 0), bg nat_w 0 (holds 0
    //    beside op 294 holding at 1), bg nat_h 0 (holds 0), bg restored (1),
    //    owned dec_w 0 (holds beside op 253 falling to 2; op 297 falls to 1),
    //    owned dec_h 0 (holds), owned restored, owned nat_w 0 (holds beside
    //    op 253 falling to 2), owned nat_h 0 (holds), owned restored.""",
"""    // 6. Pinning restamps: owned img0 (holds 36), bg adopted img77 (holds 36),
    //    bg dec_w 0 (falls to 0 beside op 254; op 301 holds at 36 — both-gate
    //    separation, op 306 falls to 0), bg dec_h 0 (holds 0), bg nat_w 0
    //    (holds 0 beside op 294 holding at 1; op 289 charges a zero term),
    //    bg nat_h 0 (holds 0), bg restored (36), owned dec_w 0 (holds 36
    //    beside op 254 falling to 136; op 297 falls to 1), owned dec_h 0
    //    (holds), owned restored, owned nat_w 0 (holds 36 beside op 254
    //    falling to 136), owned nat_h 0 (holds), owned restored.""")

# Leg 6.1 owned img0 restamp
rep("""        stamp_image(DOC_PAGE, 1, 1, 0, 5, 5, 3, 7);
        check(hokka_doc_state_op(DOC_IMAGE_BG_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 3 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) +
                  owned_both_nat_bytes_scan(DOC_PAGE) == 3,
              "page idx1 restamped img0: op 306 page 1 still (img_id stamps move nothing here), partition 1+2==3");""",
"""        stamp_image(DOC_PAGE, 1, 1, 0, 5, 5, 3, 7);
        check(hokka_doc_state_op(DOC_IMAGE_BG_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 3 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) +
                  owned_both_nat_bytes_scan(DOC_PAGE) == 936,
              "page idx1 restamped img0: op 307 page 36 still (img_id stamps move nothing here), partition 36+900==936");""")

# Leg 6.2 bg adopted img77
rep("""        stamp_image(DOC_PAGE, 2, 0, 77, 9, 1, 2, 3);
        check(hokka_doc_state_op(DOC_IMAGE_BG_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 3 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) +
                  owned_both_nat_bytes_scan(DOC_PAGE) == 3,
              "page idx2 bg adopted img77 not-failed: op 306 page 1 still (adopted bg record still counts here), partition 1+2==3");""",
"""        stamp_image(DOC_PAGE, 2, 0, 77, 9, 1, 2, 3);
        check(hokka_doc_state_op(DOC_IMAGE_BG_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 3 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) +
                  owned_both_nat_bytes_scan(DOC_PAGE) == 936,
              "page idx2 bg adopted img77 not-failed: op 307 page 36 still (adopted bg record still weighs here), partition 36+900==936");""")

# Leg 6.3 bg dec_w 0
rep("""        stamp_image(DOC_PAGE, 2, 1, 0, 9, 1, 0, 3);
        check(hokka_doc_state_op(DOC_IMAGE_BG_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) +
                  owned_both_nat_bytes_scan(DOC_PAGE) == 2,
              "page idx2 bg failed img0 nat9x1 dec0x3: op 306 page 0 (dec gate drops the bg record here; op 300 holds at 1 beside it, op 294 falls), partition 0+2==2");""",
"""        stamp_image(DOC_PAGE, 2, 1, 0, 9, 1, 0, 3);
        check(hokka_doc_state_op(DOC_IMAGE_BG_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) +
                  owned_both_nat_bytes_scan(DOC_PAGE) == 900,
              "page idx2 bg failed img0 nat9x1 dec0x3: op 307 page 0 (dec gate drops the bg record here; op 301 holds at 36 beside it, op 306 falls), partition 0+900==900");""")

# Leg 6.4 bg dec_h 0
rep("""        stamp_image(DOC_PAGE, 2, 1, 0, 9, 1, 2, 0);
        check(hokka_doc_state_op(DOC_IMAGE_BG_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) ==
                  bg_both_nat_bytes_scan(DOC_PAGE),
              "page idx2 bg failed img0 nat9x1 dec2x0: op 306 page 0 still (dec_h gate drops beside op 253; op 300 holds at 1)");""",
"""        stamp_image(DOC_PAGE, 2, 1, 0, 9, 1, 2, 0);
        check(hokka_doc_state_op(DOC_IMAGE_BG_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) ==
                  bg_both_nat_bytes_scan(DOC_PAGE),
              "page idx2 bg failed img0 nat9x1 dec2x0: op 307 page 0 still (dec_h gate drops beside op 254; op 301 holds at 36)");""")

# Leg 6.5 bg nat_w 0
rep("""        stamp_image(DOC_PAGE, 2, 1, 0, 0, 1, 2, 3);
        check(hokka_doc_state_op(DOC_IMAGE_BG_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) +
                  owned_both_nat_bytes_scan(DOC_PAGE) == 2,
              "page idx2 bg failed img0 nat0x1 dec2x3: op 306 page 0 still (nat gate drops the bg record here; op 288 holds at 1, op 294 holds at 1), partition 0+2==2");""",
"""        stamp_image(DOC_PAGE, 2, 1, 0, 0, 1, 2, 3);
        check(hokka_doc_state_op(DOC_IMAGE_BG_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) +
                  owned_both_nat_bytes_scan(DOC_PAGE) == 900,
              "page idx2 bg failed img0 nat0x1 dec2x3: op 307 page 0 still (nat gate drops the bg record here; op 288 holds at 1, op 294 holds at 1), partition 0+900==900");""")

# Leg 6.6 bg nat_h 0
rep("""        stamp_image(DOC_PAGE, 2, 1, 0, 9, 0, 2, 3);
        check(hokka_doc_state_op(DOC_IMAGE_BG_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) ==
                  bg_both_nat_bytes_scan(DOC_PAGE),
              "page idx2 bg failed img0 nat9x0 dec2x3: op 306 page 0 still (nat_h gate drops beside op 253)");""",
"""        stamp_image(DOC_PAGE, 2, 1, 0, 9, 0, 2, 3);
        check(hokka_doc_state_op(DOC_IMAGE_BG_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) ==
                  bg_both_nat_bytes_scan(DOC_PAGE),
              "page idx2 bg failed img0 nat9x0 dec2x3: op 307 page 0 still (nat_h gate drops beside op 254)");""")

# Leg 6.7 bg restored
rep("""        stamp_image(DOC_PAGE, 2, 1, 0, 9, 1, 2, 3);
        check(hokka_doc_state_op(DOC_IMAGE_BG_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 3 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 936 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) +
                  owned_both_nat_bytes_scan(DOC_PAGE) == 3,
              "page idx2 bg restored nat9x1 dec2x3: op 306 page 1 restored, op 289 pinned 36");""",
"""        stamp_image(DOC_PAGE, 2, 1, 0, 9, 1, 2, 3);
        check(hokka_doc_state_op(DOC_IMAGE_BG_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 3 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 936 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) +
                  owned_both_nat_bytes_scan(DOC_PAGE) == 936,
              "page idx2 bg restored nat9x1 dec2x3: op 307 page 36 restored, op 289 pinned 36");""")

# Leg 6.8 owned dec_w 0
rep("""        stamp_image(DOC_PAGE, 0, 1, 7, 20, 10, 0, 8);
        check(hokka_doc_state_op(DOC_IMAGE_BG_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 136 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 108 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) +
                  owned_both_nat_bytes_scan(DOC_PAGE) == 2,
              "page idx0 owned img7 nat20x10 dec0x8: op 306 page 1 still (owned dec stamps move nothing here; op 253 falls to 2 beside it, partition 1+1==2)");""",
"""        stamp_image(DOC_PAGE, 0, 1, 7, 20, 10, 0, 8);
        check(hokka_doc_state_op(DOC_IMAGE_BG_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 136 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 108 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) +
                  owned_both_nat_bytes_scan(DOC_PAGE) == 136,
              "page idx0 owned img7 nat20x10 dec0x8: op 307 page 36 still (owned dec stamps move nothing here; op 254 falls to 136 beside it, partition 36+100==136)");""")

# Leg 6.9 owned dec_h 0
rep("""        stamp_image(DOC_PAGE, 0, 0, 7, 20, 10, 5, 0);
        check(hokka_doc_state_op(DOC_IMAGE_BG_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) ==
                  bg_both_nat_bytes_scan(DOC_PAGE),
              "page idx0 owned img7 nat20x10 dec5x0: op 306 page 1 still (owned dec_h stamps move nothing here)");""",
"""        stamp_image(DOC_PAGE, 0, 0, 7, 20, 10, 5, 0);
        check(hokka_doc_state_op(DOC_IMAGE_BG_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) ==
                  bg_both_nat_bytes_scan(DOC_PAGE),
              "page idx0 owned img7 nat20x10 dec5x0: op 307 page 36 still (owned dec_h stamps move nothing here)");""")

# Leg 6.10 owned restored
rep("""        stamp_image(DOC_PAGE, 0, 0, 7, 20, 10, 5, 8);
        check(hokka_doc_state_op(DOC_IMAGE_BG_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 3 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_COUNT, DOC_PAGE, 0, 0, 0) == 2,
              "page idx0 owned restored nat20x10 dec5x8: op 306 page 1 still");""",
"""        stamp_image(DOC_PAGE, 0, 0, 7, 20, 10, 5, 8);
        check(hokka_doc_state_op(DOC_IMAGE_BG_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 3 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_COUNT, DOC_PAGE, 0, 0, 0) == 2,
              "page idx0 owned restored nat20x10 dec5x8: op 307 page 36 still");""")

# Leg 6.11 owned nat_w 0
rep("""        stamp_image(DOC_PAGE, 0, 1, 7, 0, 10, 5, 8);
        check(hokka_doc_state_op(DOC_IMAGE_BG_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) +
                  owned_both_nat_bytes_scan(DOC_PAGE) == 2,
              "page idx0 owned img7 nat0x10 dec5x8: op 306 page 1 still (bg both gate unaffected by owned stamps; op 253 falls to 2 beside it)");""",
"""        stamp_image(DOC_PAGE, 0, 1, 7, 0, 10, 5, 8);
        check(hokka_doc_state_op(DOC_IMAGE_BG_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) +
                  owned_both_nat_bytes_scan(DOC_PAGE) == 136,
              "page idx0 owned img7 nat0x10 dec5x8: op 307 page 36 still (bg both gate unaffected by owned stamps; op 254 falls to 136 beside it)");""")

# Leg 6.12 owned nat_h 0
rep("""        stamp_image(DOC_PAGE, 0, 0, 7, 20, 0, 5, 8);
        check(hokka_doc_state_op(DOC_IMAGE_BG_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) ==
                  bg_both_nat_bytes_scan(DOC_PAGE),
              "page idx0 owned img7 nat20x0 dec5x8: op 306 page 1 still (owned nat_h stamps move nothing here)");""",
"""        stamp_image(DOC_PAGE, 0, 0, 7, 20, 0, 5, 8);
        check(hokka_doc_state_op(DOC_IMAGE_BG_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) ==
                  bg_both_nat_bytes_scan(DOC_PAGE),
              "page idx0 owned img7 nat20x0 dec5x8: op 307 page 36 still (owned nat_h stamps move nothing here)");""")

# Leg 6.13 owned restored2
rep("""        stamp_image(DOC_PAGE, 0, 0, 7, 20, 10, 5, 8);
        check(hokka_doc_state_op(DOC_IMAGE_BG_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 3 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900,
              "page idx0 owned restored2 nat20x10 dec5x8: op 306 page 1 still, op 253 pinned 3");""",
"""        stamp_image(DOC_PAGE, 0, 0, 7, 20, 10, 5, 8);
        check(hokka_doc_state_op(DOC_IMAGE_BG_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 3 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900,
              "page idx0 owned restored2 nat20x10 dec5x8: op 307 page 36 still, op 254 pinned 936 beside op 253 pinned 3");""")

# ---- Leg 7: chrome ----
rep("""        check(hokka_doc_state_op(DOC_IMAGE_BG_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 136 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 56 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 72 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 8 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) +
                  owned_both_nat_bytes_scan(DOC_CHROME) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) +
                  owned_both_nat_bytes_scan(DOC_PAGE) == 3,
              "chrome idx0 failed img11 nat4x4 dec2x6 + idx1 bg not-failed img0 nat6x3 dec2x1: op 306 chrome 1 / page 1 still, partition 1+1==2 chrome / 1+2==3 page");""",
"""        check(hokka_doc_state_op(DOC_IMAGE_BG_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 72 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 136 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 56 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 72 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 8 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) +
                  owned_both_nat_bytes_scan(DOC_CHROME) == 136 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) +
                  owned_both_nat_bytes_scan(DOC_PAGE) == 936,
              "chrome idx0 failed img11 nat4x4 dec2x6 + idx1 bg not-failed img0 nat6x3 dec2x1: op 307 chrome 72 / page 36 still, partition 72+64==136 chrome / 36+900==936 page");""")

# ---- Leg 8: far args / unknown ----
rep("""        const uint64_t page_bg_both = hokka_doc_state_op(DOC_IMAGE_BG_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0);
        const uint64_t chrome_bg_both = hokka_doc_state_op(DOC_IMAGE_BG_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0);
        check(page_bg_both == 1 && chrome_bg_both == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_NAT_BYTES, DOC_PAGE, 4242u, 7u, 99ULL) == page_bg_both &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_NAT_BYTES, DOC_CHROME, 4242u, 7u, 99ULL) == chrome_bg_both &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_NAT_BYTES, DOC_UNKNOWN, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 4242u, 7u, 99ULL) == 3,
              "out-of-range stamp moves nothing; op 306 ignores arg1/arg2/arg_bytes (1/1); unknown doc answers 0");""",
"""        const uint64_t page_bg_both = hokka_doc_state_op(DOC_IMAGE_BG_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0);
        const uint64_t chrome_bg_both = hokka_doc_state_op(DOC_IMAGE_BG_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0);
        check(page_bg_both == 36 && chrome_bg_both == 72 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_NAT_BYTES, DOC_PAGE, 4242u, 7u, 99ULL) == page_bg_both &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_NAT_BYTES, DOC_CHROME, 4242u, 7u, 99ULL) == chrome_bg_both &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_NAT_BYTES, DOC_UNKNOWN, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 4242u, 7u, 99ULL) == 3,
              "out-of-range stamp moves nothing; op 307 ignores arg1/arg2/arg_bytes (36/72); unknown doc answers 0");""")

# ---- Leg 9: lifecycle ----
rep("""        check(hokka_doc_state_op(DOC_IMAGE_BG_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_CHROME, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, DOC_CHROME, 1, 0, 0) == NONE_U32_WORD,
              "page reset: op 306 page 0 (records cleared outright), chrome 1 still; closed-document op 118 answers 0 not NONE_U32");""",
"""        check(hokka_doc_state_op(DOC_IMAGE_BG_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 72 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_CHROME, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, DOC_CHROME, 1, 0, 0) == NONE_U32_WORD,
              "page reset: op 307 page 0 (records cleared outright), chrome 72 still; closed-document op 118 answers 0 not NONE_U32");""")

rep("""        check(hokka_doc_state_op(DOC_IMAGE_BG_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE, 0, 0, 0) == 3 &&
              hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, DOC_PAGE, 2, 0, 0) == NONE_U32_WORD &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) +
                  owned_both_nat_bytes_scan(DOC_PAGE) == 0,
              "page reload: op 306 page 0 restored (records re-registered unstamped at load), partition 0+0==0");""",
"""        check(hokka_doc_state_op(DOC_IMAGE_BG_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 72 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE, 0, 0, 0) == 3 &&
              hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, DOC_PAGE, 2, 0, 0) == NONE_U32_WORD &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) +
                  owned_both_nat_bytes_scan(DOC_PAGE) == 0,
              "page reload: op 307 page 0 restored (records re-registered unstamped at load), partition 0+0==0");""")

# Leg 10 pure-read uses variable names page_now/chrome_now with generic text; fix op ref text if any remains
s = s.replace('"pure-read control: repeated op 306 reads move nothing"',
              '"pure-read control: repeated op 307 reads move nothing"')

P.write_text(s)
print("stage2 legs done")
print("BG_BOTH_NAT_BYTES refs:", s.count("DOC_IMAGE_BG_BOTH_NAT_BYTES"))
print("BG_BOTH_COUNT refs:", s.count("DOC_IMAGE_BG_BOTH_COUNT"))
print("stale 'op 306 page' strings:", s.count("op 306 page"), "stale 'op 306 chrome':", s.count("op 306 chrome"))
print("stale owned_both_count_scan:", s.count("owned_both_count_scan"))
