// ============================================================================
// judges/multidoc/tabgpu_route_doc_test.c — the per-document tab
//            GPU-byte TOTAL and failed-image COUNT resolve in the
//            named document (batch 91)
// ============================================================================
//
// WHY
//   #206 stage 1: every earlier batch routed a named-document read of
//   some per-document state, but the ledger's tab GPU-byte figure
//   and the image records' failed count still have no aggregate
//   read on the batch-16 numeric multiplex. Batch 16 routed only
//   the FUSED ledger total (op 19, `ledger_total_bytes` in
//   core/lifecycle.goose: the SELECTED engine's core bytes PLUS
//   the chrome document's core bytes PLUS the SELECTED engine's
//   tab `gpu_bytes` sum — under page selection the tab figure is
//   page's tabs, under chrome selection chrome's tabs, so a host
//   composing page+chrome under one selection can learn either
//   document's core only by subtracting a figure it cannot read)
//   and the id-keyed per-tab probes (op 13 `tab_get_gpu_bytes`,
//   ops 185-189's batch-69 record words), while the only aggregate
//   serialisation is the selection-bound ledger JSON (`ledger_to_json`,
//   text op 10 — which restamps the SELECTED document's `out_buf`).
//   A host auditing "how many GPU bytes does THIS document's tab
//   ledger hold" must therefore either switch selection (clobbering
//   the selected document's pending slices) or re-derive the sum
//   tab by tab — guessing past-the-end fallbacks (an unknown tab
//   id answers the same 0 as a Frozen tab whose bytes were zeroed).
//   The failed-image figure has the mirror gap: batch 90 routed
//   the adopted-image COUNT (op 209, the `adopted_image_bytes`
//   gate) and batch 55 the per-record `failed` word (op 117), but
//   no op answers how many records in the named document carry a
//   decode failure — the count a host needs to audit its decode
//   router's failure stamps against the routed records without
//   walking every image index (and without a per-index range
//   check against op 5). Both figures are plain sums over standing
//   arrays, so they ride the batch-16 numeric document-state
//   multiplex as two new ops (no new export, no widening of any
//   pinned op, no signature change), keyed by nothing
//   (arg1/arg2/arg_bytes unused — the op-92/op-190 precedent):
//       numeric op 210 -> the tab GPU-byte TOTAL of the document
//                         `doc_id` names (the sum of
//                         `tabs[i].gpu_bytes` over that engine's
//                         tab ledger — the exact sum op 19 folds
//                         in for the selected engine)
//       numeric op 211 -> the failed-image COUNT of the document
//                         `doc_id` names (records with
//                         `failed != 0` — the exact word op 117
//                         reports per record; NO other gate term:
//                         a failed record stamped with
//                         adopted-looking dimensions still counts
//                         here AND under op 209, whose gate has no
//                         `failed` term — pinned, not repaired)
//   Numeric ops 210/211 are the next free slots after numeric op
//   209 (ledger core total + adopted-image count, batch 90);
//   numeric ops 0-209 keep their exact semantics (pinned here for
//   ops 0/5/13/19/44/117/189/194/209 and the selection-bound
//   `hokka_ledger_total_bytes` export). The reads are PURE (never
//   a register, transition, restamp, format, or dirty stamp —
//   op 210 sums the standing `gpu_bytes` words exactly as op 19
//   does, op 211 counts the standing `failed` bytes exactly as
//   op 117 does). Op 19 then decomposes for EITHER selection:
//   under page selection op19 = op208(page) + op208(chrome) +
//   op210(page); under chrome selection op19 = op208(chrome) +
//   op210(chrome) (pinned). Lifecycle (probe-verified,
//   core/lifecycle.goose `tab_register`/`tab_transition` +
//   core/dom.goose `dom_reset`): `tab_register` (op 10) pushes one
//   record carrying the registered gpu_bytes, so the page total
//   stands at 0 on a fresh load (1000 then 2000 registered, a
//   restamp to 1500 moves the total to 3500); `tab_transition`
//   (op 11) zeroes a Frozen/OnDisk/Discarded tab's gpu_bytes, so
//   freezing page tab 1 drops the page total 3500 -> 2000
//   (root cause lifecycle.goose: pixels are disposable [M:I9]);
//   `dom_reset` never touches `tabs` (host lifecycle state
//   outlives documents — the batch-47 idiom), so a closed document
//   keeps answering its last tab total (op 44 distinguishes a
//   closed document's tabs from no tabs at all) while its failed
//   count falls to 0 with the cleared image records. Only an
//   explicit reload re-stamps image records in that document.
//
// WHAT
//   Loads disjoint fixtures side by side (page: p + two <img> —
//   11 nodes, two unadopted records; chrome: p + one <img> — 10
//   nodes, one unadopted record; probe-verified in
//   raw/probe-batch91.c/.log), then requires, from EITHER
//   selection:
//   - fresh-load pin: on loads no tab is registered and no image
//     stamped into yet, op 210 answers 0 in BOTH documents (tab
//     count op 44 == 0), op 211 answers 0 in both (every record's
//     op-117 word 0, image counts op 5 == 2/1), and op 19 fuses
//     exactly as pinned (probe-verified: page core 1363 +
//     chrome core 1269 on this judge's fixtures — the probe's
//     one-byte-longer titles stood at 1364/1270; the judge pins
//     the cores via op 208 as well as the fused figures, so
//     fixture drift cannot silently pass);
//   - selection independence: each document's own title (text
//     op 0) names only itself; ops 210/211 read identically from
//     either selection;
//   - registration binding: the routed writes `tab_register`
//     (op 10, arg_bytes = gpu bytes) and `tab_set_gpu_bytes`
//     (op 15) land in the NAMED document only: page tab 1 (1000)
//     then tab 2 (2000), a restamp of tab 1 to 1500 moves op 210
//     page 0 -> 1000 -> 3000 -> 3500 (op 13/op 189 pin the
//     records), chrome pinned at 0; mirror image for chrome
//     (one 500-byte tab: op 210 chrome 0 -> 500, page pinned);
//   - transition binding: `tab_transition` (op 11) to Frozen
//     (state 2) ZEROES the transitioned tab's gpu_bytes in the
//     named document only: page tab 1 frozen moves op 210 page
//     3500 -> 2000 and op 19 page down by exactly 1500 (probe:
//     7834 -> 6334 — the adopted-bytes +1700 rides along, pinned
//     there), chrome pinned; an out-of-range restamp
//     (`tab_set_gpu_bytes` on tab 99) answers 0 and moves nothing;
//   - failed-stamp binding: the routed `hokka_image_op` op 4
//     SET_META_DECODED_FULL_DIMS stamps land in the NAMED document
//     only: page idx 1 zero-stamped failed -> op 211 page 0 -> 1
//     (op 117 pins the byte; adopted count op 209 stays 0 for it —
//     img_id 0 fails the batch-90 gate); page idx 0 adopted
//     (img 7, 10x40, not failed) -> op 211 still 1, op 209 0 -> 1,
//     op 194 -> 1600; page idx 1 re-stamped failed WITH
//     adopted-looking dimensions (img 9, 5x5) -> op 211 still 1
//     AND op 209 1 -> 2 (the batch-90 gate has no failed term —
//     pinned overlap, not repaired), op 194 -> 1700; mirror image
//     for chrome (its idx 0 zero-stamped failed: op 211 chrome
//     0 -> 1, op 209 chrome still 0). An out-of-range failed stamp
//     (idx 99) moves nothing in either document;
//   - pure-read control: repeated op-210/op-211 reads (and a
//     far-arg read) move no tab count, image count, node count,
//     accounted byte (op 19/op 208 pinned), or `out_buf` length
//     (text op 50, pinned) in either engine;
//   - reset pin: the routed lifecycle reset (LIFE_RESET) closes
//     the NAMED document only: op 211 falls to 0 there (the image
//     records are cleared; node/image counts 0 distinguish closed
//     from live) while op 210 KEEPS its last total 2000 (tabs
//     outlive documents — the batch-47 idiom; op 44 still 2) and
//     op 19 still charges it, the other document pinning exactly;
//     registering a further tab after the reset continues dense
//     minting in that document only (its total moves by the new
//     record's bytes), and a reload restamps only that document
//     (image records return unadopted/unfailed: op 209/op 211
//     back to 0, tabs standing). Mirror image is not re-run for
//     chrome closed (its tab total 500 + failed 1 ride the same
//     lifecycle code — the asymmetric pair above already pins
//     both directions of every writer);
//   - legacy pin: numeric ops 0/5/13/19/44/117/189/194/209 and
//     text op 0 stand untouched; op 19 decomposes per selection
//     on the final standing figures (page selection: op19 =
//     op208(page) + op208(chrome) + op210(page); chrome
//     selection: op19 = op208(chrome) + op210(chrome)) and the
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
// MONOGRAPH   [M:I10] [M:I9] [M:I1] [M:Y8] [M:HOKKA_LEDGER]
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

// Batch-16/47/55/69/87/90 pinned reads re-pinned here (legacy pin
// leg): 0 nodes, 5 images, 13 per-tab gpu bytes (id-keyed),
// 19 ledger total (fused), 44 tab count, 117 per-record failed
// word, 189 per-record gpu_bytes, 194 adopted image bytes,
// 208 gated core total, 209 adopted-image count.
#define DOC_NODE_COUNT     0u
#define DOC_IMAGE_COUNT    5u
#define DOC_TAB_GPU        13u
#define DOC_LEDGER_TOTAL   19u
#define DOC_TAB_COUNT      44u
#define DOC_IMAGE_FAILED   117u
#define DOC_TAB_REC_GPU    189u
#define DOC_LEDGER_IMAGE   194u
#define DOC_LEDGER_CORE    208u
#define DOC_LEDGER_ADOPTED 209u

// Batch-91 tab GPU total + failed-image count.
#define DOC_TAB_GPU_TOTAL  210u
#define DOC_IMAGE_FAILED_N 211u

// Batch-16 tab writes used as fixture setup (routed): 10 register
// (arg_bytes = gpu bytes), 11 transition (arg1 = tab id,
// arg2 = state), 15 set-gpu-bytes (arg1 = tab id, arg_bytes).
#define DOC_TAB_REGISTER   10u
#define DOC_TAB_TRANSITION 11u
#define DOC_TAB_SET_GPU    15u
#define TAB_FROZEN_STATE   2u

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

// Disjoint fixtures (probe-verified; raw/probe-batch91.c): page
// carries two <img> records, chrome one; neither carries a style
// or script. Every record stands unadopted (img_id 0) and
// unfailed (failed 0) at load.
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
// (no tabs, no stamps) — page core 1363, chrome core 1269 (the
// probe's `page-gpufail`/`chrome-gpufail` titles are each one
// byte longer at 1364/1270; this judge's shorter titles stand
// one byte lower each — verified by direct reads of ops
// 208/19/191-194 on both fixtures); page fused op 19 under page
// selection 2632 = 1363+1269, chrome 1269.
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

    // 1. Fresh-load pin: no tab registered, no image stamped —
    //    op 210 answers 0 in both documents (tab count 0), op 211
    //    answers 0 in both (every op-117 word 0; image counts
    //    2/1), op 19 fuses the two cores with no tab term
    //    (page 2632 = 1363+1269, chrome 1269 — probe-verified),
    //    op 208 pins the cores the decomposition rides on.
    {
        check(hokka_doc_state_op(DOC_TAB_GPU_TOTAL, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_TAB_GPU_TOTAL, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_TAB_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_TAB_COUNT, DOC_CHROME, 0, 0, 0) == 0,
              "fresh loads: op 210 answers 0 in both documents (no tab registered)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED, DOC_PAGE, 1, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED, DOC_CHROME, 0, 0, 0) == 0,
              "fresh loads: op 211 answers 0 in both documents (no failed record)");
        check(hokka_doc_state_op(DOC_LEDGER_CORE, DOC_PAGE, 0, 0, 0) == PAGE_CORE_FRESH &&
              hokka_doc_state_op(DOC_LEDGER_CORE, DOC_CHROME, 0, 0, 0) == CHROME_CORE_FRESH &&
              hokka_doc_state_op(DOC_LEDGER_TOTAL, DOC_PAGE, 0, 0, 0) ==
                  PAGE_CORE_FRESH + CHROME_CORE_FRESH &&
              hokka_doc_state_op(DOC_LEDGER_TOTAL, DOC_CHROME, 0, 0, 0) == CHROME_CORE_FRESH,
              "fresh loads: op 19 fuses the batch-90 cores with no tab term (2632/1269)");
    }

    // 2. Selection independence: each document's own title names
    //    only itself; ops 210/211 answer identically from either
    //    selection (here both still stand at 0 — the discriminating
    //    cross-selection reads ride leg 6 on nonzero figures).
    {
        (void)hokka_doc_select(DOC_CHROME);
        check(slice_equals_str(DOC_TEXT_TITLE, DOC_CHROME, kChromeTitle) &&
              slice_equals_str(DOC_TEXT_TITLE, DOC_PAGE, kPageTitle) &&
              hokka_doc_state_op(DOC_TAB_GPU_TOTAL, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_TAB_GPU_TOTAL, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_CHROME, 0, 0, 0) == 0,
              "ops 210/211 identical from chrome selection (fresh figures)");
        (void)hokka_doc_select(DOC_PAGE);
        check(slice_equals_str(DOC_TEXT_TITLE, DOC_PAGE, kPageTitle) &&
              slice_equals_str(DOC_TEXT_TITLE, DOC_CHROME, kChromeTitle) &&
              hokka_doc_state_op(DOC_TAB_GPU_TOTAL, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_TAB_GPU_TOTAL, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_CHROME, 0, 0, 0) == 0,
              "ops 210/211 identical from page selection (selection-independent)");
    }

    // 3. Registration binding: routed tab writes land in the NAMED
    //    document only. Page: register tab 1 (1000) -> tab 2 (2000)
    //    -> restamp tab 1 to 1500 (op 15): op 210 page climbs
    //    1000 -> 3000 -> 3500 (op 13 id-keyed + op 189 record pins
    //    agree), chrome pinned at 0. Mirror for chrome: one
    //    500-byte tab -> op 210 chrome 500, page pinned.
    {
        check(hokka_doc_state_op(DOC_TAB_REGISTER, DOC_PAGE, 0, 0, 1000) == 1 &&
              hokka_doc_state_op(DOC_TAB_GPU_TOTAL, DOC_PAGE, 0, 0, 0) == 1000 &&
              hokka_doc_state_op(DOC_TAB_GPU_TOTAL, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_TAB_COUNT, DOC_PAGE, 0, 0, 0) == 1,
              "page tab 1 registered (1000): op 210 page 1000, chrome pinned 0");
        check(hokka_doc_state_op(DOC_TAB_REGISTER, DOC_PAGE, 0, 0, 2000) == 2 &&
              hokka_doc_state_op(DOC_TAB_GPU_TOTAL, DOC_PAGE, 0, 0, 0) == 3000 &&
              hokka_doc_state_op(DOC_TAB_GPU, DOC_PAGE, 1, 0, 0) == 1000 &&
              hokka_doc_state_op(DOC_TAB_GPU, DOC_PAGE, 2, 0, 0) == 2000 &&
              hokka_doc_state_op(DOC_TAB_REC_GPU, DOC_PAGE, 0, 0, 0) == 1000 &&
              hokka_doc_state_op(DOC_TAB_REC_GPU, DOC_PAGE, 1, 0, 0) == 2000,
              "page tab 2 registered (2000): op 210 page 3000, records pin both words");
        check(hokka_doc_state_op(DOC_TAB_SET_GPU, DOC_PAGE, 1, 0, 1500) == 1 &&
              hokka_doc_state_op(DOC_TAB_GPU_TOTAL, DOC_PAGE, 0, 0, 0) == 3500 &&
              hokka_doc_state_op(DOC_TAB_GPU, DOC_PAGE, 1, 0, 0) == 1500 &&
              hokka_doc_state_op(DOC_TAB_GPU_TOTAL, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_TAB_COUNT, DOC_CHROME, 0, 0, 0) == 0,
              "page tab 1 restamped to 1500: op 210 page 3500, chrome pinned 0");
        check(hokka_doc_state_op(DOC_TAB_REGISTER, DOC_CHROME, 0, 0, 500) == 1 &&
              hokka_doc_state_op(DOC_TAB_GPU_TOTAL, DOC_CHROME, 0, 0, 0) == 500 &&
              hokka_doc_state_op(DOC_TAB_GPU_TOTAL, DOC_PAGE, 0, 0, 0) == 3500 &&
              hokka_doc_state_op(DOC_TAB_COUNT, DOC_PAGE, 0, 0, 0) == 2,
              "chrome tab 1 registered (500): op 210 chrome 500, page pinned 3500");
    }

    // 4. Failed-stamp binding: routed image op 4 stamps land in
    //    the NAMED document only. Page idx 1 zero-stamped failed:
    //    op 211 page 1 (op 117 pins the byte), adopted count
    //    still 0 (img_id 0 fails the batch-90 gate). Page idx 0
    //    adopted (img 7, 10x40): op 211 still 1, op 209 1, op 194
    //    1600. Page idx 1 re-stamped failed WITH adopted-looking
    //    dims (img 9, 5x5): op 211 still 1 AND op 209 2 (no failed
    //    term in the batch-90 gate — pinned overlap), op 194
    //    1700. Mirror for chrome idx 0 (zero-stamped failed):
    //    op 211 chrome 1, op 209 chrome still 0.
    {
        stamp_image(DOC_PAGE, 1, 1, 0, 0, 0, 0, 0);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED, DOC_PAGE, 1, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_LEDGER_ADOPTED, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_CHROME, 0, 0, 0) == 0,
              "page idx 1 failed-zero stamp: op 211 page 1 (byte pinned), chrome pinned 0");
        stamp_image(DOC_PAGE, 0, 0, 7, 10, 40, 10, 40);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_LEDGER_ADOPTED, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_LEDGER_IMAGE, DOC_PAGE, 0, 0, 0) == 1600 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_LEDGER_ADOPTED, DOC_CHROME, 0, 0, 0) == 0,
              "page idx 0 adopted (10x40): op 211 still 1, op 209 1, op 194 1600");
        stamp_image(DOC_PAGE, 1, 1, 9, 5, 5, 5, 5);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED, DOC_PAGE, 1, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_LEDGER_ADOPTED, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_LEDGER_IMAGE, DOC_PAGE, 0, 0, 0) == 1700 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_CHROME, 0, 0, 0) == 0,
              "page idx 1 failed+adopted-shaped: op 211 still 1 AND op 209 2 (pinned overlap)");
        stamp_image(DOC_CHROME, 0, 1, 0, 0, 0, 0, 0);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_LEDGER_ADOPTED, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_LEDGER_ADOPTED, DOC_PAGE, 0, 0, 0) == 2,
              "chrome idx 0 failed-zero stamp: op 211 chrome 1, page pins (1/2)");
    }

    // 5. Transition binding + out-of-range refusals: freezing
    //    page tab 1 (op 11, state Frozen) zeroes its gpu_bytes in
    //    the NAMED document only: op 210 page 3500 -> 2000 and
    //    op 19 page falls by exactly 1500 (7832 -> 6332,
    //    probe-verified: core page 1363+1700 adopted, chrome core
    //    1269, tab term 3500 -> 2000). Out-of-range restamp and
    //    failed stamp answer/move nothing.
    {
        const uint64_t fused_before = hokka_doc_state_op(DOC_LEDGER_TOTAL, DOC_PAGE, 0, 0, 0);
        check(hokka_doc_state_op(DOC_TAB_TRANSITION, DOC_PAGE, 1, TAB_FROZEN_STATE, 0) == 1 &&
              hokka_doc_state_op(DOC_TAB_GPU_TOTAL, DOC_PAGE, 0, 0, 0) == 2000 &&
              hokka_doc_state_op(DOC_TAB_GPU, DOC_PAGE, 1, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_TAB_REC_GPU, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_TAB_GPU_TOTAL, DOC_CHROME, 0, 0, 0) == 500 &&
              fused_before == 7832 &&
              hokka_doc_state_op(DOC_LEDGER_TOTAL, DOC_PAGE, 0, 0, 0) == fused_before - 1500,
              "freeze page tab 1: op 210 page 3500 -> 2000, fused total falls exactly 1500");
        check(hokka_doc_state_op(DOC_TAB_SET_GPU, DOC_PAGE, 99, 0, 777) == 0 &&
              hokka_doc_state_op(DOC_TAB_GPU_TOTAL, DOC_PAGE, 0, 0, 0) == 2000 &&
              hokka_doc_state_op(DOC_TAB_GPU_TOTAL, DOC_CHROME, 0, 0, 0) == 500,
              "out-of-range tab restamp (tab 99) answers 0 and moves no total");
        stamp_image(DOC_PAGE, 99, 1, 3, 8, 8, 8, 8);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_CHROME, 0, 0, 0) == 1,
              "out-of-range failed stamp (idx 99) moves no count in either document");
    }

    // 6. Cross-selection reads on nonzero figures + pure-read
    //    control: from EITHER selection both documents answer
    //    their standing totals (page 2000/1, chrome 500/1);
    //    repeated reads (and a far-arg read) move no tab/image/
    //    node count, no accounted byte (op 19 both selections +
    //    op 208 both documents), and no out_buf byte (text op 50).
    {
        const uint64_t fused_page = hokka_doc_state_op(DOC_LEDGER_TOTAL, DOC_PAGE, 0, 0, 0);
        const uint64_t fused_chrome = hokka_doc_state_op(DOC_LEDGER_TOTAL, DOC_CHROME, 0, 0, 0);
        (void)hokka_doc_select(DOC_CHROME);
        check(hokka_doc_state_op(DOC_TAB_GPU_TOTAL, DOC_PAGE, 0, 0, 0) == 2000 &&
              hokka_doc_state_op(DOC_TAB_GPU_TOTAL, DOC_CHROME, 0, 0, 0) == 500 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_TAB_GPU_TOTAL, DOC_PAGE, 4242u, 7u, 99ULL) == 2000 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 4242u, 7u, 99ULL) == 1,
              "nonzero totals identical from chrome selection (far args ignored)");
        (void)hokka_doc_select(DOC_PAGE);
        const int64_t out_len = slice_len(DOC_TEXT_OUT_BUF, DOC_PAGE, 0);
        check(hokka_doc_state_op(DOC_TAB_GPU_TOTAL, DOC_PAGE, 0, 0, 0) == 2000 &&
              hokka_doc_state_op(DOC_TAB_GPU_TOTAL, DOC_CHROME, 0, 0, 0) == 500 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_TAB_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_TAB_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) == page_nodes &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) == chrome_nodes &&
              hokka_doc_state_op(DOC_LEDGER_TOTAL, DOC_PAGE, 0, 0, 0) == fused_page &&
              hokka_doc_state_op(DOC_LEDGER_TOTAL, DOC_CHROME, 0, 0, 0) == fused_chrome &&
              slice_len(DOC_TEXT_OUT_BUF, DOC_PAGE, 0) == out_len,
              "pure reads: totals/counts/bytes/out_buf unmoved (page selection)");
    }

    // 7. Reset pin: the routed lifecycle reset closes the NAMED
    //    document only — op 211 falls to 0 there (image records
    //    cleared; node/image counts 0), op 210 KEEPS its last
    //    total (tabs outlive documents; tab count still 2), op 19
    //    still charges it, chrome pins exactly. A further
    //    registration continues dense minting in that document
    //    only (tab 3, total 2000+7000 = 9000), and a reload
    //    restamps only that document (fresh unadopted/unfailed
    //    records: op 209/op 211 back to 0, tabs standing).
    {
        check(hokka_doc_lifecycle_op(LIFE_RESET, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_LEDGER_ADOPTED, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_TAB_GPU_TOTAL, DOC_PAGE, 0, 0, 0) == 2000 &&
              hokka_doc_state_op(DOC_TAB_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_TAB_GPU_TOTAL, DOC_CHROME, 0, 0, 0) == 500 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_CHROME, 0, 0, 0) == 1,
              "page reset: op 211 falls to 0, op 210 keeps 2000 (tabs outlive), chrome pinned");
        check(hokka_doc_state_op(DOC_TAB_REGISTER, DOC_PAGE, 0, 0, 7000) == 3 &&
              hokka_doc_state_op(DOC_TAB_GPU_TOTAL, DOC_PAGE, 0, 0, 0) == 9000 &&
              hokka_doc_state_op(DOC_TAB_COUNT, DOC_PAGE, 0, 0, 0) == 3 &&
              hokka_doc_state_op(DOC_TAB_GPU_TOTAL, DOC_CHROME, 0, 0, 0) == 500 &&
              hokka_doc_state_op(DOC_TAB_COUNT, DOC_CHROME, 0, 0, 0) == 1,
              "page registration after reset mints dense tab 3: op 210 page 9000, chrome pinned");
        (void)hokka_doc_select(DOC_PAGE);
        (void)legacy_load(kPageHtml, 800.0f);
        (void)hokka_doc_select(DOC_PAGE);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_LEDGER_ADOPTED, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_TAB_GPU_TOTAL, DOC_PAGE, 0, 0, 0) == 9000 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_TAB_GPU_TOTAL, DOC_CHROME, 0, 0, 0) == 500,
              "page reload restamps its records (op 211/op 209 0); tabs stand at 9000");
    }

    // 8. Legacy pin + refusals: numeric ops 0/5/13/19/44/117/189/
    //    194/209 and text op 0 stand untouched; on the final
    //    standing figures op 19 decomposes per selection
    //    (page: op208(page)+op208(chrome)+op210(page); chrome:
    //    op208(chrome)+op210(chrome)) and the selection-bound
    //    `hokka_ledger_total_bytes` keeps exactly those fused
    //    semantics under each selection; unknown doc_id answers
    //    0 for ops 210/211, an unknown op (999) answers 0 from
    //    either document, arg1/arg2/arg_bytes are IGNORED
    //    (far-out-of-range args still answer the standing
    //    figures); none of the refusals mutates anything.
    {
        check(hokka_doc_state_op(DOC_LEDGER_TOTAL, DOC_PAGE, 0, 0, 0) ==
                  hokka_doc_state_op(DOC_LEDGER_CORE, DOC_PAGE, 0, 0, 0) +
                  hokka_doc_state_op(DOC_LEDGER_CORE, DOC_CHROME, 0, 0, 0) +
                  hokka_doc_state_op(DOC_TAB_GPU_TOTAL, DOC_PAGE, 0, 0, 0) &&
              hokka_doc_state_op(DOC_LEDGER_TOTAL, DOC_CHROME, 0, 0, 0) ==
                  hokka_doc_state_op(DOC_LEDGER_CORE, DOC_CHROME, 0, 0, 0) +
                  hokka_doc_state_op(DOC_TAB_GPU_TOTAL, DOC_CHROME, 0, 0, 0),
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

        const uint64_t page_tab_total = hokka_doc_state_op(DOC_TAB_GPU_TOTAL, DOC_PAGE, 0, 0, 0);
        const uint64_t chrome_tab_total = hokka_doc_state_op(DOC_TAB_GPU_TOTAL, DOC_CHROME, 0, 0, 0);
        const uint64_t page_failed = hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0);
        const uint64_t chrome_failed = hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_CHROME, 0, 0, 0);
        check(hokka_doc_state_op(DOC_TAB_GPU_TOTAL, DOC_UNKNOWN, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_UNKNOWN, 0, 0, 0) == 0,
              "ops 210/211 with unknown doc_id answer 0");
        check(hokka_doc_state_op(999, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(999, DOC_CHROME, 0, 0, 0) == 0,
              "unknown numeric op 999 answers 0 from either document");
        check(hokka_doc_state_op(DOC_TAB_GPU_TOTAL, DOC_PAGE, 4242u, 7u, 99ULL) == page_tab_total &&
              hokka_doc_state_op(DOC_TAB_GPU_TOTAL, DOC_CHROME, 4242u, 7u, 99ULL) == chrome_tab_total &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 4242u, 7u, 99ULL) == page_failed &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_CHROME, 4242u, 7u, 99ULL) == chrome_failed,
              "arg1/arg2/arg_bytes ignored: far-out-of-range args still answer standing figures");
        check(hokka_doc_state_op(DOC_TAB_GPU_TOTAL, DOC_PAGE, 0, 0, 0) == page_tab_total &&
              hokka_doc_state_op(DOC_TAB_GPU_TOTAL, DOC_CHROME, 0, 0, 0) == chrome_tab_total &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == page_failed &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_CHROME, 0, 0, 0) == chrome_failed &&
              slice_len(999, DOC_PAGE, 0) == 0,
              "unknown-doc/op and ignored-arg reads mutate no figures or counts");
    }

    printf("RESULT %s\n", g_fail ? "FAIL" : "PASS");
    return g_fail ? 1 : 0;
}
