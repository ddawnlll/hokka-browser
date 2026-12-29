// ============================================================================
// bgdecb_route_doc_test.c — the per-document background-image
//            (ownerless) DECODED-bytes resolve in the named
//            document (batch 168); natural-gated DECODED bytes
//            op 302 (batch 180)
// ============================================================================
//
// WHY
//   #206 stage 1: op 290 (batch 168) weighs ownerless records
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
//   nothing. Op 290 legs are re-pinned unchanged beneath.
//
// WHAT
//   The figure rides the batch-16 numeric document-state
//   multiplex as one new op (no new export, no widening of any
//   pinned op, no signature change), keyed by nothing
//   (arg1/arg2/arg_bytes unused — the op-92/op-190 precedent):
//       numeric op 290 -> the BACKGROUND-IMAGE (ownerless)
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
//   numeric ops 0-301 keep their exact semantics.
//   Loads disjoint fixtures side by side (page: <style> bg +
//   two <img> — three records, the last ownerless; chrome:
//   <style> bg + one <img> — two records, the last ownerless),
//   then requires, from EITHER selection, on every stamp:
//   op 290 page 0 / chrome 0 fresh (24/8 once the background
//   records are stamped), op 302 page/chrome figures and op 283
//   read as the partition parent (op 301 natural twin pinned
//   beside it), op 250 read as the ungated partition parent,
//   per-record op 118 pinning the ownerless word on the
//   background record only, companion aggregates pinned (op 286
//   with-img_id natural-gated decoded bytes, op 289 ownerless
//   natural bytes, op 250 total decoded bytes, op 258 unfailed
//   decoded bytes, op 211 failed count, op 256 unfailed count),
//   far-args identity, unknown-doc 0, reset/reload lifecycle.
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

// Pinned reads re-pinned here (legacy pin legs + family companions).
#define DOC_NODE_COUNT     0u
#define DOC_IMAGE_COUNT    5u
#define DOC_LEDGER_TOTAL   19u
#define DOC_LEDGER_CORE    208u
#define DOC_IMAGE_DOM_DENSE 118u
#define DOC_IMAGE_FAILED_N 211u
#define DOC_IMAGE_TOTAL_DEC_BYTES 250u
#define DOC_IMAGE_UNFAILED_COUNT 256u
#define DOC_IMAGE_UNFAILED_DEC_BYTES 258u
#define DOC_IMAGE_ID_NAT_DEC_BYTES 286u
#define DOC_IMAGE_BG_COUNT 288u
#define DOC_IMAGE_BG_NAT_BYTES 289u

// Batch-168 background-image (ownerless) decoded image bytes.
#define DOC_IMAGE_BG_DEC_BYTES 290u

// Batch-179 background natural-gated natural bytes / batch-180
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

// Batch-28 routed image stamp used as fixture setup: op 4
// SET_META_DECODED_FULL_DIMS (arg1 = index bits 0..30 | failed
// flag bit 31, arg2 = nat_w<<16 | nat_h, arg_bytes = img_id<<32 |
// dec_w<<16 | dec_h).
#define IMAGE_OP_SET_META_DECODED_DIMS 4u

// Batch-16 text ops pinned here (title binding + purity legs).
#define DOC_TEXT_TITLE   0u

static int g_fail = 0;

// Records one failed check.
static void check(int ok, const char *what) {
    if (!ok) { printf("FAIL %s\n", what); g_fail = 1; }
}

// Wraps a C string as a core slice.
static sl_u8 slice_of(const char *text) {
    sl_u8 slice = {(uint8_t *)text, (int64_t)strlen(text)};
    return slice;
}

// Legacy load of `html` into the selected document at `width`
// (fixture setup only).
static uint32_t legacy_load(const char *html, float width) {
    hokka_doc_reset();
    return hokka_load_html(slice_of(html), width);
}

// True when text op `op`'s slice in `doc_id` (arg1 = 0)
// byte-equals `want`.
static int slice_equals_str(uint32_t op, uint32_t doc_id, const char *want) {
    int64_t len = -1;
    const uint8_t *slice =
        hokka_doc_state_op_text(op, doc_id, 0, slice_of(""), &len);
    size_t want_len = strlen(want);
    if (len < 0 || (size_t)len != want_len) { return 0; }
    if (want_len == 0) { return 1; }
    return slice && memcmp(slice, want, want_len) == 0;
}

// Disjoint fixtures (probe-verified; raw/probe-batch168.c): page
// carries a <style> body background + two <img> (three records,
// idx 2 ownerless); chrome carries a <style> body background +
// one <img> (two records, idx 1 ownerless). Every record stands
// unadopted (img_id/nat/dec 0) and unfailed at load. Titles
// page-bg290 / chrome-bg290 give fresh cores page 1589 /
// chrome 1494 (probe-batch168).
static const char kPageHtml[] =
    "<!doctype html><html><head><title>page-bg290</title>"
    "<style>body{background-image:url(bg290.png)}</style></head><body>"
    "<p id=pageone>hi</p><img src=page290.png><img src=page2-290.png>"
    "</body></html>";
static const char kChromeHtml[] =
    "<!doctype html><html><head><title>chrome-bg290</title>"
    "<style>body{background-image:url(cbg290.png)}</style></head><body>"
    "<p id=chromex>z</p><img src=chrome290.png>"
    "</body></html>";

static const char kPageTitle[] = "page-bg290";
static const char kChromeTitle[] = "chrome-bg290";

// Probe-verified standing figures on these fixtures: fresh loads
// (no stamps) — page core 1589, chrome core 1494, page fused
// op 19 under page selection 3083 = 1589+1494, chrome 1494.
#define PAGE_CORE_FRESH    1589ULL
#define CHROME_CORE_FRESH  1494ULL

#define NONE_U32_WORD 4294967295ULL

// arg1 packing for routed image op 4 (batch-28 idiom, copied here
// so this judge stays independent of the batch-28 judge).
static uint32_t dims_arg1(uint32_t idx, uint32_t failed) {
    return (failed ? 0x80000000u : 0u) | (idx & 0x7FFFFFFFu);
}

// Stamps image record `idx` of `doc_id` through routed image op 4:
// full img_id, nat/dec dims (16-bit fields), failed flag.
static void stamp_image(uint32_t doc_id, uint32_t idx, uint32_t failed,
                        uint32_t img_id, uint32_t nat_w, uint32_t nat_h,
                        uint32_t dec_w, uint32_t dec_h) {
    uint32_t arg2 = (nat_w << 16) | nat_h;
    uint64_t arg_bytes = ((uint64_t)img_id << 32) |
                         ((uint64_t)dec_w << 16) | dec_h;
    (void)hokka_image_op(IMAGE_OP_SET_META_DECODED_DIMS, doc_id,
                         dims_arg1(idx, failed), arg2, arg_bytes);
}

// Owned natural-gated decoded bytes by per-record scan — partition twin of op 302 vs op 283.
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

int main(int argc, char **argv) {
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
