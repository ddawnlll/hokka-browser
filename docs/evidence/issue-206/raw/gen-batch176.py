#!/usr/bin/env python3
"""Generate owndecnat judge (batch 176) from owndecc (batch 175) by twin-swap.

Op 298 = owned decoded-gated NATURAL bytes: natural-charge twin of op 297
(owned decoded-gated count, batch 175) on the owned dec gate, exactly as
op 295 twins op 294 on the ownerless dec gate. Partitions op 280 with op 295.
Values probe-verified in probe-batch176.c/.log (owndecNatB+bgdecNatB==op280
on every stamp: 800+0==800 adopted, 900+36==936 bg-failed, 64+72==136 chrome,
100+36==136 at owned nat_w0, 100+36==136 at owned dec_w0/dec_h0).
Run once; kept in raw as the generation record. Output is committed and
hand-checked before the RED commit.
"""
import pathlib

src = pathlib.Path("judges/multidoc/owndecc_route_doc_test.c").read_text()
s = src

def rep(old, new):
    global s
    assert old in s, "MISSING: " + old[:90]
    s = s.replace(old, new)

# --- File header WHY ---
rep("""// owndecc_route_doc_test.c — the per-document owned-image
//            DECODED-GATED COUNT resolve in the named document (batch 175)""",
"""// owndecnat_route_doc_test.c — the per-document owned-image
//            DECODED-GATED NATURAL BYTES resolve in the named document (batch 176)""")

rep("""//   #206 stage 1: op 291 (batch 169) counts owned records
//   (dom_dense != NONE_U32) with no dims gate and op 294
//   (batch 172) counts the ownerless records AT decoded dims,
//   but no aggregate counts the owned records AT decoded dims.
//   A host auditing owned resources could not weigh how many
//   of them stand decoded without an op-118 scan. This count
//   resolves op 297 + bgDecGatedCount == op 251 on EVERY stamp
//   (pinned 2+1==3 page / 1+1==2 chrome; held at dec_w 0 and
//   dec_h 0 on an owned record where it falls beside op 251,
//   and at nat_w 0 where it holds beside op 292 falling — the
//   separations below). Pure, keyed by nothing.""",
"""//   #206 stage 1: op 292 (batch 170) weighs owned records by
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
//   separations below). Pure, keyed by nothing.""")

# --- Header WHAT ---
rep("""//       numeric op 297 -> the OWNED decoded-gated COUNT of
//                         the document `doc_id` names (records
//                         with dom_dense != NONE_U32 AND
//                         dec_w/dec_h both nonzero — NO failed
//                         term, NO img_id term, NO nat terms —
//                         the owned dec-gated count complement
//                         of `background_decoded_image_count`
//                         op 294 on the owned gate; this count
//                         and op 294 partition op 251)
//   Numeric op 297 is the next free slot after numeric op 296
//   (background decoded-gated decoded bytes, batch 174);
//   numeric ops 0-296 keep their exact semantics.""",
"""//       numeric op 298 -> the OWNED decoded-gated NATURAL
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
//   0-297 keep their exact semantics.""")

rep("""//   then requires, from EITHER selection, on every stamp:
//   op 297 page/chrome figures, op 251 read as the partition
//   parent, op 294 read as the partition twin, per-record""",
"""//   then requires, from EITHER selection, on every stamp:
//   op 298 page/chrome figures, op 280 read as the partition
//   parent, op 295 read as the partition twin, per-record""")

rep("""//   natural bytes, op 296 ownerless decoded-gated decoded
//   bytes, op 280 decoded-gated natural bytes, op 281
//   decoded-gated decoded bytes, op 211 failed count, op 256""",
"""//   natural bytes, op 296 ownerless decoded-gated decoded
//   bytes, op 280 decoded-gated natural bytes, op 281
//   decoded-gated decoded bytes, op 297 owned decoded-gated
//   count, op 211 failed count, op 256""")

# --- Defines ---
rep("""#define DOC_IMAGE_BG_DEC_DEC_BYTES 296u

// Batch-175 owned decoded-gated count.
#define DOC_IMAGE_OWNED_DEC_COUNT 297u""",
"""#define DOC_IMAGE_BG_DEC_DEC_BYTES 296u
#define DOC_IMAGE_OWNED_DEC_COUNT 297u

// Batch-176 owned decoded-gated natural bytes.
#define DOC_IMAGE_OWNED_DEC_NAT_BYTES 298u""")

rep("""#define DOC_IMAGE_DEC_W 115u
#define DOC_IMAGE_DEC_H 116u
#define DOC_IMAGE_DOM_DENSE 118u""",
"""#define DOC_IMAGE_NAT_W 113u
#define DOC_IMAGE_NAT_H 114u
#define DOC_IMAGE_DEC_W 115u
#define DOC_IMAGE_DEC_H 116u
#define DOC_IMAGE_DOM_DENSE 118u""")

# --- Fixtures ---
rep("""// Probe-verified fixtures (raw/probe-batch175.c): page bg idx2,
// chrome bg idx1; fresh cores page 1590 / chrome 1495.
static const char kPageHtml[] =
    "<!doctype html><html><head><title>page-own297</title>"
    "<style>body{background-image:url(bg297.png)}</style></head><body>"
    "<p id=pageone>hi</p><img src=page297.png><img src=page2-297.png>"
    "</body></html>";
static const char kChromeHtml[] =
    "<!doctype html><html><head><title>chrome-own297</title>"
    "<style>body{background-image:url(cbg297.png)}</style></head><body>"
    "<p id=chromex>z</p><img src=chrome297.png>"
    "</body></html>";

static const char kPageTitle[] = "page-own297";
static const char kChromeTitle[] = "chrome-own297";""",
"""// Probe-verified fixtures (raw/probe-batch176.c): page bg idx2,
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
static const char kChromeTitle[] = "chrome-own298";""")

# --- Scan helpers: replace both count scans with natural-byte scans ---
rep("""// Owned decoded-gated count by per-record scan — cross-check of op 297.
static uint64_t owned_dec_count_scan(uint32_t doc_id) {
    uint64_t n = hokka_doc_state_op(DOC_IMAGE_COUNT, doc_id, 0, 0, 0);
    uint64_t sum = 0;
    for (uint64_t i = 0; i < n; i++) {
        if (hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, doc_id, (uint32_t)i, 0, 0)
                != NONE_U32_WORD &&
            hokka_doc_state_op(DOC_IMAGE_DEC_W, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_DEC_H, doc_id, (uint32_t)i, 0, 0) != 0) {
            sum += 1;
        }
    }
    return sum;
}

// Background decoded-gated count by per-record scan — partition twin vs op 251.
static uint64_t bg_dec_count_scan(uint32_t doc_id) {
    uint64_t n = hokka_doc_state_op(DOC_IMAGE_COUNT, doc_id, 0, 0, 0);
    uint64_t sum = 0;
    for (uint64_t i = 0; i < n; i++) {
        if (hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, doc_id, (uint32_t)i, 0, 0)
                == NONE_U32_WORD &&
            hokka_doc_state_op(DOC_IMAGE_DEC_W, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_DEC_H, doc_id, (uint32_t)i, 0, 0) != 0) {
            sum += 1;
        }
    }
    return sum;
}""",
"""// Owned decoded-gated natural bytes by per-record scan — cross-check of op 298.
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
}""")

pathlib.Path("/tmp/owndecnat_stage1.c").write_text(s)
print("stage1 ok, len", len(s))
