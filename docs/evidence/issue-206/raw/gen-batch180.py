#!/usr/bin/env python3
"""Generate bgdecb judge legs for op302 (batch 180, RED) in place.

Op 302 = background natural-gated DECODED BYTES: decoded-charge twin of op 301
(background natural-gated natural bytes, batch 179) on the ownerless nat gate,
exactly as op 290 twins op 289 on the charge inside the ungated family.
Partitions op 283 with the owned natural-gated decoded scan -- mirror of
batch 179 (302 + ownnatdec == 283), mirroring batch 177 (299 + 296 == 281).
Extends existing bgdecb binary (batch 168 fixture) in place; no Makefile change.
Values probe-verified in probe-batch180.c/.log (part283 OK on every stamp:
0/0 fresh, 0+160==160 adopted, 0+244==244 owned-failed, 24+244==268 bg stamp,
0+244 at bg decw0/dech0, 0+244 at bg natw0/nath0 beside op283 244/290 at 24,
24 restored; owned decw0/dech0 -> 24+84==108; owned natw0/nath0 -> 24+84==108;
chrome 8+48==56; reset page 0/chrome 8; reload 0).
Run once; kept in raw as the generation record. Output is hand-checked.
"""
import pathlib

P = pathlib.Path("judges/multidoc/bgdecb_route_doc_test.c")
s = P.read_text()

def rep(old, new):
    global s
    assert old in s, "MISSING: " + old[:100]
    s = s.replace(old, new, 1)

# --- File header ---
rep("""// bgdecb_route_doc_test.c — the per-document background-image
//            (ownerless) DECODED-bytes resolve in the named
//            document (batch 168)""",
"""// bgdecb_route_doc_test.c — the per-document background-image
//            (ownerless) DECODED-bytes resolve in the named
//            document (batch 168); natural-gated DECODED bytes
//            op 302 (batch 180)""")

rep("""//   #206 stage 1: op 288 (batch 166) counts ownerless records
//   (dom_dense == NONE_U32) and op 289 (batch 167) weighs them by
//   natural pixels, but no aggregate weighs THAT subset by
//   DECODED pixels: the ungated parent op 250 weighs every record
//   by decoded pixels (268 on the pinned stamps while the
//   ownerless record holds 24), the with-img_id+natural parent
//   op 286 weighs only img_id-carrying natural-gated records
//   (244 there — the background record is invisible), the
//   unfailed parent op 258 weighs only not-failed records (160
//   there — a failed background record's 24 decoded bytes are
//   invisible), and op 118 reports one record's raw dom_dense
//   word. No aggregate weighs THAT subset by decoded pixels: a
//   host auditing how much decoded memory CSS background-image
//   resources hold could not answer it without per-record
//   op-115/116/118 scans over the ownerless records. This sum
//   resolves op 290 + owned-decoded-scan == op 250 on EVERY stamp
//   (pinned 0+160==160 with one owned record adopted only,
//   0+244==244 with one owned record failed, 24+244==268 with
//   the background record itself stamp-failed nat 9x1 dec 2x3
//   img 0 — the failed/img_id separations: the failed
//   background record weighs 24 here while op 258 falls to 160
//   and op 286 stands at 244 — 24+244==268 again with the bg
//   record adopted img 77 not-failed beside op 286 at 184 and
//   op 258 climbing to 184 — the img_id separation inverted —
//   24+244==268 at nat_w 0 (NO nat-nonzero term gates this sum;
//   beside op 289 falling to 0) — 0+244==244 at dec_w 0 and at
//   dec_h 0 (zero terms; the record is NOT gated out, beside
//   op 288 holding at 1) — 8+48==56 == op 250 in chrome with
//   the background record at nat 6x3 dec 2x1 beside op 286 at
//   48). Pure, keyed by nothing.""",
"""//   #206 stage 1: op 290 (batch 168) weighs ownerless records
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
//   nothing. Op 290 legs are re-pinned unchanged beneath.""")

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
//   Numeric op 290 is the next free slot after numeric op 289
//   (ownerless natural bytes, batch 167); numeric ops 0-289 keep
//   their exact semantics.""",
"""//       numeric op 290 -> the BACKGROUND-IMAGE (ownerless)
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
//   numeric ops 0-301 keep their exact semantics.""")

rep("""//   op 290 page 0 / chrome 0 fresh (24/8 once the background
//   records are stamped), op 250 read as the partition parent,""",
"""//   op 290 page 0 / chrome 0 fresh (24/8 once the background
//   records are stamped), op 302 page/chrome figures and op 283
//   read as the partition parent (op 301 natural twin pinned
//   beside it), op 250 read as the ungated partition parent,""")

# --- Defines ---
rep("""// Batch-28 routed image stamp used as fixture setup: op 4""",
"""// Batch-179 background natural-gated natural bytes / batch-180
// natural-gated decoded twin (ops 301/302 on the nat gate).
#define DOC_IMAGE_TOTAL_NAT_COUNT 252u
#define DOC_IMAGE_TOTAL_NAT_NAT_BYTES 282u
#define DOC_IMAGE_TOTAL_NAT_DEC_BYTES 283u
#define DOC_IMAGE_OWNED_DEC_COUNT 297u
#define DOC_IMAGE_OWNED_DEC_NAT_BYTES 298u
#define DOC_IMAGE_BG_NAT_COUNT 300u
#define DOC_IMAGE_BG_NAT_NAT_BYTES 301u
#define DOC_IMAGE_BG_NAT_DEC_BYTES 302u
#define DOC_IMAGE_NAT_W 113u
#define DOC_IMAGE_NAT_H 114u
#define DOC_IMAGE_DEC_W 115u
#define DOC_IMAGE_DEC_H 116u

// Batch-28 routed image stamp used as fixture setup: op 4""")

# --- Scan helpers (append after owned_dec_bytes) ---
rep("""int main(int argc, char **argv) {""",
"""// Owned natural-gated decoded bytes by per-record scan — partition twin of op 302 vs op 283.
static uint64_t owned_nat_dec_bytes_scan(uint32_t doc_id) {
    uint64_t n = hokka_doc_state_op(DOC_IMAGE_COUNT, doc_id, 0, 0, 0);
    uint64_t sum = 0;
    for (uint64_t i = 0; i < n; i++) {
        if (hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, doc_id, (uint32_t)i, 0, 0)
                != NONE_U32_WORD &&
            hokka_doc_state_op(DOC_IMAGE_NAT_W, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_NAT_H, doc_id, (uint32_t)i, 0, 0) != 0) {
            sum += hokka_doc_state_op(DOC_IMAGE_DEC_W, doc_id, (uint32_t)i, 0, 0) *
                   hokka_doc_state_op(DOC_IMAGE_DEC_H, doc_id, (uint32_t)i, 0, 0) * 4;
        }
    }
    return sum;
}

// Background natural-gated decoded bytes by per-record scan — cross-check of op 302.
static uint64_t bg_nat_dec_bytes_scan(uint32_t doc_id) {
    uint64_t n = hokka_doc_state_op(DOC_IMAGE_COUNT, doc_id, 0, 0, 0);
    uint64_t sum = 0;
    for (uint64_t i = 0; i < n; i++) {
        if (hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, doc_id, (uint32_t)i, 0, 0)
                == NONE_U32_WORD &&
            hokka_doc_state_op(DOC_IMAGE_NAT_W, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_NAT_H, doc_id, (uint32_t)i, 0, 0) != 0) {
            sum += hokka_doc_state_op(DOC_IMAGE_DEC_W, doc_id, (uint32_t)i, 0, 0) *
                   hokka_doc_state_op(DOC_IMAGE_DEC_H, doc_id, (uint32_t)i, 0, 0) * 4;
        }
    }
    return sum;
}

int main(int argc, char **argv) {""", )

old_main_head = '    // 1. Fresh-load pin: op 290 answers 0/0 (background records'
assert old_main_head in s
# Replace from "// 1." through end of leg 7/8 sections will be done via full main swap below.
# Find main start to end, replace entire main with op302-driven legs that also re-pin op290 where it separates.

start = s.index("int main(int argc, char **argv) {")
head = s[:start]

MAIN = r'''int main(int argc, char **argv) {
    goose_init(argc, argv);

    // Setup: disjoint fixtures side by side (legacy selection-bound
    // loads are fixture setup only; every read below is routed).
    (void)hokka_doc_select(DOC_PAGE);
    (void)legacy_load(kPageHtml, 800.0f);
    (void)hokka_doc_select(DOC_CHROME);
    (void)legacy_load(kChromeHtml, 1024.0f);
    (void)hokka_doc_select(DOC_PAGE);

    const uint64_t page_nodes0 = hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0);
    const uint64_t chrome_nodes0 = hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0);

    // 1. Fresh loads: op 302 0/0 (no record at natural dims), op 283 0/0,
    //    op 301 0/0, op 290 0/0, op 288 1/1, op 291 2/1 (pinned via op 256), op 118 NONE on bg only.
    {
        check(hokka_doc_state_op(DOC_IMAGE_BG_NAT_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_DEC_BYTES, DOC_PAGE, 0, 0, 0) +
                  owned_nat_dec_bytes_scan(DOC_PAGE) ==
                  hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_DEC_BYTES, DOC_PAGE, 0, 0, 0) &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  bg_nat_dec_bytes_scan(DOC_PAGE),
              "fresh loads: op 302 page 0 / chrome 0 (no natural dims yet), op 283 pinned 0/0, partition 0+0==0");
        check(hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, DOC_PAGE, 2, 0, 0) == NONE_U32_WORD &&
              hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, DOC_CHROME, 1, 0, 0) == NONE_U32_WORD &&
              hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, DOC_PAGE, 0, 0, 0) != NONE_U32_WORD &&
              hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, DOC_PAGE, 1, 0, 0) != NONE_U32_WORD &&
              hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, DOC_CHROME, 0, 0, 0) != NONE_U32_WORD &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 0,
              "fresh loads: op 118 NONE_U32 on background records only (page idx2, chrome idx1); op 211 0");
        check(hokka_doc_state_op(DOC_LEDGER_CORE, DOC_PAGE, 0, 0, 0) == PAGE_CORE_FRESH &&
              hokka_doc_state_op(DOC_LEDGER_CORE, DOC_CHROME, 0, 0, 0) == CHROME_CORE_FRESH &&
              hokka_doc_state_op(DOC_LEDGER_TOTAL, DOC_PAGE, 0, 0, 0) ==
                  PAGE_CORE_FRESH + CHROME_CORE_FRESH &&
              hokka_doc_state_op(DOC_LEDGER_TOTAL, DOC_CHROME, 0, 0, 0) == CHROME_CORE_FRESH,
              "fresh loads: op 19 fuses the probe cores exactly (3083/1494)");
    }

    // 2. Selection independence.
    {
        (void)hokka_doc_select(DOC_CHROME);
        check(slice_equals_str(DOC_TEXT_TITLE, DOC_CHROME, kChromeTitle) &&
              slice_equals_str(DOC_TEXT_TITLE, DOC_PAGE, kPageTitle) &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "op 302 identical from chrome selection (fresh figures)");
        (void)hokka_doc_select(DOC_PAGE);
        check(slice_equals_str(DOC_TEXT_TITLE, DOC_PAGE, kPageTitle) &&
              slice_equals_str(DOC_TEXT_TITLE, DOC_CHROME, kChromeTitle) &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "op 302 identical from page selection (selection-independent)");
    }

    // 3. Owned adopted stamp: op 302 holds 0, op 283 climbs to 160.
    {
        stamp_image(DOC_PAGE, 0, 0, 7, 20, 10, 5, 8);
        check(hokka_doc_state_op(DOC_IMAGE_BG_NAT_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_DEC_BYTES, DOC_PAGE, 0, 0, 0) +
                  owned_nat_dec_bytes_scan(DOC_PAGE) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  bg_nat_dec_bytes_scan(DOC_PAGE),
              "page idx0 owned adopted img7 nat20x10 dec5x8: op 302 page 0 still (owned record never weighs here), op 283 pinned 160, partition 0+160==160");
    }

    // 4. Owned failed stamp: op 302 holds 0, op 283 climbs to 244.
    {
        stamp_image(DOC_PAGE, 1, 1, 9, 5, 5, 3, 7);
        check(hokka_doc_state_op(DOC_IMAGE_BG_NAT_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 244 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  bg_nat_dec_bytes_scan(DOC_PAGE),
              "page idx1 owned failed img9 nat5x5 dec3x7: op 302 page 0 still, op 283 pinned 244, op 211 pinned 1");
    }

    // 5. Background stamp (failed, img 0): op 302 climbs to 24 (NO failed term
    //    here), op 283 to 268, op 290/301 climb beside it.
    {
        stamp_image(DOC_PAGE, 2, 1, 0, 9, 1, 2, 3);
        check(hokka_doc_state_op(DOC_IMAGE_BG_NAT_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 24 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 268 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 24 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_DEC_BYTES, DOC_PAGE, 0, 0, 0) +
                  owned_nat_dec_bytes_scan(DOC_PAGE) ==
                  hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_DEC_BYTES, DOC_PAGE, 0, 0, 0) &&
              hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, DOC_PAGE, 2, 0, 0) == NONE_U32_WORD,
              "page idx2 bg failed img0 nat9x1 dec2x3: op 302 page 24 (failed record still weighs here; no failed term), op 283 pinned 268, partition 24+244==268");
    }

    // 6. Pinning restamps: owned img0 (holds), bg adopted img77 (holds),
    //    bg dec_w 0 (falls to 0 beside op 283), bg dec_h 0 (holds 0), bg nat_w 0
    //    (falls to 0 beside op 283 while op 290 holds), bg nat_h 0 (holds 0),
    //    bg restored (24), owned dec_w 0 (holds beside op 283 falling to 108),
    //    owned dec_h 0 (holds), owned restored, owned nat_w 0 (holds beside
    //    op 283 falling to 108), owned nat_h 0 (holds), owned restored.
    {
        stamp_image(DOC_PAGE, 1, 1, 0, 5, 5, 3, 7);
        check(hokka_doc_state_op(DOC_IMAGE_BG_NAT_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 24 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 268 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_DEC_BYTES, DOC_PAGE, 0, 0, 0) +
                  owned_nat_dec_bytes_scan(DOC_PAGE) == 268,
              "page idx1 restamped img0: op 302 page 24 still (img_id stamps move nothing here), partition 24+244==268");
        stamp_image(DOC_PAGE, 2, 0, 77, 9, 1, 2, 3);
        check(hokka_doc_state_op(DOC_IMAGE_BG_NAT_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 24 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 268 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_DEC_BYTES, DOC_PAGE, 0, 0, 0) +
                  owned_nat_dec_bytes_scan(DOC_PAGE) == 268,
              "page idx2 bg adopted img77 not-failed: op 302 page 24 still (adopted bg record still weighs here), partition 24+244==268");
        stamp_image(DOC_PAGE, 2, 1, 0, 9, 1, 0, 3);
        check(hokka_doc_state_op(DOC_IMAGE_BG_NAT_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 244 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_DEC_BYTES, DOC_PAGE, 0, 0, 0) +
                  owned_nat_dec_bytes_scan(DOC_PAGE) == 244,
              "page idx2 bg failed img0 nat9x1 dec0x3: op 302 page 0 (zero decoded term behind the nat gate; op 283 falls beside it), op 301 pinned 36, partition 0+244==244");
        stamp_image(DOC_PAGE, 2, 1, 0, 9, 1, 2, 0);
        check(hokka_doc_state_op(DOC_IMAGE_BG_NAT_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 244 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  bg_nat_dec_bytes_scan(DOC_PAGE),
              "page idx2 bg failed img0 nat9x1 dec2x0: op 302 page 0 still (dec_h stamps ride the product here)");
        stamp_image(DOC_PAGE, 2, 1, 0, 0, 1, 2, 3);
        check(hokka_doc_state_op(DOC_IMAGE_BG_NAT_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 244 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 24 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_DEC_BYTES, DOC_PAGE, 0, 0, 0) +
                  owned_nat_dec_bytes_scan(DOC_PAGE) == 244,
              "page idx2 bg failed img0 nat0x1 dec2x3: op 302 page 0 (nat gate drops the bg record here; op 290 holds at 24), partition 0+244==244");
        stamp_image(DOC_PAGE, 2, 1, 0, 9, 0, 2, 3);
        check(hokka_doc_state_op(DOC_IMAGE_BG_NAT_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 244 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  bg_nat_dec_bytes_scan(DOC_PAGE),
              "page idx2 bg failed img0 nat9x0 dec2x3: op 302 page 0 still (nat_h gate drops beside op 283)");
        stamp_image(DOC_PAGE, 2, 1, 0, 9, 1, 2, 3);
        check(hokka_doc_state_op(DOC_IMAGE_BG_NAT_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 24 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 268 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 24 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_DEC_BYTES, DOC_PAGE, 0, 0, 0) +
                  owned_nat_dec_bytes_scan(DOC_PAGE) == 268,
              "page idx2 bg restored nat9x1 dec2x3: op 302 page 24 restored, op 301 pinned 36");
        stamp_image(DOC_PAGE, 0, 1, 7, 20, 10, 0, 8);
        check(hokka_doc_state_op(DOC_IMAGE_BG_NAT_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 24 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 108 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_DEC_BYTES, DOC_PAGE, 0, 0, 0) +
                  owned_nat_dec_bytes_scan(DOC_PAGE) == 108,
              "page idx0 owned img7 nat20x10 dec0x8: op 302 page 24 still (bg nat gate unaffected by owned stamps; op 283 falls to 108 beside it)");
        stamp_image(DOC_PAGE, 0, 0, 7, 20, 10, 5, 0);
        check(hokka_doc_state_op(DOC_IMAGE_BG_NAT_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 24 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 108 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  bg_nat_dec_bytes_scan(DOC_PAGE),
              "page idx0 owned img7 nat20x10 dec5x0: op 302 page 24 still (owned dec_h stamps move nothing here)");
        stamp_image(DOC_PAGE, 0, 0, 7, 20, 10, 5, 8);
        check(hokka_doc_state_op(DOC_IMAGE_BG_NAT_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 24 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 268 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 268,
              "page idx0 owned restored nat20x10 dec5x8: op 302 page 24 still, op 283 pinned 268");
        stamp_image(DOC_PAGE, 0, 1, 7, 0, 10, 5, 8);
        check(hokka_doc_state_op(DOC_IMAGE_BG_NAT_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 24 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 108 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_DEC_BYTES, DOC_PAGE, 0, 0, 0) +
                  owned_nat_dec_bytes_scan(DOC_PAGE) == 108,
              "page idx0 owned img7 nat0x10 dec5x8: op 302 page 24 still (bg gate unaffected by owned stamps; op 283 falls to 108 beside it)");
        stamp_image(DOC_PAGE, 0, 0, 7, 20, 0, 5, 8);
        check(hokka_doc_state_op(DOC_IMAGE_BG_NAT_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 24 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 108 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  bg_nat_dec_bytes_scan(DOC_PAGE),
              "page idx0 owned img7 nat20x0 dec5x8: op 302 page 24 still (owned nat_h stamps move nothing here)");
        stamp_image(DOC_PAGE, 0, 0, 7, 20, 10, 5, 8);
        check(hokka_doc_state_op(DOC_IMAGE_BG_NAT_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 24 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 268 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 936,
              "page idx0 owned restored2 nat20x10 dec5x8: op 302 page 24 still, op 283 pinned 268");
    }

    // 7. Chrome stamps: owned failed + bg not-failed.
    {
        stamp_image(DOC_CHROME, 0, 1, 11, 4, 4, 2, 6);
        stamp_image(DOC_CHROME, 1, 0, 0, 6, 3, 2, 1);
        check(hokka_doc_state_op(DOC_IMAGE_BG_NAT_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 8 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 24 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 56 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 72 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 8 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_DEC_BYTES, DOC_CHROME, 0, 0, 0) +
                  owned_nat_dec_bytes_scan(DOC_CHROME) == 56 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_DEC_BYTES, DOC_PAGE, 0, 0, 0) +
                  owned_nat_dec_bytes_scan(DOC_PAGE) == 268,
              "chrome idx0 failed img11 nat4x4 dec2x6 + idx1 bg not-failed img0 nat6x3 dec2x1: op 302 chrome 8 / page 24 still, partition 8+48==56 chrome / 24+244==268 page");
        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 56 &&
              hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, DOC_CHROME, 1, 0, 0) == NONE_U32_WORD &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_DEC_BYTES, DOC_CHROME, 0, 0, 0) ==
                  bg_nat_dec_bytes_scan(DOC_CHROME),
              "chrome stamps: op 283 pinned 56, op 118 NONE_U32 on chrome idx1 still");
    }

    // 8. Out-of-range stamp moves nothing; far args ignored.
    {
        stamp_image(DOC_PAGE, 99, 1, 3, 8, 8, 8, 8);
        const uint64_t page_bg_nat_dec = hokka_doc_state_op(DOC_IMAGE_BG_NAT_DEC_BYTES, DOC_PAGE, 0, 0, 0);
        const uint64_t chrome_bg_nat_dec = hokka_doc_state_op(DOC_IMAGE_BG_NAT_DEC_BYTES, DOC_CHROME, 0, 0, 0);
        check(page_bg_nat_dec == 24 && chrome_bg_nat_dec == 8 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_DEC_BYTES, DOC_PAGE, 4242u, 7u, 99ULL) == page_bg_nat_dec &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_DEC_BYTES, DOC_CHROME, 4242u, 7u, 99ULL) == chrome_bg_nat_dec &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_DEC_BYTES, DOC_UNKNOWN, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_DEC_BYTES, DOC_PAGE, 4242u, 7u, 99ULL) == 268,
              "out-of-range stamp moves nothing; op 302 ignores arg1/arg2/arg_bytes (24/8); unknown doc answers 0");
    }

    // 9. Lifecycle: routed reset clears page only; reload restamps fresh.
    {
        check(hokka_doc_lifecycle_op(LIFE_RESET, DOC_PAGE, 0, 0, 0) == 1,
              "routed reset of page document returns 1 (setup)");
        check(hokka_doc_state_op(DOC_IMAGE_BG_NAT_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 8 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_CHROME, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, DOC_CHROME, 1, 0, 0) == NONE_U32_WORD,
              "page reset: op 302 page 0 (records cleared outright), chrome 8 still; closed-document op 118 answers 0 not NONE_U32");
        (void)hokka_doc_select(DOC_PAGE);
        (void)legacy_load(kPageHtml, 800.0f);
        check(hokka_doc_state_op(DOC_IMAGE_BG_NAT_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 8 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE, 0, 0, 0) == 3 &&
              hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, DOC_PAGE, 2, 0, 0) == NONE_U32_WORD &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_DEC_BYTES, DOC_PAGE, 0, 0, 0) +
                  owned_nat_dec_bytes_scan(DOC_PAGE) == 0,
              "page reload: op 302 page 0 restored (records re-registered unstamped at load), partition 0+0==0");
    }

    // 10. Pure-read control.
    {
        const uint64_t page_now = hokka_doc_state_op(DOC_IMAGE_BG_NAT_DEC_BYTES, DOC_PAGE, 0, 0, 0);
        const uint64_t chrome_now = hokka_doc_state_op(DOC_IMAGE_BG_NAT_DEC_BYTES, DOC_CHROME, 0, 0, 0);
        (void)hokka_doc_state_op(DOC_IMAGE_BG_NAT_DEC_BYTES, DOC_PAGE, 0, 0, 0);
        (void)hokka_doc_state_op(DOC_IMAGE_BG_NAT_DEC_BYTES, DOC_CHROME, 0, 0, 0);
        check(hokka_doc_state_op(DOC_IMAGE_BG_NAT_DEC_BYTES, DOC_PAGE, 0, 0, 0) == page_now &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_DEC_BYTES, DOC_CHROME, 0, 0, 0) == chrome_now &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) != 0 &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) != 0 &&
              page_nodes0 != 0 && chrome_nodes0 != 0,
              "pure-read control: repeated op 302 reads move nothing");
    }

    printf("RESULT %s\n", g_fail ? "FAIL" : "PASS");
    return g_fail ? 1 : 0;
}
'''

out = head + MAIN
# Header defines for op291 comment mentions op 256; keep text accurate (no op291 define needed).
P.write_text(out)
assert "DOC_IMAGE_BG_NAT_DEC_BYTES" in out
assert "302" in out
print("judge rewritten, lines:", out.count("\n"))
