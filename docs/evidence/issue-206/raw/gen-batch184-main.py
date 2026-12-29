#!/usr/bin/env python3
"""Replace bgbothc header/defines/scans and main legs (batch 184).

Op 306 = background both-gated COUNT: count(dom_dense==NONE && nat!=0 && dec!=0);
count twin of op 288 on both gate. Partitions op 253 with owned-both scan,
mirroring batch 178 (bgnatC 300 + ownnatC scan == 252) and batch 172
(bgdecC 294 + owndecC scan == 251). Probe-verified values (probe-batch184):
fresh 0+0==0, adopted-owned 0+1==1, owned-failed 0+2==2, bg stamp 1+2==3,
bg dec_w0/dec_h0 0+2==2 beside op300 holding 1 (both-gate separation),
bg nat_w0/nat_h0 0+2==2 beside op300 falling 0, owned dec0/nat0 1+1==2
beside op253 falling 3->2, chrome 1+1==2. op254/255 pinned 936/268 at full
stamp, 900/244 at bg dec0, 136/108 at owned dec0/nat0, 136/56 chrome.
Run once; kept in raw as the generation record.
"""
import pathlib, re

P = pathlib.Path("judges/multidoc/bgbothc_route_doc_test.c")
s = P.read_text()

def rep(old, new, cnt=1):
    global s
    assert old in s, "MISSING: " + old[:140]
    s = s.replace(old, new, cnt)

# ---- WHY ----
rep("""// WHY
//   #206 stage 1: op 288 (batch 166) counts ownerless records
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
"""// WHY
//   #206 stage 1: op 288 (batch 166) counts ownerless records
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
//   op 253 falling — the separations below). Pure, keyed by nothing.""")

# ---- WHAT op description ----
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
"""//       numeric op 306 -> the BACKGROUND both-gated COUNT of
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
//   0-305 keep their exact semantics.""")

rep("""//   then requires, from EITHER selection, on every stamp:
//   op 300 page/chrome figures, op 252 read as the partition
//   parent, per-record op 118 pinning the ownerless word on the""",
"""//   then requires, from EITHER selection, on every stamp:
//   op 306 page/chrome figures, op 253 read as the partition
//   parent, op 254/op 255 read as the both-gated charge twins,
//   per-record op 118 pinning the ownerless word on the""")

# ---- defines ----
rep("""#define DOC_IMAGE_TOTAL_NAT_COUNT 252u""",
"""#define DOC_IMAGE_TOTAL_NAT_COUNT 252u
#define DOC_IMAGE_TOTAL_BOTH_COUNT 253u
#define DOC_IMAGE_TOTAL_BOTH_NAT_BYTES 254u
#define DOC_IMAGE_TOTAL_BOTH_DEC_BYTES 255u""")

rep("""// Batch-178 background natural-gated count.
#define DOC_IMAGE_BG_NAT_COUNT 300u""",
"""// Batch-178 background natural-gated count / batch-181/182/183
// owned natural-gated family (ops 303/304/305 on the nat gate).
#define DOC_IMAGE_BG_NAT_COUNT 300u
#define DOC_IMAGE_BG_NAT_NAT_BYTES 301u
#define DOC_IMAGE_BG_NAT_DEC_BYTES 302u
#define DOC_IMAGE_OWNED_NAT_COUNT 303u
#define DOC_IMAGE_OWNED_NAT_NAT_BYTES 304u
#define DOC_IMAGE_OWNED_NAT_DEC_BYTES 305u

// Batch-184 background both-gated count.
#define DOC_IMAGE_BG_BOTH_COUNT 306u""")

# ---- scans wholesale ----
start = s.index("// Owned natural-gated count by per-record scan")
end = s.index("int main(int argc, char **argv) {")
new_scans = """// Owned both-gated count by per-record scan — partition twin vs op 253.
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
}

// Background both-gated count by per-record scan — cross-check of op 306.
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
}

"""
s = s[:start] + new_scans + s[end:]

# ---- main() replacement ----
idx = s.index("int main(int argc, char **argv) {")
main_new = r'''int main(int argc, char **argv) {
    goose_init(argc, argv);

    (void)hokka_doc_select(DOC_PAGE);
    (void)legacy_load(kPageHtml, 800.0f);
    (void)hokka_doc_select(DOC_CHROME);
    (void)legacy_load(kChromeHtml, 1024.0f);
    (void)hokka_doc_select(DOC_PAGE);

    const uint64_t page_nodes0 = hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0);
    const uint64_t chrome_nodes0 = hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0);

    // 1. Fresh loads: op 306 0/0 (no record at both dims), op 253 0/0,
    //    op 288 1/1, op 291 2/1, op 118 NONE on bg only, fused cores 3083/1494.
    {
        check(hokka_doc_state_op(DOC_IMAGE_BG_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_COUNT, DOC_PAGE, 0, 0, 0) +
                  owned_both_count_scan(DOC_PAGE) ==
                  hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_COUNT, DOC_PAGE, 0, 0, 0) ==
                  bg_both_count_scan(DOC_PAGE),
              "fresh loads: op 306 page 0 / chrome 0 (no both dims yet), op 253 pinned 0/0, partition 0+0==0");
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
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 0,
              "op 306 identical from chrome selection (fresh figures)");
        (void)hokka_doc_select(DOC_PAGE);
        check(slice_equals_str(DOC_TEXT_TITLE, DOC_PAGE, kPageTitle) &&
              slice_equals_str(DOC_TEXT_TITLE, DOC_CHROME, kChromeTitle) &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 0,
              "op 306 identical from page selection (selection-independent)");
    }

    // 3. Owned adopted stamp: op 306 holds 0, op 253 climbs to 1.
    {
        stamp_image(DOC_PAGE, 0, 0, 7, 20, 10, 5, 8);
        check(hokka_doc_state_op(DOC_IMAGE_BG_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_COUNT, DOC_PAGE, 0, 0, 0) +
                  owned_both_count_scan(DOC_PAGE) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_COUNT, DOC_PAGE, 0, 0, 0) ==
                  bg_both_count_scan(DOC_PAGE),
              "page idx0 owned adopted img7 nat20x10 dec5x8: op 306 page 0 still (owned record never counts here), op 253 pinned 1, partition 0+1==1");
    }

    // 4. Owned failed stamp: op 306 holds 0, op 253 climbs to 2 (NO failed term on parent).
    {
        stamp_image(DOC_PAGE, 1, 1, 9, 5, 5, 3, 7);
        check(hokka_doc_state_op(DOC_IMAGE_BG_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_COUNT, DOC_PAGE, 0, 0, 0) ==
                  bg_both_count_scan(DOC_PAGE),
              "page idx1 owned failed img9 nat5x5 dec3x7: op 306 page 0 still, op 253 pinned 2, op 211 pinned 1");
    }

    // 5. Background stamp (failed, img 0): op 306 climbs to 1 (NO failed term
    //    here), op 253 to 3, op 289/290/294/295/296/300 climb beside it.
    {
        stamp_image(DOC_PAGE, 2, 1, 0, 9, 1, 2, 3);
        check(hokka_doc_state_op(DOC_IMAGE_BG_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 3 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 936 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 268 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_COUNT, DOC_PAGE, 0, 0, 0) +
                  owned_both_count_scan(DOC_PAGE) ==
                  hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) &&
              hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, DOC_PAGE, 2, 0, 0) == NONE_U32_WORD,
              "page idx2 bg failed img0 nat9x1 dec2x3: op 306 page 1 (failed record still counts here; no failed term), op 253 pinned 3, partition 1+2==3");
    }

    // 6. Pinning restamps: owned img0 (holds), bg adopted img77 (holds),
    //    bg dec_w 0 (falls to 0 beside op 253; op 300 holds at 1 — both-gate
    //    separation, op 294 falls), bg dec_h 0 (holds 0), bg nat_w 0 (holds 0
    //    beside op 294 holding at 1), bg nat_h 0 (holds 0), bg restored (1),
    //    owned dec_w 0 (holds beside op 253 falling to 2; op 297 falls to 1),
    //    owned dec_h 0 (holds), owned restored, owned nat_w 0 (holds beside
    //    op 253 falling to 2), owned nat_h 0 (holds), owned restored.
    {
        stamp_image(DOC_PAGE, 1, 1, 0, 5, 5, 3, 7);
        check(hokka_doc_state_op(DOC_IMAGE_BG_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 3 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_COUNT, DOC_PAGE, 0, 0, 0) +
                  owned_both_count_scan(DOC_PAGE) == 3,
              "page idx1 restamped img0: op 306 page 1 still (img_id stamps move nothing here), partition 1+2==3");
        stamp_image(DOC_PAGE, 2, 0, 77, 9, 1, 2, 3);
        check(hokka_doc_state_op(DOC_IMAGE_BG_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 3 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_COUNT, DOC_PAGE, 0, 0, 0) +
                  owned_both_count_scan(DOC_PAGE) == 3,
              "page idx2 bg adopted img77 not-failed: op 306 page 1 still (adopted bg record still counts here), partition 1+2==3");
        stamp_image(DOC_PAGE, 2, 1, 0, 9, 1, 0, 3);
        check(hokka_doc_state_op(DOC_IMAGE_BG_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_COUNT, DOC_PAGE, 0, 0, 0) +
                  owned_both_count_scan(DOC_PAGE) == 2,
              "page idx2 bg failed img0 nat9x1 dec0x3: op 306 page 0 (dec gate drops the bg record here; op 300 holds at 1 beside it, op 294 falls), partition 0+2==2");
        stamp_image(DOC_PAGE, 2, 1, 0, 9, 1, 2, 0);
        check(hokka_doc_state_op(DOC_IMAGE_BG_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_COUNT, DOC_PAGE, 0, 0, 0) ==
                  bg_both_count_scan(DOC_PAGE),
              "page idx2 bg failed img0 nat9x1 dec2x0: op 306 page 0 still (dec_h gate drops beside op 253; op 300 holds at 1)");
        stamp_image(DOC_PAGE, 2, 1, 0, 0, 1, 2, 3);
        check(hokka_doc_state_op(DOC_IMAGE_BG_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_COUNT, DOC_PAGE, 0, 0, 0) +
                  owned_both_count_scan(DOC_PAGE) == 2,
              "page idx2 bg failed img0 nat0x1 dec2x3: op 306 page 0 still (nat gate drops the bg record here; op 288 holds at 1, op 294 holds at 1), partition 0+2==2");
        stamp_image(DOC_PAGE, 2, 1, 0, 9, 0, 2, 3);
        check(hokka_doc_state_op(DOC_IMAGE_BG_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_COUNT, DOC_PAGE, 0, 0, 0) ==
                  bg_both_count_scan(DOC_PAGE),
              "page idx2 bg failed img0 nat9x0 dec2x3: op 306 page 0 still (nat_h gate drops beside op 253)");
        stamp_image(DOC_PAGE, 2, 1, 0, 9, 1, 2, 3);
        check(hokka_doc_state_op(DOC_IMAGE_BG_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 3 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 936 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_COUNT, DOC_PAGE, 0, 0, 0) +
                  owned_both_count_scan(DOC_PAGE) == 3,
              "page idx2 bg restored nat9x1 dec2x3: op 306 page 1 restored, op 289 pinned 36");
        stamp_image(DOC_PAGE, 0, 1, 7, 20, 10, 0, 8);
        check(hokka_doc_state_op(DOC_IMAGE_BG_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 136 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 108 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_COUNT, DOC_PAGE, 0, 0, 0) +
                  owned_both_count_scan(DOC_PAGE) == 2,
              "page idx0 owned img7 nat20x10 dec0x8: op 306 page 1 still (owned dec stamps move nothing here; op 253 falls to 2 beside it, partition 1+1==2)");
        stamp_image(DOC_PAGE, 0, 0, 7, 20, 10, 5, 0);
        check(hokka_doc_state_op(DOC_IMAGE_BG_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_COUNT, DOC_PAGE, 0, 0, 0) ==
                  bg_both_count_scan(DOC_PAGE),
              "page idx0 owned img7 nat20x10 dec5x0: op 306 page 1 still (owned dec_h stamps move nothing here)");
        stamp_image(DOC_PAGE, 0, 0, 7, 20, 10, 5, 8);
        check(hokka_doc_state_op(DOC_IMAGE_BG_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 3 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_COUNT, DOC_PAGE, 0, 0, 0) == 2,
              "page idx0 owned restored nat20x10 dec5x8: op 306 page 1 still");
        stamp_image(DOC_PAGE, 0, 1, 7, 0, 10, 5, 8);
        check(hokka_doc_state_op(DOC_IMAGE_BG_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_COUNT, DOC_PAGE, 0, 0, 0) +
                  owned_both_count_scan(DOC_PAGE) == 2,
              "page idx0 owned img7 nat0x10 dec5x8: op 306 page 1 still (bg both gate unaffected by owned stamps; op 253 falls to 2 beside it)");
        stamp_image(DOC_PAGE, 0, 0, 7, 20, 0, 5, 8);
        check(hokka_doc_state_op(DOC_IMAGE_BG_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_COUNT, DOC_PAGE, 0, 0, 0) ==
                  bg_both_count_scan(DOC_PAGE),
              "page idx0 owned img7 nat20x0 dec5x8: op 306 page 1 still (owned nat_h stamps move nothing here)");
        stamp_image(DOC_PAGE, 0, 0, 7, 20, 10, 5, 8);
        check(hokka_doc_state_op(DOC_IMAGE_BG_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 3 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900,
              "page idx0 owned restored2 nat20x10 dec5x8: op 306 page 1 still, op 253 pinned 3");
    }

    // 7. Chrome stamps: owned failed + bg not-failed.
    {
        stamp_image(DOC_CHROME, 0, 1, 11, 4, 4, 2, 6);
        stamp_image(DOC_CHROME, 1, 0, 0, 6, 3, 2, 1);
        check(hokka_doc_state_op(DOC_IMAGE_BG_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 136 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 56 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 72 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 8 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_COUNT, DOC_CHROME, 0, 0, 0) +
                  owned_both_count_scan(DOC_CHROME) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_COUNT, DOC_PAGE, 0, 0, 0) +
                  owned_both_count_scan(DOC_PAGE) == 3,
              "chrome idx0 failed img11 nat4x4 dec2x6 + idx1 bg not-failed img0 nat6x3 dec2x1: op 306 chrome 1 / page 1 still, partition 1+1==2 chrome / 1+2==3 page");
        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, DOC_CHROME, 1, 0, 0) == NONE_U32_WORD &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_COUNT, DOC_CHROME, 0, 0, 0) ==
                  bg_both_count_scan(DOC_CHROME),
              "chrome stamps: op 253 pinned 2, op 118 NONE_U32 on chrome idx1 still");
    }

    // 8. Out-of-range stamp moves nothing; far args ignored.
    {
        stamp_image(DOC_PAGE, 99, 1, 3, 8, 8, 8, 8);
        const uint64_t page_bg_both = hokka_doc_state_op(DOC_IMAGE_BG_BOTH_COUNT, DOC_PAGE, 0, 0, 0);
        const uint64_t chrome_bg_both = hokka_doc_state_op(DOC_IMAGE_BG_BOTH_COUNT, DOC_CHROME, 0, 0, 0);
        check(page_bg_both == 1 && chrome_bg_both == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_COUNT, DOC_PAGE, 4242u, 7u, 99ULL) == page_bg_both &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_COUNT, DOC_CHROME, 4242u, 7u, 99ULL) == chrome_bg_both &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_COUNT, DOC_UNKNOWN, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 4242u, 7u, 99ULL) == 3,
              "out-of-range stamp moves nothing; op 306 ignores arg1/arg2/arg_bytes (1/1); unknown doc answers 0");
    }

    // 9. Lifecycle: routed reset clears page only; reload restamps fresh.
    {
        check(hokka_doc_lifecycle_op(LIFE_RESET, DOC_PAGE, 0, 0, 0) == 1,
              "routed reset of page document returns 1 (setup)");
        check(hokka_doc_state_op(DOC_IMAGE_BG_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_CHROME, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, DOC_CHROME, 1, 0, 0) == NONE_U32_WORD,
              "page reset: op 306 page 0 (records cleared outright), chrome 1 still; closed-document op 118 answers 0 not NONE_U32");
        (void)hokka_doc_select(DOC_PAGE);
        (void)legacy_load(kPageHtml, 800.0f);
        check(hokka_doc_state_op(DOC_IMAGE_BG_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE, 0, 0, 0) == 3 &&
              hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, DOC_PAGE, 2, 0, 0) == NONE_U32_WORD &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_COUNT, DOC_PAGE, 0, 0, 0) +
                  owned_both_count_scan(DOC_PAGE) == 0,
              "page reload: op 306 page 0 restored (records re-registered unstamped at load), partition 0+0==0");
    }

    // 10. Pure-read control.
    {
        const uint64_t page_now = hokka_doc_state_op(DOC_IMAGE_BG_BOTH_COUNT, DOC_PAGE, 0, 0, 0);
        const uint64_t chrome_now = hokka_doc_state_op(DOC_IMAGE_BG_BOTH_COUNT, DOC_CHROME, 0, 0, 0);
        (void)hokka_doc_state_op(DOC_IMAGE_BG_BOTH_COUNT, DOC_PAGE, 0, 0, 0);
        (void)hokka_doc_state_op(DOC_IMAGE_BG_BOTH_COUNT, DOC_CHROME, 0, 0, 0);
        check(hokka_doc_state_op(DOC_IMAGE_BG_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == page_now &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == chrome_now &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) != 0 &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) != 0 &&
              page_nodes0 != 0 && chrome_nodes0 != 0,
              "pure-read control: repeated op 306 reads move nothing");
    }

    printf("RESULT %s\n", g_fail ? "FAIL" : "PASS");
    return g_fail ? 1 : 0;
}
'''
s = s[:idx] + main_new
P.write_text(s)
print("bgbothc main replaced; len", len(s))
