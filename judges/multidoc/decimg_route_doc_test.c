// ============================================================================
// judges/multidoc/decimg_route_doc_test.c — the per-document
//            DECODED-image bytes and decoded-image COUNT resolve
//            in the named document (batch 92)
// ============================================================================
//
// WHY
//   #206 stage 1: every earlier batch routed a named-document read of
//   some per-document state, but the decoded-image figures still
//   have no aggregate read on the batch-16 numeric multiplex.
//   Batch 87 routed the four ledger components (ops 191-194), among
//   them op 194 `adopted_image_bytes`: RGBA8 bytes at the NATURAL
//   dimensions (`nat_w*nat_h*4` over records passing the
//   img_id/nat_w/nat_h-nonzero gate) — the HOST-side decoded pixel
//   count the ledger charges. Batch 90 routed that gate's COUNT
//   (op 209) and batch 91 the failed COUNT (op 211), but neither
//   document's DECODED pixel count — `(dec_w*dec_h*4)` summed over
//   the same gate, the words ops 115/116 report per record — is
//   answered anywhere: a host that decodes at a different size
//   than natural (the layout copy in core/layout.goose sizes the
//   presentation box from `dec_w`/`dec_h` when stamped, else the
//   natural dims) cannot audit how many decoded pixels THIS
//   document's adopted records stand at without walking every
//   image index and re-deriving the gate — and, worse, cannot
//   distinguish "decoded at natural size" from "decoded smaller"
//   from op 194 alone, whose bytes answer identically for both.
//   Both figures are plain sums over the standing image records,
//   so they ride the batch-16 numeric document-state multiplex
//   as two new ops (no new export, no widening of any pinned op,
//   no signature change), keyed by nothing (arg1/arg2/arg_bytes
//   unused — the op-92/op-190 precedent):
//       numeric op 212 -> the decoded-image BYTES of the document
//                         `doc_id` names (sum of `dec_w*dec_h*4`
//                         over records passing the exact
//                         `adopted_image_bytes` gate op 194
//                         charges by: img_id/nat_w/nat_h nonzero;
//                         NO `failed` term, NO `dec_w`/`dec_h`
//                         term — pinned, mirrors op 209)
//       numeric op 213 -> the decoded-image COUNT of the document
//                         `doc_id` names (records passing that
//                         same gate whose decoded dims are BOTH
//                         nonzero — the count that separates
//                         "adopted, decoded pixels stand" from
//                         "adopted at zero decoded bytes", which
//                         op 212 alone cannot distinguish: a
//                         record restamped to dec_w 0 still
//                         counts under op 209 but not here)
//   Numeric ops 212/213 are the next free slots after numeric op
//   211 (tab GPU total + failed-image count, batch 91); numeric
//   ops 0-211 keep their exact semantics (pinned here for ops
//   0/5/19/112/113/114/115/116/117/194/208/209/211). The reads are
//   PURE (never a decode, restamp, format, or dirty stamp —
//   op 212 sums the standing `dec_w`/`dec_h` words exactly as
//   ops 115/116 report them, op 213 counts under the op-209 gate
//   plus the both-dec-dims terms). Op 194/reference contrast is
//   pinned throughout: every restamp below keeps nat != dec on
//   purpose, so any implementation charging nat dims (or summing
//   without the gate) fails loudly. Lifecycle (probe-verified,
//   docs/evidence/issue-206/raw/probe-batch92.c/.log):
//   `hokka_image_set_meta_decoded` (routed image op 4) stamps
//   fresh records at load (img_id/nat/dec all 0, failed 0), so
//   both ops answer 0 on a fresh load; a stamp/restamp moves
//   them in the stamped document only; a failed record stamped
//   with adopted-looking natural dims counts under ops 209/212/
//   213 (the gate has no `failed` term — the batch-91 pinned
//   overlap, extended here to the decoded figures); a zero
//   decoded width zeroes that record's op-212 term while it
//   still counts under op 213 only when BOTH decoded dims stand
//   (dec_h 9 alone does not count — pinned); `dom_reset` clears
//   `eng.images` outright, so a closed document answers 0/0 and
//   only an explicit reload restamps fresh records there.
//
// WHAT
//   Loads disjoint fixtures side by side (page: p + two <img> —
//   11 nodes, two unadopted records; chrome: p + one <img> — 10
//   nodes, one unadopted record; probe-verified in
//   raw/probe-batch92.c/.log), then requires, from EITHER
//   selection:
//   - fresh-load pin: no record stamped into yet, ops 212/213
//     answer 0 in BOTH documents (ops 115/116 words 0, op 194/209/
//     211 0, image counts op 5 == 2/1), and op 19 fuses the two
//     cores exactly as pinned (page core op 208 == 1363, chrome
//     == 1269, fused 2632/1269 — the batch-91 fixture figures);
//   - selection independence: each document's own title (text
//     op 0) names only itself; ops 212/213 read identically from
//     either selection;
//   - decoded-stamp binding: routed image op 4 stamps land in the
//     NAMED document only: page idx 0 adopted at nat==dec 10x40
//     (img 7) -> op 212 page 1600, op 213 page 1 (op 194 also
//     1600 here — the dec==nat control); restamped nat==dec
//     20x10 -> op 212 falls to 800, op 213 still 1; restamped
//     nat 20x10 with dec 5x8 -> op 212 falls to 160 WHILE op 194
//     stays 800 (the nat!=dec discriminator), op 209 still 1;
//     chrome pinned at 0/0 throughout;
//   - failed-overlap binding: page idx 1 failed with
//     adopted-looking nat dims 5x5 and dec 3x7 (img 9) ->
//     op 212 page 160+84 = 244, op 213 page 2 (the gate has no
//     `failed` term — pinned overlap with ops 209/211),
//     op 194 -> 900, op 211 -> 1 (op 117 pins the byte); idx 1
//     restamped to dec 0x9 -> op 212 falls to 160 (zero term),
//     op 213 falls to 1 (both-dec-dims term fails) WHILE op 209
//     stays 2 and op 194 stays 900 (pinned asymmetries);
//   - chrome mirror: chrome idx 0 stamped nat 4x4 dec 2x6
//     (img 11, not failed) -> op 212 chrome 48, op 213 chrome 1,
//     op 194 chrome 64 (nat-charged), page pins exactly. An
//     out-of-range stamp (idx 99) moves nothing in either
//     document;
//   - pure-read control: repeated op-212/op-213 reads (and a
//     far-arg read) move no image/node count, no accounted byte
//     (op 19/op 208 pinned), and no `out_buf` length (text
//     op 50, pinned) in either engine;
//   - reset pin: the routed lifecycle reset (LIFE_RESET) closes
//     the NAMED document only: ops 212/213 fall to 0 there (the
//     image records are cleared; node/image counts 0 distinguish
//     closed from live) while chrome pins exactly at 48/1; a
//     reload restamps only that document (fresh unadopted
//     records: ops 209/212/213 back to 0, chrome pinned).
//     Mirror image is not re-run for chrome closed (its records
//     ride the same lifecycle code — the asymmetric pair above
//     already pins both directions of every writer);
//   - legacy pin: numeric ops 5/19/112/113/114/115/116/117/194/
//     208/209/211 and text op 0 stand untouched; op 19 decomposes
//     on the final standing figures (page selection: op19 =
//     op208(page) + op208(chrome), no tabs registered in this
//     judge; chrome selection: op19 = op208(chrome)) and the
//     selection-bound `hokka_ledger_total_bytes` keeps exactly
//     those fused semantics under each selection (pinned);
//     unknown doc_id / unknown op (999) answer 0 and mutate
//     nothing; arg1/arg2/arg_bytes are IGNORED (far-out-of-range
//     args still answer the standing figures); no `__hk_*` prim
//     exposes `hokka_doc_state_op` (grep-verified in
//     host/js_prims.c, #19).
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

// Batch-16/55/87/90/91 pinned reads re-pinned here (legacy pin
// leg): 0 nodes, 5 images, 19 ledger total (fused), 112 img_id,
// 113/114 nat dims, 115/116 decoded dims, 117 failed word,
// 194 adopted (natural) image bytes, 208 gated core total,
// 209 adopted-image count, 211 failed-image count.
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

// Batch-92 decoded-image bytes + decoded-image count.
#define DOC_IMAGE_DECODED_BYTES 212u
#define DOC_IMAGE_DECODED_COUNT 213u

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

// Disjoint fixtures (probe-verified; raw/probe-batch92.c): page
// carries two <img> records, chrome one; neither carries a style
// or script. Every record stands unadopted (img_id/nat/dec 0)
// and unfailed at load. Titles match the batch-91 judge, so the
// fresh cores stand at page 1363 / chrome 1269 (batch-91 pin).
static const char kPageHtml[] =
    "<!doctype html><html><head><title>page-tabgpu</title></head><body>"
    "<p id=pageone>hi</p><img src=page.png><img src=page2.png>"
    "</body></html>";
static const char kChromeHtml[] =
    "<!doctype html><html><head><title>chrome-tabgpu</title></head><body>"
    "<p id=chromex>z</p><img src=chrome.png>"
    "</body></html>";

static const char kPageTitle[] = "page-tabgpu";
static const char kChromeTitle[] = "chrome-tabgpu";

// Probe-verified standing figures on these fixtures: fresh loads
// (no stamps) — page core 1363, chrome core 1269, page fused
// op 19 under page selection 2632 = 1363+1269, chrome 1269
// (batch-91 pins, probe-batch92 re-verified).
#define PAGE_CORE_FRESH    1363ULL
#define CHROME_CORE_FRESH  1269ULL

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

    // 1. Fresh-load pin: no record stamped — ops 212/213 answer 0
    //    in both documents (ops 115/116 words 0, op 194/209/211 0,
    //    image counts 2/1), op 19 fuses the two cores with no
    //    other term (page 2632 = 1363+1269, chrome 1269 —
    //    probe-verified), op 208 pins the cores.
    {
        check(hokka_doc_state_op(DOC_IMAGE_DECODED_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_COUNT, DOC_CHROME, 0, 0, 0) == 0,
              "fresh loads: ops 212/213 answer 0 in both documents (no decoded record)");
        check(hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_LEDGER_IMAGE, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_LEDGER_ADOPTED, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_DEC_W, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_DEC_H, DOC_PAGE, 1, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_DEC_W, DOC_CHROME, 0, 0, 0) == 0,
              "fresh loads: records unadopted/unfailed (op 194/209/211 and dec words 0)");
        check(hokka_doc_state_op(DOC_LEDGER_CORE, DOC_PAGE, 0, 0, 0) == PAGE_CORE_FRESH &&
              hokka_doc_state_op(DOC_LEDGER_CORE, DOC_CHROME, 0, 0, 0) == CHROME_CORE_FRESH &&
              hokka_doc_state_op(DOC_LEDGER_TOTAL, DOC_PAGE, 0, 0, 0) ==
                  PAGE_CORE_FRESH + CHROME_CORE_FRESH &&
              hokka_doc_state_op(DOC_LEDGER_TOTAL, DOC_CHROME, 0, 0, 0) == CHROME_CORE_FRESH,
              "fresh loads: op 19 fuses the batch-91 cores exactly (2632/1269)");
    }

    // 2. Selection independence: each document's own title names
    //    only itself; ops 212/213 answer identically from either
    //    selection (here both still stand at 0 — the discriminating
    //    cross-selection reads ride leg 6 on nonzero figures).
    {
        (void)hokka_doc_select(DOC_CHROME);
        check(slice_equals_str(DOC_TEXT_TITLE, DOC_CHROME, kChromeTitle) &&
              slice_equals_str(DOC_TEXT_TITLE, DOC_PAGE, kPageTitle) &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_COUNT, DOC_CHROME, 0, 0, 0) == 0,
              "ops 212/213 identical from chrome selection (fresh figures)");
        (void)hokka_doc_select(DOC_PAGE);
        check(slice_equals_str(DOC_TEXT_TITLE, DOC_PAGE, kPageTitle) &&
              slice_equals_str(DOC_TEXT_TITLE, DOC_CHROME, kChromeTitle) &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_COUNT, DOC_CHROME, 0, 0, 0) == 0,
              "ops 212/213 identical from page selection (selection-independent)");
    }

    // 3. Decoded-stamp binding: routed image op 4 stamps land in
    //    the NAMED document only. Page idx 0 adopted at nat==dec
    //    10x40 (img 7): op 212 page 1600, op 213 page 1 (op 194
    //    also 1600 — dec==nat control). Restamped nat==dec 20x10:
    //    op 212 falls to 800, op 213 still 1. Restamped nat 20x10
    //    with dec 5x8: op 212 falls to 160 WHILE op 194 stays 800
    //    (the nat!=dec discriminator — an op 212 charging nat
    //    dims fails here), op 209 still 1, chrome pinned at 0/0.
    {
        stamp_image(DOC_PAGE, 0, 0, 7, 10, 40, 10, 40);
        check(hokka_doc_state_op(DOC_IMAGE_DECODED_BYTES, DOC_PAGE, 0, 0, 0) == 1600 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_LEDGER_IMAGE, DOC_PAGE, 0, 0, 0) == 1600 &&
              hokka_doc_state_op(DOC_LEDGER_ADOPTED, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_ID, DOC_PAGE, 0, 0, 0) == 7 &&
              hokka_doc_state_op(DOC_IMAGE_DEC_W, DOC_PAGE, 0, 0, 0) == 10 &&
              hokka_doc_state_op(DOC_IMAGE_DEC_H, DOC_PAGE, 0, 0, 0) == 40 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_COUNT, DOC_CHROME, 0, 0, 0) == 0,
              "page idx 0 adopted nat==dec 10x40: op 212 page 1600, op 213 1, chrome pinned 0");
        stamp_image(DOC_PAGE, 0, 0, 7, 20, 10, 20, 10);
        check(hokka_doc_state_op(DOC_IMAGE_DECODED_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_LEDGER_IMAGE, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_DEC_W, DOC_PAGE, 0, 0, 0) == 20 &&
              hokka_doc_state_op(DOC_IMAGE_DEC_H, DOC_PAGE, 0, 0, 0) == 10 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "page idx 0 restamped nat==dec 20x10: op 212 page 800, op 213 still 1");
        stamp_image(DOC_PAGE, 0, 0, 7, 20, 10, 5, 8);
        check(hokka_doc_state_op(DOC_IMAGE_DECODED_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_LEDGER_IMAGE, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_LEDGER_ADOPTED, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_NAT_W, DOC_PAGE, 0, 0, 0) == 20 &&
              hokka_doc_state_op(DOC_IMAGE_NAT_H, DOC_PAGE, 0, 0, 0) == 10 &&
              hokka_doc_state_op(DOC_IMAGE_DEC_W, DOC_PAGE, 0, 0, 0) == 5 &&
              hokka_doc_state_op(DOC_IMAGE_DEC_H, DOC_PAGE, 0, 0, 0) == 8 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_COUNT, DOC_CHROME, 0, 0, 0) == 0,
              "page idx 0 restamped nat 20x10 dec 5x8: op 212 page 160 while op 194 stays 800");
    }

    // 4. Failed-overlap binding: page idx 1 failed with
    //    adopted-looking nat 5x5 and dec 3x7 (img 9): op 212 page
    //    160+84 = 244, op 213 page 2 (no failed term in the gate
    //    — pinned overlap with ops 209/211), op 194 -> 900,
    //    op 211 -> 1. Idx 1 restamped dec 0x9: op 212 falls to
    //    160 (zero term), op 213 falls to 1 (both-dec-dims term)
    //    WHILE op 209 stays 2 and op 194 stays 900 (pinned
    //    asymmetries). Chrome pinned at 0/0 throughout.
    {
        stamp_image(DOC_PAGE, 1, 1, 9, 5, 5, 3, 7);
        check(hokka_doc_state_op(DOC_IMAGE_DECODED_BYTES, DOC_PAGE, 0, 0, 0) == 244 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_LEDGER_IMAGE, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_LEDGER_ADOPTED, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED, DOC_PAGE, 1, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_COUNT, DOC_CHROME, 0, 0, 0) == 0,
              "page idx 1 failed nat5x5 dec3x7: op 212 page 244, op 213 2 (pinned overlap)");
        stamp_image(DOC_PAGE, 1, 1, 9, 5, 5, 0, 9);
        check(hokka_doc_state_op(DOC_IMAGE_DECODED_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_LEDGER_IMAGE, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_LEDGER_ADOPTED, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_DEC_W, DOC_PAGE, 1, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_DEC_H, DOC_PAGE, 1, 0, 0) == 9 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "page idx 1 restamped dec 0x9: op 212 page 160, op 213 1, op 209/194 pinned 2/900");
    }

    // 5. Chrome mirror + out-of-range refusal: chrome idx 0
    //    stamped nat 4x4 dec 2x6 (img 11, not failed): op 212
    //    chrome 48, op 213 chrome 1, op 194 chrome 64
    //    (nat-charged), page pinned exactly. An out-of-range
    //    stamp (idx 99) moves nothing in either document.
    {
        stamp_image(DOC_CHROME, 0, 0, 11, 4, 4, 2, 6);
        check(hokka_doc_state_op(DOC_IMAGE_DECODED_BYTES, DOC_CHROME, 0, 0, 0) == 48 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_LEDGER_IMAGE, DOC_CHROME, 0, 0, 0) == 64 &&
              hokka_doc_state_op(DOC_LEDGER_ADOPTED, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_COUNT, DOC_PAGE, 0, 0, 0) == 1,
              "chrome idx 0 nat4x4 dec2x6: op 212 chrome 48, op 213 1, page pinned 160/1");
        stamp_image(DOC_PAGE, 99, 0, 3, 8, 8, 8, 8);
        check(hokka_doc_state_op(DOC_IMAGE_DECODED_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_BYTES, DOC_CHROME, 0, 0, 0) == 48 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_CHROME, 0, 0, 0) == 1,
              "out-of-range stamp (idx 99) moves no decoded figure in either document");
    }

    // 6. Cross-selection reads on nonzero figures + pure-read
    //    control: from EITHER selection both documents answer
    //    their standing decoded figures (page 160/1, chrome
    //    48/1); repeated reads (and a far-arg read) move no
    //    image/node count, no accounted byte (op 19 both
    //    selections + op 208 both documents), and no out_buf
    //    byte (text op 50).
    {
        const uint64_t fused_page = hokka_doc_state_op(DOC_LEDGER_TOTAL, DOC_PAGE, 0, 0, 0);
        const uint64_t fused_chrome = hokka_doc_state_op(DOC_LEDGER_TOTAL, DOC_CHROME, 0, 0, 0);
        (void)hokka_doc_select(DOC_CHROME);
        check(hokka_doc_state_op(DOC_IMAGE_DECODED_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_BYTES, DOC_CHROME, 0, 0, 0) == 48 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_BYTES, DOC_PAGE, 4242u, 7u, 99ULL) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_COUNT, DOC_PAGE, 4242u, 7u, 99ULL) == 1,
              "nonzero decoded figures identical from chrome selection (far args ignored)");
        (void)hokka_doc_select(DOC_PAGE);
        const int64_t out_len = slice_len(DOC_TEXT_OUT_BUF, DOC_PAGE, 0);
        check(hokka_doc_state_op(DOC_IMAGE_DECODED_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_BYTES, DOC_CHROME, 0, 0, 0) == 48 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) == page_nodes &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) == chrome_nodes &&
              hokka_doc_state_op(DOC_LEDGER_TOTAL, DOC_PAGE, 0, 0, 0) == fused_page &&
              hokka_doc_state_op(DOC_LEDGER_TOTAL, DOC_CHROME, 0, 0, 0) == fused_chrome &&
              slice_len(DOC_TEXT_OUT_BUF, DOC_PAGE, 0) == out_len,
              "pure reads: decoded figures/counts/bytes/out_buf unmoved (page selection)");
    }

    // 7. Reset pin: the routed lifecycle reset closes the NAMED
    //    document only — ops 212/213 fall to 0 there (image
    //    records cleared; node/image counts 0), op 194/209/211
    //    fall with them, chrome pins exactly at 48/1. A reload
    //    restamps only that document (fresh unadopted records:
    //    ops 209/212/213 back to 0, chrome pinned).
    {
        check(hokka_doc_lifecycle_op(LIFE_RESET, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_LEDGER_IMAGE, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_LEDGER_ADOPTED, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_BYTES, DOC_CHROME, 0, 0, 0) == 48 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_COUNT, DOC_CHROME, 0, 0, 0) == 1,
              "page reset: ops 212/213 fall to 0 with cleared records, chrome pinned 48/1");
        (void)hokka_doc_select(DOC_PAGE);
        (void)legacy_load(kPageHtml, 800.0f);
        (void)hokka_doc_select(DOC_PAGE);
        check(hokka_doc_state_op(DOC_IMAGE_DECODED_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_LEDGER_ADOPTED, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_BYTES, DOC_CHROME, 0, 0, 0) == 48 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_COUNT, DOC_CHROME, 0, 0, 0) == 1,
              "page reload restamps its records (ops 212/213/209 0); chrome pinned 48/1");
    }

    // 8. Legacy pin + refusals: numeric ops 5/19/112/113/114/115/
    //    116/117/194/208/209/211 and text op 0 stand untouched;
    //    on the final standing figures op 19 decomposes per
    //    selection (page: op208(page)+op208(chrome) — no tabs
    //    registered in this judge; chrome: op208(chrome)) and
    //    the selection-bound `hokka_ledger_total_bytes` keeps
    //    exactly those fused semantics under each selection;
    //    unknown doc_id answers 0 for ops 212/213, an unknown op
    //    (999) answers 0 from either document, arg1/arg2/
    //    arg_bytes are IGNORED (far-out-of-range args still
    //    answer the standing figures); none of the refusals
    //    mutates anything.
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

        const uint64_t page_decoded_bytes = hokka_doc_state_op(DOC_IMAGE_DECODED_BYTES, DOC_PAGE, 0, 0, 0);
        const uint64_t chrome_decoded_bytes = hokka_doc_state_op(DOC_IMAGE_DECODED_BYTES, DOC_CHROME, 0, 0, 0);
        const uint64_t page_decoded_count = hokka_doc_state_op(DOC_IMAGE_DECODED_COUNT, DOC_PAGE, 0, 0, 0);
        const uint64_t chrome_decoded_count = hokka_doc_state_op(DOC_IMAGE_DECODED_COUNT, DOC_CHROME, 0, 0, 0);
        check(hokka_doc_state_op(DOC_IMAGE_DECODED_BYTES, DOC_UNKNOWN, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_COUNT, DOC_UNKNOWN, 0, 0, 0) == 0,
              "ops 212/213 with unknown doc_id answer 0");
        check(hokka_doc_state_op(999, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(999, DOC_CHROME, 0, 0, 0) == 0,
              "unknown numeric op 999 answers 0 from either document");
        check(hokka_doc_state_op(DOC_IMAGE_DECODED_BYTES, DOC_PAGE, 4242u, 7u, 99ULL) == page_decoded_bytes &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_BYTES, DOC_CHROME, 4242u, 7u, 99ULL) == chrome_decoded_bytes &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_COUNT, DOC_PAGE, 4242u, 7u, 99ULL) == page_decoded_count &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_COUNT, DOC_CHROME, 4242u, 7u, 99ULL) == chrome_decoded_count,
              "arg1/arg2/arg_bytes ignored: far-out-of-range args still answer standing figures");
        check(hokka_doc_state_op(DOC_IMAGE_DECODED_BYTES, DOC_PAGE, 0, 0, 0) == page_decoded_bytes &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_BYTES, DOC_CHROME, 0, 0, 0) == chrome_decoded_bytes &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_COUNT, DOC_PAGE, 0, 0, 0) == page_decoded_count &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_COUNT, DOC_CHROME, 0, 0, 0) == chrome_decoded_count &&
              slice_len(999, DOC_PAGE, 0) == 0,
              "unknown-doc/op and ignored-arg reads mutate no figures or counts");
    }

    printf("RESULT %s\n", g_fail ? "FAIL" : "PASS");
    return g_fail ? 1 : 0;
}
