#!/usr/bin/env python3
"""Batch188: transpose ownbothc (op 309 owned both count) judge -> ownbothnb
(op 310 owned both natural bytes).

Op 310 = owned both-gated NATURAL BYTES:
  sum(nat_w*nat_h*4 for records dom_dense!=NONE && nat!=0 && dec!=0);
owned-gate?/natural-charge twin of op 254; partitions op 254 with op 307,
mirroring batch 185 (op307 + owned scan == op254) and this sum twins
op 309 on the charge. Probe-verified (probe-batch188.log).
Run once; kept in raw as the generation record.
"""
import pathlib

src = pathlib.Path("judges/multidoc/ownbothc_route_doc_test.c")
dst = pathlib.Path("judges/multidoc/ownbothnb_route_doc_test.c")
s = src.read_text()

def rep(old, new, cnt=1):
    global s
    assert old in s, "MISSING: " + old[:200]
    s = s.replace(old, new, cnt)

def repall(old, new):
    global s
    assert old in s, "MISSING(all): " + old[:200]
    n = s.count(old)
    s = s.replace(old, new)
    return n

# ---- identifiers: keep 309 define; add 310 ----
# First: fn names / scan names / identifier tokens for target.
# Owned both scan fn -> ownbothnb scan (nat-bytes sum). Bg both count scan
# must become bg both *natural-bytes* scan (partition twin of op254).
repall("owned_both_count_scan", "@@@OWNED_SCAN@@@")
repall("bg_both_count_scan", "bg_both_natbytes_scan")
repall("@@@OWNED_SCAN@@@", "owned_both_natbytes_scan")

# scan bodies: count +=1 -> sum nat*4. Both fns currently identical apart
# from ==/!= NONE test; replace the `sum += 1;` lines with context anchors.
rep("""// Owned both-gated count by per-record scan — cross-check of op 309.
static uint64_t owned_both_natbytes_scan(uint32_t doc_id) {""",
"""// Owned both-gated natural-bytes by per-record scan — cross-check of op 310.
static uint64_t owned_both_natbytes_scan(uint32_t doc_id) {""")

rep("""// Background both-gated count by per-record scan — partition twin vs op 253.
static uint64_t bg_both_natbytes_scan(uint32_t doc_id) {""",
"""// Background both-gated natural-bytes by per-record scan — partition twin
// vs op 254 (op 307 beside op 310).
static uint64_t bg_both_natbytes_scan(uint32_t doc_id) {""")

# Both scan bodies end with `sum += 1;` — replace both occurrences with the
# natural-bytes charge (identical replacement is correct for both).
repall("            sum += 1;",
       "            sum += hokka_doc_state_op(DOC_IMAGE_NAT_W, doc_id, (uint32_t)i, 0, 0) *\n"
       "                     hokka_doc_state_op(DOC_IMAGE_NAT_H, doc_id, (uint32_t)i, 0, 0) * 4;")

# ---- target define: add 310 beside 309 ----
rep("""// Batch-187 owned both-gated count.
#define DOC_IMAGE_OWNED_BOTH_COUNT 309u""",
"""// Batch-187 owned both-gated count.
#define DOC_IMAGE_OWNED_BOTH_COUNT 309u

// Batch-188 owned both-gated natural bytes.
#define DOC_IMAGE_OWNED_BOTH_NAT_BYTES 310u""")

# ---- fixtures / titles: 309 -> 310 (fixture tokens only) ----
for a, b in [("cbg309.png", "cbg310.png"), ("page-bg309", "page-bg310"),
             ("bg309.png", "bg310.png"), ("page309.png", "page310.png"),
             ("page2-309.png", "page2-310.png"),
             ("chrome-bg309", "chrome-bg310"),
             ("chrome309.png", "chrome310.png")]:
    repall(a, b)
repall("probe-batch187", "probe-batch188")

# ---- header title ----
rep("ownbothc_route_doc_test.c — the per-document owned-image\n//            BOTH-GATED COUNT resolve in the named document (batch 187)",
    "ownbothnb_route_doc_test.c — the per-document owned-image\n//            BOTH-GATED NATURAL BYTES resolve in the named document (batch 188)")

# ---- WHY block rewrite ----
rep("""//   #206 stage 1: op 309's ownerless twin op 306 (batch 184)
//   counts the ownerless records at BOTH dims, op 308
//   (batch 186) weighs them by decoded pixels and op 253 counts
//   every record at both dims without the owner split, but no
//   aggregate counts the OWNED records at BOTH dims. A host
//   auditing owned resources could not weigh how many of them
//   stand fully sized without an op-118 scan. This count
//   resolves op 309 + bgBothGatedCount == op 253 on EVERY stamp
//   (pinned 2+1==3 page / 1+1==2 chrome; it falls at owned
//   dec_w 0 / dec_h 0 beside op 253 while op 306 holds at 1 —
//   the both-gate separation — and at owned nat_w 0 / nat_h 0
//   beside op 297 holding at 2; held at bg dec/nat stamps
//   beside op 253 falling — the separations below). Pure,
//   keyed by nothing.""",
"""//   #206 stage 1: op 310's ownerless twin op 307 (batch 185)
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
//   Pure, keyed by nothing.""")

# ---- WHAT op description rewrite ----
rep("""//       numeric op 309 -> the OWNED both-gated COUNT of the
//                         document `doc_id` names (records
//                         with dom_dense != NONE_U32 AND
//                         nat_w/nat_h AND dec_w/dec_h all
//                         nonzero — NO failed term, NO img_id
//                         term — the both-gated count twin of
//                         `total_both_image_count` op 253 on
//                         the owned gate, exactly as
//                         `background_both_image_count`
//                         op 306 (batch 184) twins op 253 on
//                         the ownerless gate and this count
//                         twins op 306 on the owned gate;
//                         this count and op 306 partition
//                         op 253)
//   Numeric op 309 is the next free slot after numeric op 308
//   (background both-gated decoded bytes, batch 186); numeric
//   ops 0-308 keep their exact semantics.""",
"""//       numeric op 310 -> the OWNED both-gated NATURAL BYTES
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
//   keep their exact semantics.""")

rep("""//   op 309 page/chrome figures, op 253 read as the partition
//   parent, op 306/op 307/op 308 read as the ownerless twins,""",
"""//   op 310 page/chrome figures, op 254 read as the partition
//   parent, op 309 read as the owned count twin, op 306/op 307/
//   op 308 read as the ownerless twins,""")

# companion list: add op 304/305 mentions? keep: existing pins already cover
# op 303/297 etc. Add op 304 (owned nat-gated nat bytes) + op 309 (owned
# both count) to the WHAT list for the charge/gate separations.
rep("""//   op 300 ownerless natural-gated count, op 301 ownerless
//   natural-gated natural bytes, op 302 ownerless natural-gated
//   decoded bytes, op 303 owned natural-gated count,""",
"""//   op 300 ownerless natural-gated count, op 301 ownerless
//   natural-gated natural bytes, op 302 ownerless natural-gated
//   decoded bytes, op 303 owned natural-gated count, op 304
//   owned natural-gated natural bytes, op 309 owned both-gated
//   count,""")

# ---- leg 1 comment ----
rep("""    // 1. Fresh loads: op 309 0/0 (no record at both dims), op 253 0/0,""",
"""    // 1. Fresh loads: op 310 0/0 (no record at both dims), op 254 0/0,""")

dst.write_text(s)
print("gen-batch188 phase1 written")
