#!/usr/bin/env python3
"""Stage 2 (batch 182): transpose bgnatb legs to ownnatb2 legs.

The stage-1 file is bgnatb (op 301 target) verbatim apart from header/defines/
fixtures and an appended duplicate owned scan. This script performs the
symmetric transpose mirroring batch 181 (ownnatc from bgnatc): every op-301
assertion becomes an op-304 assertion with the complementary pinned figure,
op 301 becomes the partition twin, and the scan calls swap owners. Values are
probe-verified (probe-batch182.log: ownnatB + op301 == op282 on every stamp).
Also folds the duplicate pre-existing owned scan into ONE helper
(owned_nat_bytes_scan, kept) and renames the appended copy away, then drops it.
Run once over the stage-1 output; kept in raw as the generation record.
Hand-check the result before the RED commit (diff vs bgnatb must be the
transpose only: header, defines, fixtures, scans, op target + figures).
"""
import pathlib, re

p = pathlib.Path("judges/multidoc/ownnatb2_route_doc_test.c")
body = p.read_text()

def rep(old, new, cnt=1):
    global body
    assert old in body, "MISSING: " + old[:140]
    body = body.replace(old, new, cnt)

def repall(old, new):
    global body
    assert old in body, "MISSING-ALL: " + old[:140]
    body = body.replace(old, new)

# --- drop the duplicated appended owned scan (keep owned_nat_bytes_scan) ---
start = body.index("// Owned natural-gated natural bytes by per-record scan — cross-check of op 304.")
end = body.index("// Background natural-gated natural bytes by per-record scan — partition twin vs op 282.")
body = body[:start] + body[end:]

# The kept owned scan comment currently reads 'partition twin of op 301';
# retitle it as the cross-check of op 304.
rep("// Owned natural-gated natural bytes by per-record scan — partition twin of op 301 vs op 282.",
    "// Owned natural-gated natural bytes by per-record scan — cross-check of op 304.")

# --- ledger fuse comment: cores are 1590/1495 now (probe-batch182) ---
rep('"fresh loads: op 19 fuses the probe cores exactly (3083/1494)");',
    '"fresh loads: op 19 fuses the probe cores exactly (3085/1495)");')

# --- stage comments + check messages: transpose 301 <-> 304 figures ---
# Fresh (stage 1 comment).
rep("""    // 1. Fresh loads: op 301 0/0 (no record at natural dims), op 282 0/0,
    //    op 300 0/0, op 288 1/1, op 291 2/1, op 118 NONE on bg only.""",
"""    // 1. Fresh loads: op 304 0/0 (no record at natural dims), op 282 0/0,
    //    op 300 0/0, op 288 1/1, op 291 2/1, op 118 NONE on bg only.""")

# Fresh check: 301 reads -> 304 target + 301 twin pin; partition form swaps.
rep("""        check(hokka_doc_state_op(DOC_IMAGE_BG_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) +
                  owned_nat_bytes_scan(DOC_PAGE) ==
                  hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) ==
                  bg_nat_bytes_scan(DOC_PAGE),
              "fresh loads: op 301 page 0 / chrome 0 (no natural dims yet), op 282 pinned 0/0, partition 0+0==0");""",
"""        check(hokka_doc_state_op(DOC_IMAGE_OWNED_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) +
                  hokka_doc_state_op(DOC_IMAGE_BG_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) ==
                  hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) ==
                  owned_nat_bytes_scan(DOC_PAGE),
              "fresh loads: op 304 page 0 / chrome 0 (no natural dims yet), op 282 pinned 0/0, partition 0+0==0");""")

# Selection independence (both legs).
rep("""              hokka_doc_state_op(DOC_IMAGE_BG_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "op 301 identical from chrome selection (fresh figures)");""",
"""              hokka_doc_state_op(DOC_IMAGE_OWNED_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "op 304 identical from chrome selection (fresh figures)");""")
rep("""              hokka_doc_state_op(DOC_IMAGE_BG_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "op 301 identical from page selection (selection-independent)");""",
"""              hokka_doc_state_op(DOC_IMAGE_OWNED_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "op 304 identical from page selection (selection-independent)");""")

# Stage 3: owned adopted.
rep("""    // 3. Owned adopted stamp: op 301 holds 0, op 282 climbs to 800.""",
"""    // 3. Owned adopted stamp: op 304 climbs to 800, op 282 to 800.""")
rep("""        check(hokka_doc_state_op(DOC_IMAGE_BG_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) +
                  owned_nat_bytes_scan(DOC_PAGE) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) ==
                  bg_nat_bytes_scan(DOC_PAGE),
              "page idx0 owned adopted img7 nat20x10 dec5x8: op 301 page 0 still (owned record never weighs here), op 282 pinned 800, partition 0+800==800");""",
"""        check(hokka_doc_state_op(DOC_IMAGE_OWNED_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) +
                  owned_nat_bytes_scan(DOC_PAGE) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) ==
                  owned_nat_bytes_scan(DOC_PAGE),
              "page idx0 owned adopted img7 nat20x10 dec5x8: op 304 page 800, op 282 pinned 800, partition 800+0==800");""")

# Stage 4: owned failed.
rep("""    // 4. Owned failed stamp: op 301 holds 0, op 282 climbs to 900 (NO failed term on parent).""",
"""    // 4. Owned failed stamp: op 304 climbs to 900 (NO failed term here), op 282 to 900.""")
rep("""        check(hokka_doc_state_op(DOC_IMAGE_BG_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) ==
                  bg_nat_bytes_scan(DOC_PAGE),
              "page idx1 owned failed img9 nat5x5 dec3x7: op 301 page 0 still, op 282 pinned 900, op 211 pinned 1");""",
"""        check(hokka_doc_state_op(DOC_IMAGE_OWNED_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) ==
                  owned_nat_bytes_scan(DOC_PAGE),
              "page idx1 owned failed img9 nat5x5 dec3x7: op 304 page 900 (failed record still weighs here), op 282 pinned 900, op 211 pinned 1");""")

# Stage 5: background stamp.
rep("""    // 5. Background stamp (failed, img 0): op 301 climbs to 36 (NO failed term
    //    here), op 282 to 936, op 289/294/295 climb beside it.""",
"""    // 5. Background stamp (failed, img 0): op 304 holds 900 (ownerless
    //    record never weighs here), op 282 to 936, op 301/289/294/295 climb beside it.""")
rep("""        check(hokka_doc_state_op(DOC_IMAGE_BG_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 936 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) +
                  owned_nat_bytes_scan(DOC_PAGE) ==
                  hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) &&
              hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, DOC_PAGE, 2, 0, 0) == NONE_U32_WORD,
              "page idx2 bg failed img0 nat9x1 dec2x3: op 301 page 36 (failed record still weighs here; no failed term), op 282 pinned 936, partition 36+900==936");""",
"""        check(hokka_doc_state_op(DOC_IMAGE_OWNED_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 936 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) +
                  hokka_doc_state_op(DOC_IMAGE_BG_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) ==
                  hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) &&
              hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, DOC_PAGE, 2, 0, 0) == NONE_U32_WORD,
              "page idx2 bg failed img0 nat9x1 dec2x3: op 304 page 900 still (ownerless record never weighs here), op 282 pinned 936, partition 900+36==936");""")

# Stage 6 comment header.
rep("""    // 6. Pinning restamps: owned img0 (holds), bg adopted img77 (holds),
    //    bg dec_w 0 (holds; op 294/295 fall), bg dec_h 0 (holds), bg nat_w 0
    //    (falls to 0 beside op 282), bg nat_h 0 (holds 0), bg restored (36),
    //    owned dec_w 0 (holds beside op 297 falling), owned dec_h 0 (holds),
    //    owned restored, owned nat_w 0 (holds beside op 282 falling to 136),
    //    owned nat_h 0 (holds), owned restored.""",
"""    // 6. Pinning restamps: owned img0 (holds), bg adopted img77 (holds),
    //    bg dec_w 0 (holds; op 294/295 fall), bg dec_h 0 (holds), bg nat_w 0
    //    (holds beside op 301 falling), bg nat_h 0 (holds), bg restored,
    //    owned dec_w 0 (holds beside op 297 falling), owned dec_h 0 (holds),
    //    owned restored, owned nat_w 0 (falls to 100 beside op 282),
    //    owned nat_h 0 (holds 100), owned restored.""")

legs = [
# idx1 restamp img0
("""        check(hokka_doc_state_op(DOC_IMAGE_BG_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 936 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) +
                  owned_nat_bytes_scan(DOC_PAGE) == 936,
              "page idx1 restamped img0: op 301 page 36 still (img_id stamps move nothing here), partition 36+900==936");""",
"""        check(hokka_doc_state_op(DOC_IMAGE_OWNED_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 936 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) +
                  hokka_doc_state_op(DOC_IMAGE_BG_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 936,
              "page idx1 restamped img0: op 304 page 900 still (img_id stamps move nothing here), partition 900+36==936");"""),
# bg adopted img77
("""        check(hokka_doc_state_op(DOC_IMAGE_BG_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 936 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) +
                  owned_nat_bytes_scan(DOC_PAGE) == 936,
              "page idx2 bg adopted img77 not-failed: op 301 page 36 still (adopted bg record still weighs here), partition 36+900==936");""",
"""        check(hokka_doc_state_op(DOC_IMAGE_OWNED_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 936 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) +
                  hokka_doc_state_op(DOC_IMAGE_BG_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 936,
              "page idx2 bg adopted img77 not-failed: op 304 page 900 still (adopted bg record still never weighs here), partition 900+36==936");"""),
# bg decw0
("""        check(hokka_doc_state_op(DOC_IMAGE_BG_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 936 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) +
                  owned_nat_bytes_scan(DOC_PAGE) == 936,
              "page idx2 bg failed img0 nat9x1 dec0x3: op 301 page 36 still (no dec term here; op 294 falls beside it), op 288 pinned 1, partition 36+900==936");""",
"""        check(hokka_doc_state_op(DOC_IMAGE_OWNED_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 936 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) +
                  hokka_doc_state_op(DOC_IMAGE_BG_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 936,
              "page idx2 bg failed img0 nat9x1 dec0x3: op 304 page 900 still (bg dec_w stamps move nothing here; op 294/295 fall beside it), op 288 pinned 1, partition 900+36==936");"""),
# bg dech0
("""        check(hokka_doc_state_op(DOC_IMAGE_BG_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 936 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) ==
                  bg_nat_bytes_scan(DOC_PAGE),
              "page idx2 bg failed img0 nat9x1 dec2x0: op 301 page 36 still (dec_h stamps move nothing here), partition 36+900==936");""",
"""        check(hokka_doc_state_op(DOC_IMAGE_OWNED_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 936 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) +
                  hokka_doc_state_op(DOC_IMAGE_BG_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 936,
              "page idx2 bg failed img0 nat9x1 dec2x0: op 304 page 900 still (bg dec_h stamps move nothing here), partition 900+36==936");"""),
# bg natw0
("""        check(hokka_doc_state_op(DOC_IMAGE_BG_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) +
                  owned_nat_bytes_scan(DOC_PAGE) == 900,
              "page idx2 bg failed img0 nat0x1 dec2x3: op 301 page 0 (nat gate drops the bg record here; op 288 holds at 1), partition 0+900==900");""",
"""        check(hokka_doc_state_op(DOC_IMAGE_OWNED_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) +
                  hokka_doc_state_op(DOC_IMAGE_BG_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900,
              "page idx2 bg failed img0 nat0x1 dec2x3: op 304 page 900 still (bg nat gate drops only op 301 beside it; op 288 holds at 1), partition 900+0==900");"""),
# bg nath0
("""        check(hokka_doc_state_op(DOC_IMAGE_BG_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) ==
                  bg_nat_bytes_scan(DOC_PAGE),
              "page idx2 bg failed img0 nat9x0 dec2x3: op 301 page 0 still (nat_h gate drops beside op 282)");""",
"""        check(hokka_doc_state_op(DOC_IMAGE_OWNED_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) +
                  hokka_doc_state_op(DOC_IMAGE_BG_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900,
              "page idx2 bg failed img0 nat9x0 dec2x3: op 304 page 900 still (bg nat_h gate moves only op 301)");"""),
# bg restored
("""        check(hokka_doc_state_op(DOC_IMAGE_BG_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 936 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) +
                  owned_nat_bytes_scan(DOC_PAGE) == 936,
              "page idx2 bg restored nat9x1 dec2x3: op 301 page 36 restored, op 289 pinned 36");""",
"""        check(hokka_doc_state_op(DOC_IMAGE_OWNED_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 936 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) +
                  hokka_doc_state_op(DOC_IMAGE_BG_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 936,
              "page idx2 bg restored nat9x1 dec2x3: op 304 page 900 still, op 289 pinned 36");"""),
# owned decw0
("""        check(hokka_doc_state_op(DOC_IMAGE_BG_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 936 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) +
                  owned_nat_bytes_scan(DOC_PAGE) == 936,
              "page idx0 owned img7 nat20x10 dec0x8: op 301 page 36 still (owned dec stamps move nothing here; op 297 falls to 1 beside it)");""",
"""        check(hokka_doc_state_op(DOC_IMAGE_OWNED_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 936 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) +
                  hokka_doc_state_op(DOC_IMAGE_BG_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 936,
              "page idx0 owned img7 nat20x10 dec0x8: op 304 page 900 still (NO dec term gates this sum; op 297 falls to 1 beside it)");"""),
# owned dech0
("""        check(hokka_doc_state_op(DOC_IMAGE_BG_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 936 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) ==
                  bg_nat_bytes_scan(DOC_PAGE),
              "page idx0 owned img7 nat20x10 dec5x0: op 301 page 36 still (owned dec_h stamps move nothing here)");""",
"""        check(hokka_doc_state_op(DOC_IMAGE_OWNED_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 936 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) +
                  hokka_doc_state_op(DOC_IMAGE_BG_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 936,
              "page idx0 owned img7 nat20x10 dec5x0: op 304 page 900 still (owned dec_h stamps move nothing here)");"""),
# owned restored (op283 pin)
("""        check(hokka_doc_state_op(DOC_IMAGE_BG_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 936 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 268,
              "page idx0 owned restored nat20x10 dec5x8: op 301 page 36 still, op 283 pinned 268");""",
"""        check(hokka_doc_state_op(DOC_IMAGE_OWNED_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 936 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 268,
              "page idx0 owned restored nat20x10 dec5x8: op 304 page 900 restored, op 283 pinned 268");"""),
# owned natw0
("""        check(hokka_doc_state_op(DOC_IMAGE_BG_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 136 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) +
                  owned_nat_bytes_scan(DOC_PAGE) == 136,
              "page idx0 owned img7 nat0x10 dec5x8: op 301 page 36 still (bg nat gate unaffected by owned stamps; op 282 falls to 136 beside it)");""",
"""        check(hokka_doc_state_op(DOC_IMAGE_OWNED_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 136 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) +
                  hokka_doc_state_op(DOC_IMAGE_BG_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 136,
              "page idx0 owned img7 nat0x10 dec5x8: op 304 page 100 (nat gate drops the owned record; op 292 holds at 100 beside it), partition 100+36==136");"""),
# owned nath0
("""        check(hokka_doc_state_op(DOC_IMAGE_BG_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 136 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) ==
                  bg_nat_bytes_scan(DOC_PAGE),
              "page idx0 owned img7 nat20x0 dec5x8: op 301 page 36 still (owned nat_h stamps move nothing here)");""",
"""        check(hokka_doc_state_op(DOC_IMAGE_OWNED_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 136 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) +
                  hokka_doc_state_op(DOC_IMAGE_BG_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 136,
              "page idx0 owned img7 nat20x0 dec5x8: op 304 page 100 still (nat_h gate drops beside op 282)");"""),
# owned restored2
("""        check(hokka_doc_state_op(DOC_IMAGE_BG_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 936 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900,
              "page idx0 owned restored2 nat20x10 dec5x8: op 301 page 36 still, op 282 pinned 936");""",
"""        check(hokka_doc_state_op(DOC_IMAGE_OWNED_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 936 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900,
              "page idx0 owned restored2 nat20x10 dec5x8: op 304 page 900 restored, op 282 pinned 936");"""),
# chrome stamps (two checks)
("""        check(hokka_doc_state_op(DOC_IMAGE_BG_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 72 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 136 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 72 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 8 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) +
                  owned_nat_bytes_scan(DOC_CHROME) == 136 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) +
                  owned_nat_bytes_scan(DOC_PAGE) == 936,
              "chrome idx0 failed img11 nat4x4 dec2x6 + idx1 bg not-failed img0 nat6x3 dec2x1: op 301 chrome 72 / page 36 still, partition 72+64==136 chrome / 36+900==936 page");""",
"""        check(hokka_doc_state_op(DOC_IMAGE_OWNED_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 136 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 72 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 8 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) +
                  hokka_doc_state_op(DOC_IMAGE_BG_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 136 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) +
                  hokka_doc_state_op(DOC_IMAGE_BG_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 936,
              "chrome idx0 failed img11 nat4x4 dec2x6 + idx1 bg not-failed img0 nat6x3 dec2x1: op 304 chrome 64 / page 900 still, partition 64+72==136 chrome / 900+36==936 page");"""),
("""        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 136 &&
              hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, DOC_CHROME, 1, 0, 0) == NONE_U32_WORD &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) ==
                  bg_nat_bytes_scan(DOC_CHROME),
              "chrome stamps: op 282 pinned 136, op 118 NONE_U32 on chrome idx1 still");""",
"""        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 136 &&
              hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, DOC_CHROME, 1, 0, 0) == NONE_U32_WORD &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) ==
                  owned_nat_bytes_scan(DOC_CHROME),
              "chrome stamps: op 282 pinned 136, op 118 NONE_U32 on chrome idx1 still");"""),
# far-args
("""        const uint64_t page_bg_nat = hokka_doc_state_op(DOC_IMAGE_BG_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0);
        const uint64_t chrome_bg_nat = hokka_doc_state_op(DOC_IMAGE_BG_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0);
        check(page_bg_nat == 36 && chrome_bg_nat == 72 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_NAT_BYTES, DOC_PAGE, 4242u, 7u, 99ULL) == page_bg_nat &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_NAT_BYTES, DOC_CHROME, 4242u, 7u, 99ULL) == chrome_bg_nat &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_NAT_BYTES, DOC_UNKNOWN, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_NAT_BYTES, DOC_PAGE, 4242u, 7u, 99ULL) == 936,
              "out-of-range stamp moves nothing; op 301 ignores arg1/arg2/arg_bytes (36/72); unknown doc answers 0");""",
"""        const uint64_t page_own_nat = hokka_doc_state_op(DOC_IMAGE_OWNED_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0);
        const uint64_t chrome_own_nat = hokka_doc_state_op(DOC_IMAGE_OWNED_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0);
        check(page_own_nat == 900 && chrome_own_nat == 64 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_NAT_NAT_BYTES, DOC_PAGE, 4242u, 7u, 99ULL) == page_own_nat &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_NAT_NAT_BYTES, DOC_CHROME, 4242u, 7u, 99ULL) == chrome_own_nat &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_NAT_NAT_BYTES, DOC_UNKNOWN, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_NAT_BYTES, DOC_PAGE, 4242u, 7u, 99ULL) == 936,
              "out-of-range stamp moves nothing; op 304 ignores arg1/arg2/arg_bytes (900/64); unknown doc answers 0");"""),
# reset
("""        check(hokka_doc_state_op(DOC_IMAGE_BG_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 72 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_CHROME, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, DOC_CHROME, 1, 0, 0) == NONE_U32_WORD,
              "page reset: op 301 page 0 (records cleared outright), chrome 72 still; closed-document op 118 answers 0 not NONE_U32");""",
"""        check(hokka_doc_state_op(DOC_IMAGE_OWNED_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_CHROME, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, DOC_CHROME, 1, 0, 0) == NONE_U32_WORD,
              "page reset: op 304 page 0 (records cleared outright), chrome 64 still; closed-document op 118 answers 0 not NONE_U32");"""),
# reload
("""        check(hokka_doc_state_op(DOC_IMAGE_BG_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 72 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE, 0, 0, 0) == 3 &&
              hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, DOC_PAGE, 2, 0, 0) == NONE_U32_WORD &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) +
                  owned_nat_bytes_scan(DOC_PAGE) == 0,
              "page reload: op 301 page 0 restored (records re-registered unstamped at load), partition 0+0==0");""",
"""        check(hokka_doc_state_op(DOC_IMAGE_OWNED_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE, 0, 0, 0) == 3 &&
              hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, DOC_PAGE, 2, 0, 0) == NONE_U32_WORD &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) +
                  hokka_doc_state_op(DOC_IMAGE_BG_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0,
              "page reload: op 304 page 0 restored (records re-registered unstamped at load), partition 0+0==0");"""),
# pure-read
("""        const uint64_t page_now = hokka_doc_state_op(DOC_IMAGE_BG_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0);
        const uint64_t chrome_now = hokka_doc_state_op(DOC_IMAGE_BG_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0);
        (void)hokka_doc_state_op(DOC_IMAGE_BG_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0);
        (void)hokka_doc_state_op(DOC_IMAGE_BG_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0);
        check(hokka_doc_state_op(DOC_IMAGE_BG_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == page_now &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == chrome_now &&""",
"""        const uint64_t page_now = hokka_doc_state_op(DOC_IMAGE_OWNED_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0);
        const uint64_t chrome_now = hokka_doc_state_op(DOC_IMAGE_OWNED_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0);
        (void)hokka_doc_state_op(DOC_IMAGE_OWNED_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0);
        (void)hokka_doc_state_op(DOC_IMAGE_OWNED_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0);
        check(hokka_doc_state_op(DOC_IMAGE_OWNED_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == page_now &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == chrome_now &&"""),
]
for old, new in legs:
    rep(old, new)

repall('"pure-read control: repeated op 301 reads move nothing"',
       '"pure-read control: repeated op 304 reads move nothing"')

# Sanity: no stale target references remain in legs (301 may remain only as twin).
assert "op 301 page" not in body and "op 301 chrome" not in body, "stale 301 target leg"
assert body.count("DOC_IMAGE_OWNED_NAT_NAT_BYTES") >= 20

p.write_text(body)
print("stage2 transposed ->", p, "lines", body.count("\n"))
