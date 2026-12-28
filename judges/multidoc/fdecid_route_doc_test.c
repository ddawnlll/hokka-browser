// ============================================================================
// judges/multidoc/fdecid_route_doc_test.c — the per-document
//            failed-with-img_id decoded-image COUNT resolves
//            in the named document (batch 101)
// ============================================================================
//
// WHY
//   #206 stage 1: every earlier batch routed a named-document read of
//   some per-document state, but the failed-with-img_id DECODED-image
//   COUNT has no aggregate read on the batch-16 numeric multiplex.
//   Batch 91 routed the failed count (op 211: failed != 0 under no
//   other term), batch 94 the failed DECODED count (op 216: failed
//   gate PLUS both dec dims nonzero, NO `img_id` term), batch 96 the
//   failed∩adopted count (op 218: failed gate INTERSECTED with the
//   adopted gate — img_id AND both nat dims nonzero, NO dec term),
//   batch 97 its DECODED count (op 219: the same intersection PLUS
//   both dec dims nonzero), batch 100 the failed-with-img_id count
//   (op 222: failed gate PLUS the `img_id` term, NO nat term, NO dec
//   term). But neither document's failed-with-img_id DECODED count —
//   the records passing the failed gate that ALSO carry a nonzero
//   `img_id` AND stand at nonzero decoded dims, with NO nat term —
//   is answered anywhere: a host auditing a failed decode's pixels
//   can count its failed decoded subset (op 216), its failed∩adopted
//   decoded subset (op 219) and its failed-with-img_id subset
//   (op 222) yet never how many failed records carry BOTH an adopted
//   identity and decoded pixels standing, because op 216 counts a
//   failed record at img_id 0 indistinguishably (no `img_id` term),
//   op 222 counts a failed-with-img_id record at dec_w 0
//   indistinguishably (no dec term), and op 219 additionally demands
//   both nat dims nonzero — a failed-with-img_id record at nat_w 0
//   with decoded pixels standing falls out of op 219 while still
//   standing here, and a failed record at img_id 0 with decoded
//   pixels falls out of op 223 while still counting under op 216
//   (probe-verified). The figure rides the batch-16 numeric
//   document-state multiplex as one new op (no new export, no
//   widening of any pinned op, no signature change), keyed by
//   nothing (arg1/arg2/arg_bytes unused — the op-92/op-190
//   precedent):
//       numeric op 223 -> the failed-with-img_id decoded-image COUNT
//                         of the document `doc_id` names (count of
//                         records with `failed != 0` AND
//                         `img_id != 0` AND `dec_w != 0` AND
//                         `dec_h != 0` — the EXACT
//                         `failed_image_count` gate op 211 counts by
//                         PLUS the single `img_id` term PLUS both
//                         decoded-dims terms; NO nat term — the
//                         {I,D} subset of the failed family, the
//                         decoded-dims twin of batch-100 op 222
//                         exactly as op 219 twins op 218, standing
//                         beside op 216 (F∧D) and op 219 (F∧I∧N∧D))
//   Numeric op 223 is the next free slot after numeric op 222
//   (failed-with-img_id image count, batch 100); numeric ops
//   0-222 keep their exact semantics (pinned here for ops
//   0/5/19/112/113/114/115/116/117/194/208/209/211/212/213/214/215/216/217/218/219/220/221/222).
//   The read is PURE (never a decode, restamp, format, or dirty
//   stamp — op 223 counts the standing `failed`/`img_id`/`dec_w`/
//   `dec_h` words exactly as ops 117/112/115/116 report them).
//   Op 194/209/211/212/213/214/215/216/217/218/219/220/221/222
//   contrast is pinned throughout: every failed stamp below keeps
//   nat != dec on purpose and walks each gate term to zero in turn,
//   so any implementation charging the wrong gate (the failed+dec
//   gate repeats op 216; the failed∩adopted gate repeats op 219;
//   the failed+img_id gate repeats op 222) fails loudly.
//   Lifecycle (probe-verified,
//   docs/evidence/issue-206/raw/probe-batch101.c/.log):
//   `hokka_image_set_meta_decoded` (routed image op 4) stamps
//   fresh records at load (img_id/nat/dec all 0, failed 0), so
//   op 223 answers 0 on a fresh load; a stamp/restamp moves it in
//   the stamped document only; a failed record stamped with
//   adopted-looking natural dims and nonzero decoded dims counts
//   under ops 194/209/211/212/213/214/215/216/217/218/219/220/221/222
//   AND op 223 (the pinned overlap, here counted at identity+decoded
//   dims for the first time); a failed record at img_id 0 falls OUT
//   of op 223 AND op 222/op 219/op 220/op 221 while op 211/216/217
//   stay pinned (the `img_id` term — pinned separation); a zero
//   natural width OR height drops that record from op 218/op 219/
//   op 220/op 221/op 217 while op 223 stays pinned — NO nat term,
//   probe-verified: nat 0x5 and nat 5x0 keep op 223 at 1 with
//   op 216/222 pinned at 1 while op 219 stands at 0 (the nat
//   separation, the leg op 219 cannot answer); a zero DECODED
//   width OR height drops that record from op 223 with ops
//   219/216 while op 222/op 218/op 220 stay pinned (probe-verified:
//   dec 0x9 and dec 3x0 restamps drop op 223 to 0 while op 222
//   stands at 1 — the dec separation); `dom_reset` clears
//   `eng.images` outright, so a closed document answers 0 and only
//   an explicit reload restamps fresh records there.
//
// WHAT
//   Loads disjoint fixtures side by side (page: p + two <img> —
//   two unadopted records; chrome: p + one <img> — one unadopted
//   record; probe-verified in raw/probe-batch101.c/.log), then
//   requires, from EITHER selection:
//   - fresh-load pin: no record stamped into yet, op 223 answers 0
//     in BOTH documents (op 222/221/220/219/218/217/216/211/209 and
//     op 215/214/194 words 0, failed words 0, image counts op 5 ==
//     2/1), and op 19 fuses the two cores exactly as pinned
//     (page core op 208 == 1370, chrome == 1272, fused 2642/1272);
//   - selection independence: each document's own title (text
//     op 0) names only itself; op 223 reads identically from
//     either selection;
//   - adopted-control binding: routed image op 4 stamps land in
//     the NAMED document only: page idx 0 adopted not-failed
//     nat 20x10 dec 5x8 (img 7) -> op 223 stays 0 while
//     op 194 800 / op 209 1 / op 212 160 / op 213 1 (the failed-term
//     control — an img_id-gated or ungated count fails here);
//     chrome pinned at 0 throughout;
//   - overlap binding: page idx 1 failed with nat 5x5 and
//     dec 3x7 (img 9) -> op 223 page 1, op 222 page 1, op 221 page
//     84, op 220 page 100, op 219 -> 1, op 218 -> 1, op 217 -> 1,
//     op 216 -> 1, op 211 -> 1, op 209 -> 2, op 214 100 / op 215 84,
//     op 194 -> 900 AND op 212 -> 244 (pinned overlap); idx 1
//     restamped failed with img_id 0 nat 9x1 dec 2x3 -> op 223
//     falls to 0 (already 0-leg) WHILE op 211/216/217 stay pinned
//     at 1, op 215 stays 24, op 214 falls to 36, op 194/212 fall
//     with the record to 800/160, op 209/213 to 1,
//     op 218/op 219/op 220/op 221/op 222 fall to 0 with it (the
//     `img_id` separation — probe-verified); idx 1 restamped failed
//     img 4 nat 0x5 dec 3x7 -> op 223 climbs to 1 (nat_w 0 drops
//     the record from op 219/op 218/op 220/op 221/op 217 while
//     op 223/op 222/op 211/op 215/op 216 stay pinned at 1/1/1/84/1 —
//     the nat separation, NO nat term, the leg op 222 pins at the
//     identity dim and op 219 cannot see); idx 1 restamped nat 5x0
//     -> op 223 stays 1 (nat_h 0 likewise); idx 1 restamped failed
//     img 4 nat 5x5 dec 0x9 -> op 223 falls to 0 (a zero decoded dim
//     drops op 223 with ops 219/216 while op 222/op 218/op 220
//     stand — the dec separation) while op 220 climbs to 100,
//     op 221 stays 0, op 218 climbs to 1, op 215 falls to 0,
//     op 213 to 1, op 194/209 to 900/2, op 212 stays 160, op 217
//     climbs to 1; idx 1 restamped dec 3x0 -> op 223 stays 0
//     (dec_h 0 likewise) with the same pins;
//   - restamp-failed mirror: page idx 0 restamped to failed
//     (img 7 kept, nat 20x10 dec 5x8) -> op 223 climbs to 1 (idx 0
//     passes F∧I∧D; idx 1 stands at dec_h 0), op 222 -> 2,
//     op 218 -> 2, op 219 pinned 1, op 217 -> 2, op 216 pinned 1,
//     op 211 -> 2, op 214 900 / op 215 160, op 220 900 / op 221 160,
//     WHILE op 194/209/212/213 stay pinned at 900/2/160/1 (the
//     same records still pass the adopted gate — the overlap from
//     the other side);
//   - chrome mirror: chrome idx 0 stamped failed nat 4x4 dec 2x6
//     (img 11) -> op 223 chrome 1, op 222 chrome 1, op 221 chrome
//     48, op 220 chrome 64, op 219 chrome 1, op 218 chrome 1,
//     op 217 chrome 1, op 216 chrome 1, op 211 chrome 1,
//     op 209 chrome 1, op 214 chrome 64 / op 215 chrome 48,
//     op 194 chrome 64 / op 212 chrome 48 / op 213 chrome 1
//     (overlap pinned), page pins exactly at op 223 1 / op 222 2 /
//     op 218 2. An out-of-range failed stamp (idx 99) moves nothing
//     in either document;
//   - pure-read control: repeated op-223 reads (and a far-arg read)
//     move no image/node count, no accounted byte (op 19/op 208
//     pinned), and no `out_buf` length (text op 50, pinned) in
//     either engine;
//   - reset pin: the routed lifecycle reset (LIFE_RESET) closes
//     the NAMED document only: op 223 falls to 0 there (the image
//     records are cleared; node/image counts 0 distinguish closed
//     from live) while chrome pins exactly at 1 (op 223); a reload
//     restamps only that document (fresh unadopted records: ops
//     211/214/215/216/217/218/219/220/221/222/223 back to 0, chrome
//     pinned). Mirror image is not re-run for chrome closed (its
//     records ride the same lifecycle code — the asymmetric pair
//     above already pins both directions of every writer);
//   - legacy pin: numeric ops 5/19/112/113/114/115/116/117/194/
//     208/209/211/212/213/214/215/216/217/218/219/220/221/222 and
//     text op 0 stand untouched; op 19 decomposes on the final
//     standing figures (page selection: op19 = op208(page) +
//     op208(chrome), no tabs registered in this judge; chrome
//     selection: op19 = op208(chrome)) and the selection-bound
//     `hokka_ledger_total_bytes` keeps exactly those fused semantics
//     under each selection (pinned); unknown doc_id / unknown op
//     (999) answer 0 and mutate nothing; arg1/arg2/arg_bytes are
//     IGNORED (far-out-of-range args still answer the standing
//     figures); no `__hk_*` prim exposes `hokka_doc_state_op`
//     (grep-verified in host/js_prims.c, #19).
//
//// WHERE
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

// Batch-16/55/87/90/91/92/93/94/95/96/97/98/99 pinned reads
// re-pinned here (legacy pin leg): 0 nodes, 5 images, 19 ledger
// total (fused), 112 img_id, 113/114 nat dims, 115/116 decoded
// dims, 117 failed word, 194 adopted (natural) image bytes, 208
// gated core total, 209 adopted-image count, 211 failed-image
// count, 212 decoded-image bytes, 213 decoded-image count, 214
// failed nat bytes, 215 failed dec bytes, 216 failed dec count,
// 217 failed nat count, 218 failed∩adopted count, 219
// failed∩adopted dec count, 220 failed∩adopted nat bytes, 221
// failed∩adopted dec bytes.
#define DOC_NODE_COUNT     0u
#define DOC_IMAGE_COUNT    5u
#define DOC_LEDGER_TOTAL   19u
#define DOC_IMAGE_ID       112u
#define DOC_IMAGE_NAT_W    113u
#define DOC_IMAGE_NAT_H    114u
#define DOC_IMAGE_DEC_W    115u
#define DOC_IMAGE_DEC_H    116u
#define DOC_IMAGE_FAILED           117u
#define DOC_LEDGER_IMAGE           194u
#define DOC_LEDGER_CORE            208u
#define DOC_LEDGER_ADOPTED         209u
#define DOC_IMAGE_FAILED_N         211u
#define DOC_IMAGE_DECODED_BYTES    212u
#define DOC_IMAGE_DECODED_COUNT    213u
#define DOC_IMAGE_FAILED_NAT_BYTES 214u
#define DOC_IMAGE_FAILED_DEC_BYTES 215u
#define DOC_IMAGE_FAILED_DEC_COUNT 216u
#define DOC_IMAGE_FAILED_NAT_COUNT 217u
#define DOC_IMAGE_FAILED_ADOPTED_COUNT      218u
#define DOC_IMAGE_FAILED_ADOPTED_DEC_COUNT  219u
#define DOC_IMAGE_FAILED_ADOPTED_NAT_BYTES  220u
#define DOC_IMAGE_FAILED_ADOPTED_DEC_BYTES  221u

// Batch-100 failed-with-img_id image count (pinned predecessor).
#define DOC_IMAGE_FAILED_ID_COUNT 222u

// Batch-101 failed-with-img_id decoded-image count.
#define DOC_IMAGE_FAILED_ID_DEC_COUNT 223u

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

// Disjoint fixtures (probe-verified; raw/probe-batch101.c): page
// carries two <img> records, chrome one; neither carries a style
// or script. Every record stands unadopted (img_id/nat/dec 0)
// and unfailed at load. Titles page-fdecid / chrome-fdecid give
// fresh cores page 1370 / chrome 1272 (probe-batch101).
static const char kPageHtml[] =
    "<!doctype html><html><head><title>page-fdecid</title></head><body>"
    "<p id=pageone>hi</p><img src=page100.png><img src=page2-100.png>"
    "</body></html>";
static const char kChromeHtml[] =
    "<!doctype html><html><head><title>chrome-fdecid</title></head><body>"
    "<p id=chromex>z</p><img src=chrome100.png>"
    "</body></html>";

static const char kPageTitle[] = "page-fdecid";
static const char kChromeTitle[] = "chrome-fdecid";

// Probe-verified standing figures on these fixtures: fresh loads
// (no stamps) — page core 1370, chrome core 1272, page fused
// op 19 under page selection 2642 = 1370+1272, chrome 1272.
#define PAGE_CORE_FRESH    1370ULL
#define CHROME_CORE_FRESH  1272ULL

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

    // 1. Fresh-load pin: no record stamped — op 222 answers 0 in
    //    both documents (op 221/220/219/218/217/216/211/209 and
    //    failed words 0, image counts 2/1), op 19 fuses the two
    //    cores with no other term (page 2642 = 1370+1272, chrome
    //    1272 — probe-verified), op 208 pins the cores.
    {
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 0,
              "fresh loads: op 222 answers 0 in both documents (no failed record carries an img_id)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_PAGE, 0, 0, 0) == 0,
              "fresh loads: op 223 answers 0 in both documents (no failed record carries an img_id at decoded dims)");
        check(hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_LEDGER_ADOPTED, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED, DOC_PAGE, 1, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED, DOC_CHROME, 0, 0, 0) == 0,
              "fresh loads: records unfailed/unadopted (ops 209/211 and failed words 0)");
        check(hokka_doc_state_op(DOC_LEDGER_CORE, DOC_PAGE, 0, 0, 0) == PAGE_CORE_FRESH &&
              hokka_doc_state_op(DOC_LEDGER_CORE, DOC_CHROME, 0, 0, 0) == CHROME_CORE_FRESH &&
              hokka_doc_state_op(DOC_LEDGER_TOTAL, DOC_PAGE, 0, 0, 0) ==
                  PAGE_CORE_FRESH + CHROME_CORE_FRESH &&
              hokka_doc_state_op(DOC_LEDGER_TOTAL, DOC_CHROME, 0, 0, 0) == CHROME_CORE_FRESH,
              "fresh loads: op 19 fuses the probe cores exactly (2642/1272)");
    }

    // 2. Selection independence: each document's own title names
    //    only itself; op 222 answers identically from either
    //    selection (here both still stand at 0 — the discriminating
    //    cross-selection reads ride leg 6 on nonzero figures).
    {
        (void)hokka_doc_select(DOC_CHROME);
        check(slice_equals_str(DOC_TEXT_TITLE, DOC_CHROME, kChromeTitle) &&
              slice_equals_str(DOC_TEXT_TITLE, DOC_PAGE, kPageTitle) &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_COUNT, DOC_PAGE, 0, 0, 0) == 0,
              "op 222 identical from chrome selection (fresh figures)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_COUNT, DOC_CHROME, 0, 0, 0) == 0,
              "op 223 identical from chrome selection (fresh figures)");
        (void)hokka_doc_select(DOC_PAGE);
        check(slice_equals_str(DOC_TEXT_TITLE, DOC_PAGE, kPageTitle) &&
              slice_equals_str(DOC_TEXT_TITLE, DOC_CHROME, kChromeTitle) &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_COUNT, DOC_PAGE, 0, 0, 0) == 0,
              "op 222 identical from page selection (selection-independent)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_COUNT, DOC_CHROME, 0, 0, 0) == 0,
              "op 223 identical from page selection (selection-independent)");
    }

    // 3. Adopted-control binding: page idx 0 adopted not-failed
    //    nat 20x10 dec 5x8 (img 7): op 222 stays 0 while
    //    op 194 800 / op 209 1 / op 212 160 / op 213 1 (the
    //    failed-term control — an img_id-gated or ungated count
    //    fails here), chrome pinned at 0.
    {
        stamp_image(DOC_PAGE, 0, 0, 7, 20, 10, 5, 8);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_LEDGER_IMAGE, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_LEDGER_ADOPTED, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_CHROME, 0, 0, 0) == 0,
              "page idx 0 adopted not-failed: op 222 stays 0 (failed-term control), op 209 1");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_COUNT, DOC_CHROME, 0, 0, 0) == 0,
              "page idx 0 adopted not-failed: op 223 stays 0 (failed-term control), op 213 1");
    }

    // 4. Overlap binding: page idx 1 failed with nat 5x5 and
    //    dec 3x7 (img 9): op 222 page 1, op 221 84, op 220 100,
    //    op 219/218/217/216/211 -> 1, op 209 -> 2, op 214 100 /
    //    op 215 84, op 194 -> 900 AND op 212 -> 244 (pinned
    //    overlap). Idx 1 restamped failed with img_id 0 nat 9x1
    //    dec 2x3: op 222 falls to 0 WHILE op 211/216/217 stay
    //    pinned at 1, op 215 stays 24, op 214 falls to 36,
    //    op 194/212 fall with the record to 800/160, op 209/213 to
    //    1, op 218/219/220/221 fall to 0 with it (the `img_id`
    //    separation — probe-verified). Idx 1 restamped failed
    //    img 4 nat 0x5 dec 3x7: op 222 climbs to 1 (nat_w 0 drops
    //    the record from op 218/219/220/221/217 while op 222 stays
    //    pinned — the nat separation, NO nat term). Idx 1
    //    restamped nat 5x0: op 222 stays 1 (nat_h 0 likewise).
    //    Idx 1 restamped failed img 4 nat 5x5 dec 0x9: op 222
    //    stays 1 (dec_w 0 drops op 219/op 216 while this count
    //    stands — the dec separation, NO dec term) while op 220
    //    climbs to 100, op 221 stays 0, op 218 climbs to 1,
    //    op 216 falls to 0, op 215 to 0, op 213 to 1, op 194/209 to
    //    900/2, op 212 stays 160, op 217 climbs to 1. Idx 1
    //    restamped dec 3x0: op 222 stays 1 (dec_h 0 likewise).
    {
        stamp_image(DOC_PAGE, 1, 1, 9, 5, 5, 3, 7);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED, DOC_PAGE, 1, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84 &&
              hokka_doc_state_op(DOC_LEDGER_IMAGE, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_BYTES, DOC_PAGE, 0, 0, 0) == 244 &&
              hokka_doc_state_op(DOC_LEDGER_ADOPTED, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_CHROME, 0, 0, 0) == 0,
              "page idx 1 failed nat5x5 dec3x7 img9: op 222 page 1 (failed record carries an img_id)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_COUNT, DOC_CHROME, 0, 0, 0) == 0,
              "page idx 1 failed nat5x5 dec3x7 img9: op 223 page 1 (failed-with-img_id record stands decoded)");
        stamp_image(DOC_PAGE, 1, 1, 0, 9, 1, 2, 3);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_ID, DOC_PAGE, 1, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_NAT_W, DOC_PAGE, 1, 0, 0) == 9 &&
              hokka_doc_state_op(DOC_IMAGE_NAT_H, DOC_PAGE, 1, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_DEC_W, DOC_PAGE, 1, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_DEC_H, DOC_PAGE, 1, 0, 0) == 3 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 24 &&
              hokka_doc_state_op(DOC_LEDGER_IMAGE, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_LEDGER_ADOPTED, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_COUNT, DOC_PAGE, 0, 0, 0) == 1,
              "page idx 1 failed img0 nat9x1 dec2x3: op 222 falls to 0, ops 216/217 pinned 1 (img_id separation)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 0,
              "page idx 1 failed img0 nat9x1 dec2x3: op 223 stays 0, op 216 pinned 1 (img_id separation)");
        stamp_image(DOC_PAGE, 1, 1, 4, 0, 5, 3, 7);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84 &&
              hokka_doc_state_op(DOC_IMAGE_ID, DOC_PAGE, 1, 0, 0) == 4 &&
              hokka_doc_state_op(DOC_IMAGE_NAT_W, DOC_PAGE, 1, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_NAT_H, DOC_PAGE, 1, 0, 0) == 5 &&
              hokka_doc_state_op(DOC_IMAGE_DEC_W, DOC_PAGE, 1, 0, 0) == 3 &&
              hokka_doc_state_op(DOC_IMAGE_DEC_H, DOC_PAGE, 1, 0, 0) == 7 &&
              hokka_doc_state_op(DOC_LEDGER_IMAGE, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_LEDGER_ADOPTED, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_COUNT, DOC_PAGE, 0, 0, 0) == 1,
              "page idx 1 failed img4 nat0x5 dec3x7: op 222 climbs to 1, ops 217/218 pinned 0 (nat separation)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_PAGE, 0, 0, 0) == 1,
              "page idx 1 failed img4 nat0x5 dec3x7: op 223 climbs to 1, op 219 pinned 0 (nat separation, NO nat term)");
        stamp_image(DOC_PAGE, 1, 1, 4, 5, 0, 3, 7);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84 &&
              hokka_doc_state_op(DOC_IMAGE_NAT_W, DOC_PAGE, 1, 0, 0) == 5 &&
              hokka_doc_state_op(DOC_IMAGE_NAT_H, DOC_PAGE, 1, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_LEDGER_ADOPTED, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_COUNT, DOC_PAGE, 0, 0, 0) == 1,
              "page idx 1 failed nat5x0: op 222 stays 1 (nat_h 0 charges nothing either), op 211 pinned");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 0,
              "page idx 1 failed nat5x0: op 223 stays 1 (nat_h 0 likewise), op 219 pinned 0");
        stamp_image(DOC_PAGE, 1, 1, 4, 5, 5, 0, 9);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_DEC_W, DOC_PAGE, 1, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_DEC_H, DOC_PAGE, 1, 0, 0) == 9 &&
              hokka_doc_state_op(DOC_LEDGER_IMAGE, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_LEDGER_ADOPTED, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_CHROME, 0, 0, 0) == 0,
              "page idx 1 failed img4 nat5x5 dec0x9: op 222 stays 1, ops 216/219 pinned 0 (dec separation)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_COUNT, DOC_PAGE, 0, 0, 0) == 1,
              "page idx 1 failed img4 nat5x5 dec0x9: op 223 falls to 0, ops 218/222 pinned 1 (dec separation)");
        stamp_image(DOC_PAGE, 1, 1, 4, 5, 5, 3, 0);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_DEC_W, DOC_PAGE, 1, 0, 0) == 3 &&
              hokka_doc_state_op(DOC_IMAGE_DEC_H, DOC_PAGE, 1, 0, 0) == 0,
              "page idx 1 failed img4 nat5x5 dec3x0: op 222 stays 1 (dec_h 0 likewise), op 211 pinned");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_PAGE, 0, 0, 0) == 1,
              "page idx 1 failed img4 nat5x5 dec3x0: op 223 stays 0 (dec_h 0 likewise), op 222 pinned 1");
    }

    // 5. Restamp-failed mirror: page idx 0 restamped to failed
    //    (img 7 kept, nat 20x10 dec 5x8): op 222 climbs to 2,
    //    op 218 -> 2, op 219 pinned 1, op 217 -> 2, op 216 pinned 1,
    //    op 211 -> 2, op 214 900 / op 215 160, op 220 900 / op 221
    //    160, WHILE op 194/209/212/213 stay pinned at 900/2/160/1
    //    (the same records still pass the adopted gate — the
    //    overlap from the other side).
    {
        stamp_image(DOC_PAGE, 0, 1, 7, 20, 10, 5, 8);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_LEDGER_IMAGE, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_LEDGER_ADOPTED, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_CHROME, 0, 0, 0) == 0,
              "page idx 0 restamped failed: op 222 page 2, op 218 page 2 (both failed records carry img_ids)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_COUNT, DOC_CHROME, 0, 0, 0) == 0,
              "page idx 0 restamped failed: op 223 page 1 (idx 0 decoded, idx 1 at dec_h 0), op 219 pinned 1");
    }

    // 6. Chrome mirror + out-of-range refusal + pure-read
    //    control: chrome idx 0 stamped failed nat 4x4 dec 2x6
    //    (img 11): op 222 chrome 1, op 221 chrome 48, op 220 chrome
    //    64, op 219/218/217/216/211 chrome 1, op 209 chrome 1,
    //    op 214 chrome 64 / op 215 chrome 48, op 194 chrome 64 /
    //    op 212 chrome 48 / op 213 chrome 1 (overlap pinned), page
    //    pins exactly at op 222 2 / op 218 2. An out-of-range failed
    //    stamp (idx 99) moves nothing. From EITHER selection both
    //    documents answer their standing figures (page 2, chrome
    //    1); repeated reads (and a far-arg read) move no image/node
    //    count, no accounted byte (op 19 both selections + op 208
    //    both documents), and no out_buf byte (text op 50).
    {
        stamp_image(DOC_CHROME, 0, 1, 11, 4, 4, 2, 6);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_DEC_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_LEDGER_ADOPTED, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48 &&
              hokka_doc_state_op(DOC_LEDGER_IMAGE, DOC_CHROME, 0, 0, 0) == 64 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_BYTES, DOC_CHROME, 0, 0, 0) == 48 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 2,
              "chrome idx 0 failed nat4x4 dec2x6: op 222 chrome 1, page pinned 2");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1,
              "chrome idx 0 failed nat4x4 dec2x6: op 223 chrome 1, page pinned 1");
        stamp_image(DOC_PAGE, 99, 1, 3, 8, 8, 8, 8);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_CHROME, 0, 0, 0) == 1,
              "out-of-range failed stamp (idx 99) moves no failed-with-img_id count");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_CHROME, 0, 0, 0) == 1,
              "out-of-range failed stamp (idx 99) moves no failed-with-img_id decoded count");

        const uint64_t fused_page = hokka_doc_state_op(DOC_LEDGER_TOTAL, DOC_PAGE, 0, 0, 0);
        const uint64_t fused_chrome = hokka_doc_state_op(DOC_LEDGER_TOTAL, DOC_CHROME, 0, 0, 0);
        (void)hokka_doc_select(DOC_CHROME);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_PAGE, 4242u, 7u, 99ULL) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_COUNT, DOC_PAGE, 0, 0, 0) == 2,
              "nonzero op 222 identical from chrome selection (far args ignored)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_COUNT, DOC_PAGE, 4242u, 7u, 99ULL) == 1,
              "nonzero op 223 identical from chrome selection (far args ignored)");
        (void)hokka_doc_select(DOC_PAGE);
        const int64_t out_len = slice_len(DOC_TEXT_OUT_BUF, DOC_PAGE, 0);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) == page_nodes &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) == chrome_nodes &&
              hokka_doc_state_op(DOC_LEDGER_TOTAL, DOC_PAGE, 0, 0, 0) == fused_page &&
              hokka_doc_state_op(DOC_LEDGER_TOTAL, DOC_CHROME, 0, 0, 0) == fused_chrome &&
              slice_len(DOC_TEXT_OUT_BUF, DOC_PAGE, 0) == out_len,
              "pure reads: op 222/counts/bytes/out_buf unmoved (page selection)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              slice_len(DOC_TEXT_OUT_BUF, DOC_PAGE, 0) == out_len,
              "pure reads: op 223/counts/bytes/out_buf unmoved (page selection)");
    }

    // 7. Reset pin: the routed lifecycle reset closes the NAMED
    //    document only — op 222 falls to 0 there (image records
    //    cleared; node/image counts 0), op 211 falls with them,
    //    chrome pins exactly at 1 (op 222). A reload restamps only
    //    that document (fresh unadopted records: ops
    //    211/214/215/216/217/218/219/220/221/222 back to 0, chrome
    //    pinned).
    {
        check(hokka_doc_lifecycle_op(LIFE_RESET, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48,
              "page reset: op 222 falls to 0 with cleared records, chrome pinned 1");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_DEC_COUNT, DOC_CHROME, 0, 0, 0) == 1,
              "page reset: op 223 falls to 0 with cleared records, chrome pinned 1");
        (void)hokka_doc_select(DOC_PAGE);
        (void)legacy_load(kPageHtml, 800.0f);
        (void)hokka_doc_select(DOC_PAGE);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_COUNT, DOC_CHROME, 0, 0, 0) == 1,
              "page reload restamps its records (ops 211/214/215/216/217/218/219/220/221/222 0); chrome pinned 1");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE, 0, 0, 0) == 2,
              "page reload restamps its records (ops 211/214/215/216/217/218/219/220/221/222/223 0); chrome pinned 1");
    }

    // 8. Legacy pin + refusals: numeric ops 5/19/112/113/114/115/
    //    116/117/194/208/209/211/212/213/214/215/216/217/218/219/220/221
    //    and text op 0 stand untouched; on the final standing
    //    figures op 19 decomposes per selection (page:
    //    op208(page)+op208(chrome) — no tabs registered in this
    //    judge; chrome: op208(chrome)) and the selection-bound
    //    `hokka_ledger_total_bytes` keeps exactly those fused
    //    semantics under each selection; unknown doc_id answers
    //    0 for op 222, an unknown op (999) answers 0 from either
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

        const uint64_t page_failed_id_count = hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_PAGE, 0, 0, 0);
        const uint64_t chrome_failed_id_count = hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_CHROME, 0, 0, 0);
        const uint64_t page_failed_adopted_count = hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_COUNT, DOC_PAGE, 0, 0, 0);
        const uint64_t chrome_failed_adopted_count = hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_COUNT, DOC_CHROME, 0, 0, 0);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_UNKNOWN, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_COUNT, DOC_UNKNOWN, 0, 0, 0) == 0,
              "op 222 with unknown doc_id answers 0");
        const uint64_t page_failed_id_dec_count = hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_COUNT, DOC_PAGE, 0, 0, 0);
        const uint64_t chrome_failed_id_dec_count = hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_COUNT, DOC_CHROME, 0, 0, 0);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_COUNT, DOC_UNKNOWN, 0, 0, 0) == 0,
              "op 223 with unknown doc_id answers 0");
        check(hokka_doc_state_op(999, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(999, DOC_CHROME, 0, 0, 0) == 0,
              "unknown numeric op 999 answers 0 from either document");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_PAGE, 4242u, 7u, 99ULL) == page_failed_id_count &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_CHROME, 4242u, 7u, 99ULL) == chrome_failed_id_count &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_COUNT, DOC_PAGE, 4242u, 7u, 99ULL) == page_failed_adopted_count &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_COUNT, DOC_CHROME, 4242u, 7u, 99ULL) == chrome_failed_adopted_count &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_COUNT, DOC_PAGE, 4242u, 7u, 99ULL) == page_failed_id_dec_count &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_COUNT, DOC_CHROME, 4242u, 7u, 99ULL) == chrome_failed_id_dec_count,
              "arg1/arg2/arg_bytes ignored: far-out-of-range args still answer standing figures");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_PAGE, 0, 0, 0) == page_failed_id_count &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_CHROME, 0, 0, 0) == chrome_failed_id_count &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_COUNT, DOC_PAGE, 0, 0, 0) == page_failed_adopted_count &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_COUNT, DOC_CHROME, 0, 0, 0) == chrome_failed_adopted_count &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_COUNT, DOC_PAGE, 0, 0, 0) == page_failed_id_dec_count &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_COUNT, DOC_CHROME, 0, 0, 0) == chrome_failed_id_dec_count &&
              slice_len(999, DOC_PAGE, 0) == 0,
              "unknown-doc/op and ignored-arg reads mutate no figures or counts");
    }

    printf("RESULT %s\n", g_fail ? "FAIL" : "PASS");
    return g_fail ? 1 : 0;
}
