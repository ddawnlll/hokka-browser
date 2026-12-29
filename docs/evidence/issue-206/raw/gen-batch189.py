#!/usr/bin/env python3
"""Batch189: transpose ownbothnb judge (op 310 nat charge) -> ownbothdb
(op 311 dec charge). Partition op311+op308==op255. Probe-verified
(probe-batch189.log, 0 MISMATCH). Run once; kept as generation record."""
import pathlib

src = pathlib.Path("judges/multidoc/ownbothnb_route_doc_test.c")
dst = pathlib.Path("judges/multidoc/ownbothdb_route_doc_test.c")
s = src.read_text()

def rep(old, new, cnt=1):
    global s
    assert old in s, "MISSING: " + old[:200]
    assert s.count(old) == cnt, f"COUNT {s.count(old)} != {cnt}: " + old[:140]
    s = s.replace(old, new, cnt)

def repall(old, new):
    global s
    assert old in s, "MISSING(all): " + old[:200]
    n = s.count(old)
    s = s.replace(old, new)
    return n

# ---- identifiers / scans (nat charge -> dec charge) ----
repall("owned_both_natbytes_scan", "@@@OWNED_SCAN@@@")
repall("bg_both_natbytes_scan", "bg_both_decbytes_scan")
repall("@@@OWNED_SCAN@@@", "owned_both_decbytes_scan")
repall("DOC_IMAGE_OWNED_BOTH_NAT_BYTES", "DOC_IMAGE_OWNED_BOTH_DEC_BYTES")
repall("DOC_IMAGE_BG_BOTH_NAT_BYTES", "@@@BG_NAT@@@")
# keep existing BG_BOTH_DEC_BYTES (308) as the partition twin; the two
# placeholder swaps below must not double-rename it.
repall("@@@BG_NAT@@@", "DOC_IMAGE_BG_BOTH_NAT_BYTES")

# scan bodies: charge nat (113/114) -> dec (115/116), both fns.
rep("""// Owned both-gated natural-bytes by per-record scan — cross-check of op 310.
static uint64_t owned_both_decbytes_scan(uint32_t doc_id) {""",
"""// Owned both-gated decoded-bytes by per-record scan — cross-check of op 311.
static uint64_t owned_both_decbytes_scan(uint32_t doc_id) {""")
rep("""// Background both-gated natural-bytes by per-record scan — partition twin
// vs op 254 (op 307 beside op 310).
static uint64_t bg_both_decbytes_scan(uint32_t doc_id) {""",
"""// Background both-gated decoded-bytes by per-record scan — partition twin
// vs op 255 (op 308 beside op 311).
static uint64_t bg_both_decbytes_scan(uint32_t doc_id) {""")
repall("""            sum += hokka_doc_state_op(DOC_IMAGE_NAT_W, doc_id, (uint32_t)i, 0, 0) *
                     hokka_doc_state_op(DOC_IMAGE_NAT_H, doc_id, (uint32_t)i, 0, 0) * 4;""",
"""            sum += hokka_doc_state_op(DOC_IMAGE_DEC_W, doc_id, (uint32_t)i, 0, 0) *
                     hokka_doc_state_op(DOC_IMAGE_DEC_H, doc_id, (uint32_t)i, 0, 0) * 4;""")

# ---- target define: add 311 beside 310 ----
rep("""// Batch-188 owned both-gated natural bytes.
#define DOC_IMAGE_OWNED_BOTH_DEC_BYTES 310u""",
"""// Batch-188 owned both-gated natural bytes.
#define DOC_IMAGE_OWNED_BOTH_NAT_BYTES 310u

// Batch-189 owned both-gated decoded bytes.
#define DOC_IMAGE_OWNED_BOTH_DEC_BYTES 311u""")

# ---- fixtures / titles: 310 -> 311 (fixture tokens only) ----
for a, b in [("cbg310.png", "cbg311.png"), ("page-bg310", "page-bg311"),
             ("bg310.png", "bg311.png"), ("page310.png", "page311.png"),
             ("page2-310.png", "page2-311.png"),
             ("chrome-bg310", "chrome-bg311"),
             ("chrome310.png", "chrome311.png")]:
    repall(a, b)
repall("probe-batch188", "probe-batch189")

# ---- header title ----
rep("ownbothnb_route_doc_test.c — the per-document owned-image\n//            BOTH-GATED NATURAL BYTES resolve in the named document (batch 188)",
    "ownbothdb_route_doc_test.c — the per-document owned-image\n//            BOTH-GATED DECODED BYTES resolve in the named document (batch 189)")

# ---- WHY block rewrite ----
rep("""//   #206 stage 1: op 310's ownerless twin op 307 (batch 185)
//   weighs the ownerless records at BOTH dims by natural
//   pixels, op 309 (batch 187) counts the OWNED records at
//   BOTH dims and op 254 weighs every record at both dims
//   without the owner split, but no aggregate weighs the OWNED
//   records at BOTH dims by natural pixels. A host auditing
//   owned resources could not weigh how many natural bytes
//   stand fully sized without an op-118 scan. This sum
//   resolves op 310 + bgBothNatBytes == op 254 on EVERY stamp
//   (pinned 900+36==936 page / 64+72==136 chrome; it falls at
//   owned dec_w 0 / dec_h 0 beside op 254 while op 307 holds
//   at 36 — the both-gate separation — and at owned nat_w 0 /
//   nat_h 0 beside op 298 holding at 100; held at bg dec/nat
//   stamps beside op 254 falling — the separations below).
//   Pure, keyed by nothing.""",
"""//   #206 stage 1: op 311's ownerless twin op 308 (batch 186)
//   weighs the ownerless records at BOTH dims by decoded
//   pixels, op 310 (batch 188) weighs the OWNED records at
//   BOTH dims by natural pixels and op 255 weighs every
//   record at both dims without the owner split, but no
//   aggregate weighs the OWNED records at BOTH dims by
//   decoded pixels. A host auditing owned resources could
//   not weigh how many decoded bytes stand fully sized
//   without an op-118 scan. This sum resolves op 311 +
//   bgBothDecBytes == op 255 on EVERY stamp (pinned
//   244+24==268 page / 48+8==56 chrome; it falls at owned
//   dec_w 0 / dec_h 0 beside op 255 while op 308 holds at
//   24 — the both-gate separation — and at owned nat_w 0 /
//   nat_h 0 beside op 299 holding at 244; held at bg dec/nat
//   stamps beside op 255 falling — the separations below).
//   Pure, keyed by nothing.""")

# ---- WHAT op description rewrite ----
rep("""//       numeric op 310 -> the OWNED both-gated NATURAL BYTES
//                         of the document `doc_id` names
//                         (records with dom_dense != NONE_U32
//                         AND nat_w/nat_h AND dec_w/dec_h all
//                         nonzero, each charging nat_w*nat_h*4
//                         — NO failed term, NO img_id term —
//                         the both-gated natural-bytes twin of
//                         `total_both_natural_image_bytes`
//                         op 254 on the owned gate, exactly as
//                         `background_both_natural_image_bytes`
//                         op 307 (batch 185) twins op 254 on
//                         the ownerless gate and this sum
//                         twins op 309 on the charge; this sum
//                         and op 307 partition op 254)
//   Numeric op 310 is the next free slot after numeric op 309
//   (owned both-gated count, batch 187); numeric ops 0-309
//   keep their exact semantics.""",
"""//       numeric op 311 -> the OWNED both-gated DECODED BYTES
//                         of the document `doc_id` names
//                         (records with dom_dense != NONE_U32
//                         AND nat_w/nat_h AND dec_w/dec_h all
//                         nonzero, each charging dec_w*dec_h*4
//                         — NO failed term, NO img_id term —
//                         the both-gated decoded-bytes twin of
//                         `total_both_decoded_image_bytes`
//                         op 255 on the owned gate, exactly as
//                         `background_both_decoded_image_bytes`
//                         op 308 (batch 186) twins op 255 on
//                         the ownerless gate and this sum
//                         twins op 310 on the charge; this sum
//                         and op 308 partition op 255)
//   Numeric op 311 is the next free slot after numeric op 310
//   (owned both-gated natural bytes, batch 188); numeric ops
//   0-310 keep their exact semantics.""")

rep("""//   op 310 page/chrome figures, op 254 read as the partition
//   parent, op 309 read as the owned count twin, op 306/op 307/
//   op 308 read as the ownerless twins,""",
"""//   op 311 page/chrome figures, op 255 read as the partition
//   parent, op 310 read as the owned natural-bytes twin, op
//   306/op 307/op 308 read as the ownerless twins,""")

rep("""//   owned natural-gated natural bytes, op 309 owned both-gated
//   count,""",
"""//   owned natural-gated natural bytes, op 309 owned both-gated
//   count, op 310 owned both-gated natural bytes, op 305 owned
//   natural-gated decoded bytes,""")

# ---- leg 1 comment ----
rep("""    // 1. Fresh loads: op 310 0/0 (no record at both dims), op 254 0/0,""",
"""    // 1. Fresh loads: op 311 0/0 (no record at both dims), op 255 0/0,""")

# ---- value transpositions (probe-batch189.log) ----
# Leg 3: adopted owned stamp: op311 160 (dec 5x8*4), op255 160; op310 stays 800.
rep("""        stamp_image(DOC_PAGE, 0, 0, 7, 20, 10, 5, 8);
        check(hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&""",
"""        stamp_image(DOC_PAGE, 0, 0, 7, 20, 10, 5, 8);
        check(hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&""")
rep("""              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) +
                  bg_both_decbytes_scan(DOC_PAGE) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  owned_both_decbytes_scan(DOC_PAGE),
              "page idx0 owned adopted img7 nat20x10 dec5x8: op 310 page 800 (adopted owned record weighs here; op 307 holds 0 beside it, op 309 counts 1 there), op 254 pinned 800, partition 800+0==800");""",
"""              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) +
                  bg_both_decbytes_scan(DOC_PAGE) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  owned_both_decbytes_scan(DOC_PAGE) &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800,
              "page idx0 owned adopted img7 nat20x10 dec5x8: op 311 page 160 (adopted owned record weighs here; op 308 holds 0 beside it, op 310 weighs 800 there), op 255 pinned 160, partition 160+0==160");""")

# Leg 4: owned failed stamp idx1: op311 244 (160+3x7*4=84), op255 244.
rep("""        stamp_image(DOC_PAGE, 1, 1, 9, 5, 5, 3, 7);
        check(hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&""",
"""        stamp_image(DOC_PAGE, 1, 1, 9, 5, 5, 3, 7);
        check(hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 244 &&""")
rep("""              hokka_doc_state_op(DOC_IMAGE_OWNED_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 1 &&""",
"""              hokka_doc_state_op(DOC_IMAGE_OWNED_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 244 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 1 &&""")
rep("""              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) +
                  bg_both_decbytes_scan(DOC_PAGE) == 900,
              "page idx1 owned failed img9 nat5x5 dec3x7: op 310 page 900 (failed owned record still weighs here; no failed term), op 254 pinned 900, op 211 pinned 1, partition 900+0==900");""",
"""              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) +
                  bg_both_decbytes_scan(DOC_PAGE) == 244,
              "page idx1 owned failed img9 nat5x5 dec3x7: op 311 page 244 (failed owned record still weighs here; no failed term), op 255 pinned 244, op 211 pinned 1, partition 244+0==244");""")

# Leg 5: bg stamp idx2: op311 holds 244; op255 268; op308 24; op307 36.
rep("""    // 5. Background stamp (failed, img 0): op 310 holds 900 (bg record never
    //    weighs here), op 254 to 936, op 306/307/308/289/290/294/300 climb beside it.""",
"""    // 5. Background stamp (failed, img 0): op 311 holds 244 (bg record never
    //    weighs here), op 255 to 268, op 306/307/308/289/290/294/300 climb beside it.""")
rep("""        stamp_image(DOC_PAGE, 2, 1, 0, 9, 1, 2, 3);
        check(hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&""",
"""        stamp_image(DOC_PAGE, 2, 1, 0, 9, 1, 2, 3);
        check(hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 244 &&""", 2)
rep("""              "page idx2 bg failed img0 nat9x1 dec2x3: op 310 page 900 still (bg record never weighs here; op 307 climbs to 36 beside it), op 254 pinned 936, partition 900+36==936");""",
"""              "page idx2 bg failed img0 nat9x1 dec2x3: op 311 page 244 still (bg record never weighs here; op 308 climbs to 24 beside it), op 255 pinned 268, partition 244+24==268");""")

dst.write_text(s)
print("gen-batch189 phase1 written")
