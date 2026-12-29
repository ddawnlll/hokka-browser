#!/usr/bin/env python3
"""Generate owndecdec judge (batch 177) from owndecnat (batch 176) by twin-swap.

Op 299 = owned decoded-gated DECODED bytes: decoded-charge twin of op 298
(owned decoded-gated natural bytes, batch 176) on the owned dec gate, exactly as
op 296 twins op 295 on the ownerless dec gate. Partitions op 281 with op 296.
Values probe-verified in probe-batch177.c/.log (owndecDecB+bgdecDecB==op281
on every stamp: 160+0==160 adopted, 244+24==268 bg-failed, 48+8==56 chrome,
244+24==268 at owned nat_w0 beside op298=100, 84+24==108 at owned dec_w0).
Run once; kept in raw as the generation record. Output is committed and
hand-checked before the RED commit.
"""
import pathlib

src = pathlib.Path("judges/multidoc/owndecnat_route_doc_test.c").read_text()
s = src

def rep(old, new):
    global s
    assert old in s, "MISSING: " + old[:90]
    s = s.replace(old, new)

# --- File header WHY ---
rep("""// owndecnat_route_doc_test.c — the per-document owned-image
//            DECODED-GATED NATURAL BYTES resolve in the named document (batch 176)""",
"""// owndecdec_route_doc_test.c — the per-document owned-image
//            DECODED-GATED DECODED BYTES resolve in the named document (batch 177)""")

rep("""//   #206 stage 1: op 292 (batch 170) weighs owned records by
//   natural pixels with no dims gate and op 280 weighs every
//   record at decoded dims by natural pixels, but no aggregate
//   weighs the intersection: the owned records AT decoded
//   dims. A host auditing owned resources could not weigh how
//   many natural bytes of them stand decoded without an
//   op-118 scan. This sum resolves op 298 + bgDecGatedNatScan
//   == op 280 on EVERY stamp (pinned 900+36==936 page /
//   64+72==136 chrome; held at dec_w 0 and dec_h 0 on an owned
//   record where it falls beside op 280, and at nat_w 0 where
//   it charges its zero term beside op 292 falling — the
//   separations below). Pure, keyed by nothing.""",
"""//   #206 stage 1: op 293 (batch 171) weighs owned records by
//   decoded pixels with no dims gate and op 281 weighs every
//   record at decoded dims by decoded pixels, but no aggregate
//   weighs the intersection: the owned records AT decoded
//   dims. A host auditing owned resources could not weigh how
//   many decoded bytes of them stand decoded without an
//   op-118 scan. This sum resolves op 299 + bgDecGatedDecScan
//   == op 281 on EVERY stamp (pinned 244+24==268 page /
//   48+8==56 chrome; held at dec_w 0 and dec_h 0 on an owned
//   record where it falls beside op 281, and at nat_w 0 where
//   it holds beside op 298 falling — the separations below).
//   Pure, keyed by nothing.""")

# --- Header WHAT ---
rep("""//       numeric op 298 -> the OWNED decoded-gated NATURAL
//                         BYTES of the document `doc_id` names
//                         (records with dom_dense != NONE_U32
//                         AND dec_w/dec_h both nonzero — NO
//                         failed term, NO img_id term, NO
//                         nat-nonzero terms — each charging
//                         nat_w*nat_h*4 — the natural-charge
//                         twin of `owned_decoded_image_count`
//                         op 297 on the owned dec gate; this
//                         sum and op 295 partition op 280)
//   Numeric op 298 is the next free slot after numeric op 297
//   (owned decoded-gated count, batch 175); numeric ops
//   0-297 keep their exact semantics.""",
"""//       numeric op 299 -> the OWNED decoded-gated DECODED
//                         BYTES of the document `doc_id` names
//                         (records with dom_dense != NONE_U32
//                         AND dec_w/dec_h both nonzero — NO
//                         failed term, NO img_id term, NO
//                         nat-nonzero terms — each charging
//                         dec_w*dec_h*4 — the decoded-charge
//                         twin of `owned_decoded_natural_image_bytes`
//                         op 298 on the owned dec gate; this
//                         sum and op 296 partition op 281)
//   Numeric op 299 is the next free slot after numeric op 298
//   (owned decoded-gated natural bytes, batch 176); numeric ops
//   0-298 keep their exact semantics.""")

rep("""//   then requires, from EITHER selection, on every stamp:
//   op 298 page/chrome figures, op 280 read as the partition
//   parent, op 295 read as the partition twin, per-record""",
"""//   then requires, from EITHER selection, on every stamp:
//   op 299 page/chrome figures, op 281 read as the partition
//   parent, op 296 read as the partition twin, per-record""")

rep("""//   bytes, op 280 decoded-gated natural bytes, op 281
//   decoded-gated decoded bytes, op 297 owned decoded-gated
//   count, op 211 failed count, op 256""",
"""//   bytes, op 280 decoded-gated natural bytes, op 281
//   decoded-gated decoded bytes, op 297 owned decoded-gated
//   count, op 298 owned decoded-gated natural bytes, op 211
//   failed count, op 256""")

# --- Defines ---
rep("""#define DOC_IMAGE_OWNED_DEC_COUNT 297u

// Batch-176 owned decoded-gated natural bytes.
#define DOC_IMAGE_OWNED_DEC_NAT_BYTES 298u""",
"""#define DOC_IMAGE_OWNED_DEC_COUNT 297u
#define DOC_IMAGE_OWNED_DEC_NAT_BYTES 298u

// Batch-177 owned decoded-gated decoded bytes.
#define DOC_IMAGE_OWNED_DEC_DEC_BYTES 299u""")

rep("""#define DOC_IMAGE_NAT_W 113u
#define DOC_IMAGE_NAT_H 114u
#define DOC_IMAGE_DEC_W 115u
#define DOC_IMAGE_DEC_H 116u
#define DOC_IMAGE_DOM_DENSE 118u""",
"""#define DOC_IMAGE_NAT_W 113u
#define DOC_IMAGE_NAT_H 114u
#define DOC_IMAGE_DEC_W 115u
#define DOC_IMAGE_DEC_H 116u
#define DOC_IMAGE_DOM_DENSE 118u""")

# --- Fixtures ---
rep("""// Probe-verified fixtures (raw/probe-batch176.c): page bg idx2,
// chrome bg idx1; fresh cores page 1590 / chrome 1495.
static const char kPageHtml[] =
    "<!doctype html><html><head><title>page-own298</title>"
    "<style>body{background-image:url(bg298.png)}</style></head><body>"
    "<p id=pageone>hi</p><img src=page298.png><img src=page2-298.png>"
    "</body></html>";
static const char kChromeHtml[] =
    "<!doctype html><html><head><title>chrome-own298</title>"
    "<style>body{background-image:url(cbg298.png)}</style></head><body>"
    "<p id=chromex>z</p><img src=chrome298.png>"
    "</body></html>";

static const char kPageTitle[] = "page-own298";
static const char kChromeTitle[] = "chrome-own298";""",
"""// Probe-verified fixtures (raw/probe-batch177.c): page bg idx2,
// chrome bg idx1; fresh cores page 1590 / chrome 1495.
static const char kPageHtml[] =
    "<!doctype html><html><head><title>page-own299</title>"
    "<style>body{background-image:url(bg299.png)}</style></head><body>"
    "<p id=pageone>hi</p><img src=page299.png><img src=page2-299.png>"
    "</body></html>";
static const char kChromeHtml[] =
    "<!doctype html><html><head><title>chrome-own299</title>"
    "<style>body{background-image:url(cbg299.png)}</style></head><body>"
    "<p id=chromex>z</p><img src=chrome299.png>"
    "</body></html>";

static const char kPageTitle[] = "page-own299";
static const char kChromeTitle[] = "chrome-own299";""")

# --- Scan helpers: replace both natural-byte scans with decoded-byte scans ---
rep("""// Owned decoded-gated natural bytes by per-record scan — cross-check of op 298.
static uint64_t owned_dec_nat_scan(uint32_t doc_id) {
    uint64_t n = hokka_doc_state_op(DOC_IMAGE_COUNT, doc_id, 0, 0, 0);
    uint64_t sum = 0;
    for (uint64_t i = 0; i < n; i++) {
        if (hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, doc_id, (uint32_t)i, 0, 0)
                != NONE_U32_WORD &&
            hokka_doc_state_op(DOC_IMAGE_DEC_W, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_DEC_H, doc_id, (uint32_t)i, 0, 0) != 0) {
            sum += hokka_doc_state_op(DOC_IMAGE_NAT_W, doc_id, (uint32_t)i, 0, 0) *
                   hokka_doc_state_op(DOC_IMAGE_NAT_H, doc_id, (uint32_t)i, 0, 0) * 4ULL;
        }
    }
    return sum;
}

// Background decoded-gated natural bytes by per-record scan — partition twin vs op 280.
static uint64_t bg_dec_nat_scan(uint32_t doc_id) {
    uint64_t n = hokka_doc_state_op(DOC_IMAGE_COUNT, doc_id, 0, 0, 0);
    uint64_t sum = 0;
    for (uint64_t i = 0; i < n; i++) {
        if (hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, doc_id, (uint32_t)i, 0, 0)
                == NONE_U32_WORD &&
            hokka_doc_state_op(DOC_IMAGE_DEC_W, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_DEC_H, doc_id, (uint32_t)i, 0, 0) != 0) {
            sum += hokka_doc_state_op(DOC_IMAGE_NAT_W, doc_id, (uint32_t)i, 0, 0) *
                   hokka_doc_state_op(DOC_IMAGE_NAT_H, doc_id, (uint32_t)i, 0, 0) * 4ULL;
        }
    }
    return sum;
}""",
"""// Owned decoded-gated decoded bytes by per-record scan — cross-check of op 299.
static uint64_t owned_dec_dec_scan(uint32_t doc_id) {
    uint64_t n = hokka_doc_state_op(DOC_IMAGE_COUNT, doc_id, 0, 0, 0);
    uint64_t sum = 0;
    for (uint64_t i = 0; i < n; i++) {
        if (hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, doc_id, (uint32_t)i, 0, 0)
                != NONE_U32_WORD &&
            hokka_doc_state_op(DOC_IMAGE_DEC_W, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_DEC_H, doc_id, (uint32_t)i, 0, 0) != 0) {
            sum += hokka_doc_state_op(DOC_IMAGE_DEC_W, doc_id, (uint32_t)i, 0, 0) *
                   hokka_doc_state_op(DOC_IMAGE_DEC_H, doc_id, (uint32_t)i, 0, 0) * 4ULL;
        }
    }
    return sum;
}

// Background decoded-gated decoded bytes by per-record scan — partition twin vs op 281.
static uint64_t bg_dec_dec_scan(uint32_t doc_id) {
    uint64_t n = hokka_doc_state_op(DOC_IMAGE_COUNT, doc_id, 0, 0, 0);
    uint64_t sum = 0;
    for (uint64_t i = 0; i < n; i++) {
        if (hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, doc_id, (uint32_t)i, 0, 0)
                == NONE_U32_WORD &&
            hokka_doc_state_op(DOC_IMAGE_DEC_W, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_DEC_H, doc_id, (uint32_t)i, 0, 0) != 0) {
            sum += hokka_doc_state_op(DOC_IMAGE_DEC_W, doc_id, (uint32_t)i, 0, 0) *
                   hokka_doc_state_op(DOC_IMAGE_DEC_H, doc_id, (uint32_t)i, 0, 0) * 4ULL;
        }
    }
    return sum;
}""")

pathlib.Path("/tmp/owndecdec_stage1.c").write_text(s)
print("stage1 ok, len", len(s))
