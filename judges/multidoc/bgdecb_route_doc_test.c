// ============================================================================
// bgdecb_route_doc_test.c — the per-document background-image
//            (ownerless) DECODED-bytes resolve in the named
//            document (batch 168)
// ============================================================================
//
// WHY
//   #206 stage 1: op 288 (batch 166) counts ownerless records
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
//   48). Pure, keyed by nothing.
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
//   Numeric op 290 is the next free slot after numeric op 289
//   (ownerless natural bytes, batch 167); numeric ops 0-289 keep
//   their exact semantics.
//   Loads disjoint fixtures side by side (page: <style> bg +
//   two <img> — three records, the last ownerless; chrome:
//   <style> bg + one <img> — two records, the last ownerless),
//   then requires, from EITHER selection, on every stamp:
//   op 290 page 0 / chrome 0 fresh (24/8 once the background
//   records are stamped), op 250 read as the partition parent,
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

// Sums owned (dom_dense != NONE_U32) decoded bytes of `doc_id` by
// per-record op-115/116/118 scan — the partition complement of
// op 290 against op 250.
static uint64_t owned_dec_bytes(uint32_t doc_id) {
    uint64_t n = hokka_doc_state_op(DOC_IMAGE_COUNT, doc_id, 0, 0, 0);
    uint64_t sum = 0;
    for (uint64_t i = 0; i < n; i++) {
        if (hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, doc_id, (uint32_t)i, 0, 0)
                != NONE_U32_WORD) {
            sum += hokka_doc_state_op(115u, doc_id, (uint32_t)i, 0, 0) *
                   hokka_doc_state_op(116u, doc_id, (uint32_t)i, 0, 0) * 4ULL;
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

    // 1. Fresh-load pin: op 290 answers 0/0 (background records
    //    stand at dec 0), op 250/op 5 count 0/0 and 3/2, op 288
    //    counts 1/1, op 289 weighs 0/0, op 118 pins NONE_U32 on
    //    the background record only, op 19 fuses the cores.
    {
        check(hokka_doc_state_op(DOC_IMAGE_BG_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE, 0, 0, 0) == 3 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_CHROME, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_BYTES, DOC_PAGE, 0, 0, 0) + owned_dec_bytes(DOC_PAGE) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_BYTES, DOC_CHROME, 0, 0, 0) + owned_dec_bytes(DOC_CHROME) == 0,
              "fresh loads: op 290 page 0 / chrome 0 (background records at dec 0), op 288 pinned 1/1, op 289 pinned 0/0, partition 0+0==0==op 250");
        check(hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, DOC_PAGE, 2, 0, 0) == NONE_U32_WORD &&
              hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, DOC_CHROME, 1, 0, 0) == NONE_U32_WORD &&
              hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, DOC_PAGE, 0, 0, 0) != NONE_U32_WORD &&
              hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, DOC_PAGE, 1, 0, 0) != NONE_U32_WORD &&
              hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, DOC_CHROME, 0, 0, 0) != NONE_U32_WORD &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_COUNT, DOC_PAGE, 0, 0, 0) == 3 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_COUNT, DOC_CHROME, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 0,
              "fresh loads: op 118 NONE_U32 on background records only (page idx2, chrome idx1); op 256 3/2, op 211 0");
        check(hokka_doc_state_op(DOC_LEDGER_CORE, DOC_PAGE, 0, 0, 0) == PAGE_CORE_FRESH &&
              hokka_doc_state_op(DOC_LEDGER_CORE, DOC_CHROME, 0, 0, 0) == CHROME_CORE_FRESH &&
              hokka_doc_state_op(DOC_LEDGER_TOTAL, DOC_PAGE, 0, 0, 0) ==
                  PAGE_CORE_FRESH + CHROME_CORE_FRESH &&
              hokka_doc_state_op(DOC_LEDGER_TOTAL, DOC_CHROME, 0, 0, 0) == CHROME_CORE_FRESH,
              "fresh loads: op 19 fuses the probe cores exactly (3083/1494)");
    }

    // 2. Selection independence: each document's own title names
    //    only itself; op 290 answers identically from either
    //    selection.
    {
        (void)hokka_doc_select(DOC_CHROME);
        check(slice_equals_str(DOC_TEXT_TITLE, DOC_CHROME, kChromeTitle) &&
              slice_equals_str(DOC_TEXT_TITLE, DOC_PAGE, kPageTitle) &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "op 290 identical from chrome selection (fresh figures)");
        (void)hokka_doc_select(DOC_PAGE);
        check(slice_equals_str(DOC_TEXT_TITLE, DOC_PAGE, kPageTitle) &&
              slice_equals_str(DOC_TEXT_TITLE, DOC_CHROME, kChromeTitle) &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "op 290 identical from page selection (selection-independent)");
    }

    // 3. Adopted-owned stamp: page record 0 (owned) adopted
    //    not-failed nat 20x10 dec 5x8 (img 7): op 290 stands 0
    //    (the stamp moves no ownerless record), op 250 climbs
    //    to 160, op 286 to 160.
    {
        stamp_image(DOC_PAGE, 0, 0, 7, 20, 10, 5, 8);
        check(hokka_doc_state_op(DOC_IMAGE_BG_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_ID_NAT_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_BYTES, DOC_PAGE, 0, 0, 0) + owned_dec_bytes(DOC_PAGE) ==
                  hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_PAGE, 0, 0, 0),
              "page idx0 owned adopted img7 nat20x10 dec5x8: op 290 page 0 still (owned stamp moves nothing), op 286 pinned 160, op 250 pinned 160, op 258 pinned 160, partition 0+160==160");
    }

    // 4. Failed-owned stamp: page record 1 (owned) failed
    //    img 9 nat 5x5 dec 3x7: op 290 stands 0; op 211 climbs
    //    to 1.
    {
        stamp_image(DOC_PAGE, 1, 1, 9, 5, 5, 3, 7);
        check(hokka_doc_state_op(DOC_IMAGE_BG_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_ID_NAT_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 244 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 244 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_BYTES, DOC_PAGE, 0, 0, 0) + owned_dec_bytes(DOC_PAGE) == 244,
              "page idx1 owned failed img9 nat5x5 dec3x7: op 290 page 0 still (failed owned record never weighs here), op 211 pinned 1, op 256 pinned 2, op 286/op 250 pinned 244, op 258 pinned 160");
    }

    // 5. Background-record stamp: page record 2 (ownerless)
    //    failed img 0 nat 9x1 dec 2x3: op 290 climbs to 24
    //    (2*3*4), op 211 climbs to 2, op 256 falls to 1, op 250
    //    to 268, op 286 stands at 244 — the failed and img_id
    //    separations.
    {
        stamp_image(DOC_PAGE, 2, 1, 0, 9, 1, 2, 3);
        check(hokka_doc_state_op(DOC_IMAGE_BG_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 24 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_ID_NAT_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 244 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 268 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&
              hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, DOC_PAGE, 2, 0, 0) == NONE_U32_WORD &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_BYTES, DOC_PAGE, 0, 0, 0) + owned_dec_bytes(DOC_PAGE) == 268,
              "page idx2 ownerless failed img0 nat9x1 dec2x3: op 290 page 24 (failed background record still weighs its decoded bytes here), op 211 pinned 2, op 256 pinned 1, op 286 pinned 244, op 258 pinned 160, op 289 pinned 36, op 250 pinned 268 (160+84+24), partition 24+244==268");
    }

    // 6. Pinning restamps: owned record 1 to img 0 (op 286 falls
    //    to 160, op 250 holds at 268, op 290 holds at 24), then
    //    the background record adopted img 77 not-failed (op 290
    //    holds at 24, op 286 climbs to 184, op 258 climbs to
    //    184, op 211 falls to 1).
    {
        stamp_image(DOC_PAGE, 1, 1, 0, 5, 5, 3, 7);
        check(hokka_doc_state_op(DOC_IMAGE_BG_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 24 &&
              hokka_doc_state_op(DOC_IMAGE_ID_NAT_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 268 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_BYTES, DOC_PAGE, 0, 0, 0) + owned_dec_bytes(DOC_PAGE) == 268,
              "page idx1 restamped img0 nat5x5: op 290 page 24 still, op 286 pinned 160 (img_id separation), op 250 pinned 268");
        stamp_image(DOC_PAGE, 2, 0, 77, 9, 1, 2, 3);
        check(hokka_doc_state_op(DOC_IMAGE_BG_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 24 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_ID_NAT_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 184 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 184 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 268 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_BYTES, DOC_PAGE, 0, 0, 0) + owned_dec_bytes(DOC_PAGE) == 268,
              "page idx2 ownerless adopted img77 not-failed nat9x1 dec2x3: op 290 page 24 (adopted background record still weighs here, img_id stamp moves nothing), op 286 pinned 184, op 258 pinned 184, op 211 pinned 1, partition 24+244==268");
    }

    // 7. Dim separations on the background record: nat_w 0 with
    //    dec 2x3 intact (op 290 holds at 24 — NO nat term gates
    //    this sum — beside op 289 falling to 0); dec_w 0 drops
    //    op 290 to 0 with a zero term (op 288 holds at 1, op 250
    //    falls to 244); dec_h 0 holds op 290 at 0 again with a
    //    zero term beside op 289 restored at 36 (dec_w intact at
    //    2 with dec_h 0 — the charge rides the product, not the
    //    gate).
    {
        stamp_image(DOC_PAGE, 2, 1, 0, 0, 1, 2, 3);
        check(hokka_doc_state_op(DOC_IMAGE_BG_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 24 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_ID_NAT_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 268 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_BYTES, DOC_PAGE, 0, 0, 0) + owned_dec_bytes(DOC_PAGE) == 268,
              "page idx2 ownerless failed img0 nat0x1 dec2x3: op 290 page 24 (no nat term gates this sum, decoded bytes stand), op 289 pinned 0 (nat separation inverted), op 288 pinned 1, op 286 pinned 160, op 250 pinned 268");
        stamp_image(DOC_PAGE, 2, 1, 0, 9, 1, 0, 3);
        check(hokka_doc_state_op(DOC_IMAGE_BG_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 244 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_BYTES, DOC_PAGE, 0, 0, 0) + owned_dec_bytes(DOC_PAGE) == 244,
              "page idx2 ownerless failed img0 nat9x1 dec0x3: op 290 page 0 (zero decoded term, record not gated out), op 288 pinned 1, op 289 pinned 36, op 250 pinned 244");
        stamp_image(DOC_PAGE, 2, 1, 0, 9, 1, 2, 0);
        check(hokka_doc_state_op(DOC_IMAGE_BG_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 244 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_BYTES, DOC_PAGE, 0, 0, 0) + owned_dec_bytes(DOC_PAGE) == 244,
              "page idx2 ownerless failed img0 nat9x1 dec2x0: op 290 page 0 (zero decoded term at dec_h 0), op 288 pinned 1, op 289 pinned 36, op 250 pinned 244");
    }

    // 8. Chrome stamps: owned record failed img 11 nat 4x4
    //    dec 2x6, then background record not-failed img 0
    //    nat 6x3 dec 2x1: op 290 chrome climbs to 8
    //    (2*1*4), op 286 beside it pinned 48, partition
    //    8+48==56==op 250; page figures untouched.
    {
        stamp_image(DOC_CHROME, 0, 1, 11, 4, 4, 2, 6);
        stamp_image(DOC_CHROME, 1, 0, 0, 6, 3, 2, 1);
        check(hokka_doc_state_op(DOC_IMAGE_BG_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 8 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_ID_NAT_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 56 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 72 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 8 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_BYTES, DOC_CHROME, 0, 0, 0) + owned_dec_bytes(DOC_CHROME) == 56 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_BYTES, DOC_PAGE, 0, 0, 0) + owned_dec_bytes(DOC_PAGE) == 244,
              "chrome idx0 failed img11 nat4x4 + idx1 ownerless not-failed img0 nat6x3 dec2x1: op 290 chrome 8, page 0 still, op 286/250 pinned 48/56 chrome, op 289 pinned 72, op 258 pinned 8, partition 8+48==56");
        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 56 &&
              hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, DOC_CHROME, 1, 0, 0) == NONE_U32_WORD,
              "chrome stamps: op 250 pinned 56 (48+8 decoded), op 118 NONE_U32 on chrome idx1 still");
    }

    // 9. Out-of-range stamp moves nothing; far args ignored.
    {
        stamp_image(DOC_PAGE, 99, 1, 3, 8, 8, 8, 8);
        const uint64_t page_bg = hokka_doc_state_op(DOC_IMAGE_BG_DEC_BYTES, DOC_PAGE, 0, 0, 0);
        const uint64_t chrome_bg = hokka_doc_state_op(DOC_IMAGE_BG_DEC_BYTES, DOC_CHROME, 0, 0, 0);
        check(page_bg == 0 && chrome_bg == 8 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_BYTES, DOC_PAGE, 4242u, 7u, 99ULL) == page_bg &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_BYTES, DOC_CHROME, 4242u, 7u, 99ULL) == chrome_bg &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_BYTES, DOC_UNKNOWN, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_PAGE, 4242u, 7u, 99ULL) == 244,
              "out-of-range stamp moves nothing; op 290 ignores arg1/arg2/arg_bytes (0/8); unknown doc answers 0");
    }

    // 10. Lifecycle: routed reset clears the page document only;
    //     reload restamps fresh records with the background
    //     record back at idx 2.
    {
        check(hokka_doc_lifecycle_op(LIFE_RESET, DOC_PAGE, 0, 0, 0) == 1,
              "routed reset of page document returns 1 (setup)");
        check(hokka_doc_state_op(DOC_IMAGE_BG_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 8 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_CHROME, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, DOC_CHROME, 1, 0, 0) == NONE_U32_WORD,
              "page reset: op 290 page 0 (records cleared outright), chrome 8 still; closed-document op 118 answers 0 not NONE_U32");
        (void)hokka_doc_select(DOC_PAGE);
        (void)legacy_load(kPageHtml, 800.0f);
        check(hokka_doc_state_op(DOC_IMAGE_BG_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 8 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE, 0, 0, 0) == 3 &&
              hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, DOC_PAGE, 2, 0, 0) == NONE_U32_WORD &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_BYTES, DOC_PAGE, 0, 0, 0) + owned_dec_bytes(DOC_PAGE) == 0,
              "page reload: op 290 page 0 restored (background record re-registered at load, at dec 0), partition 0+0==0");
    }

    // 11. Pure-read control: repeated routed reads move no figure
    //     or count in either document.
    {
        const uint64_t page_bg_now = hokka_doc_state_op(DOC_IMAGE_BG_DEC_BYTES, DOC_PAGE, 0, 0, 0);
        const uint64_t chrome_bg_now = hokka_doc_state_op(DOC_IMAGE_BG_DEC_BYTES, DOC_CHROME, 0, 0, 0);
        (void)hokka_doc_state_op(DOC_IMAGE_BG_DEC_BYTES, DOC_PAGE, 0, 0, 0);
        (void)hokka_doc_state_op(DOC_IMAGE_BG_DEC_BYTES, DOC_CHROME, 0, 0, 0);
        check(hokka_doc_state_op(DOC_IMAGE_BG_DEC_BYTES, DOC_PAGE, 0, 0, 0) == page_bg_now &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_BYTES, DOC_CHROME, 0, 0, 0) == chrome_bg_now &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) != 0 &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) != 0 &&
              page_nodes0 != 0 && chrome_nodes0 != 0,
              "pure-read control: repeated op 290 reads move nothing");
    }

    printf("RESULT %s\n", g_fail ? "FAIL" : "PASS");
    return g_fail ? 1 : 0;
}
