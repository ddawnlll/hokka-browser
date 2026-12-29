// ============================================================================
// bgdecc_route_doc_test.c — the per-document background-image
//            DECODED-GATED COUNT resolve in the named document (batch 172)
// ============================================================================
//
// WHY
//   #206 stage 1: op 288 (batch 166) counts ownerless records
//   (dom_dense == NONE_U32) with no dims gate and op 251 counts
//   every record at decoded dims, but no aggregate counts the
//   intersection: the ownerless records AT decoded dims. A host
//   auditing background resources could not weigh how many of
//   them stand decoded without an op-118 scan. This count
//   resolves op 294 + ownedDecGatedCount == op 251 on EVERY
//   stamp (pinned 1+2==3 page / 1+1==2 chrome; held at dec_w 0
//   and dec_h 0 where it falls beside op 251, and at nat_w 0
//   where it holds beside op 289 falling — the separations
//   below). Pure, keyed by nothing.
//
// WHAT
//   The figure rides the batch-16 numeric document-state
//   multiplex as one new op (no new export, no widening of any
//   pinned op, no signature change), keyed by nothing
//   (arg1/arg2/arg_bytes unused — the op-92/op-190 precedent):
//       numeric op 294 -> the BACKGROUND decoded-gated COUNT of
//                         the document `doc_id` names (records
//                         with dom_dense == NONE_U32 AND
//                         dec_w/dec_h both nonzero — NO failed
//                         term, NO img_id term, NO nat terms —
//                         the decoded-gated count twin of
//                         `background_image_count` op 288 on
//                         the ownerless gate; this count and
//                         the owned decoded-gated scan
//                         partition op 251)
//   Numeric op 294 is the next free slot after numeric op 293
//   (owned decoded image bytes, batch 171); numeric ops 0-293
//   keep their exact semantics.
//   Loads disjoint fixtures side by side (page: <style> bg +
//   two <img> — three records, the last ownerless; chrome:
//   <style> bg + one <img> — two records, the last ownerless),
//   then requires, from EITHER selection, on every stamp:
//   op 294 page/chrome figures, op 251 read as the partition
//   parent, per-record op 118 pinning the ownerless word on the
//   background record only, companion aggregates pinned (op 288
//   ownerless count, op 289 ownerless natural bytes, op 290
//   ownerless decoded bytes, op 291 owned count, op 292 owned
//   natural bytes, op 293 owned decoded bytes, op 280 decoded-
//   gated natural bytes, op 281 decoded-gated decoded bytes,
//   op 211 failed count, op 256 unfailed count), far-args
//   identity, unknown-doc 0, reset/reload lifecycle.
//
// WHERE
//   `make multidoc-test` ──builds/runs──▶ this test ──▶ core exports
//
// INVARIANTS
//   - Judge and implementation change in separate commits [M:I10].
//   - Exit 0 = PASS; every failed check prints one line and exits 1.
//
// MONOGRAPH   [M:I10] [M:I9] [M:I1] [M:Y8] [M:HOKKA_LEDGER] [M:M1c]
// ============================================================================
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "hokka_core.h"

#define DOC_PAGE    0u
#define DOC_CHROME  1u
#define DOC_UNKNOWN 9u

#define LIFE_RESET 0u

#define DOC_NODE_COUNT     0u
#define DOC_IMAGE_COUNT    5u
#define DOC_LEDGER_TOTAL   19u
#define DOC_LEDGER_CORE    208u
#define DOC_IMAGE_FAILED_N 211u
#define DOC_IMAGE_UNFAILED_N 256u
#define DOC_IMAGE_UNFAILED_NAT_BYTES 257u
#define DOC_IMAGE_UNFAILED_DEC_BYTES 258u
#define DOC_IMAGE_DECGATED_NAT_BYTES 280u
#define DOC_IMAGE_DECGATED_DEC_BYTES 281u
#define DOC_IMAGE_TOTAL_NAT_BYTES 249u
#define DOC_IMAGE_TOTAL_DEC_BYTES 250u
#define DOC_IMAGE_TOTAL_DEC_COUNT 251u
#define DOC_IMAGE_BG_COUNT 288u
#define DOC_IMAGE_BG_NAT_BYTES 289u
#define DOC_IMAGE_BG_DEC_BYTES 290u
#define DOC_IMAGE_OWNED_COUNT 291u
#define DOC_IMAGE_OWNED_NAT_BYTES 292u
#define DOC_IMAGE_OWNED_DEC_BYTES 293u

// Batch-172 background decoded-gated count.
#define DOC_IMAGE_BG_DEC_COUNT 294u

#define DOC_IMAGE_DEC_W 115u
#define DOC_IMAGE_DEC_H 116u
#define DOC_IMAGE_DOM_DENSE 118u

#define IMAGE_OP_SET_META_DECODED_DIMS 4u

#define DOC_TEXT_TITLE   0u

static int g_fail = 0;

static void check(int ok, const char *what) {
    if (!ok) { printf("FAIL %s\n", what); g_fail = 1; }
}

static sl_u8 slice_of(const char *text) {
    sl_u8 slice = {(uint8_t *)text, (int64_t)strlen(text)};
    return slice;
}

static uint32_t legacy_load(const char *html, float width) {
    hokka_doc_reset();
    return hokka_load_html(slice_of(html), width);
}

static int slice_equals_str(uint32_t op, uint32_t doc_id, const char *want) {
    int64_t len = -1;
    const uint8_t *slice =
        hokka_doc_state_op_text(op, doc_id, 0, slice_of(""), &len);
    size_t want_len = strlen(want);
    if (len < 0 || (size_t)len != want_len) { return 0; }
    if (want_len == 0) { return 1; }
    return slice && memcmp(slice, want, want_len) == 0;
}

// Probe-verified fixtures (raw/probe-batch172.c): page bg idx2,
// chrome bg idx1; fresh cores page 1589 / chrome 1494.
static const char kPageHtml[] =
    "<!doctype html><html><head><title>page-bg294</title>"
    "<style>body{background-image:url(bg294.png)}</style></head><body>"
    "<p id=pageone>hi</p><img src=page294.png><img src=page2-294.png>"
    "</body></html>";
static const char kChromeHtml[] =
    "<!doctype html><html><head><title>chrome-bg294</title>"
    "<style>body{background-image:url(cbg294.png)}</style></head><body>"
    "<p id=chromex>z</p><img src=chrome294.png>"
    "</body></html>";

static const char kPageTitle[] = "page-bg294";
static const char kChromeTitle[] = "chrome-bg294";

#define PAGE_CORE_FRESH    1589ULL
#define CHROME_CORE_FRESH  1494ULL

#define NONE_U32_WORD 4294967295ULL

static uint32_t dims_arg1(uint32_t idx, uint32_t failed) {
    return (failed ? 0x80000000u : 0u) | (idx & 0x7FFFFFFFu);
}

static void stamp_image(uint32_t doc_id, uint32_t idx, uint32_t failed,
                        uint32_t img_id, uint32_t nat_w, uint32_t nat_h,
                        uint32_t dec_w, uint32_t dec_h) {
    uint32_t arg2 = (nat_w << 16) | nat_h;
    uint64_t arg_bytes = ((uint64_t)img_id << 32) |
                         ((uint64_t)dec_w << 16) | dec_h;
    (void)hokka_image_op(IMAGE_OP_SET_META_DECODED_DIMS, doc_id,
                         dims_arg1(idx, failed), arg2, arg_bytes);
}

// Owned decoded-gated count by per-record scan — partition twin of op 294 vs op 251.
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

// Background decoded-gated count by per-record scan — cross-check of op 294.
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
}

int main(int argc, char **argv) {
    goose_init(argc, argv);

    (void)hokka_doc_select(DOC_PAGE);
    (void)legacy_load(kPageHtml, 800.0f);
    (void)hokka_doc_select(DOC_CHROME);
    (void)legacy_load(kChromeHtml, 1024.0f);
    (void)hokka_doc_select(DOC_PAGE);

    const uint64_t page_nodes0 = hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0);
    const uint64_t chrome_nodes0 = hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0);

    // 1. Fresh loads: op 294 0/0 (no record at decoded dims), op 251 0/0,
    //    op 288 1/1, op 291 2/1, op 118 NONE on bg only, fused cores 3083/1494.
    {
        check(hokka_doc_state_op(DOC_IMAGE_BG_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_COUNT, DOC_PAGE, 0, 0, 0) +
                  owned_dec_count_scan(DOC_PAGE) ==
                  hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_COUNT, DOC_PAGE, 0, 0, 0) &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_COUNT, DOC_PAGE, 0, 0, 0) ==
                  bg_dec_count_scan(DOC_PAGE),
              "fresh loads: op 294 page 0 / chrome 0 (no decoded dims yet), op 251 pinned 0/0, partition 0+0==0");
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
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_COUNT, DOC_CHROME, 0, 0, 0) == 0,
              "op 294 identical from chrome selection (fresh figures)");
        (void)hokka_doc_select(DOC_PAGE);
        check(slice_equals_str(DOC_TEXT_TITLE, DOC_PAGE, kPageTitle) &&
              slice_equals_str(DOC_TEXT_TITLE, DOC_CHROME, kChromeTitle) &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_COUNT, DOC_CHROME, 0, 0, 0) == 0,
              "op 294 identical from page selection (selection-independent)");
    }

    // 3. Owned adopted stamp: op 294 holds 0, op 251 climbs to 1.
    {
        stamp_image(DOC_PAGE, 0, 0, 7, 20, 10, 5, 8);
        check(hokka_doc_state_op(DOC_IMAGE_BG_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_DECGATED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_DECGATED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_COUNT, DOC_PAGE, 0, 0, 0) +
                  owned_dec_count_scan(DOC_PAGE) ==
                  hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_COUNT, DOC_PAGE, 0, 0, 0) &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_COUNT, DOC_PAGE, 0, 0, 0) ==
                  bg_dec_count_scan(DOC_PAGE),
              "page idx0 owned adopted img7 nat20x10 dec5x8: op 294 page 0 still (owned record never counts here), op 251 pinned 1, partition 0+1==1");
    }

    // 4. Owned failed stamp: op 294 holds 0 (NO failed/img terms move it), op 251 to 2.
    {
        stamp_image(DOC_PAGE, 1, 1, 9, 5, 5, 3, 7);
        check(hokka_doc_state_op(DOC_IMAGE_BG_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_DECGATED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_COUNT, DOC_PAGE, 0, 0, 0) ==
                  bg_dec_count_scan(DOC_PAGE),
              "page idx1 owned failed img9 nat5x5 dec3x7: op 294 page 0 still, op 251 pinned 2, op 211 pinned 1");
    }

    // 5. Background stamp (failed, img 0): op 294 climbs to 1 (NO failed term),
    //    op 251 to 3, op 288 holds 1, op 289/290 climb beside it.
    {
        stamp_image(DOC_PAGE, 2, 1, 0, 9, 1, 2, 3);
        check(hokka_doc_state_op(DOC_IMAGE_BG_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 3 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 24 &&
              hokka_doc_state_op(DOC_IMAGE_DECGATED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 936 &&
              hokka_doc_state_op(DOC_IMAGE_DECGATED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 268 &&
              hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, DOC_PAGE, 2, 0, 0) == NONE_U32_WORD &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_COUNT, DOC_PAGE, 0, 0, 0) +
                  owned_dec_count_scan(DOC_PAGE) ==
                  hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_COUNT, DOC_PAGE, 0, 0, 0),
              "page idx2 bg failed img0 nat9x1 dec2x3: op 294 page 1 (failed record still counts here), op 251 pinned 3, partition 1+2==3");
    }

    // 6. Pinning restamps: owned img0 (holds), bg adopted img77 (holds),
    //    bg dec_w 0 (falls), bg dec_h 0 (falls), bg nat_w 0 (holds), restored.
    {
        stamp_image(DOC_PAGE, 1, 1, 0, 5, 5, 3, 7);
        check(hokka_doc_state_op(DOC_IMAGE_BG_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 3 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_COUNT, DOC_PAGE, 0, 0, 0) +
                  owned_dec_count_scan(DOC_PAGE) == 3,
              "page idx1 restamped img0: op 294 page 1 still (img_id stamps move nothing here), partition 1+2==3");
        stamp_image(DOC_PAGE, 2, 0, 77, 9, 1, 2, 3);
        check(hokka_doc_state_op(DOC_IMAGE_BG_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 3 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_COUNT, DOC_PAGE, 0, 0, 0) +
                  owned_dec_count_scan(DOC_PAGE) == 3,
              "page idx2 bg adopted img77 not-failed: op 294 page 1 still (adopted bg record still counts here), partition 1+2==3");
        stamp_image(DOC_PAGE, 2, 1, 0, 9, 1, 0, 3);
        check(hokka_doc_state_op(DOC_IMAGE_BG_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_DECGATED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_COUNT, DOC_PAGE, 0, 0, 0) +
                  owned_dec_count_scan(DOC_PAGE) == 2,
              "page idx2 bg failed img0 nat9x1 dec0x3: op 294 page 0 (dec gate drops it), op 288 pinned 1, partition 0+2==2");
        stamp_image(DOC_PAGE, 2, 1, 0, 9, 1, 2, 0);
        check(hokka_doc_state_op(DOC_IMAGE_BG_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_COUNT, DOC_PAGE, 0, 0, 0) ==
                  bg_dec_count_scan(DOC_PAGE),
              "page idx2 bg failed img0 nat9x1 dec2x0: op 294 page 0 still (dec_h gate drops it), partition 0+2==2");
        stamp_image(DOC_PAGE, 2, 1, 0, 0, 1, 2, 3);
        check(hokka_doc_state_op(DOC_IMAGE_BG_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 3 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 24 &&
              hokka_doc_state_op(DOC_IMAGE_DECGATED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_COUNT, DOC_PAGE, 0, 0, 0) +
                  owned_dec_count_scan(DOC_PAGE) == 3,
              "page idx2 bg failed img0 nat0x1 dec2x3: op 294 page 1 restored (NO nat term gates this count; op 289 falls to 0 beside it), partition 1+2==3");
        stamp_image(DOC_PAGE, 2, 1, 0, 9, 1, 2, 3);
        check(hokka_doc_state_op(DOC_IMAGE_BG_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 3 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36,
              "page idx2 bg restored nat9x1 dec2x3: op 294 page 1 still, op 289 pinned 36");
    }

    // 7. Chrome stamps: owned failed + bg not-failed.
    {
        stamp_image(DOC_CHROME, 0, 1, 11, 4, 4, 2, 6);
        stamp_image(DOC_CHROME, 1, 0, 0, 6, 3, 2, 1);
        check(hokka_doc_state_op(DOC_IMAGE_BG_DEC_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_COUNT, DOC_CHROME, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 72 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 8 &&
              hokka_doc_state_op(DOC_IMAGE_DECGATED_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 136 &&
              hokka_doc_state_op(DOC_IMAGE_DECGATED_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 56 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_COUNT, DOC_CHROME, 0, 0, 0) +
                  owned_dec_count_scan(DOC_CHROME) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_COUNT, DOC_PAGE, 0, 0, 0) +
                  owned_dec_count_scan(DOC_PAGE) ==
                  hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_COUNT, DOC_PAGE, 0, 0, 0),
              "chrome idx0 failed img11 nat4x4 dec2x6 + idx1 bg not-failed img0 nat6x3 dec2x1: op 294 chrome 1 / page 1 still, partition 1+1==2 chrome / 1+2==3 page");
        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_COUNT, DOC_CHROME, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, DOC_CHROME, 1, 0, 0) == NONE_U32_WORD &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_COUNT, DOC_CHROME, 0, 0, 0) ==
                  bg_dec_count_scan(DOC_CHROME),
              "chrome stamps: op 251 pinned 2, op 118 NONE_U32 on chrome idx1 still");
    }

    // 8. Out-of-range stamp moves nothing; far args ignored.
    {
        stamp_image(DOC_PAGE, 99, 1, 3, 8, 8, 8, 8);
        const uint64_t page_bg_dec = hokka_doc_state_op(DOC_IMAGE_BG_DEC_COUNT, DOC_PAGE, 0, 0, 0);
        const uint64_t chrome_bg_dec = hokka_doc_state_op(DOC_IMAGE_BG_DEC_COUNT, DOC_CHROME, 0, 0, 0);
        check(page_bg_dec == 1 && chrome_bg_dec == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_COUNT, DOC_PAGE, 4242u, 7u, 99ULL) == page_bg_dec &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_COUNT, DOC_CHROME, 4242u, 7u, 99ULL) == chrome_bg_dec &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_COUNT, DOC_UNKNOWN, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_COUNT, DOC_PAGE, 4242u, 7u, 99ULL) == 3,
              "out-of-range stamp moves nothing; op 294 ignores arg1/arg2/arg_bytes (1/1); unknown doc answers 0");
    }

    // 9. Lifecycle: routed reset clears page only; reload restamps fresh.
    {
        check(hokka_doc_lifecycle_op(LIFE_RESET, DOC_PAGE, 0, 0, 0) == 1,
              "routed reset of page document returns 1 (setup)");
        check(hokka_doc_state_op(DOC_IMAGE_BG_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_CHROME, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, DOC_CHROME, 1, 0, 0) == NONE_U32_WORD,
              "page reset: op 294 page 0 (records cleared outright), chrome 1 still; closed-document op 118 answers 0 not NONE_U32");
        (void)hokka_doc_select(DOC_PAGE);
        (void)legacy_load(kPageHtml, 800.0f);
        check(hokka_doc_state_op(DOC_IMAGE_BG_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE, 0, 0, 0) == 3 &&
              hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, DOC_PAGE, 2, 0, 0) == NONE_U32_WORD &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_COUNT, DOC_PAGE, 0, 0, 0) +
                  owned_dec_count_scan(DOC_PAGE) == 0,
              "page reload: op 294 page 0 restored (bg record re-registered unstamped at load), partition 0+0==0");
    }

    // 10. Pure-read control.
    {
        const uint64_t page_now = hokka_doc_state_op(DOC_IMAGE_BG_DEC_COUNT, DOC_PAGE, 0, 0, 0);
        const uint64_t chrome_now = hokka_doc_state_op(DOC_IMAGE_BG_DEC_COUNT, DOC_CHROME, 0, 0, 0);
        (void)hokka_doc_state_op(DOC_IMAGE_BG_DEC_COUNT, DOC_PAGE, 0, 0, 0);
        (void)hokka_doc_state_op(DOC_IMAGE_BG_DEC_COUNT, DOC_CHROME, 0, 0, 0);
        check(hokka_doc_state_op(DOC_IMAGE_BG_DEC_COUNT, DOC_PAGE, 0, 0, 0) == page_now &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_COUNT, DOC_CHROME, 0, 0, 0) == chrome_now &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) != 0 &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) != 0 &&
              page_nodes0 != 0 && chrome_nodes0 != 0,
              "pure-read control: repeated op 294 reads move nothing");
    }

    printf("RESULT %s\n", g_fail ? "FAIL" : "PASS");
    return g_fail ? 1 : 0;
}
