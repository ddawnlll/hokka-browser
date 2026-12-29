#!/usr/bin/env python3
"""Stage 2 (batch 183): transpose bgdecb legs (op 302 target) to ownnatdecb legs (op 305).

Every op-302 assertion becomes an op-305 assertion with the complementary
pinned figure, op 302 becomes the partition twin, and the scan calls swap
owners. Values are probe-verified (probe-batch183.log: ownnatdecB + op302 ==
op283 on every stamp: 0+0 fresh, 160+0==160 adopted, 244+0==244 owned-failed,
244+24==268 bg stamp, 244+0 at bg decw0/dech0, 244+0 at bg natw0/nath0 beside
op290 at 24, 244+24 restored; owned decw0/dech0 -> 84+24==108; owned
natw0/nath0 -> 84+24==108; chrome 48+8==56; reset page 0/chrome 48; reload 0).
Also keeps the ungated op-290 legs re-pinned where the bgdecb legs pinned them
(transposed companions below).
Run once over the stage-1 output; kept in raw as the generation record.
Hand-check the result before the RED commit (diff vs bgdecb must be the
transpose only: header, defines, fixtures, scans, op target + figures).
"""
import pathlib

p = pathlib.Path("judges/multidoc/ownnatdecb_route_doc_test.c")
body = p.read_text()

def rep(old, new, cnt=1):
    global body
    assert old in body, "MISSING: " + old[:140]
    body = body.replace(old, new, cnt)

# --- WHY block ---
rep("""//   #206 stage 1: op 290 (batch 168) weighs ownerless records
//   (dom_dense == NONE_U32) by decoded pixels ungated and
//   op 283 weighs every record at natural dims by decoded
//   pixels, but no aggregate weighs the intersection: the
//   ownerless records AT natural dims, by decoded pixels. A
//   host auditing background resources could not weigh how
//   many ownerless decoded bytes stand behind natural-dims
//   records without an op-118 scan. Op 302 resolves op 302 +
//   ownedNatGatedDecScan == op 283 on EVERY stamp (pinned
//   24+244==268 page / 8+48==56 chrome; held at dec_w 0 and
//   dec_h 0 where it falls beside op 283 to its zero term, at
//   nat_w 0 and nat_h 0 where it falls beside op 283 while
//   op 290 holds — the separations below). Pure, keyed by
//   nothing. Op 290 legs are re-pinned unchanged beneath.""",
"""//   #206 stage 1: op 293 (batch 171) weighs owned records
//   (dom_dense != NONE_U32) by decoded pixels with no dims gate
//   and op 302 (batch 180) weighs the ownerless records AT
//   natural dims by decoded pixels, but no aggregate weighs
//   the owned records AT natural dims by decoded pixels. A
//   host auditing owned resources could not weigh how many
//   decoded bytes of them stand behind natural-dims records
//   without an op-118 scan. This sum resolves op 305 +
//   bgNatGatedDecBytes == op 283 on EVERY stamp (pinned
//   244+24==268 page / 48+8==56 chrome; held at dec_w 0 and
//   dec_h 0 on an owned record where it falls beside op 283
//   to its zero term, and at nat_w 0 and nat_h 0 where it
//   falls beside op 283 while op 293 holds — the separations
//   below). Pure, keyed by nothing.""")

# --- WHAT op description ---
rep("""//       numeric op 290 -> the BACKGROUND-IMAGE (ownerless)
//                         DECODED-image BYTES of the document
//                         `doc_id` names (the sum of
//                         dec_w*dec_h*4 over every record with
//                         dom_dense == NONE_U32 — NO failed
//                         term, NO img_id term, NO nat-nonzero
//                         terms, NO dec-nonzero terms — the
//                         decoded-charge twin of op 289 inside
//                         the ungated family; this sum and the
//                         owned decoded bytes partition op 250)
//       numeric op 302 -> the BACKGROUND natural-gated DECODED
//                         BYTES of the document `doc_id` names
//                         (records with dom_dense == NONE_U32
//                         AND nat_w/nat_h both nonzero — NO
//                         failed term, NO img_id term, NO
//                         dec-nonzero terms — each charging
//                         dec_w*dec_h*4 — the decoded-byte twin
//                         of op 301; this sum and the owned
//                         natural-gated decoded scan partition
//                         op 283)
//   Numeric op 302 is the next free slot after numeric op 301
//   (background natural-gated natural bytes, batch 179);
//   numeric ops 0-301 keep their exact semantics.""",
"""//       numeric op 305 -> the OWNED natural-gated DECODED
//                         BYTES of the document `doc_id` names
//                         (records with dom_dense != NONE_U32
//                         AND nat_w/nat_h both nonzero — NO
//                         failed term, NO img_id term, NO
//                         dec-nonzero terms — each charging
//                         dec_w*dec_h*4 — the decoded-charge
//                         twin of `owned_natural_natural_image_bytes`
//                         op 304 (batch 182) on the owned nat
//                         gate, exactly as
//                         `background_natural_decoded_image_bytes`
//                         op 302 (batch 180) twins
//                         `background_natural_natural_image_bytes`
//                         op 301 on the ownerless nat gate; this
//                         sum and op 302 partition op 283)
//   Numeric op 305 is the next free slot after numeric op 304
//   (owned natural-gated natural bytes, batch 182); numeric
//   ops 0-304 keep their exact semantics.""")

rep("""//   op 290 page 0 / chrome 0 fresh (24/8 once the background
//   records are stamped), op 302 page/chrome figures and op 283
//   read as the partition parent (op 301 natural twin pinned
//   beside it), op 250 read as the ungated partition parent,""",
"""//   op 305 page/chrome figures, op 283 read as the partition
//   parent, op 302 read as the partition twin, op 304 pinned
//   as the natural-charge twin beside it,""")

# --- Defines ---
rep("""// Batch-179 background natural-gated natural bytes / batch-180
// natural-gated decoded twin (ops 301/302 on the nat gate).
#define DOC_IMAGE_TOTAL_NAT_COUNT 252u
#define DOC_IMAGE_TOTAL_NAT_NAT_BYTES 282u
#define DOC_IMAGE_TOTAL_NAT_DEC_BYTES 283u
#define DOC_IMAGE_OWNED_DEC_COUNT 297u
#define DOC_IMAGE_OWNED_DEC_NAT_BYTES 298u
#define DOC_IMAGE_BG_NAT_COUNT 300u
#define DOC_IMAGE_BG_NAT_NAT_BYTES 301u
#define DOC_IMAGE_BG_NAT_DEC_BYTES 302u""",
"""// Batch-178/179/180 background natural-gated family.
#define DOC_IMAGE_TOTAL_NAT_COUNT 252u
#define DOC_IMAGE_TOTAL_NAT_NAT_BYTES 282u
#define DOC_IMAGE_TOTAL_NAT_DEC_BYTES 283u
#define DOC_IMAGE_OWNED_DEC_COUNT 297u
#define DOC_IMAGE_OWNED_DEC_NAT_BYTES 298u
#define DOC_IMAGE_BG_NAT_COUNT 300u
#define DOC_IMAGE_BG_NAT_NAT_BYTES 301u
#define DOC_IMAGE_BG_NAT_DEC_BYTES 302u

// Batch-181/182 owned natural-gated count / natural bytes.
#define DOC_IMAGE_OWNED_NAT_COUNT 303u
#define DOC_IMAGE_OWNED_NAT_NAT_BYTES 304u

// Batch-183 owned natural-gated decoded bytes.
#define DOC_IMAGE_OWNED_NAT_DEC_BYTES 305u""")

# Ungated owned decoded companion (op 293) used beside op 290 pins.
rep("""// Batch-168 background-image (ownerless) decoded image bytes.
#define DOC_IMAGE_BG_DEC_BYTES 290u""",
"""// Batch-168 background-image (ownerless) decoded image bytes.
#define DOC_IMAGE_BG_DEC_BYTES 290u
#define DOC_IMAGE_OWNED_DEC_BYTES 293u""")

# --- Scan helpers: retitle + keep both (targets swap in legs) ---
rep("// Owned natural-gated decoded bytes by per-record scan — partition twin of op 302 vs op 283.",
    "// Owned natural-gated decoded bytes by per-record scan — cross-check of op 305.")
rep("// Background natural-gated decoded bytes by per-record scan — cross-check of op 302.",
    "// Background natural-gated decoded bytes by per-record scan — partition twin vs op 283.")

BG = "DOC_IMAGE_BG_NAT_DEC_BYTES"
OWN = "DOC_IMAGE_OWNED_NAT_DEC_BYTES"
TOT = "DOC_IMAGE_TOTAL_NAT_DEC_BYTES"

# --- Stage comments + legs: transpose 302 <-> 305 ---
# Fresh.
rep("""    // 1. Fresh loads: op 302 0/0 (no record at natural dims), op 283 0/0,
    //    op 301 0/0, op 290 0/0, op 288 1/1, op 291 2/1 (pinned via op 256), op 118 NONE on bg only.""",
"""    // 1. Fresh loads: op 305 0/0 (no record at natural dims), op 283 0/0,
    //    op 302 0/0, op 290 0/0, op 288 1/1, op 291 2/1 (pinned via op 256), op 118 NONE on bg only.""")
rep(f"""        check(hokka_doc_state_op({BG}, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op({BG}, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op({TOT}, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op({TOT}, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op({BG}, DOC_PAGE, 0, 0, 0) +
                  owned_nat_dec_bytes_scan(DOC_PAGE) ==
                  hokka_doc_state_op({TOT}, DOC_PAGE, 0, 0, 0) &&
              hokka_doc_state_op({BG}, DOC_PAGE, 0, 0, 0) ==
                  bg_nat_dec_bytes_scan(DOC_PAGE),
              "fresh loads: op 302 page 0 / chrome 0 (no natural dims yet), op 283 pinned 0/0, partition 0+0==0");""",
f"""        check(hokka_doc_state_op({OWN}, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op({OWN}, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op({TOT}, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op({TOT}, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op({BG}, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op({OWN}, DOC_PAGE, 0, 0, 0) +
                  hokka_doc_state_op({BG}, DOC_PAGE, 0, 0, 0) ==
                  hokka_doc_state_op({TOT}, DOC_PAGE, 0, 0, 0) &&
              hokka_doc_state_op({BG}, DOC_PAGE, 0, 0, 0) ==
                  bg_nat_dec_bytes_scan(DOC_PAGE) &&
              hokka_doc_state_op({OWN}, DOC_PAGE, 0, 0, 0) ==
                  owned_nat_dec_bytes_scan(DOC_PAGE),
              "fresh loads: op 305 page 0 / chrome 0 (no natural dims yet), op 283 pinned 0/0, partition 0+0==0");""")

# Selection independence (both legs).
rep(f"""              hokka_doc_state_op({BG}, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op({BG}, DOC_CHROME, 0, 0, 0) == 0,
              "op 302 identical from chrome selection (fresh figures)");""",
f"""              hokka_doc_state_op({OWN}, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op({OWN}, DOC_CHROME, 0, 0, 0) == 0,
              "op 305 identical from chrome selection (fresh figures)");""")
rep(f"""              hokka_doc_state_op({BG}, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op({BG}, DOC_CHROME, 0, 0, 0) == 0,
              "op 302 identical from page selection (selection-independent)");""",
f"""              hokka_doc_state_op({OWN}, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op({OWN}, DOC_CHROME, 0, 0, 0) == 0,
              "op 305 identical from page selection (selection-independent)");""")

# Stage 3: owned adopted.
rep("""    // 3. Owned adopted stamp: op 302 holds 0, op 283 climbs to 160.""",
"""    // 3. Owned adopted stamp: op 305 climbs to 160, op 283 to 160.""")
rep(f"""        check(hokka_doc_state_op({BG}, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op({BG}, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op({TOT}, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op({BG}, DOC_PAGE, 0, 0, 0) +
                  owned_nat_dec_bytes_scan(DOC_PAGE) == 160 &&
              hokka_doc_state_op({BG}, DOC_PAGE, 0, 0, 0) ==
                  bg_nat_dec_bytes_scan(DOC_PAGE),
              "page idx0 owned adopted img7 nat20x10 dec5x8: op 302 page 0 still (owned record never weighs here), op 283 pinned 160, partition 0+160==160");""",
f"""        check(hokka_doc_state_op({OWN}, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op({OWN}, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op({TOT}, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op({OWN}, DOC_PAGE, 0, 0, 0) +
                  hokka_doc_state_op({BG}, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op({OWN}, DOC_PAGE, 0, 0, 0) ==
                  owned_nat_dec_bytes_scan(DOC_PAGE),
              "page idx0 owned adopted img7 nat20x10 dec5x8: op 305 page 160, op 283 pinned 160, partition 160+0==160");""")

# Stage 4: owned failed.
rep("""    // 4. Owned failed stamp: op 302 holds 0, op 283 climbs to 244.""",
"""    // 4. Owned failed stamp: op 305 climbs to 244 (NO failed term here), op 283 to 244.""")
rep(f"""        check(hokka_doc_state_op({BG}, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op({BG}, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op({TOT}, DOC_PAGE, 0, 0, 0) == 244 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op({BG}, DOC_PAGE, 0, 0, 0) ==
                  bg_nat_dec_bytes_scan(DOC_PAGE),
              "page idx1 owned failed img9 nat5x5 dec3x7: op 302 page 0 still, op 283 pinned 244, op 211 pinned 1");""",
f"""        check(hokka_doc_state_op({OWN}, DOC_PAGE, 0, 0, 0) == 244 &&
              hokka_doc_state_op({OWN}, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op({TOT}, DOC_PAGE, 0, 0, 0) == 244 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op({OWN}, DOC_PAGE, 0, 0, 0) ==
                  owned_nat_dec_bytes_scan(DOC_PAGE),
              "page idx1 owned failed img9 nat5x5 dec3x7: op 305 page 244 (failed record still weighs here), op 283 pinned 244, op 211 pinned 1");""")

# Stage 5: background stamp.
rep("""    // 5. Background stamp (failed, img 0): op 302 climbs to 24 (NO failed term
    //    here), op 283 to 268, op 290/301 climb beside it.""",
"""    // 5. Background stamp (failed, img 0): op 305 holds 244 (ownerless
    //    record never weighs here), op 283 to 268, op 302/290/301 climb beside it.""")
rep(f"""        check(hokka_doc_state_op({BG}, DOC_PAGE, 0, 0, 0) == 24 &&
              hokka_doc_state_op({BG}, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op({TOT}, DOC_PAGE, 0, 0, 0) == 268 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 24 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op({BG}, DOC_PAGE, 0, 0, 0) +
                  owned_nat_dec_bytes_scan(DOC_PAGE) ==
                  hokka_doc_state_op({TOT}, DOC_PAGE, 0, 0, 0) &&
              hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, DOC_PAGE, 2, 0, 0) == NONE_U32_WORD,
              "page idx2 bg failed img0 nat9x1 dec2x3: op 302 page 24 (failed record still weighs here; no failed term), op 283 pinned 268, partition 24+244==268");""",
f"""        check(hokka_doc_state_op({OWN}, DOC_PAGE, 0, 0, 0) == 244 &&
              hokka_doc_state_op({OWN}, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op({TOT}, DOC_PAGE, 0, 0, 0) == 268 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op({BG}, DOC_PAGE, 0, 0, 0) == 24 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op({OWN}, DOC_PAGE, 0, 0, 0) +
                  hokka_doc_state_op({BG}, DOC_PAGE, 0, 0, 0) ==
                  hokka_doc_state_op({TOT}, DOC_PAGE, 0, 0, 0) &&
              hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, DOC_PAGE, 2, 0, 0) == NONE_U32_WORD,
              "page idx2 bg failed img0 nat9x1 dec2x3: op 305 page 244 still (ownerless record never weighs here), op 283 pinned 268, partition 244+24==268");""")

p.write_text(body)
print("stage2 part1 done")

# --- Stage 6 + chrome + lifecycle (appended; part1 wrote stages 1-5) ---
body = p.read_text()
BG = "DOC_IMAGE_BG_NAT_DEC_BYTES"
OWN = "DOC_IMAGE_OWNED_NAT_DEC_BYTES"
TOT = "DOC_IMAGE_TOTAL_NAT_DEC_BYTES"

def rep2(old, new):
    global body
    assert old in body, "MISSING2: " + old[:140]
    body = body.replace(old, new, 1)

rep2("""    // 6. Pinning restamps: owned img0 (holds), bg adopted img77 (holds),
    //    bg dec_w 0 (falls to 0 beside op 283), bg dec_h 0 (holds 0), bg nat_w 0
    //    (falls to 0 beside op 283 while op 290 holds), bg nat_h 0 (holds 0),
    //    bg restored (24), owned dec_w 0 (holds beside op 283 falling to 108),
    //    owned dec_h 0 (holds), owned restored, owned nat_w 0 (holds beside
    //    op 283 falling to 108), owned nat_h 0 (holds), owned restored.""",
"""    // 6. Pinning restamps: owned img0 (holds), bg adopted img77 (holds),
    //    bg dec_w 0 (holds; op 302 falls to its zero term beside it), bg dec_h 0
    //    (holds), bg nat_w 0 (holds beside op 302 falling, op 290 at 24),
    //    bg nat_h 0 (holds), bg restored, owned dec_w 0 (falls to 84 beside
    //    op 283 falling to 108), owned dec_h 0 (holds 84), owned restored,
    //    owned nat_w 0 (falls to 84 beside op 283, op 293 at 244), owned
    //    nat_h 0 (holds 84), owned restored.""")

legs = [
(f"""        check(hokka_doc_state_op({BG}, DOC_PAGE, 0, 0, 0) == 24 &&
              hokka_doc_state_op({TOT}, DOC_PAGE, 0, 0, 0) == 268 &&
              hokka_doc_state_op({BG}, DOC_PAGE, 0, 0, 0) +
                  owned_nat_dec_bytes_scan(DOC_PAGE) == 268,
              "page idx1 restamped img0: op 302 page 24 still (img_id stamps move nothing here), partition 24+244==268");""",
f"""        check(hokka_doc_state_op({OWN}, DOC_PAGE, 0, 0, 0) == 244 &&
              hokka_doc_state_op({TOT}, DOC_PAGE, 0, 0, 0) == 268 &&
              hokka_doc_state_op({OWN}, DOC_PAGE, 0, 0, 0) +
                  hokka_doc_state_op({BG}, DOC_PAGE, 0, 0, 0) == 268,
              "page idx1 restamped img0: op 305 page 244 still (img_id stamps move nothing here), partition 244+24==268");"""),
(f"""        check(hokka_doc_state_op({BG}, DOC_PAGE, 0, 0, 0) == 24 &&
              hokka_doc_state_op({BG}, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op({TOT}, DOC_PAGE, 0, 0, 0) == 268 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op({BG}, DOC_PAGE, 0, 0, 0) +
                  owned_nat_dec_bytes_scan(DOC_PAGE) == 268,
              "page idx2 bg adopted img77 not-failed: op 302 page 24 still (adopted bg record still weighs here), partition 24+244==268");""",
f"""        check(hokka_doc_state_op({OWN}, DOC_PAGE, 0, 0, 0) == 244 &&
              hokka_doc_state_op({OWN}, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op({TOT}, DOC_PAGE, 0, 0, 0) == 268 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op({OWN}, DOC_PAGE, 0, 0, 0) +
                  hokka_doc_state_op({BG}, DOC_PAGE, 0, 0, 0) == 268,
              "page idx2 bg adopted img77 not-failed: op 305 page 244 still (adopted bg record still never weighs here), partition 244+24==268");"""),
(f"""        check(hokka_doc_state_op({BG}, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op({TOT}, DOC_PAGE, 0, 0, 0) == 244 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&
              hokka_doc_state_op({BG}, DOC_PAGE, 0, 0, 0) +
                  owned_nat_dec_bytes_scan(DOC_PAGE) == 244,
              "page idx2 bg failed img0 nat9x1 dec0x3: op 302 page 0 (zero decoded term behind the nat gate; op 283 falls beside it), op 301 pinned 36, partition 0+244==244");""",
f"""        check(hokka_doc_state_op({OWN}, DOC_PAGE, 0, 0, 0) == 244 &&
              hokka_doc_state_op({TOT}, DOC_PAGE, 0, 0, 0) == 244 &&
              hokka_doc_state_op({BG}, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&
              hokka_doc_state_op({OWN}, DOC_PAGE, 0, 0, 0) +
                  hokka_doc_state_op({BG}, DOC_PAGE, 0, 0, 0) == 244,
              "page idx2 bg failed img0 nat9x1 dec0x3: op 305 page 244 still (bg dec_w stamps move nothing here; op 302 falls to its zero term beside it), op 301 pinned 36, partition 244+0==244");"""),
(f"""        check(hokka_doc_state_op({BG}, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op({TOT}, DOC_PAGE, 0, 0, 0) == 244 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op({BG}, DOC_PAGE, 0, 0, 0) ==
                  bg_nat_dec_bytes_scan(DOC_PAGE),
              "page idx2 bg failed img0 nat9x1 dec2x0: op 302 page 0 still (dec_h stamps ride the product here)");""",
f"""        check(hokka_doc_state_op({OWN}, DOC_PAGE, 0, 0, 0) == 244 &&
              hokka_doc_state_op({TOT}, DOC_PAGE, 0, 0, 0) == 244 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op({OWN}, DOC_PAGE, 0, 0, 0) +
                  hokka_doc_state_op({BG}, DOC_PAGE, 0, 0, 0) == 244,
              "page idx2 bg failed img0 nat9x1 dec2x0: op 305 page 244 still (bg dec_h stamps move nothing here)");"""),
(f"""        check(hokka_doc_state_op({BG}, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op({TOT}, DOC_PAGE, 0, 0, 0) == 244 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 24 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op({BG}, DOC_PAGE, 0, 0, 0) +
                  owned_nat_dec_bytes_scan(DOC_PAGE) == 244,
              "page idx2 bg failed img0 nat0x1 dec2x3: op 302 page 0 (nat gate drops the bg record here; op 290 holds at 24), partition 0+244==244");""",
f"""        check(hokka_doc_state_op({OWN}, DOC_PAGE, 0, 0, 0) == 244 &&
              hokka_doc_state_op({TOT}, DOC_PAGE, 0, 0, 0) == 244 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 24 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op({OWN}, DOC_PAGE, 0, 0, 0) +
                  hokka_doc_state_op({BG}, DOC_PAGE, 0, 0, 0) == 244,
              "page idx2 bg failed img0 nat0x1 dec2x3: op 305 page 244 still (bg nat gate drops only op 302 beside it; op 290 holds at 24), partition 244+0==244");"""),
(f"""        check(hokka_doc_state_op({BG}, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op({TOT}, DOC_PAGE, 0, 0, 0) == 244 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op({BG}, DOC_PAGE, 0, 0, 0) ==
                  bg_nat_dec_bytes_scan(DOC_PAGE),
              "page idx2 bg failed img0 nat9x0 dec2x3: op 302 page 0 still (nat_h gate drops beside op 283)");""",
f"""        check(hokka_doc_state_op({OWN}, DOC_PAGE, 0, 0, 0) == 244 &&
              hokka_doc_state_op({TOT}, DOC_PAGE, 0, 0, 0) == 244 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op({OWN}, DOC_PAGE, 0, 0, 0) ==
                  owned_nat_dec_bytes_scan(DOC_PAGE),
              "page idx2 bg failed img0 nat9x0 dec2x3: op 305 page 244 still (bg nat_h gate moves only op 302)");"""),
(f"""        check(hokka_doc_state_op({BG}, DOC_PAGE, 0, 0, 0) == 24 &&
              hokka_doc_state_op({TOT}, DOC_PAGE, 0, 0, 0) == 268 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 24 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&
              hokka_doc_state_op({BG}, DOC_PAGE, 0, 0, 0) +
                  owned_nat_dec_bytes_scan(DOC_PAGE) == 268,
              "page idx2 bg restored nat9x1 dec2x3: op 302 page 24 restored, op 301 pinned 36");""",
f"""        check(hokka_doc_state_op({OWN}, DOC_PAGE, 0, 0, 0) == 244 &&
              hokka_doc_state_op({TOT}, DOC_PAGE, 0, 0, 0) == 268 &&
              hokka_doc_state_op({BG}, DOC_PAGE, 0, 0, 0) == 24 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&
              hokka_doc_state_op({OWN}, DOC_PAGE, 0, 0, 0) +
                  hokka_doc_state_op({BG}, DOC_PAGE, 0, 0, 0) == 268,
              "page idx2 bg restored nat9x1 dec2x3: op 305 page 244 still, op 301 pinned 36");"""),
(f"""        check(hokka_doc_state_op({BG}, DOC_PAGE, 0, 0, 0) == 24 &&
              hokka_doc_state_op({TOT}, DOC_PAGE, 0, 0, 0) == 108 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&
              hokka_doc_state_op({BG}, DOC_PAGE, 0, 0, 0) +
                  owned_nat_dec_bytes_scan(DOC_PAGE) == 108,
              "page idx0 owned img7 nat20x10 dec0x8: op 302 page 24 still (bg nat gate unaffected by owned stamps; op 283 falls to 108 beside it)");""",
f"""        check(hokka_doc_state_op({OWN}, DOC_PAGE, 0, 0, 0) == 84 &&
              hokka_doc_state_op({TOT}, DOC_PAGE, 0, 0, 0) == 108 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&
              hokka_doc_state_op({OWN}, DOC_PAGE, 0, 0, 0) +
                  hokka_doc_state_op({BG}, DOC_PAGE, 0, 0, 0) == 108,
              "page idx0 owned img7 nat20x10 dec0x8: op 305 page 84 (zero decoded term behind the nat gate; op 283 falls beside it), partition 84+24==108");"""),
(f"""        check(hokka_doc_state_op({BG}, DOC_PAGE, 0, 0, 0) == 24 &&
              hokka_doc_state_op({TOT}, DOC_PAGE, 0, 0, 0) == 108 &&
              hokka_doc_state_op({BG}, DOC_PAGE, 0, 0, 0) ==
                  bg_nat_dec_bytes_scan(DOC_PAGE),
              "page idx0 owned img7 nat20x10 dec5x0: op 302 page 24 still (owned dec_h stamps move nothing here)");""",
f"""        check(hokka_doc_state_op({OWN}, DOC_PAGE, 0, 0, 0) == 84 &&
              hokka_doc_state_op({TOT}, DOC_PAGE, 0, 0, 0) == 108 &&
              hokka_doc_state_op({OWN}, DOC_PAGE, 0, 0, 0) +
                  hokka_doc_state_op({BG}, DOC_PAGE, 0, 0, 0) == 108,
              "page idx0 owned img7 nat20x10 dec5x0: op 305 page 84 still (dec_h stamps ride the product here)");"""),
(f"""        check(hokka_doc_state_op({BG}, DOC_PAGE, 0, 0, 0) == 24 &&
              hokka_doc_state_op({TOT}, DOC_PAGE, 0, 0, 0) == 268 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 268,
              "page idx0 owned restored nat20x10 dec5x8: op 302 page 24 still, op 283 pinned 268");""",
f"""        check(hokka_doc_state_op({OWN}, DOC_PAGE, 0, 0, 0) == 244 &&
              hokka_doc_state_op({TOT}, DOC_PAGE, 0, 0, 0) == 268 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 268,
              "page idx0 owned restored nat20x10 dec5x8: op 305 page 244 restored, op 283 pinned 268");"""),
(f"""        check(hokka_doc_state_op({BG}, DOC_PAGE, 0, 0, 0) == 24 &&
              hokka_doc_state_op({TOT}, DOC_PAGE, 0, 0, 0) == 108 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op({BG}, DOC_PAGE, 0, 0, 0) +
                  owned_nat_dec_bytes_scan(DOC_PAGE) == 108,
              "page idx0 owned img7 nat0x10 dec5x8: op 302 page 24 still (bg gate unaffected by owned stamps; op 283 falls to 108 beside it)");""",
f"""        check(hokka_doc_state_op({OWN}, DOC_PAGE, 0, 0, 0) == 84 &&
              hokka_doc_state_op({TOT}, DOC_PAGE, 0, 0, 0) == 108 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 244 &&
              hokka_doc_state_op({OWN}, DOC_PAGE, 0, 0, 0) +
                  hokka_doc_state_op({BG}, DOC_PAGE, 0, 0, 0) == 108,
              "page idx0 owned img7 nat0x10 dec5x8: op 305 page 84 (nat gate drops the owned record; op 293 holds at 244 beside it), partition 84+24==108");"""),
(f"""        check(hokka_doc_state_op({BG}, DOC_PAGE, 0, 0, 0) == 24 &&
              hokka_doc_state_op({TOT}, DOC_PAGE, 0, 0, 0) == 108 &&
              hokka_doc_state_op({BG}, DOC_PAGE, 0, 0, 0) ==
                  bg_nat_dec_bytes_scan(DOC_PAGE),
              "page idx0 owned img7 nat20x0 dec5x8: op 302 page 24 still (owned nat_h stamps move nothing here)");""",
f"""        check(hokka_doc_state_op({OWN}, DOC_PAGE, 0, 0, 0) == 84 &&
              hokka_doc_state_op({TOT}, DOC_PAGE, 0, 0, 0) == 108 &&
              hokka_doc_state_op({OWN}, DOC_PAGE, 0, 0, 0) +
                  hokka_doc_state_op({BG}, DOC_PAGE, 0, 0, 0) == 108,
              "page idx0 owned img7 nat20x0 dec5x8: op 305 page 84 still (nat_h gate drops beside op 283)");"""),
(f"""        check(hokka_doc_state_op({BG}, DOC_PAGE, 0, 0, 0) == 24 &&
              hokka_doc_state_op({TOT}, DOC_PAGE, 0, 0, 0) == 268 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 936,
              "page idx0 owned restored2 nat20x10 dec5x8: op 302 page 24 still, op 283 pinned 268");""",
f"""        check(hokka_doc_state_op({OWN}, DOC_PAGE, 0, 0, 0) == 244 &&
              hokka_doc_state_op({TOT}, DOC_PAGE, 0, 0, 0) == 268 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 936,
              "page idx0 owned restored2 nat20x10 dec5x8: op 305 page 244 restored, op 283 pinned 268");"""),
]
for old, new in legs:
    rep2(old, new)

# Chrome stages.
rep2(f"""        check(hokka_doc_state_op({BG}, DOC_CHROME, 0, 0, 0) == 8 &&
              hokka_doc_state_op({BG}, DOC_PAGE, 0, 0, 0) == 24 &&
              hokka_doc_state_op({TOT}, DOC_CHROME, 0, 0, 0) == 56 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 72 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 8 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op({BG}, DOC_CHROME, 0, 0, 0) +
                  owned_nat_dec_bytes_scan(DOC_CHROME) == 56 &&
              hokka_doc_state_op({BG}, DOC_PAGE, 0, 0, 0) +
                  owned_nat_dec_bytes_scan(DOC_PAGE) == 268,
              "chrome idx0 failed img11 nat4x4 dec2x6 + idx1 bg not-failed img0 nat6x3 dec2x1: op 302 chrome 8 / page 24 still, partition 8+48==56 chrome / 24+244==268 page");""",
f"""        check(hokka_doc_state_op({OWN}, DOC_CHROME, 0, 0, 0) == 48 &&
              hokka_doc_state_op({OWN}, DOC_PAGE, 0, 0, 0) == 244 &&
              hokka_doc_state_op({TOT}, DOC_CHROME, 0, 0, 0) == 56 &&
              hokka_doc_state_op({BG}, DOC_CHROME, 0, 0, 0) == 8 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 72 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 8 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op({OWN}, DOC_CHROME, 0, 0, 0) +
                  hokka_doc_state_op({BG}, DOC_CHROME, 0, 0, 0) == 56 &&
              hokka_doc_state_op({OWN}, DOC_PAGE, 0, 0, 0) +
                  hokka_doc_state_op({BG}, DOC_PAGE, 0, 0, 0) == 268,
              "chrome idx0 failed img11 nat4x4 dec2x6 + idx1 bg not-failed img0 nat6x3 dec2x1: op 305 chrome 48 / page 244 still, partition 48+8==56 chrome / 244+24==268 page");""")
rep2(f"""        check(hokka_doc_state_op({TOT}, DOC_CHROME, 0, 0, 0) == 56 &&
              hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, DOC_CHROME, 1, 0, 0) == NONE_U32_WORD &&
              hokka_doc_state_op({BG}, DOC_CHROME, 0, 0, 0) ==
                  bg_nat_dec_bytes_scan(DOC_CHROME),
              "chrome stamps: op 283 pinned 56, op 118 NONE_U32 on chrome idx1 still");""",
f"""        check(hokka_doc_state_op({TOT}, DOC_CHROME, 0, 0, 0) == 56 &&
              hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, DOC_CHROME, 1, 0, 0) == NONE_U32_WORD &&
              hokka_doc_state_op({OWN}, DOC_CHROME, 0, 0, 0) ==
                  owned_nat_dec_bytes_scan(DOC_CHROME),
              "chrome stamps: op 283 pinned 56, op 118 NONE_U32 on chrome idx1 still");""")

# Far args.
rep2(f"""        const uint64_t page_bg_nat_dec = hokka_doc_state_op({BG}, DOC_PAGE, 0, 0, 0);
        const uint64_t chrome_bg_nat_dec = hokka_doc_state_op({BG}, DOC_CHROME, 0, 0, 0);
        check(page_bg_nat_dec == 24 && chrome_bg_nat_dec == 8 &&
              hokka_doc_state_op({BG}, DOC_PAGE, 4242u, 7u, 99ULL) == page_bg_nat_dec &&
              hokka_doc_state_op({BG}, DOC_CHROME, 4242u, 7u, 99ULL) == chrome_bg_nat_dec &&
              hokka_doc_state_op({BG}, DOC_UNKNOWN, 0, 0, 0) == 0 &&
              hokka_doc_state_op({TOT}, DOC_PAGE, 4242u, 7u, 99ULL) == 268,
              "out-of-range stamp moves nothing; op 302 ignores arg1/arg2/arg_bytes (24/8); unknown doc answers 0");""",
f"""        const uint64_t page_own_nat_dec = hokka_doc_state_op({OWN}, DOC_PAGE, 0, 0, 0);
        const uint64_t chrome_own_nat_dec = hokka_doc_state_op({OWN}, DOC_CHROME, 0, 0, 0);
        check(page_own_nat_dec == 244 && chrome_own_nat_dec == 48 &&
              hokka_doc_state_op({OWN}, DOC_PAGE, 4242u, 7u, 99ULL) == page_own_nat_dec &&
              hokka_doc_state_op({OWN}, DOC_CHROME, 4242u, 7u, 99ULL) == chrome_own_nat_dec &&
              hokka_doc_state_op({OWN}, DOC_UNKNOWN, 0, 0, 0) == 0 &&
              hokka_doc_state_op({TOT}, DOC_PAGE, 4242u, 7u, 99ULL) == 268,
              "out-of-range stamp moves nothing; op 305 ignores arg1/arg2/arg_bytes (244/48); unknown doc answers 0");""")

# Lifecycle.
rep2(f"""        check(hokka_doc_state_op({BG}, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op({BG}, DOC_CHROME, 0, 0, 0) == 8 &&""",
f"""        check(hokka_doc_state_op({OWN}, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op({OWN}, DOC_CHROME, 0, 0, 0) == 48 &&""")
rep2('"page reset: op 302 page 0 (records cleared outright), chrome 8 still; closed-document op 118 answers 0 not NONE_U32");',
     '"page reset: op 305 page 0 (records cleared outright), chrome 48 still; closed-document op 118 answers 0 not NONE_U32");')
rep2(f"""        check(hokka_doc_state_op({BG}, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op({BG}, DOC_CHROME, 0, 0, 0) == 8 &&""",
f"""        check(hokka_doc_state_op({OWN}, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op({OWN}, DOC_CHROME, 0, 0, 0) == 48 &&""")
rep2(f"""              hokka_doc_state_op({BG}, DOC_PAGE, 0, 0, 0) +
                  owned_nat_dec_bytes_scan(DOC_PAGE) == 0,
              "page reload: op 302 page 0 restored (records re-registered unstamped at load), partition 0+0==0");""",
f"""              hokka_doc_state_op({OWN}, DOC_PAGE, 0, 0, 0) +
                  hokka_doc_state_op({BG}, DOC_PAGE, 0, 0, 0) == 0,
              "page reload: op 305 page 0 restored (records re-registered unstamped at load), partition 0+0==0");""")

# Pure-read control.
rep2(f"""        const uint64_t page_now = hokka_doc_state_op({BG}, DOC_PAGE, 0, 0, 0);
        const uint64_t chrome_now = hokka_doc_state_op({BG}, DOC_CHROME, 0, 0, 0);
        (void)hokka_doc_state_op({BG}, DOC_PAGE, 0, 0, 0);
        (void)hokka_doc_state_op({BG}, DOC_CHROME, 0, 0, 0);
        check(hokka_doc_state_op({BG}, DOC_PAGE, 0, 0, 0) == page_now &&
              hokka_doc_state_op({BG}, DOC_CHROME, 0, 0, 0) == chrome_now &&""",
f"""        const uint64_t page_now = hokka_doc_state_op({OWN}, DOC_PAGE, 0, 0, 0);
        const uint64_t chrome_now = hokka_doc_state_op({OWN}, DOC_CHROME, 0, 0, 0);
        (void)hokka_doc_state_op({OWN}, DOC_PAGE, 0, 0, 0);
        (void)hokka_doc_state_op({OWN}, DOC_CHROME, 0, 0, 0);
        check(hokka_doc_state_op({OWN}, DOC_PAGE, 0, 0, 0) == page_now &&
              hokka_doc_state_op({OWN}, DOC_CHROME, 0, 0, 0) == chrome_now &&""")
rep2('"pure-read control: repeated op 302 reads move nothing");',
     '"pure-read control: repeated op 305 reads move nothing");')

p.write_text(body)
print("stage2 part2 done; remaining BG refs:", body.count("DOC_IMAGE_BG_NAT_DEC_BYTES"))
