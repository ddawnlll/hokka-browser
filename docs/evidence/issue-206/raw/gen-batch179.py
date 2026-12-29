#!/usr/bin/env python3
"""Generate bgnatb judge (batch 179) from bgnatc (batch 178) by count->byte twin-swap.

Op 301 = background natural-gated NATURAL BYTES: natural-charge twin of op 300
(background natural-gated count, batch 178) on the ownerless nat gate, exactly as
op 289 twins op 288 on the ownerless gate. Partitions op 282 with the owned
natural-gated scan -- mirroring batch 176 (owndecnat 298 + bgdecnat 295 == 280).
Values probe-verified in probe-batch179.c/.log (bgnatB + ownnatB == op282 on
every stamp: 0+800==800 adopted, 36+900==936 bg stamp, 0+900==900 at bg nat_w0/
nat_h0, 72+64==136 chrome; holds through bg dec_w0/dec_h0, owned dec/nat stamps).
Run once; kept in raw as the generation record. Output is committed and
hand-checked before the RED commit.
"""
import pathlib

src = pathlib.Path("judges/multidoc/bgnatc_route_doc_test.c").read_text()
s = src

def rep(old, new):
    global s
    assert old in s, "MISSING: " + old[:90]
    s = s.replace(old, new)

# --- File header WHY/WHAT file line ---
rep("""// bgnatc_route_doc_test.c — the per-document background-image
//            NATURAL-GATED COUNT resolve in the named document (batch 178)""",
"""// bgnatb_route_doc_test.c — the per-document background-image
//            NATURAL-GATED NATURAL BYTES resolve in the named document (batch 179)""")

rep("""//   #206 stage 1: op 288 (batch 166) counts ownerless records
//   (dom_dense == NONE_U32) with no dims gate and op 252 counts
//   every record at natural dims, but no aggregate counts the
//   intersection: the ownerless records AT natural dims. A host
//   auditing background resources could not weigh how many of
//   them stand at natural size without an op-118 scan. This count
//   resolves op 300 + ownedNatGatedCount == op 252 on EVERY
//   stamp (pinned 1+2==3 page / 1+1==2 chrome; held at nat_w 0
//   and nat_h 0 where it falls beside op 252, and at dec_w 0
//   where it holds beside op 294/295 falling — the separations
//   below). Pure, keyed by nothing.""",
"""//   #206 stage 1: op 289 (batch 167) weighs ownerless records
//   (dom_dense == NONE_U32) by natural pixels with no dims gate
//   and op 282 weighs every record at natural dims by natural
//   pixels, but no aggregate weighs the intersection: the
//   ownerless records AT natural dims, by natural pixels. A host
//   auditing background resources could not weigh how many
//   natural bytes of them stand at natural size without an
//   op-118 scan. This sum resolves op 301 + ownedNatGatedNatScan
//   == op 282 on EVERY stamp (pinned 36+900==936 page /
//   72+64==136 chrome; held at nat_w 0 and nat_h 0 where it
//   falls beside op 282, and at dec_w 0 where it holds beside
//   op 294/295 falling — the separations below). Pure, keyed by
//   nothing.""")

rep("""//       numeric op 300 -> the BACKGROUND natural-gated COUNT of
//                         the document `doc_id` names (records
//                         with dom_dense == NONE_U32 AND
//                         nat_w/nat_h both nonzero — NO failed
//                         term, NO img_id term, NO dec terms —
//                         the natural-gated count twin of
//                         `background_image_count` op 288 on
//                         the ownerless gate; this count and
//                         the owned natural-gated scan
//                         partition op 252)
//   Numeric op 300 is the next free slot after numeric op 299
//   (owned decoded-gated decoded bytes, batch 177); numeric ops
//   0-299 keep their exact semantics.""",
"""//       numeric op 301 -> the BACKGROUND natural-gated NATURAL
//                         BYTES of the document `doc_id` names
//                         (records with dom_dense == NONE_U32
//                         AND nat_w/nat_h both nonzero — NO
//                         failed term, NO img_id term, NO dec
//                         terms — each charging nat_w*nat_h*4
//                         — the natural-gated natural-byte twin
//                         of `background_image_count` op 288 on
//                         the ownerless gate and the byte twin
//                         of op 300; this sum and the owned
//                         natural-gated scan partition op 282)
//   Numeric op 301 is the next free slot after numeric op 300
//   (background natural-gated count, batch 178); numeric ops
//   0-300 keep their exact semantics.""")

rep("""//   op 300 page/chrome figures, op 252 read as the partition
//   parent, per-record op 118 pinning the ownerless word on the""",
"""//   op 301 page/chrome figures, op 282 read as the partition
//   parent, per-record op 118 pinning the ownerless word on the""")

rep("""//   owned decoded-gated count, op 298 owned decoded-gated
//   natural bytes, op 299 owned decoded-gated decoded bytes,
//   op 251 decoded-gated count, op 280 decoded-gated natural
//   bytes, op 281 decoded-gated decoded bytes, op 211 failed
//   count, op 256 unfailed count), far-args identity,""",
"""//   owned decoded-gated count, op 298 owned decoded-gated
//   natural bytes, op 299 owned decoded-gated decoded bytes,
//   op 300 background natural-gated count, op 251 decoded-gated
//   count, op 280 decoded-gated natural bytes, op 281
//   decoded-gated decoded bytes, op 283 natural-gated decoded
//   bytes, op 211 failed count, op 256 unfailed count),
//   far-args identity,""")

# --- Defines ---
rep("""#define DOC_IMAGE_TOTAL_NAT_COUNT 252u""",
"""#define DOC_IMAGE_TOTAL_NAT_COUNT 252u
#define DOC_IMAGE_TOTAL_NAT_NAT_BYTES 282u
#define DOC_IMAGE_TOTAL_NAT_DEC_BYTES 283u""")

rep("""// Batch-178 background natural-gated count.
#define DOC_IMAGE_BG_NAT_COUNT 300u""",
"""#define DOC_IMAGE_BG_NAT_COUNT 300u

// Batch-179 background natural-gated natural bytes.
#define DOC_IMAGE_BG_NAT_NAT_BYTES 301u""")

# --- Fixtures ---
rep("""// Probe-verified fixtures (raw/probe-batch178.c): page bg idx2,
// chrome bg idx1; fresh cores page 1589 / chrome 1494.""",
"""// Probe-verified fixtures (raw/probe-batch179.c): page bg idx2,
// chrome bg idx1; fresh cores page 1589 / chrome 1494.""")

s = s.replace("page-bg300", "page-bg301").replace("chrome-bg300", "chrome-bg301")
s = s.replace("bg300.png", "bg301.png").replace("cbg300.png", "cbg301.png")
s = s.replace("page300.png", "page301.png").replace("page2-300.png", "page2-301.png")
s = s.replace("chrome300.png", "chrome301.png")

# --- Scans: replace whole helper block ---
rep("""// Owned natural-gated count by per-record scan — partition twin of op 300 vs op 252.
static uint64_t owned_nat_count_scan(uint32_t doc_id) {
    uint64_t n = hokka_doc_state_op(DOC_IMAGE_COUNT, doc_id, 0, 0, 0);
    uint64_t sum = 0;
    for (uint64_t i = 0; i < n; i++) {
        if (hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, doc_id, (uint32_t)i, 0, 0)
                != NONE_U32_WORD &&
            hokka_doc_state_op(DOC_IMAGE_NAT_W, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_NAT_H, doc_id, (uint32_t)i, 0, 0) != 0) {
            sum += 1;
        }
    }
    return sum;
}

// Background natural-gated count by per-record scan — cross-check of op 300.
static uint64_t bg_nat_count_scan(uint32_t doc_id) {
    uint64_t n = hokka_doc_state_op(DOC_IMAGE_COUNT, doc_id, 0, 0, 0);
    uint64_t sum = 0;
    for (uint64_t i = 0; i < n; i++) {
        if (hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, doc_id, (uint32_t)i, 0, 0)
                == NONE_U32_WORD &&
            hokka_doc_state_op(DOC_IMAGE_NAT_W, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_NAT_H, doc_id, (uint32_t)i, 0, 0) != 0) {
            sum += 1;
        }
    }
    return sum;
}""",
"""// Owned natural-gated natural bytes by per-record scan — partition twin of op 301 vs op 282.
static uint64_t owned_nat_bytes_scan(uint32_t doc_id) {
    uint64_t n = hokka_doc_state_op(DOC_IMAGE_COUNT, doc_id, 0, 0, 0);
    uint64_t sum = 0;
    for (uint64_t i = 0; i < n; i++) {
        if (hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, doc_id, (uint32_t)i, 0, 0)
                != NONE_U32_WORD &&
            hokka_doc_state_op(DOC_IMAGE_NAT_W, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_NAT_H, doc_id, (uint32_t)i, 0, 0) != 0) {
            sum += hokka_doc_state_op(DOC_IMAGE_NAT_W, doc_id, (uint32_t)i, 0, 0) *
                   hokka_doc_state_op(DOC_IMAGE_NAT_H, doc_id, (uint32_t)i, 0, 0) * 4;
        }
    }
    return sum;
}

// Background natural-gated natural bytes by per-record scan — cross-check of op 301.
static uint64_t bg_nat_bytes_scan(uint32_t doc_id) {
    uint64_t n = hokka_doc_state_op(DOC_IMAGE_COUNT, doc_id, 0, 0, 0);
    uint64_t sum = 0;
    for (uint64_t i = 0; i < n; i++) {
        if (hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, doc_id, (uint32_t)i, 0, 0)
                == NONE_U32_WORD &&
            hokka_doc_state_op(DOC_IMAGE_NAT_W, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_NAT_H, doc_id, (uint32_t)i, 0, 0) != 0) {
            sum += hokka_doc_state_op(DOC_IMAGE_NAT_W, doc_id, (uint32_t)i, 0, 0) *
                   hokka_doc_state_op(DOC_IMAGE_NAT_H, doc_id, (uint32_t)i, 0, 0) * 4;
        }
    }
    return sum;
}""")

out = pathlib.Path("judges/multidoc/bgnatb_route_doc_test.c")
out.write_text(s)
print("stage1 bgnatc -> bgnatb:", out, len(s))
