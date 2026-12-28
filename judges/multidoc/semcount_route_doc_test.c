// ============================================================================
// judges/multidoc/semcount_route_doc_test.c — the PURE standing Semantic
//                            count resolves in the named document (batch 89)
// ============================================================================
//
// WHY
//   #206 stage 1: every earlier batch routed a named-document read of
//   some per-document state, but one count still has NO pure read:
//   `semantic.len`, the standing Semantic IR record count. Batch 16
//   routed the count as numeric op 8 — but op 8 CALLS
//   `ensure_semantic` before answering, so it BUILDS the IR it
//   counts (and restyles first when `style_dirty`): the legacy
//   selection-bound `hokka_semantic_count` twin does the same.
//   Every other pure semantic read therefore has to assume a build
//   already happened: batch 66's record fields (numeric ops
//   175-184) answer 0 at every index of a never-built document,
//   batch 80's name arena (text op 51) answers "", and batch 87's
//   fused IR component (numeric op 193) charges `semantic.len * 32`
//   for whatever happens to stand. A host composing page+chrome
//   under one selection can count either document's nodes and
//   styles purely (ops 0/1) yet cannot ask "does the other
//   document already hold a built Semantic IR, and how large?"
//   without BUILDING it — restyling, re-projecting and clearing
//   the very state it wanted to audit. The batch-87 judge pinned
//   exactly this contrast (op 193 counts the standing length,
//   never an `ensure_semantic` build — the op-8 contrast), but the
//   standing length itself was still observable only fused into
//   op 193's arithmetic (scene*76 + semantic*32 + styles*88), never
//   alone. The field rides the batch-16 numeric document-state
//   multiplex as one new op (no new export, no widening of any
//   pinned op, no signature change), keyed by nothing (arg1 /
//   arg2 / arg_bytes unused — the batch-86 op-190 precedent):
//       numeric op 207 -> `semantic.len` of the document `doc_id`
//                         names, standing, WITHOUT building
//   Numeric op 207 is the next free slot after numeric op 206
//   (directed attr fields, batch 88); numeric ops 0-206 keep their
//   exact semantics (pinned here for ops 0/1/8/37/61/175/193 and
//   the batch-31 doc-mode ops 0-5). A freshly loaded document
//   nobody has built yet stands at 0 with `semantic_dirty` set
//   (probe-verified), so op 207 answers 0 there while op 8 on the
//   same document BUILDS and answers the record count (page 5 /
//   chrome 3 on the fixed fixtures); after a build the document
//   stands at exactly op 8's answer and op 207 equals op 8 without
//   ever building. A DOM mutation (`set_attr`) re-dirties
//   (`semantic_dirty` = 1, `style_dirty` = 1 — core/dom.goose,
//   core/hokka.goose `hokka_dom_set_attr__doc` via the attribute
//   write path) but NEVER clears the standing records, so op 207
//   keeps answering the stale standing count until a consumer
//   rebuilds (probe-verified). `dom_reset` CLEARS `semantic`
//   outright (core/dom.goose), so a closed document answers 0
//   (with dirty set) and only its next consumer build restamps
//   records in that document. An unknown doc_id answers 0; an
//   unknown op answers 0; none of the answers mutates either
//   engine (reading the count builds nothing, restyles nothing,
//   and dirties nothing — the op-8 contrast, pinned here).
//
// WHAT
//   Loads disjoint fixtures side by side (page: h1 + p>a +
//   button — 5 Semantic records incl. the record-0 Engine node;
//   chrome: h2 + p — 3 records), then requires, from EITHER
//   selection:
//   - fresh-load pin: on a load where NO consumer has built yet,
//     op 207 answers 0 in BOTH documents (byte-equal to the
//     standing length) while `semantic_dirty` (op 37) stands at 1,
//     `sem_text` (op 61) at 0, and op 193 charges (scene*76 +
//     0*32 + styles*88) — the never-built shape; op 8 has NOT been
//     called yet in this leg, and the pure reads themselves
//     (207/37/61/175/193) build nothing (repeat reads identical,
//     dirty still 1, sem_text still 0, counts still 0);
//   - selection independence: the same standing counts read
//     identically from either selection, and each document's own
//     title (text op 0) names only itself;
//   - build binding: op 8 BUILDS the named document only (page
//     first: answers 5, page dirty clears to 0, page op 207 now
//     answers exactly 5 == op 8, op 175 answers the Engine role
//     word 0 on the live record, op 61 > 0 — while chrome still
//     stands unbuilt at op 207 == 0, dirty 1, sem_text 0; mirror
//     image for chrome: op 8 answers 3, chrome op 207 == 3,
//     page pinned at 5). Cross-document absence holds by exact
//     counts: neither document's standing count ever equals the
//     other's pre-build 0 nor its built count;
//   - mutation pin: a DOM write (`hokka_dom_set_attr` on the
//     page h1, selected page — fixture setup) re-dirties the
//     page (ops 37/36 back to 1) but op 207 KEEPS answering the
//     standing 5 (stale, unbuilt) and op 61 the standing arena;
//     chrome pinned at 3/clean; a routed recompute (numeric op
//     29) in the page does NOT rebuild the Semantic IR either
//     (op 207 still the standing 5) — only a consumer build
//     (op 8) restamps (dirty clears, count still 5 here);
//   - pure-read control: repeated op-207 reads move no standing
//     count, dirty flag, arena length, node/style counts, or
//     accounted bytes in either engine, and never build (a
//     never-built document stays never-built across reads);
//   - reset pin: `dom_reset` (routed LIFE_RESET) CLEARS
//    `semantic` in the NAMED document only (core/dom.goose):
//    op 207 answers 0 there (dirty back to 1, sem_text 0, op 193
//    back to its 0-semantic charge 88 — one seeded default style
//    record, zero scene/semantic — probe-verified), the other
//    document pins exactly;
//     a reload restamps only that document (fresh load stands
//     unbuilt at 0 until its next build). Mirror image;
//   - legacy pin: numeric ops 0/1/8/37/61/193 and text op 0 stand
//     untouched; the selection-bound `hokka_semantic_count`
//     keeps its BUILDING semantics (pinned: under page selection
//     on a dirtied page it rebuilds and answers 5, dirty 0 after —
//     the op-207 contrast: our read never builds); unknown
//     doc_id / unknown op (999) answer 0 and mutate nothing
//     (standing counts, dirty flags and both accounted bytes
//     pinned across the refusals); arg1/arg2/arg_bytes are
//     IGNORED (a far-out-of-range arg1 still answers the whole
//     standing count); no `__hk_*` prim exposes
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

// Batch-16/66 pinned reads re-pinned here (legacy pin leg):
// 0 nodes, 1 styles, 8 semantic count (BUILDS), 37 semantic_dirty,
// 61 sem_text bytes, 175 semantic record 0 role, 193 ir_bytes.
#define DOC_NODE_COUNT    0u
#define DOC_STYLE_COUNT   1u
#define DOC_SEM_COUNT     8u
#define DOC_SEM_DIRTY     37u
#define DOC_SEM_TEXT_LEN  61u
#define DOC_SEM_ROLE      175u
#define DOC_IR_BYTES      193u

// Batch-19 routed recompute (judged mutation): 29 recompute
// (arg1 = viewport width milli-px).
#define DOC_RECOMPUTE       29u
#define RECOMPUTE_WIDTH_MILLI 800000u

// Batch-16 text op pinned here (title binding leg).
#define DOC_TEXT_TITLE 0u

// Batch-89 pure standing semantic count: 207 semantic.len (no build).
#define DOC_SEM_STANDING 207u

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

// Legacy load of `html` into the selected document (fixture
// setup only).
static uint32_t legacy_load(const char *html) {
    hokka_doc_reset();
    return hokka_load_html(slice_of(html), 800.0f);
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

// Disjoint fixtures (probe-verified; raw/probe-batch89.c):
// page — h1 + p>a + button (op 8 answers 5 records); chrome —
// h2 + p (op 8 answers 3). Counts pinned against op 8 itself
// and the final literals, probe-verified.
static const char kPageHtml[] =
    "<!doctype html><html><head><title>page-semcount</title></head><body>"
    "<h1 id=ph>Page head</h1><p><a href=/x>linktext</a></p>"
    "<button>Btn</button>"
    "</body></html>";
static const char kChromeHtml[] =
    "<!doctype html><html><head><title>chrome-semcount</title></head><body>"
    "<h2 id=ch>Chrome head</h2><p>chrometext</p>"
    "</body></html>";

static const char kPageTitle[] = "page-semcount";
static const char kChromeTitle[] = "chrome-semcount";

// Probe-verified built counts on these fixtures (op 8 answers).
#define PAGE_SEM_BUILT   5u
#define CHROME_SEM_BUILT 3u

int main(int argc, char **argv) {
    goose_init(argc, argv);
    const char *page_path = (argc > 1) ? argv[1] : "fixtures/welcome.html";
    (void)page_path;

    uint64_t page_nodes = 0, chrome_nodes = 0;

    // 1. Fresh-load standing pin: neither document has been
    //    built by any consumer yet (the loads' own parse/style/
    //    layout never call ensure_semantic). Op 207 answers the
    //    standing 0 in BOTH documents, dirty stands at 1, sem_text
    //    at 0, op 175 answers 0 (no record 0 yet) and op 193
    //    charges 0 for semantic (scene*76 + styles*88 only,
    //    probe: page 920 / chrome 592). The pure reads themselves
    //    build nothing: repeat reads are identical and the
    //    documents stay unbuilt and dirty.
    {
        (void)hokka_doc_select(DOC_PAGE);
        check(legacy_load(kPageHtml) > 0, "page loads (setup)");
        (void)hokka_doc_select(DOC_CHROME);
        check(legacy_load(kChromeHtml) > 0, "chrome loads (setup)");
        (void)hokka_doc_select(DOC_PAGE);
        page_nodes = hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0);
        chrome_nodes = hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0);
        check(page_nodes > 0 && chrome_nodes > 0,
              "both documents carry nodes (setup pins)");
        check(hokka_doc_state_op(DOC_SEM_STANDING, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_SEM_STANDING, DOC_CHROME, 0, 0, 0) == 0,
              "freshly loaded documents stand unbuilt: op 207 answers 0 in both");
        check(hokka_doc_state_op(DOC_SEM_DIRTY, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_SEM_DIRTY, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_SEM_TEXT_LEN, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_SEM_TEXT_LEN, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_SEM_ROLE, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_SEM_ROLE, DOC_CHROME, 0, 0, 0) == 0,
              "never-built shape: dirty 1, empty arena, no record 0 (ops 37/61/175 pinned)");
        check(hokka_doc_state_op(DOC_IR_BYTES, DOC_PAGE, 0, 0, 0) == 920 &&
              hokka_doc_state_op(DOC_IR_BYTES, DOC_CHROME, 0, 0, 0) == 592,
              "op 193 charges 0 semantic bytes pre-build (920/592, probe-verified)");
        // Pure-read purity on the never-built shape: op 207 (and
        // the other pure reads) build nothing — dirty stays 1,
        // arena stays empty, standing stays 0.
        (void)hokka_doc_state_op(DOC_SEM_STANDING, DOC_PAGE, 0, 0, 0);
        (void)hokka_doc_state_op(DOC_SEM_STANDING, DOC_CHROME, 0, 0, 0);
        check(hokka_doc_state_op(DOC_SEM_STANDING, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_SEM_STANDING, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_SEM_DIRTY, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_SEM_DIRTY, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_SEM_TEXT_LEN, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_SEM_TEXT_LEN, DOC_CHROME, 0, 0, 0) == 0,
              "pure reads build nothing: both documents stay unbuilt and dirty");
    }

    // 2. Selection independence: each document's own title
    //    (text op 0) names only itself; the standing counts read
    //    identically from either selection.
    {
        check(slice_equals_str(DOC_TEXT_TITLE, DOC_PAGE, kPageTitle) &&
              slice_equals_str(DOC_TEXT_TITLE, DOC_CHROME, kChromeTitle),
              "each document's title names only itself (slice binding, text op 0 pinned)");
        (void)hokka_doc_select(DOC_CHROME);
        check(hokka_doc_state_op(DOC_SEM_STANDING, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_SEM_STANDING, DOC_CHROME, 0, 0, 0) == 0,
              "standing counts identical from chrome selection (selection-independent)");
        (void)hokka_doc_select(DOC_PAGE);
        check(hokka_doc_state_op(DOC_SEM_STANDING, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_SEM_STANDING, DOC_CHROME, 0, 0, 0) == 0,
              "standing counts identical from page selection (selection-independent)");
    }

    // 3. Build binding: op 8 BUILDS the named document only.
    //    Page first: op 8 answers 5, page dirty clears, page op
    //    207 now equals op 8 exactly (5), arena non-empty —
    //    while chrome still stands unbuilt (0 / dirty 1 / arena
    //    0). Mirror image for chrome (3). Cross-document absence:
    //    no standing count equals the other document's count.
    {
        uint64_t built_page = hokka_doc_state_op(DOC_SEM_COUNT, DOC_PAGE, 0, 0, 0);
        check(built_page == PAGE_SEM_BUILT &&
              hokka_doc_state_op(DOC_SEM_STANDING, DOC_PAGE, 0, 0, 0) == built_page &&
              hokka_doc_state_op(DOC_SEM_DIRTY, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_SEM_TEXT_LEN, DOC_PAGE, 0, 0, 0) > 0 &&
              hokka_doc_state_op(DOC_IR_BYTES, DOC_PAGE, 0, 0, 0) == 1080,
              "op 8 builds page (5): op 207 now equals it exactly, dirty cleared, arena stamped");
        check(hokka_doc_state_op(DOC_SEM_STANDING, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_SEM_DIRTY, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_SEM_TEXT_LEN, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IR_BYTES, DOC_CHROME, 0, 0, 0) == 592,
              "page build leaves chrome standing unbuilt (0, dirty, 592)");
        check(hokka_doc_state_op(DOC_SEM_STANDING, DOC_PAGE, 0, 0, 0) !=
              hokka_doc_state_op(DOC_SEM_STANDING, DOC_CHROME, 0, 0, 0),
              "cross-document absence: standing counts differ once page is built");

        uint64_t built_chrome = hokka_doc_state_op(DOC_SEM_COUNT, DOC_CHROME, 0, 0, 0);
        check(built_chrome == CHROME_SEM_BUILT &&
              hokka_doc_state_op(DOC_SEM_STANDING, DOC_CHROME, 0, 0, 0) == built_chrome &&
              hokka_doc_state_op(DOC_SEM_DIRTY, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_SEM_TEXT_LEN, DOC_CHROME, 0, 0, 0) > 0 &&
              hokka_doc_state_op(DOC_IR_BYTES, DOC_CHROME, 0, 0, 0) == 688,
              "op 8 builds chrome (3): op 207 now equals it exactly, dirty cleared, arena stamped");
        check(hokka_doc_state_op(DOC_SEM_STANDING, DOC_PAGE, 0, 0, 0) == PAGE_SEM_BUILT &&
              hokka_doc_state_op(DOC_SEM_DIRTY, DOC_PAGE, 0, 0, 0) == 0,
              "chrome build leaves page standing pinned (5, clean)");
        check(hokka_doc_state_op(DOC_SEM_STANDING, DOC_PAGE, 0, 0, 0) ==
              hokka_doc_state_op(DOC_SEM_COUNT, DOC_PAGE, 0, 0, 0) &&
              hokka_doc_state_op(DOC_SEM_STANDING, DOC_CHROME, 0, 0, 0) ==
              hokka_doc_state_op(DOC_SEM_COUNT, DOC_CHROME, 0, 0, 0),
              "op 207 equals the building op 8 answer in both built documents");
    }

    // 4. Mutation pin: a DOM write re-dirties WITHOUT clearing.
    //    `hokka_dom_set_attr` on the page h1 (selected page —
    //    fixture setup) stamps style+semantic dirty (ops 37/36
    //    back to 1, probe-verified) but the standing records and
    //    arena survive: op 207 keeps answering the stale 5,
    //    op 61 the standing 28. A routed recompute (op 29) in
    //    the page restyles/relayouts but does NOT rebuild the
    //    Semantic IR (op 207 still 5, dirty still 1). Only a
    //    consumer build (op 8) restamps. Chrome pinned.
    {
        (void)hokka_doc_select(DOC_PAGE);
        uint64_t h1 = hokka_dom_get_by_id(slice_of("ph"));
        check(h1 != 0, "page h1 resolves (setup)");
        check(hokka_dom_set_attr(h1, slice_of("data-x"), slice_of("9")) == 1,
              "page set_attr lands (setup)");
        check(hokka_doc_state_op(DOC_SEM_DIRTY, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_SEM_STANDING, DOC_PAGE, 0, 0, 0) == PAGE_SEM_BUILT &&
              hokka_doc_state_op(DOC_SEM_TEXT_LEN, DOC_PAGE, 0, 0, 0) == 28,
              "mutation re-dirties but never clears: standing 5 + arena 28 survive (stale)");
        check(hokka_doc_state_op(DOC_SEM_STANDING, DOC_CHROME, 0, 0, 0) == CHROME_SEM_BUILT &&
              hokka_doc_state_op(DOC_SEM_DIRTY, DOC_CHROME, 0, 0, 0) == 0,
              "page mutation leaves chrome standing pinned (3, clean)");
        uint64_t w = hokka_doc_state_op(DOC_RECOMPUTE, DOC_PAGE,
                                        RECOMPUTE_WIDTH_MILLI, 0, 0);
        check(w > 0 && hokka_doc_state_op(DOC_SEM_STANDING, DOC_PAGE, 0, 0, 0) == PAGE_SEM_BUILT &&
              hokka_doc_state_op(DOC_SEM_DIRTY, DOC_PAGE, 0, 0, 0) == 1,
              "routed recompute restyles but never rebuilds Semantic IR (standing 5, still dirty)");
        check(hokka_doc_state_op(DOC_SEM_COUNT, DOC_PAGE, 0, 0, 0) == PAGE_SEM_BUILT &&
              hokka_doc_state_op(DOC_SEM_DIRTY, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_SEM_STANDING, DOC_PAGE, 0, 0, 0) == PAGE_SEM_BUILT,
              "consumer build restamps (dirty cleared, count still 5)");
        check(hokka_doc_state_op(DOC_SEM_STANDING, DOC_CHROME, 0, 0, 0) == CHROME_SEM_BUILT,
              "page mutation/recompute/rebuild leave chrome standing pinned");
    }

    // 5. Pure-read control: repeated op-207 reads move no
    //    standing count, dirty flag, arena length, node/style
    //    counts, or accounted bytes in either engine.
    {
        uint64_t page_bytes0 = hokka_ledger_doc_bytes(DOC_PAGE);
        uint64_t chrome_bytes0 = hokka_ledger_doc_bytes(DOC_CHROME);
        uint64_t page_styles0 = hokka_doc_state_op(DOC_STYLE_COUNT, DOC_PAGE, 0, 0, 0);
        uint64_t chrome_styles0 = hokka_doc_state_op(DOC_STYLE_COUNT, DOC_CHROME, 0, 0, 0);
        (void)hokka_doc_state_op(DOC_SEM_STANDING, DOC_PAGE, 0, 0, 0);
        (void)hokka_doc_state_op(DOC_SEM_STANDING, DOC_CHROME, 0, 0, 0);
        (void)hokka_doc_state_op(DOC_SEM_STANDING, DOC_PAGE, 7, 9, 123);
        check(hokka_doc_state_op(DOC_SEM_STANDING, DOC_PAGE, 0, 0, 0) == PAGE_SEM_BUILT &&
              hokka_doc_state_op(DOC_SEM_STANDING, DOC_CHROME, 0, 0, 0) == CHROME_SEM_BUILT &&
              hokka_doc_state_op(DOC_SEM_DIRTY, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_SEM_DIRTY, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_SEM_TEXT_LEN, DOC_PAGE, 0, 0, 0) == 28 &&
              hokka_doc_state_op(DOC_STYLE_COUNT, DOC_PAGE, 0, 0, 0) == page_styles0 &&
              hokka_doc_state_op(DOC_STYLE_COUNT, DOC_CHROME, 0, 0, 0) == chrome_styles0 &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) == page_nodes &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) == chrome_nodes &&
              hokka_ledger_doc_bytes(DOC_PAGE) == page_bytes0 &&
              hokka_ledger_doc_bytes(DOC_CHROME) == chrome_bytes0,
              "repeated standing reads never mutate counts, flags, arena, bytes or nodes");
    }

    // 6. Reset pin: `dom_reset` (routed LIFE_RESET) CLEARS
    //    `semantic` in the NAMED document only: op 207 answers 0
    //    there (dirty back to 1, arena 0, op 193 back to its
    //    0-semantic charge — page: scene 0 + 1 seeded style*88 =
    //    88, probe-verified), the other document pins exactly;
    //    a reload restamps only that document (fresh load stands
    //    unbuilt at 0 until its next build). Mirror image.
    {
        (void)hokka_doc_select(DOC_PAGE);
        uint64_t w = hokka_doc_lifecycle_op(LIFE_RESET, DOC_PAGE, 0, 0, 0);
        check(w == 1, "routed page RESET return remains 1 (pinned)");
        check(hokka_doc_state_op(DOC_SEM_STANDING, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_SEM_DIRTY, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_SEM_TEXT_LEN, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IR_BYTES, DOC_PAGE, 0, 0, 0) == 88,
              "page closed: semantic CLEARED (op 207 at 0, dirty 1, op 193 at 88 — dom_reset clears)");
        check(hokka_doc_state_op(DOC_SEM_STANDING, DOC_CHROME, 0, 0, 0) == CHROME_SEM_BUILT &&
              hokka_doc_state_op(DOC_SEM_DIRTY, DOC_CHROME, 0, 0, 0) == 0,
              "page reset leaves chrome standing pinned (3, clean)");
        check(legacy_load(kPageHtml) > 0, "page reloads (setup)");
        check(hokka_doc_state_op(DOC_SEM_STANDING, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_SEM_DIRTY, DOC_PAGE, 0, 0, 0) == 1,
              "reloaded page stands unbuilt again (0, dirty — fresh parse)");
        check(hokka_doc_state_op(DOC_SEM_COUNT, DOC_PAGE, 0, 0, 0) == PAGE_SEM_BUILT &&
              hokka_doc_state_op(DOC_SEM_STANDING, DOC_PAGE, 0, 0, 0) == PAGE_SEM_BUILT,
              "reloaded page builds to 5 under op 8 (pinned)");
        check(hokka_doc_state_op(DOC_SEM_STANDING, DOC_CHROME, 0, 0, 0) == CHROME_SEM_BUILT,
              "page reload leaves chrome standing pinned");

        (void)hokka_doc_select(DOC_CHROME);
        w = hokka_doc_lifecycle_op(LIFE_RESET, DOC_CHROME, 0, 0, 0);
        check(w == 1, "routed chrome RESET return remains 1 (pinned)");
        check(hokka_doc_state_op(DOC_SEM_STANDING, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_SEM_DIRTY, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_SEM_TEXT_LEN, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IR_BYTES, DOC_CHROME, 0, 0, 0) == 88,
              "chrome closed: semantic CLEARED (op 207 at 0, dirty 1, op 193 at 88 — dom_reset clears)");
        check(hokka_doc_state_op(DOC_SEM_STANDING, DOC_PAGE, 0, 0, 0) == PAGE_SEM_BUILT &&
              hokka_doc_state_op(DOC_SEM_DIRTY, DOC_PAGE, 0, 0, 0) == 0,
              "chrome reset leaves page standing pinned (5, clean)");
        check(legacy_load(kChromeHtml) > 0, "chrome reloads (setup)");
        check(hokka_doc_state_op(DOC_SEM_STANDING, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_SEM_DIRTY, DOC_CHROME, 0, 0, 0) == 1,
              "reloaded chrome stands unbuilt again (0, dirty — fresh parse)");
        check(hokka_doc_state_op(DOC_SEM_COUNT, DOC_CHROME, 0, 0, 0) == CHROME_SEM_BUILT &&
              hokka_doc_state_op(DOC_SEM_STANDING, DOC_CHROME, 0, 0, 0) == CHROME_SEM_BUILT,
              "reloaded chrome builds to 3 under op 8 (pinned)");
        check(hokka_doc_state_op(DOC_SEM_STANDING, DOC_PAGE, 0, 0, 0) == PAGE_SEM_BUILT,
              "chrome reload leaves page standing pinned");
        (void)hokka_doc_select(DOC_PAGE);
    }

    // 7. Legacy pin + refusals: numeric ops 0/1/8/37/61/193 and
    //    text op 0 stand untouched (re-pinned in legs 1/3/6);
    //    the selection-bound `hokka_semantic_count` keeps its
    //    BUILDING semantics (dirties the page first via set_attr,
    //    then the legacy count rebuilds under page selection:
    //    answers 5, dirty 0 after — while op 207 on the same
    //    dirtied page answered the standing 5 WITHOUT building);
    //    unknown doc_id answers 0 for op 207, an unknown op (999)
    //    answers 0 from either document, arg1/arg2/arg_bytes are
    //    IGNORED (far-out-of-range args still answer the standing
    //    count); none of the refusals mutates anything (standing
    //    counts, dirty flags and both accounted bytes pinned).
    {
        // Dirty the page again (standing records survive).
        uint64_t h1 = hokka_dom_get_by_id(slice_of("ph"));
        check(h1 != 0 && hokka_dom_set_attr(h1, slice_of("data-y"), slice_of("7")) == 1 &&
              hokka_doc_state_op(DOC_SEM_DIRTY, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_SEM_STANDING, DOC_PAGE, 0, 0, 0) == PAGE_SEM_BUILT,
              "dirtied page: op 207 answers standing 5 without building (setup + contrast)");
        (void)hokka_doc_select(DOC_PAGE);
        check(hokka_semantic_count() == PAGE_SEM_BUILT &&
              hokka_doc_state_op(DOC_SEM_DIRTY, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_SEM_STANDING, DOC_PAGE, 0, 0, 0) == PAGE_SEM_BUILT,
              "legacy hokka_semantic_count still BUILDs (answers 5, dirty cleared — pinned)");
        check(hokka_doc_state_op(DOC_SEM_STANDING, DOC_CHROME, 0, 0, 0) == CHROME_SEM_BUILT &&
              hokka_doc_state_op(DOC_SEM_DIRTY, DOC_CHROME, 0, 0, 0) == 0,
              "page legacy build leaves chrome standing pinned (3, clean)");

        uint64_t page_bytes = hokka_ledger_doc_bytes(DOC_PAGE);
        uint64_t chrome_bytes = hokka_ledger_doc_bytes(DOC_CHROME);
        check(hokka_doc_state_op(DOC_SEM_STANDING, DOC_UNKNOWN, 0, 0, 0) == 0,
              "op 207 with unknown doc_id answers 0");
        check(hokka_doc_state_op(999, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(999, DOC_CHROME, 0, 0, 0) == 0,
              "unknown numeric op 999 answers 0 from either document");
        check(hokka_doc_state_op(DOC_SEM_STANDING, DOC_PAGE, 4242, 99, 777) == PAGE_SEM_BUILT &&
              hokka_doc_state_op(DOC_SEM_STANDING, DOC_CHROME, 4242, 99, 777) == CHROME_SEM_BUILT,
              "arg1/arg2/arg_bytes ignored: far-out-of-range args still answer the standing count");
        check(hokka_doc_state_op(DOC_SEM_STANDING, DOC_PAGE, 0, 0, 0) == PAGE_SEM_BUILT &&
              hokka_doc_state_op(DOC_SEM_STANDING, DOC_CHROME, 0, 0, 0) == CHROME_SEM_BUILT &&
              hokka_doc_state_op(DOC_SEM_DIRTY, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_SEM_DIRTY, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_ledger_doc_bytes(DOC_PAGE) == page_bytes &&
              hokka_ledger_doc_bytes(DOC_CHROME) == chrome_bytes,
              "unknown-doc/op and ignored-arg standing reads mutate no counts, flags or bytes");
    }

    printf("RESULT %s\n", g_fail ? "FAIL" : "PASS");
    return g_fail ? 1 : 0;
}
