// ============================================================================
// owndecb_route_doc_test.c — the per-document owned-image
//            DECODED BYTES resolve in the named document (batch 171)
// ============================================================================
//
// WHY
//   #206 stage 1: op 290 (batch 168) weighs ownerless records
//   (dom_dense == NONE_U32) by decoded pixels and op 292
//   (batch 170) weighs the COMPLEMENT records by natural
//   pixels, but no aggregate weighs the complement by
//   DECODED pixels: op 250 weighs every record by decoded
//   pixels (268 on the pinned page stamps while the owned
//   records weigh 244) and op 118 reports one record's raw
//   dom_dense word. No aggregate weighs THAT subset without an
//   op-118 scan: a host auditing how many decoded bytes the
//   <img>-owned records hold could not answer it without
//   per-record scans. This sum resolves
//   op 293 + op 290 == op 250 on EVERY stamp (pinned 160+0==160
//   with one owned record adopted, 244+24==268 with the
//   background record itself stamp-failed at img_id 0 dec 2x3,
//   48+8==56 in chrome with the background record at dec 2x1 —
//   the failed/adopted/dims separations: no non-ownership stamp
//   moves this sum while op 211/258/289/292 move around it), and
//   with op 292 it completes the owned-gate partition pair
//   (op 249 partitions by natural charge in batch 170, op 250
//   by decoded charge here). Pure, keyed by nothing.
//
// WHAT
//   The figure rides the batch-16 numeric document-state
//   multiplex as one new op (no new export, no widening of any
//   pinned op, no signature change), keyed by nothing
//   (arg1/arg2/arg_bytes unused — the op-92/op-190 precedent):
//       numeric op 293 -> the OWNED decoded image BYTES of the
//                         document `doc_id` names (dec_w*dec_h*4
//                         summed over every record with
//                         dom_dense != NONE_U32 — NO failed
//                         term, NO img_id term, NO nat terms,
//                         NO dec-nonzero terms — the owned-gate
//                         complement of op 290 inside the
//                         ungated family; this sum and op 290
//                         partition op 250)
//   Numeric op 293 is the next free slot after numeric op 292
//   (owned natural image bytes, batch 170); numeric ops 0-292 keep
//   their exact semantics.
//   Loads disjoint fixtures side by side (page: <style> bg +
//   two <img> — three records, the last ownerless; chrome:
//   <style> bg + one <img> — two records, the last ownerless),
//   then requires, from EITHER selection, on every stamp:
//   op 293 page/chrome figures, op 250 read as the partition
//   parent, per-record op 118 pinning the ownerless word on the
//   background record only, companion aggregates pinned (op 290
//   ownerless decoded bytes, op 289 ownerless natural bytes,
//   op 292 owned natural bytes, op 258 unfailed decoded bytes,
//   op 257 unfailed natural bytes, op 291 owned count, op 288
//   ownerless count, op 211 failed count, op 249 total natural
//   bytes), far-args identity, unknown-doc 0, reset/reload
//   lifecycle.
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
#define DOC_IMAGE_FAILED_N 211u
#define DOC_IMAGE_UNFAILED_NAT_BYTES 257u
#define DOC_IMAGE_UNFAILED_DEC_BYTES 258u
#define DOC_IMAGE_TOTAL_NAT_BYTES 249u
#define DOC_IMAGE_TOTAL_DEC_BYTES 250u
#define DOC_IMAGE_TOTAL_COUNT 284u
#define DOC_IMAGE_BG_COUNT 288u
#define DOC_IMAGE_BG_NAT_BYTES 289u
#define DOC_IMAGE_BG_DEC_BYTES 290u
#define DOC_IMAGE_OWNED_COUNT 291u
#define DOC_IMAGE_OWNED_NAT_BYTES 292u

// Batch-171 owned decoded image bytes.
#define DOC_IMAGE_OWNED_DEC_BYTES 293u

// Per-record reads used by the scanning complement.
#define DOC_IMAGE_DEC_W 115u
#define DOC_IMAGE_DEC_H 116u
#define DOC_IMAGE_DOM_DENSE 118u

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

// Disjoint fixtures (probe-verified; raw/probe-batch171.c): page
// carries a <style> body background + two <img> (three records,
// idx 2 ownerless); chrome carries a <style> body background +
// one <img> (two records, idx 1 ownerless). Every record stands
// unadopted (img_id/nat/dec 0) and unfailed at load. Titles
// page-own293 / chrome-own293 give fresh cores page 1590 /
// chrome 1495 (probe-batch171).
static const char kPageHtml[] =
    "<!doctype html><html><head><title>page-own293</title>"
    "<style>body{background-image:url(bg293.png)}</style></head><body>"
    "<p id=pageone>hi</p><img src=page293.png><img src=page2-293.png>"
    "</body></html>";
static const char kChromeHtml[] =
    "<!doctype html><html><head><title>chrome-own293</title>"
    "<style>body{background-image:url(cbg293.png)}</style></head><body>"
    "<p id=chromex>z</p><img src=chrome293.png>"
    "</body></html>";

static const char kPageTitle[] = "page-own293";
static const char kChromeTitle[] = "chrome-own293";

// Probe-verified standing figures on these fixtures: fresh loads
// (no stamps) — page core 1590, chrome core 1495, page fused
// op 19 under page selection 3085 = 1590+1495, chrome 1495.
#define PAGE_CORE_FRESH    1590ULL
#define CHROME_CORE_FRESH  1495ULL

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

// Sums owned (dom_dense != NONE_U32) decoded bytes of `doc_id`
// by per-record op-115/116/118 scan — the partition complement
// of op 293 against op 250.
static uint64_t owned_dec_scan(uint32_t doc_id) {
    uint64_t n = hokka_doc_state_op(DOC_IMAGE_COUNT, doc_id, 0, 0, 0);
    uint64_t sum = 0;
    for (uint64_t i = 0; i < n; i++) {
        if (hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, doc_id, (uint32_t)i, 0, 0)
                != NONE_U32_WORD) {
            sum += hokka_doc_state_op(DOC_IMAGE_DEC_W, doc_id, (uint32_t)i, 0, 0) *
                   hokka_doc_state_op(DOC_IMAGE_DEC_H, doc_id, (uint32_t)i, 0, 0) * 4ULL;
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

    // 1. Fresh-load pin: op 293 answers 0/0 (no record stamped
    //    yet), op 290 weighs 0/0, op 292 weighs 0/0, op 250
    //    weighs 0/0, op 291 counts 2/1, op 288 counts 1/1,
    //    op 284 counts 3/2, op 118 pins NONE_U32 on the
    //    background record only, op 19 fuses the cores.
    {
        check(hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_COUNT, DOC_PAGE, 0, 0, 0) == 3 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_COUNT, DOC_CHROME, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_BYTES, DOC_PAGE, 0, 0, 0) +
                  hokka_doc_state_op(DOC_IMAGE_BG_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_PAGE, 0, 0, 0) &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_BYTES, DOC_CHROME, 0, 0, 0) +
                  hokka_doc_state_op(DOC_IMAGE_BG_DEC_BYTES, DOC_CHROME, 0, 0, 0) ==
                  hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_CHROME, 0, 0, 0) &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  owned_dec_scan(DOC_PAGE) &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_BYTES, DOC_CHROME, 0, 0, 0) ==
                  owned_dec_scan(DOC_CHROME),
              "fresh loads: op 293 page 0 / chrome 0 (unstamped owned records), op 250 pinned 0/0, partition 0+0==0");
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
              "fresh loads: op 19 fuses the probe cores exactly (3085/1495)");
    }

    // 2. Selection independence: each document's own title names
    //    only itself; op 293 answers identically from either
    //    selection.
    {
        (void)hokka_doc_select(DOC_CHROME);
        check(slice_equals_str(DOC_TEXT_TITLE, DOC_CHROME, kChromeTitle) &&
              slice_equals_str(DOC_TEXT_TITLE, DOC_PAGE, kPageTitle) &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "op 293 identical from chrome selection (fresh figures)");
        (void)hokka_doc_select(DOC_PAGE);
        check(slice_equals_str(DOC_TEXT_TITLE, DOC_PAGE, kPageTitle) &&
              slice_equals_str(DOC_TEXT_TITLE, DOC_CHROME, kChromeTitle) &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "op 293 identical from page selection (selection-independent)");
    }

    // 3. Adopted-owned stamp: page record 0 (owned) adopted
    //    not-failed nat 20x10 dec 5x8 (img 7): op 293 climbs to
    //    160, op 250 climbs to 160, op 258 to 160, op 292 to 800.
    {
        stamp_image(DOC_PAGE, 0, 0, 7, 20, 10, 5, 8);
        check(hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_BYTES, DOC_PAGE, 0, 0, 0) +
                  hokka_doc_state_op(DOC_IMAGE_BG_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_PAGE, 0, 0, 0) &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  owned_dec_scan(DOC_PAGE),
              "page idx0 owned adopted img7 nat20x10 dec5x8: op 293 page 160, op 250 pinned 160, op 258 pinned 160, op 292 pinned 800, partition 160+0==160");
    }

    // 4. Failed-owned stamp: page record 1 (owned) failed
    //    img 9 nat 5x5 dec 3x7: op 293 climbs to 244 (NO failed
    //    term); op 258 holds at 160 (failed excluded there);
    //    op 211 climbs to 1.
    {
        stamp_image(DOC_PAGE, 1, 1, 9, 5, 5, 3, 7);
        check(hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 244 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 244 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  owned_dec_scan(DOC_PAGE),
              "page idx1 owned failed img9 nat5x5 dec3x7: op 293 page 244 (failed owned record still weighs here), op 258 pinned 160, op 211 pinned 1, op 250 pinned 244");
    }

    // 5. Background-record stamp: page record 2 (ownerless)
    //    failed img 0 nat 9x1 dec 2x3: op 293 stands 244 (the
    //    ownerless record never weighs here), op 290 climbs to
    //    24, op 250 to 268, op 211 climbs to 2.
    {
        stamp_image(DOC_PAGE, 2, 1, 0, 9, 1, 2, 3);
        check(hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 244 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 24 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 268 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 936 &&
              hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, DOC_PAGE, 2, 0, 0) == NONE_U32_WORD &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_BYTES, DOC_PAGE, 0, 0, 0) +
                  hokka_doc_state_op(DOC_IMAGE_BG_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_PAGE, 0, 0, 0),
              "page idx2 ownerless failed img0 nat9x1 dec2x3: op 293 page 244 still (ownerless record never weighs here), op 290 pinned 24, op 289 pinned 36, op 250 pinned 268, partition 244+24==268");
    }

    // 6. Pinning restamps: owned record 1 to img 0 (op 293 holds
    //    at 244), then the background record adopted img 77
    //    not-failed (op 293 holds at 244, op 258 climbs to 184).
    {
        stamp_image(DOC_PAGE, 1, 1, 0, 5, 5, 3, 7);
        check(hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 244 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 268 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_BYTES, DOC_PAGE, 0, 0, 0) +
                  hokka_doc_state_op(DOC_IMAGE_BG_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 268,
              "page idx1 restamped img0 nat5x5 dec3x7: op 293 page 244 still (img_id stamps move nothing here), op 250 pinned 268");
        stamp_image(DOC_PAGE, 2, 0, 77, 9, 1, 2, 3);
        check(hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 244 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 24 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 184 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 836 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 268 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_BYTES, DOC_PAGE, 0, 0, 0) +
                  hokka_doc_state_op(DOC_IMAGE_BG_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 268,
              "page idx2 ownerless adopted img77 not-failed nat9x1 dec2x3: op 293 page 244 still (adopted background record still ownerless here), op 258 pinned 184, partition 244+24==268");
    }

    // 7. Dim separations: owned record 0 at nat_w 0 (op 293
    //    holds, op 292 falls), restored at dec_w 0 (op 293
    //    drops, op 292 restored), then the background record
    //    at dec_w 0 (op 290 falls, here holds) — the charge
    //    rides the decoded product, not the gate.
    {
        stamp_image(DOC_PAGE, 0, 0, 7, 0, 10, 5, 8);
        check(hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 244 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 268 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 136 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 24 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 184 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_BYTES, DOC_PAGE, 0, 0, 0) +
                  hokka_doc_state_op(DOC_IMAGE_BG_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 268 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  owned_dec_scan(DOC_PAGE),
              "page idx0 owned adopted img7 nat0x10 dec5x8: op 293 page 244 still (nat_w 0 moves only op 292 there), op 292 pinned 100, op 250 pinned 268, partition 244+24==268");
        stamp_image(DOC_PAGE, 0, 0, 7, 20, 10, 0, 8);
        check(hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 24 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 108 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 936 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 24 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 836 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_BYTES, DOC_PAGE, 0, 0, 0) +
                  hokka_doc_state_op(DOC_IMAGE_BG_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 108,
              "page idx0 owned adopted img7 nat20x10 dec0x8: op 293 page 84 (zero decoded term rides the product), op 292 pinned 900, op 250 pinned 108, partition 84+24==108");
        stamp_image(DOC_PAGE, 2, 1, 0, 9, 1, 0, 3);
        check(hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_BYTES, DOC_PAGE, 0, 0, 0) +
                  hokka_doc_state_op(DOC_IMAGE_BG_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84,
              "page idx2 ownerless failed img0 nat9x1 dec0x3: op 293 page 84 still (background dims move only op 290), op 290 pinned 0, partition 84+0==84");
        stamp_image(DOC_PAGE, 2, 1, 0, 9, 1, 2, 3);
        check(hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 24 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 108,
              "page idx2 ownerless failed img0 nat9x1 dec2x3 restored: op 293 page 84 still, op 290 pinned 24, partition 84+24==108");
    }

    // 8. Chrome stamps: owned record failed img 11 nat 4x4
    //    dec 2x6, then background record not-failed img 0
    //    nat 6x3 dec 2x1: op 293 chrome 48, page holds at 84,
    //    partitions 48+8==56 / 84+24==108.
    {
        stamp_image(DOC_CHROME, 0, 1, 11, 4, 4, 2, 6);
        stamp_image(DOC_CHROME, 1, 0, 0, 6, 3, 2, 1);
        check(hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 8 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 72 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 56 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 136 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 8 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 72 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_BYTES, DOC_CHROME, 0, 0, 0) +
                  hokka_doc_state_op(DOC_IMAGE_BG_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 56 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_BYTES, DOC_PAGE, 0, 0, 0) +
                  hokka_doc_state_op(DOC_IMAGE_BG_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_PAGE, 0, 0, 0),
              "chrome idx0 failed img11 nat4x4 dec2x6 + idx1 ownerless not-failed img0 nat6x3 dec2x1: op 293 chrome 48 / page 84 still, op 290 chrome 8, op 250 pinned 56, op 258 chrome 8, partition 48+8==56");
        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 56 &&
              hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, DOC_CHROME, 1, 0, 0) == NONE_U32_WORD &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_BYTES, DOC_CHROME, 0, 0, 0) ==
                  owned_dec_scan(DOC_CHROME),
              "chrome stamps: op 250 pinned 56 (48+8 decoded), op 118 NONE_U32 on chrome idx1 still");
    }

    // 9. Out-of-range stamp moves nothing; far args ignored.
    {
        stamp_image(DOC_PAGE, 99, 1, 3, 8, 8, 8, 8);
        const uint64_t page_owned_dec = hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_BYTES, DOC_PAGE, 0, 0, 0);
        const uint64_t chrome_owned_dec = hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_BYTES, DOC_CHROME, 0, 0, 0);
        check(page_owned_dec == 84 && chrome_owned_dec == 48 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_BYTES, DOC_PAGE, 4242u, 7u, 99ULL) == page_owned_dec &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_BYTES, DOC_CHROME, 4242u, 7u, 99ULL) == chrome_owned_dec &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_BYTES, DOC_UNKNOWN, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_PAGE, 4242u, 7u, 99ULL) == 108,
              "out-of-range stamp moves nothing; op 293 ignores arg1/arg2/arg_bytes (84/48); unknown doc answers 0");
    }

    // 10. Lifecycle: routed reset clears the page document only;
    //     reload restamps fresh records with the background
    //     record back at idx 2.
    {
        check(hokka_doc_lifecycle_op(LIFE_RESET, DOC_PAGE, 0, 0, 0) == 1,
              "routed reset of page document returns 1 (setup)");
        check(hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_CHROME, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, DOC_CHROME, 1, 0, 0) == NONE_U32_WORD,
              "page reset: op 293 page 0 (records cleared outright), chrome 48 still; closed-document op 118 answers 0 not NONE_U32");
        (void)hokka_doc_select(DOC_PAGE);
        (void)legacy_load(kPageHtml, 800.0f);
        check(hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE, 0, 0, 0) == 3 &&
              hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, DOC_PAGE, 2, 0, 0) == NONE_U32_WORD &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_BYTES, DOC_PAGE, 0, 0, 0) +
                  hokka_doc_state_op(DOC_IMAGE_BG_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0,
              "page reload: op 293 page 0 restored (owned records re-registered unstamped at load), partition 0+0==0");
    }

    // 11. Pure-read control: repeated routed reads move no figure
    //     or count in either document.
    {
        const uint64_t page_owned_dec_now = hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_BYTES, DOC_PAGE, 0, 0, 0);
        const uint64_t chrome_owned_dec_now = hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_BYTES, DOC_CHROME, 0, 0, 0);
        (void)hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_BYTES, DOC_PAGE, 0, 0, 0);
        (void)hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_BYTES, DOC_CHROME, 0, 0, 0);
        check(hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == page_owned_dec_now &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_BYTES, DOC_CHROME, 0, 0, 0) == chrome_owned_dec_now &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) != 0 &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) != 0 &&
              page_nodes0 != 0 && chrome_nodes0 != 0,
              "pure-read control: repeated op 293 reads move nothing");
    }

    printf("RESULT %s\n", g_fail ? "FAIL" : "PASS");
    return g_fail ? 1 : 0;
}
