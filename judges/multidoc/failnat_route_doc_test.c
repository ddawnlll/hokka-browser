// ============================================================================
// judges/multidoc/failnat_route_doc_test.c — the per-document
//            FAILED NATURAL-image COUNT resolves
//            in the named document (batch 95)
// ============================================================================
//
// WHY
//   #206 stage 1: every earlier batch routed a named-document read of
//   some per-document state, but the failed NATURAL-image COUNT has
//   no aggregate read on the batch-16 numeric multiplex. Batch 87
//   routed op 194 `adopted_image_bytes` (RGBA8 at the NATURAL dims
//   over the img_id/nat_w/nat_h-nonzero adopted gate), batch 90 its
//   COUNT (op 209), batch 91 the failed COUNT (op 211, `failed != 0`
//   under no other term), batch 92 the decoded-dims twins for the
//   ADOPTED family (ops 212/213) and batch 93 the failed-family
//   BYTES (ops 214/215: natural/decoded byte sums over the records
//   op 211 counts), and batch 94 the failed family's DECODED count
//   (op 216: failed gate PLUS both dec dims nonzero), but neither
//   document's FAILED natural count — the records passing the exact
//   failed gate whose NATURAL dims are BOTH nonzero — is answered
//   anywhere: a host auditing a failed decode's cost cannot tell
//   "failed, natural dims stamped" from "failed at zero natural
//   bytes" from op 211 alone, nor from the byte sum op 214 alone (a
//   zero-width failed record contributes a zero term to op 214
//   indistinguishable from no record), and op 209 counts only
//   adopted-gate records (a failed record at img_id 0 falls out of
//   op 209 while still standing at natural dims). The figure is a
//   plain count over the standing image records, so it rides the
//   batch-16 numeric document-state multiplex as one new op (no new
//   export, no widening of any pinned op, no signature change),
//   keyed by nothing (arg1/arg2/arg_bytes unused — the
//   op-92/op-190 precedent):
//       numeric op 217 -> the failed NATURAL-image COUNT of the
//                         document `doc_id` names (count of records
//                         with `failed != 0` AND `nat_w != 0` AND
//                         `nat_h != 0` — the EXACT `failed_image_count`
//                         gate op 211 counts by PLUS both nat-dims
//                         terms, exactly as op 216 twins op 215 on
//                         the dec dims; NO `img_id` term, NO dec term
//                         — pinned, mirrors op 216's both-dims terms
//                         on the nat dims)
//   Numeric op 217 is the next free slot after numeric op 216
//   (failed decoded-image count, batch 94); numeric ops 0-216 keep
//   their exact semantics (pinned here for ops
//   0/5/19/112/113/114/115/116/117/194/208/209/211/212/213/214/215/216).
//   The read is PURE (never a decode, restamp, format, or dirty
//   stamp — op 217 counts the standing `nat_w`/`nat_h`/`failed` words
//   exactly as ops 113/114/117 report them). Op 209/214/216 contrast
//   is pinned throughout: every failed stamp below keeps nat != dec
//   on purpose, so any implementation charging the wrong gate (or
//   gating on the adopted gate) fails loudly. Lifecycle
//   (probe-verified,
//   docs/evidence/issue-206/raw/probe-batch95.c/.log):
//   `hokka_image_set_meta_decoded` (routed image op 4) stamps
//   fresh records at load (img_id/nat/dec all 0, failed 0), so
//   op 217 answers 0 on a fresh load; a stamp/restamp moves
//   it in the stamped document only; a failed record stamped
//   with adopted-looking natural dims counts under ops
//   209/212/213/214/215/216/217 (the adopted gate has no `failed`
//   term — the batch-91 pinned overlap, extended here to the failed
//   natural count); a failed record at img_id 0 falls OUT of the
//   adopted gate (ops 194/209/212/213 drop it) while still counting
//   under op 217 (the failed gate has no `img_id` term — pinned
//   separation); a zero natural width OR height drops that record
//   from op 217 while op 211 stays pinned and op 215/216 stay pinned
//   (the dec terms are untouched — probe-verified: nat 0x5 drops
//   194/209/212/213/214 with the record while 215/216 stay pinned);
//   `dom_reset` clears `eng.images` outright, so a closed document
//   answers 0 and only an explicit reload restamps fresh records there.
//
// WHAT
//   Loads disjoint fixtures side by side (page: p + two <img> —
//   11 nodes, two unadopted records; chrome: p + one <img> — 10
//   nodes, one unadopted record; probe-verified in
//   raw/probe-batch95.c/.log), then requires, from EITHER
//   selection:
//   - fresh-load pin: no record stamped into yet, op 217
//     answers 0 in BOTH documents (op 211 words 0, failed words 0,
//     image counts op 5 == 2/1), and op 19 fuses the two cores
//     exactly as pinned (page core op 208 == 1364, chrome
//     == 1270, fused 2634/1270);
//   - selection independence: each document's own title (text
//     op 0) names only itself; op 217 reads identically from
//     either selection;
//   - adopted-control binding: routed image op 4 stamps land in
//     the NAMED document only: page idx 0 adopted not-failed
//     nat 20x10 dec 5x8 (img 7) -> op 217 stays 0 while
//     op 194 800 / op 212 160 / op 213 1 (the failed-gate control —
//     an ungated or adopted-gated count fails here); chrome pinned
//     at 0 throughout;
//   - failed-stamp binding: page idx 1 failed with nat 5x5 and
//     dec 3x7 (img 9) -> op 217 page 1 (op 216 pinned 1), op 211
//     -> 1 (op 117 pins the byte), op 214 100 / op 215 84,
//     op 194 -> 900 AND op 212 -> 244 (the adopted gate has no
//     `failed` term — pinned overlap); idx 1 restamped nat 0x5 ->
//     op 217 falls to 0 WHILE op 211 stays 1 (pinned), op 214 falls
//     to 0, op 215 stays 84 (pinned), op 216 stays 1 (pinned — dec
//     terms untouched), op 213 falls to 1 and op 194/212 fall with
//     the record to 800/160, op 209 to 1 (pinned asymmetries);
//     idx 1 restamped nat 5x0 -> op 217 stays 0 (nat_h 0 alone does
//     not count either — symmetric nat term);
//   - failed-gate separation: page idx 1 restamped failed with
//     img_id 0 nat 9x1 dec 2x3 -> op 217 climbs to 1 (both nat dims
//     nonzero) while op 211 stays 1, op 214 falls to 36, op 215
//     climbs to 24, op 216 pinned 1, WHILE the adopted figures fall
//     OUT (op 194 900 -> 800 in the probe sequence, op 209 2 -> 1,
//     op 212 244 -> 160, op 213 2 -> 1; the failed gate has no
//     `img_id` term, pinned); page idx 0 restamped to failed
//     (img 7, nat 20x10 dec 5x8) -> op 217 climbs to 2, op 211 -> 2,
//     op 214 836 / op 215 184, op 216 pinned 2, WHILE
//     op 194/209/212/213 stay pinned at 800/1/160/1 (the same record
//     still passes the adopted gate — the overlap from the other
//     side);
//   - chrome mirror: chrome idx 0 stamped failed nat 4x4 dec 2x6
//     (img 11) -> op 217 chrome 1, op 211 chrome 1,
//     op 214 chrome 64 / op 215 chrome 48, op 216 chrome 1,
//     op 194 chrome 64 / op 212 chrome 48 / op 213 chrome 1 (overlap
//     pinned), page pins exactly at 2. An out-of-range failed stamp
//     (idx 99) moves nothing in either document;
//   - pure-read control: repeated op-217 reads (and a far-arg read)
//     move no image/node count, no accounted byte (op 19/op 208
//     pinned), and no `out_buf` length (text op 50, pinned) in
//     either engine;
//   - reset pin: the routed lifecycle reset (LIFE_RESET) closes
//     the NAMED document only: op 217 falls to 0 there (the image
//     records are cleared; node/image counts 0 distinguish closed
//     from live) while chrome pins exactly at 1; a reload restamps
//     only that document (fresh unadopted records: ops 211/214/
//     215/216/217 back to 0, chrome pinned). Mirror image is not
//     re-run for chrome closed (its records ride the same lifecycle
//     code — the asymmetric pair above already pins both directions
//     of every writer);
//   - legacy pin: numeric ops 5/19/112/113/114/115/116/117/194/
//     208/209/211/212/213/214/215/216 and text op 0 stand untouched;
//     op 19 decomposes on the final standing figures (page
//     selection: op19 = op208(page) + op208(chrome), no tabs
//     registered in this judge; chrome selection: op19 =
//     op208(chrome)) and the selection-bound
//     `hokka_ledger_total_bytes` keeps exactly those fused semantics
//     under each selection (pinned); unknown doc_id / unknown op
//     (999) answer 0 and mutate nothing; arg1/arg2/arg_bytes are
//     IGNORED (far-out-of-range args still answer the standing
//     figures); no `__hk_*` prim exposes `hokka_doc_state_op`
//     (grep-verified in host/js_prims.c, #19).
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

// Batch-18 routed lifecycle op used here: reset (numeric).
#define LIFE_RESET 0u

// Batch-16/55/87/90/91/92/93 pinned reads re-pinned here (legacy pin
// leg): 0 nodes, 5 images, 19 ledger total (fused), 112 img_id,
// 113/114 nat dims, 115/116 decoded dims, 117 failed word,
// 194 adopted (natural) image bytes, 208 gated core total,
// 209 adopted-image count, 211 failed-image count,
// 212 decoded-image bytes, 213 decoded-image count,
// 214 failed nat bytes, 215 failed dec bytes,
// 216 failed dec count.
#define DOC_NODE_COUNT     0u
#define DOC_IMAGE_COUNT    5u
#define DOC_LEDGER_TOTAL   19u
#define DOC_IMAGE_ID       112u
#define DOC_IMAGE_NAT_W    113u
#define DOC_IMAGE_NAT_H    114u
#define DOC_IMAGE_DEC_W    115u
#define DOC_IMAGE_DEC_H    116u
#define DOC_IMAGE_FAILED   117u
#define DOC_LEDGER_IMAGE   194u
#define DOC_LEDGER_CORE    208u
#define DOC_LEDGER_ADOPTED 209u
#define DOC_IMAGE_FAILED_N 211u
#define DOC_IMAGE_DECODED_BYTES 212u
#define DOC_IMAGE_DECODED_COUNT 213u
#define DOC_IMAGE_FAILED_NAT_BYTES 214u
#define DOC_IMAGE_FAILED_DEC_BYTES 215u

// Batch-94 failed decoded-image count; batch-95 failed NATURAL-image count.
#define DOC_IMAGE_FAILED_DEC_COUNT 216u
#define DOC_IMAGE_FAILED_NAT_COUNT 217u

// Batch-28 routed image stamp used as fixture setup: op 4
// SET_META_DECODED_FULL_DIMS (arg1 = index bits 0..30 | failed
// flag bit 31, arg2 = nat_w<<16 | nat_h, arg_bytes = img_id<<32 |
// dec_w<<16 | dec_h).
#define IMAGE_OP_SET_META_DECODED_DIMS 4u

// Batch-16 text ops pinned here (title binding + purity legs).
#define DOC_TEXT_TITLE   0u
#define DOC_TEXT_OUT_BUF 50u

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

// Length of text op `op`'s slice in `doc_id` (arg1 as given),
// or -1 on refusal.
static int64_t slice_len(uint32_t op, uint32_t doc_id, uint32_t arg1) {
    int64_t len = -1;
    (void)hokka_doc_state_op_text(op, doc_id, arg1, slice_of(""), &len);
    return len;
}

// Disjoint fixtures (probe-verified; raw/probe-batch95.c): page
// carries two <img> records, chrome one; neither carries a style
// or script. Every record stands unadopted (img_id/nat/dec 0)
// and unfailed at load. Titles page-failnat / chrome-failnat
// give fresh cores page 1364 / chrome 1270 (probe-batch95).
static const char kPageHtml[] =
    "<!doctype html><html><head><title>page-failnat</title></head><body>"
    "<p id=pageone>hi</p><img src=page.png><img src=page2.png>"
    "</body></html>";
static const char kChromeHtml[] =
    "<!doctype html><html><head><title>chrome-failnat</title></head><body>"
    "<p id=chromex>z</p><img src=chrome.png>"
    "</body></html>";

static const char kPageTitle[] = "page-failnat";
static const char kChromeTitle[] = "chrome-failnat";

// Probe-verified standing figures on these fixtures: fresh loads
// (no stamps) — page core 1364, chrome core 1270, page fused
// op 19 under page selection 2634 = 1364+1270, chrome 1270.
#define PAGE_CORE_FRESH    1364ULL
#define CHROME_CORE_FRESH  1270ULL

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

int main(int argc, char **argv) {
    goose_init(argc, argv);

    // Setup: disjoint fixtures side by side (legacy selection-bound
    // loads are fixture setup only; every read below is routed).
    (void)hokka_doc_select(DOC_PAGE);
    (void)legacy_load(kPageHtml, 800.0f);
    (void)hokka_doc_select(DOC_CHROME);
    (void)legacy_load(kChromeHtml, 1024.0f);
    (void)hokka_doc_select(DOC_PAGE);

    const uint64_t page_nodes = hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0);
    const uint64_t chrome_nodes = hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0);

    // 1. Fresh-load pin: no record stamped — op 217 answers 0
    //    in both documents (op 216/211 and failed words 0, image
    //    counts 2/1), op 19 fuses the two cores with no other
    //    term (page 2634 = 1364+1270, chrome 1270 —
    //    probe-verified), op 208 pins the cores.
    {
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_COUNT, DOC_CHROME, 0, 0, 0) == 0,
              "fresh loads: op 217 answers 0 in both documents (no failed natural record)");
        check(hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED, DOC_PAGE, 1, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED, DOC_CHROME, 0, 0, 0) == 0,
              "fresh loads: records unfailed (op 211 and per-record failed words 0)");
        check(hokka_doc_state_op(DOC_LEDGER_CORE, DOC_PAGE, 0, 0, 0) == PAGE_CORE_FRESH &&
              hokka_doc_state_op(DOC_LEDGER_CORE, DOC_CHROME, 0, 0, 0) == CHROME_CORE_FRESH &&
              hokka_doc_state_op(DOC_LEDGER_TOTAL, DOC_PAGE, 0, 0, 0) ==
                  PAGE_CORE_FRESH + CHROME_CORE_FRESH &&
              hokka_doc_state_op(DOC_LEDGER_TOTAL, DOC_CHROME, 0, 0, 0) == CHROME_CORE_FRESH,
              "fresh loads: op 19 fuses the probe cores exactly (2634/1270)");
    }

    // 2. Selection independence: each document's own title names
    //    only itself; op 217 answers identically from either
    //    selection (here both still stand at 0 — the discriminating
    //    cross-selection reads ride leg 6 on nonzero figures).
    {
        (void)hokka_doc_select(DOC_CHROME);
        check(slice_equals_str(DOC_TEXT_TITLE, DOC_CHROME, kChromeTitle) &&
              slice_equals_str(DOC_TEXT_TITLE, DOC_PAGE, kPageTitle) &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_COUNT, DOC_CHROME, 0, 0, 0) == 0,
              "op 217 identical from chrome selection (fresh figures)");
        (void)hokka_doc_select(DOC_PAGE);
        check(slice_equals_str(DOC_TEXT_TITLE, DOC_PAGE, kPageTitle) &&
              slice_equals_str(DOC_TEXT_TITLE, DOC_CHROME, kChromeTitle) &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_COUNT, DOC_CHROME, 0, 0, 0) == 0,
              "op 217 identical from page selection (selection-independent)");
    }

    // 3. Adopted-control binding: page idx 0 adopted not-failed
    //    nat 20x10 dec 5x8 (img 7): op 217 stays 0 while
    //    op 194 800 / op 212 160 / op 213 1 (the failed-gate
    //    control — an ungated or adopted-gated count fails here),
    //    chrome pinned at 0.
    {
        stamp_image(DOC_PAGE, 0, 0, 7, 20, 10, 5, 8);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_LEDGER_IMAGE, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_LEDGER_ADOPTED, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_COUNT, DOC_CHROME, 0, 0, 0) == 0,
              "page idx 0 adopted not-failed: op 217 stays 0 (failed-gate control), op 213 1");
        stamp_image(DOC_PAGE, 0, 0, 7, 20, 10, 5, 8);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 0,
              "page idx 0 restamped identically: op 217 still 0 (no-op stamp)");
    }

    // 4. Failed-stamp binding: page idx 1 failed with nat 5x5
    //    and dec 3x7 (img 9): op 217 page 1 (op 216 pinned 1),
    //    op 211 -> 1, op 214 100 / op 215 84, op 194 -> 900 AND
    //    op 212 -> 244 (the adopted gate has no `failed` term —
    //    pinned overlap). Idx 1 restamped nat 0x5: op 217 falls
    //    to 0 WHILE op 211 stays 1 (pinned), op 214 falls to 0,
    //    op 215 stays 84 (pinned), op 216 stays 1 (pinned — dec
    //    terms untouched), op 213 falls to 1 with the record and
    //    op 194/212 fall to 800/160, op 209 to 1 (pinned
    //    asymmetries; probe-verified). Idx 1 restamped nat 5x0:
    //    op 217 stays 0 (nat_h 0 alone does not count either).
    //    Chrome at 0.
    {
        stamp_image(DOC_PAGE, 1, 1, 9, 5, 5, 3, 7);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED, DOC_PAGE, 1, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84 &&
              hokka_doc_state_op(DOC_LEDGER_IMAGE, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_BYTES, DOC_PAGE, 0, 0, 0) == 244 &&
              hokka_doc_state_op(DOC_LEDGER_ADOPTED, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_COUNT, DOC_CHROME, 0, 0, 0) == 0,
              "page idx 1 failed nat5x5 dec3x7: op 217 page 1 (pinned overlap)");
        stamp_image(DOC_PAGE, 1, 1, 9, 0, 5, 3, 7);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84 &&
              hokka_doc_state_op(DOC_IMAGE_NAT_W, DOC_PAGE, 1, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_NAT_H, DOC_PAGE, 1, 0, 0) == 5 &&
              hokka_doc_state_op(DOC_IMAGE_DEC_W, DOC_PAGE, 1, 0, 0) == 3 &&
              hokka_doc_state_op(DOC_IMAGE_DEC_H, DOC_PAGE, 1, 0, 0) == 7 &&
              hokka_doc_state_op(DOC_LEDGER_IMAGE, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_LEDGER_ADOPTED, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_COUNT, DOC_PAGE, 0, 0, 0) == 1,
              "page idx 1 restamped nat 0x5: op 217 falls to 0, op 211/215/216 pinned");
        stamp_image(DOC_PAGE, 1, 1, 9, 5, 0, 3, 7);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84 &&
              hokka_doc_state_op(DOC_IMAGE_NAT_W, DOC_PAGE, 1, 0, 0) == 5 &&
              hokka_doc_state_op(DOC_IMAGE_NAT_H, DOC_PAGE, 1, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_LEDGER_ADOPTED, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_COUNT, DOC_PAGE, 0, 0, 0) == 1,
              "page idx 1 restamped nat 5x0: op 217 stays 0 (nat_h 0 does not count), op 211 pinned");
    }

    // 5. Failed-gate separation: page idx 1 restamped failed
    //    with img_id 0 nat 9x1 dec 2x3: op 217 climbs to 1 (both
    //    nat dims nonzero) while op 211 stays 1, op 214 falls to
    //    36, op 215 climbs to 24, op 216 pinned 1, WHILE the
    //    adopted figures fall OUT (op 194 900 -> 800 from the
    //    probe sequence, op 209 2 -> 1, op 212 244 -> 160,
    //    op 213 2 -> 1; the failed gate has no `img_id` term,
    //    pinned). Page idx 0 restamped to failed (img 7, nat
    //    20x10 dec 5x8): op 217 climbs to 2, op 211 -> 2,
    //    op 214 836 / op 215 184, op 216 pinned 2, WHILE
    //    op 194/209/212/213 stay pinned at 800/1/160/1 (the same
    //    record still passes the adopted gate — the overlap from
    //    the other side).
    {
        stamp_image(DOC_PAGE, 1, 1, 0, 9, 1, 2, 3);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_ID, DOC_PAGE, 1, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_NAT_W, DOC_PAGE, 1, 0, 0) == 9 &&
              hokka_doc_state_op(DOC_IMAGE_NAT_H, DOC_PAGE, 1, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_DEC_W, DOC_PAGE, 1, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_DEC_H, DOC_PAGE, 1, 0, 0) == 3 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 24 &&
              hokka_doc_state_op(DOC_LEDGER_IMAGE, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_LEDGER_ADOPTED, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_COUNT, DOC_PAGE, 0, 0, 0) == 1,
              "page idx 1 failed img0 nat9x1 dec2x3: op 217 page 1 (no img_id term), adopted falls out");
        stamp_image(DOC_PAGE, 0, 1, 7, 20, 10, 5, 8);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 836 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 184 &&
              hokka_doc_state_op(DOC_LEDGER_IMAGE, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_LEDGER_ADOPTED, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_COUNT, DOC_CHROME, 0, 0, 0) == 0,
              "page idx 0 restamped failed: op 217 page 2, adopted pinned (overlap)");
    }

    // 6. Chrome mirror + out-of-range refusal + pure-read
    //    control: chrome idx 0 stamped failed nat 4x4 dec 2x6
    //    (img 11): op 217 chrome 1, op 211 chrome 1, op 214
    //    chrome 64 / op 215 chrome 48, op 216 chrome 1,
    //    op 194 chrome 64 / op 212
    //    chrome 48 / op 213 chrome 1 (overlap pinned), page pins
    //    exactly at 2. An out-of-range failed stamp (idx 99) moves
    //    nothing. From EITHER selection both documents answer
    //    their standing figures (page 2, chrome 1); repeated reads
    //    (and a far-arg read) move no image/node count, no accounted
    //    byte (op 19 both selections + op 208 both documents),
    //    and no out_buf byte (text op 50).
    {
        stamp_image(DOC_CHROME, 0, 1, 11, 4, 4, 2, 6);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48 &&
              hokka_doc_state_op(DOC_LEDGER_IMAGE, DOC_CHROME, 0, 0, 0) == 64 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_BYTES, DOC_CHROME, 0, 0, 0) == 48 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 2,
              "chrome idx 0 failed nat4x4 dec2x6: op 217 chrome 1, page pinned 2");
        stamp_image(DOC_PAGE, 99, 1, 3, 8, 8, 8, 8);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_CHROME, 0, 0, 0) == 1,
              "out-of-range failed stamp (idx 99) moves no failed natural count");

        const uint64_t fused_page = hokka_doc_state_op(DOC_LEDGER_TOTAL, DOC_PAGE, 0, 0, 0);
        const uint64_t fused_chrome = hokka_doc_state_op(DOC_LEDGER_TOTAL, DOC_CHROME, 0, 0, 0);
        (void)hokka_doc_select(DOC_CHROME);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_COUNT, DOC_PAGE, 4242u, 7u, 99ULL) == 2,
              "nonzero op 217 identical from chrome selection (far args ignored)");
        (void)hokka_doc_select(DOC_PAGE);
        const int64_t out_len = slice_len(DOC_TEXT_OUT_BUF, DOC_PAGE, 0);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) == page_nodes &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) == chrome_nodes &&
              hokka_doc_state_op(DOC_LEDGER_TOTAL, DOC_PAGE, 0, 0, 0) == fused_page &&
              hokka_doc_state_op(DOC_LEDGER_TOTAL, DOC_CHROME, 0, 0, 0) == fused_chrome &&
              slice_len(DOC_TEXT_OUT_BUF, DOC_PAGE, 0) == out_len,
              "pure reads: op 217/counts/bytes/out_buf unmoved (page selection)");
    }

    // 7. Reset pin: the routed lifecycle reset closes the NAMED
    //    document only — op 217 falls to 0 there (image records
    //    cleared; node/image counts 0), op 211 falls with them,
    //    chrome pins exactly at 1 (ops 214/215/216 at 64/48/1). A
    //    reload restamps only that document (fresh unadopted
    //    records: ops 211/214/215/216/217 back to 0, chrome pinned).
    {
        check(hokka_doc_lifecycle_op(LIFE_RESET, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48,
              "page reset: op 217 falls to 0 with cleared records, chrome pinned 1");
        (void)hokka_doc_select(DOC_PAGE);
        (void)legacy_load(kPageHtml, 800.0f);
        (void)hokka_doc_select(DOC_PAGE);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_COUNT, DOC_CHROME, 0, 0, 0) == 1,
              "page reload restamps its records (ops 211/214/215/216/217 0); chrome pinned 1");
    }

    // 8. Legacy pin + refusals: numeric ops 5/19/112/113/114/115/
    //    116/117/194/208/209/211/212/213/214/215/216 and text op 0 stand
    //    untouched; on the final standing figures op 19
    //    decomposes per selection (page:
    //    op208(page)+op208(chrome) — no tabs registered in this
    //    judge; chrome: op208(chrome)) and the selection-bound
    //    `hokka_ledger_total_bytes` keeps exactly those fused
    //    semantics under each selection; unknown doc_id answers
    //    0 for op 217, an unknown op (999) answers 0 from either
    //    document, arg1/arg2/arg_bytes are IGNORED
    //    (far-out-of-range args still answer the standing
    //    figures); none of the refusals mutates anything.
    {
        check(hokka_doc_state_op(DOC_LEDGER_TOTAL, DOC_PAGE, 0, 0, 0) ==
                  hokka_doc_state_op(DOC_LEDGER_CORE, DOC_PAGE, 0, 0, 0) +
                  hokka_doc_state_op(DOC_LEDGER_CORE, DOC_CHROME, 0, 0, 0) &&
              hokka_doc_state_op(DOC_LEDGER_TOTAL, DOC_CHROME, 0, 0, 0) ==
                  hokka_doc_state_op(DOC_LEDGER_CORE, DOC_CHROME, 0, 0, 0),
              "op 19 decomposition pinned on final figures (page fused, chrome alone)");
        (void)hokka_doc_select(DOC_PAGE);
        check(hokka_ledger_total_bytes() ==
                  hokka_doc_state_op(DOC_LEDGER_TOTAL, DOC_PAGE, 0, 0, 0),
              "legacy hokka_ledger_total_bytes under page selection keeps fused semantics (pinned)");
        (void)hokka_doc_select(DOC_CHROME);
        check(hokka_ledger_total_bytes() ==
                  hokka_doc_state_op(DOC_LEDGER_TOTAL, DOC_CHROME, 0, 0, 0),
              "legacy hokka_ledger_total_bytes under chrome selection keeps lone semantics (pinned)");
        (void)hokka_doc_select(DOC_PAGE);
        check(hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) == page_nodes &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) == chrome_nodes &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              slice_equals_str(DOC_TEXT_TITLE, DOC_PAGE, kPageTitle) &&
              slice_equals_str(DOC_TEXT_TITLE, DOC_CHROME, kChromeTitle),
              "batch-16 pinned reads stand (counts, titles)");

        const uint64_t page_failed_nat_n = hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_COUNT, DOC_PAGE, 0, 0, 0);
        const uint64_t chrome_failed_nat_n = hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_COUNT, DOC_CHROME, 0, 0, 0);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_COUNT, DOC_UNKNOWN, 0, 0, 0) == 0,
              "op 217 with unknown doc_id answers 0");
        check(hokka_doc_state_op(999, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(999, DOC_CHROME, 0, 0, 0) == 0,
              "unknown numeric op 999 answers 0 from either document");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_COUNT, DOC_PAGE, 4242u, 7u, 99ULL) == page_failed_nat_n &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_COUNT, DOC_CHROME, 4242u, 7u, 99ULL) == chrome_failed_nat_n,
              "arg1/arg2/arg_bytes ignored: far-out-of-range args still answer standing figures");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_COUNT, DOC_PAGE, 0, 0, 0) == page_failed_nat_n &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_COUNT, DOC_CHROME, 0, 0, 0) == chrome_failed_nat_n &&
              slice_len(999, DOC_PAGE, 0) == 0,
              "unknown-doc/op and ignored-arg reads mutate no figures or counts");
    }

    printf("RESULT %s\n", g_fail ? "FAIL" : "PASS");
    return g_fail ? 1 : 0;
}
