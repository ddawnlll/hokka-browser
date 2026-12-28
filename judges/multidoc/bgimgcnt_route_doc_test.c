// ============================================================================
// bgimgcnt_route_doc_test.c — the per-document background-image
//            (ownerless) record COUNT resolve in the named
//            document (batch 166)
// ============================================================================
//
// WHY
//   #206 stage 1: batches 90-165 filled the gated image-ledger
//   matrix (every record gated by failed/img_id/nat/dec) and ops
//   112-118 routed every ImageMeta field per record — including
//   op 118 `dom_dense`, where a CSS background-image record reads
//   NONE_U32 (4294967295) because no <img> owns it (core/css.goose
//   registers `body{background-image:url(...)}` resources with
//   dom_dense = NONE_U32 so the host decodes them like <img> src).
//   But no aggregate read isolates the ownerless records: a host
//   auditing image adoption could count every record (op 284 —
//   the ungated parent: the same stamps count 3 here while
//   counting 1 background record), count the with-img_id records
//   (op 243 — an adopted background record counts there while
//   standing unadopted here), weigh every record by natural
//   pixels (op 249), and read one record's raw dom_dense word
//   (op 118 — the per-record parent) yet never how many
//   OWNERLESS (background-image) records stand in the document.
//   Until op 288 the only way to answer that was per-record
//   op-118 scans over op 284 records either selection.
//   This count resolves op 288 + owned == op 284 == op 5 on
//   EVERY stamp, where owned counts records with
//   dom_dense != NONE_U32 by op-118 scan (pinned 1+2==3 on a
//   fresh page load, 1+1==2 in chrome, 1+2==3 with one record
//   adopted, 1+2==3 with one record failed, 1+2==3 with the
//   background record itself stamp-failed at img_id 0 — the
//   ownerless gate HOLDS there against op 243 at 2 and op 284
//   at 3, the pinned img_id/failed separation: the failed
//   background record still counts here while op 256 falls to
//   1 — beside op 274 + op 242 == 800 == op 287 partitioning
//   at the same stamps — 1+2==3 at nat_w 0 and dec_w 0 (NO nat
//   term, NO dec term gates this count) — 1+2==3 with idx 0
//   restamped failed (idx 0 owned-failed still not counted
//   here) — and 1+1==2 after the chrome owned record is
//   stamped failed). Pure, keyed by nothing.
//
// WHAT
//   The figure rides the batch-16 numeric document-state
//   multiplex as one new op (no new export, no widening of any
//   pinned op, no signature change), keyed by nothing
//   (arg1/arg2/arg_bytes unused — the op-92/op-190 precedent):
//       numeric op 288 -> the BACKGROUND-IMAGE (ownerless)
//                         RECORD COUNT of the document
//                         `doc_id` names (the count of every
//                         record with dom_dense == NONE_U32 —
//                         NO failed term, NO img_id term, NO
//                         nat terms, NO dec terms — the
//                         ownerless twin inside the ungated
//                         family; this count is the complement
//                         of the owned records against op 284)
//   Numeric op 288 is the next free slot after numeric op 287
//   (with-img_id natural-gated natural bytes, batch 165);
//   numeric ops 0-287 keep their exact semantics.
//   Loads disjoint fixtures side by side (page: <style> bg +
//   two <img> — three records, the last ownerless; chrome:
//   <style> bg + one <img> — two records, the last ownerless),
//   then requires, from EITHER selection, on every stamp:
//   op 288 page 1 / chrome 1 (0 after page reset), op 5 read as
//   the partition parent (3/2), per-record op 118 pinning the
//   ownerless word on the background record only, companion
//   aggregates pinned (op 243 with-img_id count, op 284 total
//   count, op 249 natural bytes, op 211 failed count,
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
#define DOC_IMAGE_ID       112u
#define DOC_IMAGE_NAT_W    113u
#define DOC_IMAGE_NAT_H    114u
#define DOC_IMAGE_DEC_W    115u
#define DOC_IMAGE_DEC_H    116u
#define DOC_IMAGE_FAILED   117u
#define DOC_IMAGE_DOM_DENSE 118u
#define DOC_IMAGE_FAILED_N 211u
#define DOC_IMAGE_ID_COUNT 243u
#define DOC_IMAGE_ID_NAT_BYTES 244u
#define DOC_IMAGE_TOTAL_NAT_BYTES 249u
#define DOC_IMAGE_UNFAILED_COUNT 256u
#define DOC_IMAGE_UNFAILED_IDNATNAT_BYTES 274u
#define DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES 242u
#define DOC_IMAGE_ID_NAT_NAT_BYTES 287u
#define DOC_IMAGE_TOTAL_COUNT 284u

// Batch-166 background-image (ownerless) record count.
#define DOC_IMAGE_BG_COUNT 288u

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

// Disjoint fixtures (probe-verified; raw/probe-batch166.c): page
// carries a <style> body background + two <img> (three records,
// idx 2 ownerless); chrome carries a <style> body background +
// one <img> (two records, idx 1 ownerless). Every record stands
// unadopted (img_id/nat/dec 0) and unfailed at load. Titles
// page-bg288 / chrome-bg288 give fresh cores page 1589 /
// chrome 1494 (probe-batch166).
static const char kPageHtml[] =
    "<!doctype html><html><head><title>page-bg288</title>"
    "<style>body{background-image:url(bg288.png)}</style></head><body>"
    "<p id=pageone>hi</p><img src=page288.png><img src=page2-288.png>"
    "</body></html>";
static const char kChromeHtml[] =
    "<!doctype html><html><head><title>chrome-bg288</title>"
    "<style>body{background-image:url(cbg288.png)}</style></head><body>"
    "<p id=chromex>z</p><img src=chrome288.png>"
    "</body></html>";

static const char kPageTitle[] = "page-bg288";
static const char kChromeTitle[] = "chrome-bg288";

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

// Counts owned (dom_dense != NONE_U32) records of `doc_id` by
// per-record op-118 scan — the partition complement of op 288.
static uint64_t owned_count(uint32_t doc_id) {
    uint64_t n = hokka_doc_state_op(DOC_IMAGE_COUNT, doc_id, 0, 0, 0);
    uint64_t owned = 0;
    for (uint64_t i = 0; i < n; i++) {
        if (hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, doc_id, (uint32_t)i, 0, 0)
                != NONE_U32_WORD) {
            owned++;
        }
    }
    return owned;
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

    // 1. Fresh-load pin: op 288 answers 1/1 (one ownerless
    //    background record per document), op 284/op 5 count
    //    3/2, op 118 pins NONE_U32 on the background record
    //    only, op 19 fuses the cores (3083/1494).
    {
        check(hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE, 0, 0, 0) == 3 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_CHROME, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_COUNT, DOC_PAGE, 0, 0, 0) == 3 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_COUNT, DOC_CHROME, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) + owned_count(DOC_PAGE) == 3 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_CHROME, 0, 0, 0) + owned_count(DOC_CHROME) == 2,
              "fresh loads: op 288 page 1 / chrome 1 (one ownerless record each), partition 1+2==3 / 1+1==2 against op 284/op 5");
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
    //    only itself; op 288 answers identically from either
    //    selection.
    {
        (void)hokka_doc_select(DOC_CHROME);
        check(slice_equals_str(DOC_TEXT_TITLE, DOC_CHROME, kChromeTitle) &&
              slice_equals_str(DOC_TEXT_TITLE, DOC_PAGE, kPageTitle) &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_CHROME, 0, 0, 0) == 1,
              "op 288 identical from chrome selection (fresh figures)");
        (void)hokka_doc_select(DOC_PAGE);
        check(slice_equals_str(DOC_TEXT_TITLE, DOC_PAGE, kPageTitle) &&
              slice_equals_str(DOC_TEXT_TITLE, DOC_CHROME, kChromeTitle) &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_CHROME, 0, 0, 0) == 1,
              "op 288 identical from page selection (selection-independent)");
    }

    // 3. Adopted-owned stamp: page record 0 (owned) adopted
    //    not-failed nat 20x10 dec 5x8 (img 7): op 288 stands 1
    //    (the stamp moves no ownerless record), op 243 climbs
    //    to 1, op 249 to 800.
    {
        stamp_image(DOC_PAGE, 0, 0, 7, 20, 10, 5, 8);
        check(hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_ID_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) + owned_count(DOC_PAGE) == 3,
              "page idx0 owned adopted img7 nat20x10 dec5x8: op 288 page 1 still (owned stamp moves nothing), op 243 pinned 1, op 249 pinned 800, partition 1+2==3");
    }

    // 4. Failed-owned stamp: page record 1 (owned) failed
    //    nat 5x5 dec 3x7 (img 9): op 288 stands 1; op 211
    //    climbs to 1.
    {
        stamp_image(DOC_PAGE, 1, 1, 9, 5, 5, 3, 7);
        check(hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) + owned_count(DOC_PAGE) == 3,
              "page idx1 owned failed img9 nat5x5 dec3x7: op 288 page 1 still (failed owned record never counts here), op 211 pinned 1, op 256 pinned 2, op 249 pinned 900");
    }

    // 5. Background-record stamp: page record 2 (ownerless)
    //    failed img 0 nat 9x1 dec 2x3: op 288 stands 1 (the
    //    failed/img0/nat/dec stamps move no ownerless gate),
    //    op 211 climbs to 2, op 256 falls to 1, op 243 stands
    //    at 2 — the failed and img_id separations.
    {
        stamp_image(DOC_PAGE, 2, 1, 0, 9, 1, 2, 3);
        check(hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_ID_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 936 &&
              hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, DOC_PAGE, 2, 0, 0) == NONE_U32_WORD &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) + owned_count(DOC_PAGE) == 3,
              "page idx2 ownerless failed img0 nat9x1 dec2x3: op 288 page 1 (failed background record still counts here), op 211 pinned 2, op 256 pinned 1, op 243 pinned 2, op 249 pinned 936 (800+100+36)");
    }

    // 6. Restamp-failed owned record 0 + chrome owned failed:
    //    op 288 stands 1/1 on both documents.
    {
        stamp_image(DOC_PAGE, 0, 1, 7, 20, 10, 5, 8);
        stamp_image(DOC_CHROME, 0, 1, 11, 4, 4, 2, 6);
        check(hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 3 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 936 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) + owned_count(DOC_PAGE) == 3 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_CHROME, 0, 0, 0) + owned_count(DOC_CHROME) == 2,
              "page idx0 restamped failed + chrome idx0 failed img11 nat4x4 dec2x6: op 288 1/1 still (failed toggle moves nothing here), op 211 pinned 3/1, op 284 partition holds");
        check(hokka_doc_state_op(DOC_IMAGE_ID_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_ID_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_IDNATNAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900,
              "restamp-failed stamps: op 287 pinned 900/64, partition op 274 + op 242 == 0+900 beside op 288 at 1/1 (background record invisible to the img_id gate)");
    }

    // 7. Out-of-range stamp moves nothing; far args ignored.
    {
        stamp_image(DOC_PAGE, 99, 1, 3, 8, 8, 8, 8);
        const uint64_t page_bg = hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0);
        const uint64_t chrome_bg = hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_CHROME, 0, 0, 0);
        check(page_bg == 1 && chrome_bg == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 4242u, 7u, 99ULL) == page_bg &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_CHROME, 4242u, 7u, 99ULL) == chrome_bg &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_UNKNOWN, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_COUNT, DOC_PAGE, 4242u, 7u, 99ULL) == 3,
              "out-of-range stamp moves nothing; op 288 ignores arg1/arg2/arg_bytes (1/1); unknown doc answers 0");
    }

    // 8. Lifecycle: routed reset clears the page document only;
    //    reload restamps fresh records with the background
    //    record back at idx 2.
    {
        check(hokka_doc_lifecycle_op(LIFE_RESET, DOC_PAGE, 0, 0, 0) == 1,
              "routed reset of page document returns 1 (setup)");
        check(hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_CHROME, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, DOC_CHROME, 1, 0, 0) == NONE_U32_WORD,
              "page reset: op 288 page 0 (records cleared outright), chrome 1 still; closed-document op 118 answers 0 not NONE_U32");
        (void)hokka_doc_select(DOC_PAGE);
        (void)legacy_load(kPageHtml, 800.0f);
        check(hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE, 0, 0, 0) == 3 &&
              hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, DOC_PAGE, 2, 0, 0) == NONE_U32_WORD &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) + owned_count(DOC_PAGE) == 3,
              "page reload: op 288 page 1 restored (background record re-registered at load), partition 1+2==3");
    }

    // 9. Pure-read control: repeated routed reads move no figure
    //    or count in either document.
    {
        const uint64_t page_bg_now = hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0);
        const uint64_t chrome_bg_now = hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_CHROME, 0, 0, 0);
        (void)hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0);
        (void)hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_CHROME, 0, 0, 0);
        check(hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == page_bg_now &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_CHROME, 0, 0, 0) == chrome_bg_now &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) != 0 &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) != 0 &&
              page_nodes0 != 0 && chrome_nodes0 != 0,
              "pure-read control: repeated op 288 reads move nothing");
    }

    printf("RESULT %s\n", g_fail ? "FAIL" : "PASS");
    return g_fail ? 1 : 0;
}
