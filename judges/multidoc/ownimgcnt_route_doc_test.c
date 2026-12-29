// ============================================================================
// ownimgcnt_route_doc_test.c — the per-document owned-image
//            COUNT resolve in the named document (batch 169)
// ============================================================================
//
// WHY
//   #206 stage 1: op 288 (batch 166) counts ownerless records
//   (dom_dense == NONE_U32) and ops 289/290 (batches 167/168)
//   weigh THAT subset by natural/decoded pixels, but no aggregate
//   counts the COMPLEMENT: op 284 counts every record (3 on the
//   pinned page stamps while the owned records are 2), op 5
//   reports the raw record length (the same 3), and op 118
//   reports one record's raw dom_dense word. No aggregate counts
//   THAT subset without an op-118 scan: a host auditing how many
//   records are owned by an <img> node could not answer it
//   without per-record scans. This count resolves
//   op 291 + op 288 == op 284 on EVERY stamp (pinned 2+1==3
//   page / 1+1==2 chrome fresh; held at 2+1==3 with an owned
//   record adopted, failed, restamped img 0, and with the
//   background record itself stamp-failed / adopted img 77 /
//   nat_w 0 / dec_w 0 / dec_h 0 — the failed/img_id/nat/dec
//   separations: no stamp moves this count while op 211/256/
//   289/290 move around it), and with ops 289/290 it completes
//   the ownerless/owned partition of the ungated family
//   (op 284 partitions by count here, op 249/op 250 by charge
//   in batches 167/168). Pure, keyed by nothing.
//
// WHAT
//   The figure rides the batch-16 numeric document-state
//   multiplex as one new op (no new export, no widening of any
//   pinned op, no signature change), keyed by nothing
//   (arg1/arg2/arg_bytes unused — the op-92/op-190 precedent):
//       numeric op 291 -> the OWNED image-record COUNT of the
//                         document `doc_id` names (the count of
//                         every record with
//                         dom_dense != NONE_U32 — NO failed
//                         term, NO img_id term, NO nat terms,
//                         NO dec terms — the owned-gate
//                         complement of op 288 inside the
//                         ungated family; this count and
//                         op 288 partition op 284)
//   Numeric op 291 is the next free slot after numeric op 290
//   (ownerless decoded bytes, batch 168); numeric ops 0-290 keep
//   their exact semantics.
//   Loads disjoint fixtures side by side (page: <style> bg +
//   two <img> — three records, the last ownerless; chrome:
//   <style> bg + one <img> — two records, the last ownerless),
//   then requires, from EITHER selection, on every stamp:
//   op 291 page 2 / chrome 1 invariant, op 284 read as the
//   partition parent, per-record op 118 pinning the ownerless
//   word on the background record only, companion aggregates
//   pinned (op 288 ownerless count, op 289 ownerless natural
//   bytes, op 290 ownerless decoded bytes, op 211 failed count,
//   op 256 unfailed count), far-args identity, unknown-doc 0,
//   reset/reload lifecycle.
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
#define DOC_IMAGE_TOTAL_NAT_BYTES 249u
#define DOC_IMAGE_TOTAL_DEC_BYTES 250u
#define DOC_IMAGE_UNFAILED_COUNT 256u
#define DOC_IMAGE_TOTAL_COUNT 284u
#define DOC_IMAGE_BG_COUNT 288u
#define DOC_IMAGE_BG_NAT_BYTES 289u
#define DOC_IMAGE_BG_DEC_BYTES 290u

// Batch-169 owned image-record count.
#define DOC_IMAGE_OWNED_COUNT 291u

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

// Disjoint fixtures (probe-verified; raw/probe-batch169.c): page
// carries a <style> body background + two <img> (three records,
// idx 2 ownerless); chrome carries a <style> body background +
// one <img> (two records, idx 1 ownerless). Every record stands
// unadopted (img_id/nat/dec 0) and unfailed at load. Titles
// page-own291 / chrome-own291 give fresh cores page 1590 /
// chrome 1495 (probe-batch169).
static const char kPageHtml[] =
    "<!doctype html><html><head><title>page-own291</title>"
    "<style>body{background-image:url(bg291.png)}</style></head><body>"
    "<p id=pageone>hi</p><img src=page291.png><img src=page2-291.png>"
    "</body></html>";
static const char kChromeHtml[] =
    "<!doctype html><html><head><title>chrome-own291</title>"
    "<style>body{background-image:url(cbg291.png)}</style></head><body>"
    "<p id=chromex>z</p><img src=chrome291.png>"
    "</body></html>";

static const char kPageTitle[] = "page-own291";
static const char kChromeTitle[] = "chrome-own291";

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

// Counts owned (dom_dense != NONE_U32) records of `doc_id` by
// per-record op-118 scan — the partition complement of op 291
// against op 284.
static uint64_t owned_scan_count(uint32_t doc_id) {
    uint64_t n = hokka_doc_state_op(DOC_IMAGE_COUNT, doc_id, 0, 0, 0);
    uint64_t sum = 0;
    for (uint64_t i = 0; i < n; i++) {
        if (hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, doc_id, (uint32_t)i, 0, 0)
                != NONE_U32_WORD) {
            sum += 1;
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

    // 1. Fresh-load pin: op 291 answers 2/1 (two owned page
    //    records, one owned chrome record), op 288 counts 1/1,
    //    op 284 counts 3/2, op 5 counts 3/2, op 289/op 290 weigh
    //    0/0, op 118 pins NONE_U32 on the background record only,
    //    op 19 fuses the cores.
    {
        check(hokka_doc_state_op(DOC_IMAGE_OWNED_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_COUNT, DOC_PAGE, 0, 0, 0) == 3 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_COUNT, DOC_CHROME, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE, 0, 0, 0) == 3 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_CHROME, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_COUNT, DOC_PAGE, 0, 0, 0) +
                  hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 3 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_COUNT, DOC_CHROME, 0, 0, 0) +
                  hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_CHROME, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_COUNT, DOC_PAGE, 0, 0, 0) ==
                  owned_scan_count(DOC_PAGE) &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_COUNT, DOC_CHROME, 0, 0, 0) ==
                  owned_scan_count(DOC_CHROME),
              "fresh loads: op 291 page 2 / chrome 1 (owned records), op 288 pinned 1/1, op 284 pinned 3/2, partition 2+1==3 / 1+1==2");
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
              "fresh loads: op 19 fuses the probe cores exactly (3085/1495)");
    }

    // 2. Selection independence: each document's own title names
    //    only itself; op 291 answers identically from either
    //    selection.
    {
        (void)hokka_doc_select(DOC_CHROME);
        check(slice_equals_str(DOC_TEXT_TITLE, DOC_CHROME, kChromeTitle) &&
              slice_equals_str(DOC_TEXT_TITLE, DOC_PAGE, kPageTitle) &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_COUNT, DOC_CHROME, 0, 0, 0) == 1,
              "op 291 identical from chrome selection (fresh figures)");
        (void)hokka_doc_select(DOC_PAGE);
        check(slice_equals_str(DOC_TEXT_TITLE, DOC_PAGE, kPageTitle) &&
              slice_equals_str(DOC_TEXT_TITLE, DOC_CHROME, kChromeTitle) &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_COUNT, DOC_CHROME, 0, 0, 0) == 1,
              "op 291 identical from page selection (selection-independent)");
    }

    // 3. Adopted-owned stamp: page record 0 (owned) adopted
    //    not-failed nat 20x10 dec 5x8 (img 7): op 291 stands 2
    //    (the stamp moves no ownership), op 249 climbs to 800,
    //    op 250 to 160.
    {
        stamp_image(DOC_PAGE, 0, 0, 7, 20, 10, 5, 8);
        check(hokka_doc_state_op(DOC_IMAGE_OWNED_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_COUNT, DOC_PAGE, 0, 0, 0) +
                  hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 3,
              "page idx0 owned adopted img7 nat20x10 dec5x8: op 291 page 2 still (owned stamp moves nothing), op 249 pinned 800, op 250 pinned 160, partition 2+1==3");
    }

    // 4. Failed-owned stamp: page record 1 (owned) failed
    //    img 9 nat 5x5 dec 3x7: op 291 stands 2 (NO failed term);
    //    op 211 climbs to 1.
    {
        stamp_image(DOC_PAGE, 1, 1, 9, 5, 5, 3, 7);
        check(hokka_doc_state_op(DOC_IMAGE_OWNED_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_COUNT, DOC_PAGE, 0, 0, 0) == 3 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 244 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_COUNT, DOC_PAGE, 0, 0, 0) ==
                  owned_scan_count(DOC_PAGE),
              "page idx1 owned failed img9 nat5x5 dec3x7: op 291 page 2 still (failed owned record still counts here), op 211 pinned 1, op 256 pinned 2, op 284 pinned 3, op 250 pinned 244");
    }

    // 5. Background-record stamp: page record 2 (ownerless)
    //    failed img 0 nat 9x1 dec 2x3: op 291 stands 2 (the
    //    ownerless record never counts here), op 211 climbs
    //    to 2, op 256 falls to 1.
    {
        stamp_image(DOC_PAGE, 2, 1, 0, 9, 1, 2, 3);
        check(hokka_doc_state_op(DOC_IMAGE_OWNED_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 24 &&
              hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, DOC_PAGE, 2, 0, 0) == NONE_U32_WORD &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_COUNT, DOC_PAGE, 0, 0, 0) +
                  hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) ==
                  hokka_doc_state_op(DOC_IMAGE_TOTAL_COUNT, DOC_PAGE, 0, 0, 0),
              "page idx2 ownerless failed img0 nat9x1 dec2x3: op 291 page 2 still (ownerless record never counts here), op 211 pinned 2, op 256 pinned 1, op 289 pinned 36, op 290 pinned 24, partition 2+1==3==op 284");
    }

    // 6. Pinning restamps: owned record 1 to img 0 (op 291 holds
    //    at 2), then the background record adopted img 77
    //    not-failed (op 291 holds at 2, op 211 falls to 1).
    {
        stamp_image(DOC_PAGE, 1, 1, 0, 5, 5, 3, 7);
        check(hokka_doc_state_op(DOC_IMAGE_OWNED_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 268 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_COUNT, DOC_PAGE, 0, 0, 0) +
                  hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 3,
              "page idx1 restamped img0 nat5x5: op 291 page 2 still (img_id stamps move nothing here), op 211 pinned 2, op 250 pinned 268");
        stamp_image(DOC_PAGE, 2, 0, 77, 9, 1, 2, 3);
        check(hokka_doc_state_op(DOC_IMAGE_OWNED_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 24 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_COUNT, DOC_PAGE, 0, 0, 0) == 3 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_COUNT, DOC_PAGE, 0, 0, 0) +
                  hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 3,
              "page idx2 ownerless adopted img77 not-failed nat9x1 dec2x3: op 291 page 2 still (adopted background record still ownerless here), op 211 pinned 1, partition 2+1==3");
    }

    // 7. Dim separations on the background record: nat_w 0,
    //    dec_w 0, dec_h 0 — op 291 holds at 2 throughout (NO
    //    nat/dec terms gate this count) beside op 289/290
    //    moving (36->0, 24->0).
    {
        stamp_image(DOC_PAGE, 2, 1, 0, 0, 1, 2, 3);
        check(hokka_doc_state_op(DOC_IMAGE_OWNED_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 24 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_COUNT, DOC_PAGE, 0, 0, 0) == 3,
              "page idx2 ownerless failed img0 nat0x1 dec2x3: op 291 page 2 still (no nat term gates this count), op 289 pinned 0, op 288 pinned 1, op 284 pinned 3");
        stamp_image(DOC_PAGE, 2, 1, 0, 9, 1, 0, 3);
        check(hokka_doc_state_op(DOC_IMAGE_OWNED_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 244,
              "page idx2 ownerless failed img0 nat9x1 dec0x3: op 291 page 2 still, op 288 pinned 1, op 289 pinned 36, op 290 pinned 0, op 250 pinned 244");
        stamp_image(DOC_PAGE, 2, 1, 0, 9, 1, 2, 0);
        check(hokka_doc_state_op(DOC_IMAGE_OWNED_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 244,
              "page idx2 ownerless failed img0 nat9x1 dec2x0: op 291 page 2 still (no dec term gates this count), op 288 pinned 1, op 289 pinned 36, op 250 pinned 244");
    }

    // 8. Chrome stamps: owned record failed img 11 nat 4x4
    //    dec 2x6, then background record not-failed img 0
    //    nat 6x3 dec 2x1: op 291 chrome holds at 1, page at 2,
    //    partitions 1+1==2 / 2+1==3.
    {
        stamp_image(DOC_CHROME, 0, 1, 11, 4, 4, 2, 6);
        stamp_image(DOC_CHROME, 1, 0, 0, 6, 3, 2, 1);
        check(hokka_doc_state_op(DOC_IMAGE_OWNED_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_COUNT, DOC_CHROME, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 56 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 72 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 8 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_COUNT, DOC_CHROME, 0, 0, 0) +
                  hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_CHROME, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_COUNT, DOC_PAGE, 0, 0, 0) +
                  hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) ==
                  hokka_doc_state_op(DOC_IMAGE_TOTAL_COUNT, DOC_PAGE, 0, 0, 0),
              "chrome idx0 failed img11 nat4x4 + idx1 ownerless not-failed img0 nat6x3 dec2x1: op 291 chrome 1 / page 2 still, op 284 pinned 2/3, op 289 chrome 72, op 290 chrome 8, partition 1+1==2");
        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 56 &&
              hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, DOC_CHROME, 1, 0, 0) == NONE_U32_WORD,
              "chrome stamps: op 250 pinned 56 (48+8 decoded), op 118 NONE_U32 on chrome idx1 still");
    }

    // 9. Out-of-range stamp moves nothing; far args ignored.
    {
        stamp_image(DOC_PAGE, 99, 1, 3, 8, 8, 8, 8);
        const uint64_t page_owned = hokka_doc_state_op(DOC_IMAGE_OWNED_COUNT, DOC_PAGE, 0, 0, 0);
        const uint64_t chrome_owned = hokka_doc_state_op(DOC_IMAGE_OWNED_COUNT, DOC_CHROME, 0, 0, 0);
        check(page_owned == 2 && chrome_owned == 1 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_COUNT, DOC_PAGE, 4242u, 7u, 99ULL) == page_owned &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_COUNT, DOC_CHROME, 4242u, 7u, 99ULL) == chrome_owned &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_COUNT, DOC_UNKNOWN, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_COUNT, DOC_PAGE, 4242u, 7u, 99ULL) == 3,
              "out-of-range stamp moves nothing; op 291 ignores arg1/arg2/arg_bytes (2/1); unknown doc answers 0");
    }

    // 10. Lifecycle: routed reset clears the page document only;
    //     reload restamps fresh records with the background
    //     record back at idx 2.
    {
        check(hokka_doc_lifecycle_op(LIFE_RESET, DOC_PAGE, 0, 0, 0) == 1,
              "routed reset of page document returns 1 (setup)");
        check(hokka_doc_state_op(DOC_IMAGE_OWNED_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_CHROME, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, DOC_CHROME, 1, 0, 0) == NONE_U32_WORD,
              "page reset: op 291 page 0 (records cleared outright), chrome 1 still; closed-document op 118 answers 0 not NONE_U32");
        (void)hokka_doc_select(DOC_PAGE);
        (void)legacy_load(kPageHtml, 800.0f);
        check(hokka_doc_state_op(DOC_IMAGE_OWNED_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE, 0, 0, 0) == 3 &&
              hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, DOC_PAGE, 2, 0, 0) == NONE_U32_WORD &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_COUNT, DOC_PAGE, 0, 0, 0) +
                  hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 3,
              "page reload: op 291 page 2 restored (owned records re-registered at load), partition 2+1==3");
    }

    // 11. Pure-read control: repeated routed reads move no figure
    //     or count in either document.
    {
        const uint64_t page_owned_now = hokka_doc_state_op(DOC_IMAGE_OWNED_COUNT, DOC_PAGE, 0, 0, 0);
        const uint64_t chrome_owned_now = hokka_doc_state_op(DOC_IMAGE_OWNED_COUNT, DOC_CHROME, 0, 0, 0);
        (void)hokka_doc_state_op(DOC_IMAGE_OWNED_COUNT, DOC_PAGE, 0, 0, 0);
        (void)hokka_doc_state_op(DOC_IMAGE_OWNED_COUNT, DOC_CHROME, 0, 0, 0);
        check(hokka_doc_state_op(DOC_IMAGE_OWNED_COUNT, DOC_PAGE, 0, 0, 0) == page_owned_now &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_COUNT, DOC_CHROME, 0, 0, 0) == chrome_owned_now &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) != 0 &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) != 0 &&
              page_nodes0 != 0 && chrome_nodes0 != 0,
              "pure-read control: repeated op 291 reads move nothing");
    }

    printf("RESULT %s\n", g_fail ? "FAIL" : "PASS");
    return g_fail ? 1 : 0;
}
