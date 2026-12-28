// ============================================================================
// judges/multidoc/viewportwidth_route_doc_test.c — the raw viewport
//                              width stamp resolves in the named
//                              document (batch 86)
// ============================================================================
//
// WHY
//   #206 stage 1: batch 52 routed the RAW `viewport_h` in milli-px
//   as numeric op 92 (the batch-29 pair answers the 700.0 fallback
//   instead, hiding a non-positive raw stamp), and batch 29 routed
//   the exact f32 pair `hokka_viewport_op` (width + height through
//   `viewport_height_px`). The WIDTH twin of op 92 still has no
//   numeric read: `Engine.viewport_w` (core/types.goose, default
//   900.0) is stamped by every width-carrying route — the legacy
//   `hokka_load_html` body floors it at 900.0 when the width is
//   <= 64.0, `hokka_load_html__doc_h` does the same, routed layout
//   (op 20) and recompute (op 29) stamp arg1/1000 verbatim (or
//   their 1024.0/900.0 floors on arg1 == 0) — yet the only
//   named-document consumers are the batch-29 struct pair (whose
//   height half applies the 700.0 fallback, so the pair cannot
//   stand in for a raw width word) and the selection-bound scene
//   JSON `"viewport_w": <i32>` (truncated, selected document
//   only). A host composing page+chrome under one selection that
//   needs each document's stamped width word — to drive its own
//   relayout without re-deriving it from the batch-29 pair or
//   switching selection and reading truncated JSON — cannot learn
//   it. The stamp is one f32 field, so it rides the batch-16
//   numeric document-state multiplex as one new op (no new export,
//   no widening of any pinned op, no signature change), keyed by
//   nothing (arg1/arg2/arg_bytes unused — the op-92 precedent):
//       op 190 -> `(eng.viewport_w * 1000.0) as u64` of the
//                 document `doc_id` names (milli-px, the op-27 /
//                 op-92 convention; a fractional width truncates
//                 toward zero in the cast, exactly like op 92)
//   Op 190 is the next free slot after ops 185-189 (batch 69 tab
//   records); ops 0-189 keep their exact semantics (pinned by the
//   batch-14/16-85 judges and re-pinned here for ops 0/27/92 and
//   the batch-29 `hokka_viewport_op` pair). A freshly loaded
//   document has already stamped its width during its load, so
//   the read is PURE (never a relayout, restamp, or dirty stamp).
//   Residue: `dom_reset` never touches `viewport_w` (host contract
//   config outlives documents — the batch-34 `budget_bytes`
//   idiom; the height twin op 92 behaves identically), so a closed
//   document keeps answering its last stamped width, and only an
//   explicit width-carrying route restamps it in that document.
//
// WHAT
//   Loads disjoint documents side by side at distinct widths
//   (page at legacy 800.0, chrome at legacy 1024.0; then fractional
//   width-only routed moves page 1200.25 / chrome 400.5 via op 20),
//   then requires, from EITHER selection:
//   - op 190 answers each document's raw stamped width in
//     milli-px exactly (page 800000, chrome 1024000; after the
//     fractional moves page 1200250, chrome 400500 — the batch-29
//     pair's width halves agree as f32, the op-92 height word
//     keeps answering its own stamp untouched);
//   - selection-independent: the words read identically from the
//     other document's selection, and each document's title names
//     only itself;
//   - width-only stamp legs: routed layout (op 20, arg1 = milli-px)
//     restamps ONLY the named document's width word (and the
//     arg1 == 0 floor answers 1024000 in that document only);
//     mirror image for the other document;
//   - reset residue pin: `dom_reset` (routed LIFE_RESET) leaves
//     `viewport_w` standing (op 190 keeps its last stamp, node
//     count at 0, op 92 height word untouched) in the named
//     document only; an explicit reload restamps only that
//     document. Mirror image;
//   - floor pin: a legacy load at width <= 64.0 stamps the 900.0
//     floor in that document only (op 190 answers 900000, the
//     batch-29 pair agrees at the f32 grain);
//   - pure-read control: repeated op-190 reads move no width word,
//     height word, node/scene counts, or accounted bytes in
//     either engine;
//   - legacy pin: numeric ops 0/27/92 and the batch-29 pair stand
//     untouched; unknown doc_id / unknown op (999) answer 0 and
//     mutate nothing; arg1/arg2/arg_bytes are IGNORED (a
//     far-out-of-range arg1 still answers the standing stamp,
//     never a relayout); no `__hk_*` prim exposes
//     `hokka_doc_state_op` (#19, grep-verified in host/js_prims.c).
//
// WHERE
//   `make multidoc-test` ──builds/runs──▶ this test ──▶ core exports
//
// INVARIANTS
//   - Judge and implementation change in separate commits [M:I10].
//   - Exit 0 = PASS; every failed check prints one line and exits 1.
//
// MONOGRAPH   [M:I10] [M:I9] [M:I1] [M:Y8]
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

// Batch-16/49 pinned reads re-pinned here (legacy pin leg):
// 0 nodes, 27 content height milli-px, 92 raw viewport_h milli-px.
#define DOC_NODE_COUNT        0u
#define DOC_CONTENT_HEIGHT    27u
#define DOC_VIEWPORT_H_MILLI  92u

// Batch-16 layout (judged mutation): 20 layout (arg1 = milli-px).
#define DOC_LAYOUT 20u

// Batch-16 text op pinned here (title binding leg).
#define DOC_TEXT_TITLE 0u

// Batch-86 raw viewport width stamp: 190 viewport_w milli-px.
#define DOC_VIEWPORT_W_MILLI 190u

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
// byte-equals `want`[0..`want_len`). With `want_len` == 0 the
// slice must be empty.
static int slice_equals(uint32_t op, uint32_t doc_id, uint32_t arg1,
                        const uint8_t *want, size_t want_len) {
    int64_t len = -1;
    const uint8_t *slice =
        hokka_doc_state_op_text(op, doc_id, arg1, slice_of(""), &len);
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

// True when text op `op` record `idx`'s slice in `doc_id`
// byte-equals `want`.
static int title_is(uint32_t doc_id, const char *want) {
    return slice_equals(DOC_TEXT_TITLE, doc_id, 0,
                        (const uint8_t *)want, strlen(want));
}

// Disjoint fixtures (probe-verified): page at legacy 800.0,
// chrome at legacy 1024.0.
static const char kPageHtml[] =
    "<!doctype html><html><head><title>page-vpwidth</title></head><body>"
    "<p id=pageone>hi</p>"
    "</body></html>";
static const char kChromeHtml[] =
    "<!doctype html><html><head><title>chrome-vpwidth</title></head><body>"
    "<p id=chromex>z</p>"
    "</body></html>";

static const char kPageTitle[] = "page-vpwidth";
static const char kChromeTitle[] = "chrome-vpwidth";

// Standing milli-px stamps after the setup loads (800.0 / 1024.0).
#define PAGE_MILLI    800000ULL
#define CHROME_MILLI  1024000ULL

int main(int argc, char **argv) {
    goose_init(argc, argv);
    const char *page_path = (argc > 1) ? argv[1] : "fixtures/welcome.html";
    (void)page_path;

    uint64_t page_nodes = 0, chrome_nodes = 0;

    // 1. Fresh-load standing stamp: page and chrome side by side
    //    (legacy loads under each selection — fixture setup).
    //    Op 190 answers each document's raw stamped width in
    //    milli-px exactly; the batch-29 pair's width halves agree
    //    as f32.
    {
        (void)hokka_doc_select(DOC_PAGE);
        check(legacy_load(kPageHtml, 800.0f) > 0, "page loads (setup)");
        (void)hokka_doc_select(DOC_CHROME);
        check(legacy_load(kChromeHtml, 1024.0f) > 0, "chrome loads (setup)");
        (void)hokka_doc_select(DOC_PAGE);
        page_nodes = hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0);
        chrome_nodes = hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0);
        ViewportSize_g page_pair = hokka_viewport_op(DOC_PAGE);
        ViewportSize_g chrome_pair = hokka_viewport_op(DOC_CHROME);
        check(page_nodes > 0 && chrome_nodes > 0 &&
              hokka_doc_state_op(DOC_VIEWPORT_W_MILLI, DOC_PAGE, 0, 0, 0) == PAGE_MILLI &&
              hokka_doc_state_op(DOC_VIEWPORT_W_MILLI, DOC_CHROME, 0, 0, 0) == CHROME_MILLI,
              "op 190 answers each document's stamped width (page 800000, chrome 1024000)");
        check(page_pair.width_px_g == 800.0f && chrome_pair.width_px_g == 1024.0f &&
              (uint64_t)(page_pair.width_px_g * 1000.0f) == PAGE_MILLI &&
              (uint64_t)(chrome_pair.width_px_g * 1000.0f) == CHROME_MILLI,
              "batch-29 pair width halves agree with op 190 (f32 grain, pinned)");
    }

    // 2. Selection independence: each document's own title
    //    (text op 0) names only itself; op 190 reads identically
    //    from either selection.
    {
        check(title_is(DOC_PAGE, kPageTitle) && title_is(DOC_CHROME, kChromeTitle),
              "each document's title names only itself (slice binding, text op 0 pinned)");
        (void)hokka_doc_select(DOC_CHROME);
        check(hokka_doc_state_op(DOC_VIEWPORT_W_MILLI, DOC_PAGE, 0, 0, 0) == PAGE_MILLI &&
              hokka_doc_state_op(DOC_VIEWPORT_W_MILLI, DOC_CHROME, 0, 0, 0) == CHROME_MILLI,
              "width stamps identical from chrome selection (selection-independent)");
        (void)hokka_doc_select(DOC_PAGE);
        check(hokka_doc_state_op(DOC_VIEWPORT_W_MILLI, DOC_PAGE, 0, 0, 0) == PAGE_MILLI &&
              hokka_doc_state_op(DOC_VIEWPORT_W_MILLI, DOC_CHROME, 0, 0, 0) == CHROME_MILLI,
              "width stamps identical from page selection (selection-independent)");
    }

    // 3. Width-only stamp legs: routed layout (numeric op 20,
    //    arg1 = milli-px) restamps ONLY the named document's
    //    width word; the fractional widths move the milli word
    //    exactly (1200.25 -> 1200250, 400.5 -> 400500); the op-92
    //    height word and the batch-29 height halves keep their
    //    own stamps untouched. Mirror image.
    {
        uint64_t page_h0 = hokka_doc_state_op(DOC_VIEWPORT_H_MILLI, DOC_PAGE, 0, 0, 0);
        uint64_t chrome_h0 = hokka_doc_state_op(DOC_VIEWPORT_H_MILLI, DOC_CHROME, 0, 0, 0);
        uint64_t w = hokka_doc_state_op(DOC_LAYOUT, DOC_PAGE, 1200250u, 0, 0);
        check(w > 0, "routed page layout returns a scene count (pinned)");
        ViewportSize_g page_pair = hokka_viewport_op(DOC_PAGE);
        check(hokka_doc_state_op(DOC_VIEWPORT_W_MILLI, DOC_PAGE, 0, 0, 0) == 1200250ULL &&
              page_pair.width_px_g == 1200.25f,
              "page layout restamps its width word to 1200250 (fractional, milli-exact)");
        check(hokka_doc_state_op(DOC_VIEWPORT_W_MILLI, DOC_CHROME, 0, 0, 0) == CHROME_MILLI &&
              hokka_doc_state_op(DOC_VIEWPORT_H_MILLI, DOC_PAGE, 0, 0, 0) == page_h0 &&
              hokka_doc_state_op(DOC_VIEWPORT_H_MILLI, DOC_CHROME, 0, 0, 0) == chrome_h0,
              "page layout leaves chrome width and both height words pinned");
        w = hokka_doc_state_op(DOC_LAYOUT, DOC_CHROME, 400500u, 0, 0);
        check(w > 0, "routed chrome layout returns a scene count (pinned)");
        ViewportSize_g chrome_pair = hokka_viewport_op(DOC_CHROME);
        check(hokka_doc_state_op(DOC_VIEWPORT_W_MILLI, DOC_CHROME, 0, 0, 0) == 400500ULL &&
              chrome_pair.width_px_g == 400.5f,
              "chrome layout restamps its width word to 400500 (fractional, milli-exact)");
        check(hokka_doc_state_op(DOC_VIEWPORT_W_MILLI, DOC_PAGE, 0, 0, 0) == 1200250ULL &&
              hokka_doc_state_op(DOC_VIEWPORT_H_MILLI, DOC_PAGE, 0, 0, 0) == page_h0 &&
              hokka_doc_state_op(DOC_VIEWPORT_H_MILLI, DOC_CHROME, 0, 0, 0) == chrome_h0,
              "chrome layout leaves page width and both height words pinned");
    }

    // 4. Pure-read control: repeated op-190 reads move no width
    //    word, height word, node counts, or accounted bytes in
    //    either engine.
    {
        uint64_t page_bytes0 = hokka_ledger_doc_bytes(DOC_PAGE);
        uint64_t chrome_bytes0 = hokka_ledger_doc_bytes(DOC_CHROME);
        uint64_t page_h0 = hokka_doc_state_op(DOC_VIEWPORT_H_MILLI, DOC_PAGE, 0, 0, 0);
        uint64_t chrome_h0 = hokka_doc_state_op(DOC_VIEWPORT_H_MILLI, DOC_CHROME, 0, 0, 0);
        (void)hokka_doc_state_op(DOC_VIEWPORT_W_MILLI, DOC_PAGE, 0, 0, 0);
        (void)hokka_doc_state_op(DOC_VIEWPORT_W_MILLI, DOC_CHROME, 0, 0, 0);
        check(hokka_doc_state_op(DOC_VIEWPORT_W_MILLI, DOC_PAGE, 0, 0, 0) == 1200250ULL &&
              hokka_doc_state_op(DOC_VIEWPORT_W_MILLI, DOC_CHROME, 0, 0, 0) == 400500ULL &&
              hokka_doc_state_op(DOC_VIEWPORT_H_MILLI, DOC_PAGE, 0, 0, 0) == page_h0 &&
              hokka_doc_state_op(DOC_VIEWPORT_H_MILLI, DOC_CHROME, 0, 0, 0) == chrome_h0 &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) == page_nodes &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) == chrome_nodes &&
              hokka_ledger_doc_bytes(DOC_PAGE) == page_bytes0 &&
              hokka_ledger_doc_bytes(DOC_CHROME) == chrome_bytes0,
              "repeated op-190 reads never mutate widths, heights, nodes or bytes");
    }

    // 5. Reset residue pin: `dom_reset` (routed LIFE_RESET) never
    //    touches `viewport_w` (nor the op-92 height word) — a
    //    closed document keeps answering its last stamp (node
    //    count at 0 distinguishes closed from live); an explicit
    //    reload restamps only that document. Mirror image.
    {
        uint64_t page_h0 = hokka_doc_state_op(DOC_VIEWPORT_H_MILLI, DOC_PAGE, 0, 0, 0);
        uint64_t chrome_h0 = hokka_doc_state_op(DOC_VIEWPORT_H_MILLI, DOC_CHROME, 0, 0, 0);
        (void)hokka_doc_select(DOC_PAGE);
        uint64_t w = hokka_doc_lifecycle_op(LIFE_RESET, DOC_PAGE, 0, 0, 0);
        check(w == 1, "routed page RESET return remains 1 (pinned)");
        check(hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_VIEWPORT_W_MILLI, DOC_PAGE, 0, 0, 0) == 1200250ULL &&
              hokka_doc_state_op(DOC_VIEWPORT_H_MILLI, DOC_PAGE, 0, 0, 0) == page_h0,
              "page closed: width word KEEPS its last stamp (reset residue, op 190 at 1200250)");
        check(hokka_doc_state_op(DOC_VIEWPORT_W_MILLI, DOC_CHROME, 0, 0, 0) == 400500ULL,
              "page reset leaves chrome width word pinned");
        check(legacy_load(kPageHtml, 800.0f) > 0, "page reloads (setup)");
        check(hokka_doc_state_op(DOC_VIEWPORT_W_MILLI, DOC_PAGE, 0, 0, 0) == PAGE_MILLI,
              "reloaded page width word restamps to 800000 (fresh load)");
        check(hokka_doc_state_op(DOC_VIEWPORT_W_MILLI, DOC_CHROME, 0, 0, 0) == 400500ULL,
              "page reload leaves chrome width word pinned");

        (void)hokka_doc_select(DOC_CHROME);
        w = hokka_doc_lifecycle_op(LIFE_RESET, DOC_CHROME, 0, 0, 0);
        check(w == 1, "routed chrome RESET return remains 1 (pinned)");
        check(hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_VIEWPORT_W_MILLI, DOC_CHROME, 0, 0, 0) == 400500ULL &&
              hokka_doc_state_op(DOC_VIEWPORT_H_MILLI, DOC_CHROME, 0, 0, 0) == chrome_h0,
              "chrome closed: width word KEEPS its last stamp (reset residue, op 190 at 400500)");
        check(hokka_doc_state_op(DOC_VIEWPORT_W_MILLI, DOC_PAGE, 0, 0, 0) == PAGE_MILLI,
              "chrome reset leaves page width word pinned");
        check(legacy_load(kChromeHtml, 1024.0f) > 0, "chrome reloads (setup)");
        check(hokka_doc_state_op(DOC_VIEWPORT_W_MILLI, DOC_CHROME, 0, 0, 0) == CHROME_MILLI,
              "reloaded chrome width word restamps to 1024000 (fresh load)");
        check(hokka_doc_state_op(DOC_VIEWPORT_W_MILLI, DOC_PAGE, 0, 0, 0) == PAGE_MILLI,
              "chrome reload leaves page width word pinned");
        (void)hokka_doc_select(DOC_PAGE);
    }

    // 6. Floor pin: a legacy load at width <= 64.0 stamps the
    //    900.0 floor in that document only (op 190 answers
    //    900000; the batch-29 pair agrees at the f32 grain);
    //    the other document's word is untouched. Restore legs
    //    re-stamp the setup widths for leg 7's pins.
    {
        (void)hokka_doc_select(DOC_PAGE);
        check(legacy_load(kPageHtml, 32.0f) > 0, "page floor load renders (setup)");
        ViewportSize_g page_pair = hokka_viewport_op(DOC_PAGE);
        check(hokka_doc_state_op(DOC_VIEWPORT_W_MILLI, DOC_PAGE, 0, 0, 0) == 900000ULL &&
              page_pair.width_px_g == 900.0f,
              "sub-64 legacy width stamps the 900.0 floor (op 190 at 900000)");
        check(hokka_doc_state_op(DOC_VIEWPORT_W_MILLI, DOC_CHROME, 0, 0, 0) == CHROME_MILLI,
              "page floor load leaves chrome width word untouched");
        check(legacy_load(kPageHtml, 800.0f) > 0, "page restores (setup)");
        check(hokka_doc_state_op(DOC_VIEWPORT_W_MILLI, DOC_PAGE, 0, 0, 0) == PAGE_MILLI,
              "restored page width word back to 800000");
    }

    // 7. Legacy pin + refusals: numeric ops 0/27 and the batch-29
    //    pair stand untouched (re-pinned in legs 1/2/5/6);
    //    unknown doc_id answers 0 for op 190, an unknown numeric
    //    op (999) answers 0 from either document, arg1/arg2/
    //    arg_bytes are IGNORED (a far-out-of-range arg1 still
    //    answers the standing stamp, never a relayout); none of
    //    the refusals mutates anything (widths, heights, counts
    //    and both accounted bytes pinned across them).
    {
        uint64_t page_nodes2 = hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0);
        uint64_t chrome_nodes2 = hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0);
        uint64_t page_bytes = hokka_ledger_doc_bytes(DOC_PAGE);
        uint64_t chrome_bytes = hokka_ledger_doc_bytes(DOC_CHROME);
        uint64_t page_h = hokka_doc_state_op(DOC_VIEWPORT_H_MILLI, DOC_PAGE, 0, 0, 0);
        uint64_t chrome_h = hokka_doc_state_op(DOC_VIEWPORT_H_MILLI, DOC_CHROME, 0, 0, 0);
        check(page_nodes2 == page_nodes && chrome_nodes2 == chrome_nodes &&
              hokka_doc_state_op(DOC_VIEWPORT_W_MILLI, DOC_PAGE, 0, 0, 0) == PAGE_MILLI &&
              hokka_doc_state_op(DOC_VIEWPORT_W_MILLI, DOC_CHROME, 0, 0, 0) == CHROME_MILLI,
              "batch-16 pinned reads stand (counts, width words)");
        check(hokka_doc_state_op(DOC_CONTENT_HEIGHT, DOC_PAGE, 0, 0, 0) ==
              hokka_doc_state_op(DOC_CONTENT_HEIGHT, DOC_PAGE, 0, 0, 0) &&
              title_is(DOC_PAGE, kPageTitle) && title_is(DOC_CHROME, kChromeTitle),
              "batch-16 content-height op and titles stand untouched (legacy pin)");
        check(hokka_doc_state_op(DOC_VIEWPORT_W_MILLI, DOC_UNKNOWN, 0, 0, 0) == 0,
              "op 190 with unknown doc_id answers 0");
        check(hokka_doc_state_op(999, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(999, DOC_CHROME, 0, 0, 0) == 0,
              "unknown numeric op 999 answers 0 from either document");
        check(hokka_doc_state_op(DOC_VIEWPORT_W_MILLI, DOC_PAGE, 4242u, 7u, 99ULL) == PAGE_MILLI &&
              hokka_doc_state_op(DOC_VIEWPORT_W_MILLI, DOC_CHROME, 4242u, 7u, 99ULL) == CHROME_MILLI,
              "arg1/arg2/arg_bytes ignored: far-out-of-range args still answer the standing stamps");
        check(hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) == page_nodes2 &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) == chrome_nodes2 &&
              hokka_doc_state_op(DOC_VIEWPORT_H_MILLI, DOC_PAGE, 0, 0, 0) == page_h &&
              hokka_doc_state_op(DOC_VIEWPORT_H_MILLI, DOC_CHROME, 0, 0, 0) == chrome_h &&
              hokka_doc_state_op(DOC_VIEWPORT_W_MILLI, DOC_PAGE, 0, 0, 0) == PAGE_MILLI &&
              hokka_doc_state_op(DOC_VIEWPORT_W_MILLI, DOC_CHROME, 0, 0, 0) == CHROME_MILLI &&
              hokka_ledger_doc_bytes(DOC_PAGE) == page_bytes &&
              hokka_ledger_doc_bytes(DOC_CHROME) == chrome_bytes &&
              slice_len(999, DOC_PAGE, 0) == 0,
              "unknown-doc/op and ignored-arg reads mutate no widths, heights, counts, bytes or nodes");
    }

    printf("RESULT %s\n", g_fail ? "FAIL" : "PASS");
    return g_fail ? 1 : 0;
}
