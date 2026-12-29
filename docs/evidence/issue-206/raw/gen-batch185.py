#!/usr/bin/env python3
"""Transpose bgbothc (op 306 count) judge -> bgbothnb (op 307 natural bytes) judge.

Keeps the bgbothc body/stamps verbatim apart from: target op 306 -> op 307,
count scan -> natural-bytes scan, fixtures bg306 -> bg307, and per-leg
expected values (probe-batch185: bgbothNB=36 full stamp / 72 chrome /
0 at bg dec_w0/dec_h0/nat_w0/nat_h0; partition vs op 254).
Run once; kept in raw as the generation record (stage 2 below rewrites legs).
"""
import pathlib

P = pathlib.Path("judges/multidoc/bgbothnb_route_doc_test.c")
s = P.read_text()

def rep(old, new, cnt=1):
    global s
    assert old in s, "MISSING: " + old[:140]
    s = s.replace(old, new, cnt)

# File name / header title
rep("bgbothc_route_doc_test.c — the per-document background-image\n//            BOTH-GATED COUNT resolve in the named document (batch 184)",
    "bgbothnb_route_doc_test.c — the per-document background-image\n//            BOTH-GATED NATURAL BYTES resolve in the named document (batch 185)")

# WHY block (lines 6-20 of bgbothc)
rep("""//   #206 stage 1: op 288 (batch 166) counts ownerless records
//   (dom_dense == NONE_U32) with no dims gate, op 300 (batch 178)
//   counts the ownerless records at natural dims and op 294
//   (batch 172) counts them at decoded dims, but no aggregate
//   counts the ownerless records at BOTH dims, and op 253 counts
//   every record at both dims without the owner split. A host
//   auditing background resources could not weigh how many of
//   them stand fully sized without an op-118 scan. This count
//   resolves op 306 + ownedBothGatedCount == op 253 on EVERY
//   stamp (pinned 1+2==3 page / 1+1==2 chrome; it falls at bg
//   dec_w 0 / dec_h 0 beside op 253 while op 300 holds at 1 —
//   the both-gate separation — and at bg nat_w 0 / nat_h 0 beside
//   op 294 holding at 1; held at owned dec/nat stamps beside
//   op 253 falling — the separations below). Pure, keyed by nothing.""",
"""//   #206 stage 1: op 288 (batch 166) counts ownerless records
//   (dom_dense == NONE_U32) with no dims gate, op 306 (batch 184)
//   counts the ownerless records at BOTH dims and op 254 weighs
//   every record at both dims without the owner split, but no
//   aggregate weighs the ownerless records at both dims by
//   natural pixels. A host auditing background resources could
//   not weigh how many natural bytes of them stand fully sized
//   without an op-118 scan. This sum resolves
//   op 307 + ownedBothGatedNaturalBytes == op 254 on EVERY
//   stamp (pinned 36+900==936 page / 72+64==136 chrome; it falls
//   at bg dec_w 0 / dec_h 0 beside op 254 while op 301 holds
//   at 36 — the both-gate separation — and at bg nat_w 0 /
//   nat_h 0 beside op 289 charging a zero term; held at owned
//   dec/nat stamps beside op 254 falling — the separations
//   below). Pure, keyed by nothing.""")

# WHAT op description
rep("""//       numeric op 306 -> the BACKGROUND both-gated COUNT of
//                         the document `doc_id` names (records
//                         with dom_dense == NONE_U32 AND
//                         nat_w/nat_h AND dec_w/dec_h all
//                         nonzero — NO failed term, NO img_id
//                         term — the both-gated count twin of
//                         `background_image_count` op 288 on
//                         the ownerless gate; this count and
//                         the owned both-gated scan
//                         partition op 253)
//   Numeric op 306 is the next free slot after numeric op 305
//   (owned natural-gated decoded bytes, batch 183); numeric ops
//   0-305 keep their exact semantics.""",
"""//       numeric op 307 -> the BACKGROUND both-gated NATURAL
//                         BYTES of the document `doc_id` names
//                         (records with dom_dense == NONE_U32
//                         AND nat_w/nat_h AND dec_w/dec_h all
//                         nonzero — NO failed term, NO img_id
//                         term — each charging nat_w*nat_h*4 —
//                         the both-gated natural-bytes twin of
//                         `total_both_natural_image_bytes`
//                         op 254 on the ownerless gate; this
//                         sum and the owned both-gated scan
//                         partition op 254)
//   Numeric op 307 is the next free slot after numeric op 306
//   (background both-gated count, batch 184); numeric ops
//   0-306 keep their exact semantics.""")

# WHAT fixture/companion paragraph bits mentioning op 306/op 253 as target
rep("""//   then requires, from EITHER selection, on every stamp:
//   op 306 page/chrome figures, op 253 read as the partition
//   parent, op 254/op 255 read as the both-gated charge twins,""",
"""//   then requires, from EITHER selection, on every stamp:
//   op 307 page/chrome figures, op 254 read as the partition
//   parent, op 253/op 255 read as the both-gated count and
//   decoded-charge twins,""")

rep("""//   natural bytes, op 299 owned decoded-gated decoded bytes,
//   op 251 decoded-gated count, op 280 decoded-gated natural
//   bytes, op 281 decoded-gated decoded bytes, op 211 failed
//   count, op 256 unfailed count), far-args identity,""",
"""//   natural bytes, op 299 owned decoded-gated decoded bytes,
//   op 300 ownerless natural-gated count, op 301 ownerless
//   natural-gated natural bytes, op 302 ownerless natural-
//   gated decoded bytes, op 306 ownerless both-gated count,
//   op 253 total both-gated count, op 255 total both-gated
//   decoded bytes, op 251 decoded-gated count, op 280
//   decoded-gated natural bytes, op 281 decoded-gated decoded
//   bytes, op 211 failed count, op 256 unfailed count),
//   far-args identity,""")

# defines: add 306 already there? bgbothc defines 306 as BG_BOTH_COUNT; keep, add 307
rep("""// Batch-184 background both-gated count.
#define DOC_IMAGE_BG_BOTH_COUNT 306u""",
"""// Batch-184 background both-gated count.
#define DOC_IMAGE_BG_BOTH_COUNT 306u

// Batch-185 background both-gated natural bytes.
#define DOC_IMAGE_BG_BOTH_NAT_BYTES 307u""")

# fixtures
rep("raw/probe-batch184.c", "raw/probe-batch185.c")
rep("page-bg306", "page-bg307", 1)
rep("bg306.png", "bg307.png", 1)
rep("page306.png", "page307.png", 1)
rep("page2-306.png", "page2-307.png", 1)
rep("chrome-bg306", "chrome-bg307", 1)
rep("cbg306.png", "cbg307.png", 1)
rep("chrome306.png", "chrome307.png", 1)
rep('static const char kPageTitle[] = "page-bg306";', 'static const char kPageTitle[] = "page-bg307";')
rep('static const char kChromeTitle[] = "chrome-bg306";', 'static const char kChromeTitle[] = "chrome-bg307";')

# scans: owned_both_count_scan -> owned both natural-bytes scan; bg scan likewise
rep("""// Owned both-gated count by per-record scan — partition twin vs op 253.
static uint64_t owned_both_count_scan(uint32_t doc_id) {
    uint64_t n = hokka_doc_state_op(DOC_IMAGE_COUNT, doc_id, 0, 0, 0);
    uint64_t sum = 0;
    for (uint64_t i = 0; i < n; i++) {
        if (hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, doc_id, (uint32_t)i, 0, 0)
                != NONE_U32_WORD &&
            hokka_doc_state_op(DOC_IMAGE_NAT_W, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_NAT_H, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_DEC_W, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_DEC_H, doc_id, (uint32_t)i, 0, 0) != 0) {
            sum += 1;
        }
    }
    return sum;
}""",
"""// Owned both-gated natural bytes by per-record scan — partition twin vs op 254.
static uint64_t owned_both_nat_bytes_scan(uint32_t doc_id) {
    uint64_t n = hokka_doc_state_op(DOC_IMAGE_COUNT, doc_id, 0, 0, 0);
    uint64_t sum = 0;
    for (uint64_t i = 0; i < n; i++) {
        if (hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, doc_id, (uint32_t)i, 0, 0)
                != NONE_U32_WORD &&
            hokka_doc_state_op(DOC_IMAGE_NAT_W, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_NAT_H, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_DEC_W, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_DEC_H, doc_id, (uint32_t)i, 0, 0) != 0) {
            sum += hokka_doc_state_op(DOC_IMAGE_NAT_W, doc_id, (uint32_t)i, 0, 0) *
                   hokka_doc_state_op(DOC_IMAGE_NAT_H, doc_id, (uint32_t)i, 0, 0) * 4;
        }
    }
    return sum;
}""")

rep("""// Background both-gated count by per-record scan — cross-check of op 306.
static uint64_t bg_both_count_scan(uint32_t doc_id) {
    uint64_t n = hokka_doc_state_op(DOC_IMAGE_COUNT, doc_id, 0, 0, 0);
    uint64_t sum = 0;
    for (uint64_t i = 0; i < n; i++) {
        if (hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, doc_id, (uint32_t)i, 0, 0)
                == NONE_U32_WORD &&
            hokka_doc_state_op(DOC_IMAGE_NAT_W, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_NAT_H, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_DEC_W, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_DEC_H, doc_id, (uint32_t)i, 0, 0) != 0) {
            sum += 1;
        }
    }
    return sum;
}""",
"""// Background both-gated natural bytes by per-record scan — cross-check of op 307.
static uint64_t bg_both_nat_bytes_scan(uint32_t doc_id) {
    uint64_t n = hokka_doc_state_op(DOC_IMAGE_COUNT, doc_id, 0, 0, 0);
    uint64_t sum = 0;
    for (uint64_t i = 0; i < n; i++) {
        if (hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, doc_id, (uint32_t)i, 0, 0)
                == NONE_U32_WORD &&
            hokka_doc_state_op(DOC_IMAGE_NAT_W, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_NAT_H, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_DEC_W, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_DEC_H, doc_id, (uint32_t)i, 0, 0) != 0) {
            sum += hokka_doc_state_op(DOC_IMAGE_NAT_W, doc_id, (uint32_t)i, 0, 0) *
                   hokka_doc_state_op(DOC_IMAGE_NAT_H, doc_id, (uint32_t)i, 0, 0) * 4;
        }
    }
    return sum;
}""")

P.write_text(s)
print("stage1 header/scans done; legs still bgbothc-shaped (stage2 next)")
print("remaining BG_BOTH_COUNT refs:", s.count("DOC_IMAGE_BG_BOTH_COUNT"))
print("owned_both_count_scan refs:", s.count("owned_both_count_scan"))
print("bg_both_count_scan refs:", s.count("bg_both_count_scan"))
