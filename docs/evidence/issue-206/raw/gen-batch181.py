#!/usr/bin/env python3
"""Generate ownnatc judge (batch 181) from bgnatc judge (batch 178) by owner-swap.

Op 303 = owned natural-gated COUNT: count twin of op 291 on the nat gate,
exactly as op 297 twins op 291 on the dec gate. Partitions op 252 with op 300 --
mirroring batch 178 (bgnatC 300 + ownnatC scan == total nat-gated count 252)
and batch 175 (owndecC 297 + bgdecC 294 == 251).
Values probe-verified in probe-batch181.c/.log (ownnatC + bgnatC == op252 on
every stamp: 0+0 fresh, 1+0==1 adopted, 2+0==2 owned-failed, 2+1==3 bg stamp,
2+1 at bg decw0/dech0, 2+0==2 at bg natw0/nath0, 1+1==2 owned natw0/nath0,
1+1==2 chrome; holds through bg dec stamps and owned dec stamps).
For count cells the judge's scan cross-check IS the expected value, so the
stored bgnatc legs are re-pinned with op303 substituted symmetrically.
Run once; kept in raw as the generation record. Output is committed and
hand-checked before the RED commit.
"""
import pathlib

src = pathlib.Path("judges/multidoc/bgnatc_route_doc_test.c").read_text()
body = src

def rep(old, new, cnt=1):
    global body
    assert old in body, "MISSING: " + old[:120]
    body = body.replace(old, new, cnt)

# File header title.
rep("""// bgnatc_route_doc_test.c — the per-document background-image
//            NATURAL-GATED COUNT resolve in the named document (batch 178)""",
"""// ownnatc_route_doc_test.c — the per-document owned-image
//            NATURAL-GATED COUNT resolve in the named document (batch 181)""")

# WHY block.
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
"""//   #206 stage 1: op 291 (batch 169) counts owned records
//   (dom_dense != NONE_U32) with no dims gate and op 300
//   (batch 178) counts the ownerless records AT natural dims,
//   but no aggregate counts the owned records AT natural dims.
//   A host auditing owned resources could not weigh how many
//   of them stand at natural size without an op-118 scan. This
//   count resolves op 303 + bgNatGatedCount == op 252 on EVERY
//   stamp (pinned 2+1==3 page / 1+1==2 chrome; held at nat_w 0
//   and nat_h 0 on an owned record where it falls beside
//   op 252, and at dec_w 0 where it holds beside op 297
//   falling — the separations below). Pure, keyed by nothing.""")

# WHAT op description.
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
"""//       numeric op 303 -> the OWNED natural-gated COUNT of
//                         the document `doc_id` names (records
//                         with dom_dense != NONE_U32 AND
//                         nat_w/nat_h both nonzero — NO failed
//                         term, NO img_id term, NO dec terms —
//                         the owned nat-gated count complement
//                         of `background_natural_image_count`
//                         op 300 on the owned gate; this count
//                         and op 300 partition op 252)
//   Numeric op 303 is the next free slot after numeric op 302
//   (background natural-gated decoded bytes, batch 180); numeric
//   ops 0-302 keep their exact semantics.""")

# WHAT companions list: swap 300/252 roles.
rep("""//   op 300 page/chrome figures, op 252 read as the partition
//   parent, per-record op 118 pinning the ownerless word on the""",
"""//   op 303 page/chrome figures, op 252 read as the partition
//   parent, op 300 read as the partition twin, per-record
//   op 118 pinning the ownerless word on the""")

# Defines: keep 300 (partition twin), add 301/302 companions, add 303 target.
rep("""// Batch-178 background natural-gated count.
#define DOC_IMAGE_BG_NAT_COUNT 300u""",
"""// Batch-178 background natural-gated count / batch-179/180
// natural-gated byte twins (ops 301/302 on the nat gate).
#define DOC_IMAGE_BG_NAT_COUNT 300u
#define DOC_IMAGE_BG_NAT_NAT_BYTES 301u
#define DOC_IMAGE_BG_NAT_DEC_BYTES 302u

// Batch-181 owned natural-gated count.
#define DOC_IMAGE_OWNED_NAT_COUNT 303u""")

# Fixtures.
rep("// Probe-verified fixtures (raw/probe-batch178.c): page bg idx2,",
    "// Probe-verified fixtures (raw/probe-batch181.c): page bg idx2,")
rep("""    "<!doctype html><html><head><title>page-bg300</title>"
    "<style>body{background-image:url(bg300.png)}</style></head><body>"
    "<p id=pageone>hi</p><img src=page300.png><img src=page2-300.png>"
    "</body></html>";""",
"""    "<!doctype html><html><head><title>page-own303</title>"
    "<style>body{background-image:url(bg303.png)}</style></head><body>"
    "<p id=pageone>hi</p><img src=page303.png><img src=page2-303.png>"
    "</body></html>";""")
rep("""    "<!doctype html><html><head><title>chrome-bg300</title>"
    "<style>body{background-image:url(cbg300.png)}</style></head><body>"
    "<p id=chromex>z</p><img src=chrome300.png>"
    "</body></html>";""",
"""    "<!doctype html><html><head><title>chrome-own303</title>"
    "<style>body{background-image:url(cbg303.png)}</style></head><body>"
    "<p id=chromex>z</p><img src=chrome303.png>"
    "</body></html>";""")
rep('static const char kPageTitle[] = "page-bg300";',
    'static const char kPageTitle[] = "page-own303";')
rep('static const char kChromeTitle[] = "chrome-bg300";',
    'static const char kChromeTitle[] = "chrome-own303";')
rep("""#define PAGE_CORE_FRESH    1589ULL
#define CHROME_CORE_FRESH  1494ULL""",
"""#define PAGE_CORE_FRESH    1590ULL
#define CHROME_CORE_FRESH  1495ULL""")

# Scan helpers: transpose. Replace both function bodies wholesale.
import re
start = body.index("// Owned natural-gated count by per-record scan")
end = body.index("int main(int argc, char **argv) {")
new_scans = """// Owned natural-gated count by per-record scan — cross-check of op 303.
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

// Background natural-gated count by per-record scan — partition twin vs op 252.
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
}

"""
body = body[:start] + new_scans + body[end:]

out = pathlib.Path("judges/multidoc/ownnatc_route_doc_test.c")
out.write_text(body)
print("stage1 copied bgnatc ->", out)
