#!/usr/bin/env python3
"""Generate ownnatb2 judge (batch 182) from bgnatb judge (batch 179) by owner-swap.

Op 304 = owned natural-gated NATURAL BYTES: byte-charge twin of op 303 on the
owned nat gate, exactly as op 301 twins op 300 on the ownerless nat gate.
Partitions op 282 with op 301 -- mirroring batch 179 (bgnatB 301 + owned scan
== total nat-gated nat bytes 282).
Values probe-verified in probe-batch182.c/.log (ownnatB + op301 == op282 on
every stamp: 0+0 fresh, 800+0==800 adopted, 900+0==900 owned-failed,
900+36==936 bg stamp, 900+36 at bg decw0/dech0, 900+0==900 at bg natw0/nath0,
100+36==136 owned natw0/nath0, 64+72==136 chrome).
For byte cells the judge's scan cross-check IS the expected value, so the
stored bgnatb legs are re-pinned with op304 substituted symmetrically.
Run once; kept in raw as the generation record. Output is committed and
hand-checked before the RED commit.
"""
import pathlib

src = pathlib.Path("judges/multidoc/bgnatb_route_doc_test.c").read_text()
body = src

def rep(old, new, cnt=1):
    global body
    assert old in body, "MISSING: " + old[:120]
    body = body.replace(old, new, cnt)

# File header title.
rep("""// bgnatb_route_doc_test.c — the per-document background-image
//            NATURAL-GATED NATURAL BYTES resolve in the named document (batch 179)""",
"""// ownnatb2_route_doc_test.c — the per-document owned-image
//            NATURAL-GATED NATURAL BYTES resolve in the named document (batch 182)""")

# WHY block.
rep("""//   #206 stage 1: op 289 (batch 167) weighs ownerless records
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
//   nothing.""",
"""//   #206 stage 1: op 292 (batch 170) weighs owned records
//   (dom_dense != NONE_U32) by natural pixels with no dims gate
//   and op 301 (batch 179) weighs the ownerless records AT
//   natural dims by natural pixels, but no aggregate weighs
//   the owned records AT natural dims by natural pixels. A host
//   auditing owned resources could not weigh how many natural
//   bytes of them stand at natural size without an op-118 scan.
//   This sum resolves op 304 + bgNatGatedNatBytes == op 282 on
//   EVERY stamp (pinned 900+36==936 page / 64+72==136 chrome;
//   held at nat_w 0 and nat_h 0 on an owned record where it
//   falls beside op 282, and at dec_w 0 where it holds beside
//   op 297/298 falling — the separations below). Pure, keyed by
//   nothing.""")

# WHAT op description.
rep("""//       numeric op 301 -> the BACKGROUND natural-gated NATURAL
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
//   0-300 keep their exact semantics.""",
"""//       numeric op 304 -> the OWNED natural-gated NATURAL
//                         BYTES of the document `doc_id` names
//                         (records with dom_dense != NONE_U32
//                         AND nat_w/nat_h both nonzero — NO
//                         failed term, NO img_id term, NO dec
//                         terms — each charging nat_w*nat_h*4
//                         — the natural-gated natural-byte twin
//                         of `owned_image_count` op 291 on the
//                         owned gate and the byte twin of
//                         op 303; this sum and op 301 partition
//                         op 282)
//   Numeric op 304 is the next free slot after numeric op 303
//   (owned natural-gated count, batch 181); numeric ops
//   0-303 keep their exact semantics.""")

# WHAT companions list: swap 301/282 roles, add op 303 + op 302 companions.
rep("""//   op 301 page/chrome figures, op 282 read as the partition
//   parent, per-record op 118 pinning the ownerless word on the""",
"""//   op 304 page/chrome figures, op 282 read as the partition
//   parent, op 301 read as the partition twin, per-record
//   op 118 pinning the ownerless word on the""")

rep("""//   op 300 background natural-gated count, op 251 decoded-gated""",
"""//   op 300 background natural-gated count, op 302 background
//   natural-gated decoded bytes, op 303 owned natural-gated
//   count, op 251 decoded-gated""")

# Defines: keep 300/301/302, add 303 companion, add 304 target.
rep("""// Batch-179 background natural-gated natural bytes.
#define DOC_IMAGE_BG_NAT_NAT_BYTES 301u""",
"""// Batch-178/179/180 background natural-gated family.
#define DOC_IMAGE_BG_NAT_NAT_BYTES 301u
#define DOC_IMAGE_BG_NAT_DEC_BYTES 302u

// Batch-181 owned natural-gated count.
#define DOC_IMAGE_OWNED_NAT_COUNT 303u

// Batch-182 owned natural-gated natural bytes.
#define DOC_IMAGE_OWNED_NAT_NAT_BYTES 304u""")

# Fixtures.
rep("// Probe-verified fixtures (raw/probe-batch179.c): page bg idx2,",
    "// Probe-verified fixtures (raw/probe-batch182.c): page bg idx2,")
rep("""    "<!doctype html><html><head><title>page-bg301</title>"
    "<style>body{background-image:url(bg301.png)}</style></head><body>"
    "<p id=pageone>hi</p><img src=page301.png><img src=page2-301.png>"
    "</body></html>";""",
"""    "<!doctype html><html><head><title>page-own304</title>"
    "<style>body{background-image:url(bg304.png)}</style></head><body>"
    "<p id=pageone>hi</p><img src=page304.png><img src=page2-304.png>"
    "</body></html>";""")
rep("""    "<!doctype html><html><head><title>chrome-bg301</title>"
    "<style>body{background-image:url(cbg301.png)}</style></head><body>"
    "<p id=chromex>z</p><img src=chrome301.png>"
    "</body></html>";""",
"""    "<!doctype html><html><head><title>chrome-own304</title>"
    "<style>body{background-image:url(cbg304.png)}</style></head><body>"
    "<p id=chromex>z</p><img src=chrome304.png>"
    "</body></html>";""")
rep('static const char kPageTitle[] = "page-bg301";',
    'static const char kPageTitle[] = "page-own304";')
rep('static const char kChromeTitle[] = "chrome-bg301";',
    'static const char kChromeTitle[] = "chrome-own304";')
rep("""#define PAGE_CORE_FRESH    1589ULL
#define CHROME_CORE_FRESH  1494ULL""",
"""#define PAGE_CORE_FRESH    1590ULL
#define CHROME_CORE_FRESH  1495ULL""")

# Scan helpers: transpose. Replace both function bodies wholesale.
import re
start = body.index("// Background natural-gated natural bytes by per-record scan")
end = body.index("int main(int argc, char **argv) {")
new_scans = """// Owned natural-gated natural bytes by per-record scan — cross-check of op 304.
static uint64_t owned_nat_nat_bytes_scan(uint32_t doc_id) {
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

// Background natural-gated natural bytes by per-record scan — partition twin vs op 282.
static uint64_t bg_nat_nat_bytes_scan(uint32_t doc_id) {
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
}

"""
body = body[:start] + new_scans + body[end:]

out = pathlib.Path("judges/multidoc/ownnatb2_route_doc_test.c")
out.write_text(body)
print("stage1 copied bgnatb ->", out)
