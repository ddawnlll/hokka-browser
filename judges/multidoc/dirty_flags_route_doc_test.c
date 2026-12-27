// ============================================================================
// judges/multidoc/dirty_flags_route_doc_test.c — the per-document
//                                              dirty flags resolve in
//                                              the named document
//                                              (batch 43)
// ============================================================================
//
// WHY
//   #206 stage 1: batches 7-42 routed every handle-, id-, focus-,
//   query-, document-state-, pointer- and mode-taking export by its
//   document token. The three dirty flags have NO named-document
//   read at all:
//   - `Engine.scene_dirty` (`bool`, core/types.goose) — stamped true
//     by every DOM/CSS mutation and by style recompute
//     (`css_compute_styles`, core/css.goose) and cleared only by
//     `layout_document` (core/layout.goose). Its only reads are the
//     coalesce checks in `hokka_layout__doc` /
//     `hokka_recompute_and_layout__doc` (core/hokka.goose) and the
//     selection-bound `hokka_pointer_needs_layout`
//     (`if eng.scene_dirty { 1 }` in core/pointer.goose, routed as
//     pointer op 2 since batch 17) — so a host composing page+chrome
//     under one selection can observe the OTHER document's scene
//     flag only by switching selection, or through a pointer op
//     whose name lies about what it reads.
//   - `Engine.style_dirty` — stamped true by every mutation that
//     needs a style pass and cleared only by `css_compute_styles`.
//     Observed today only as the *effect* of a coalesced
//     recompute/layout call, never as a value.
//   - `Engine.semantic_dirty` — stamped true beside the other two
//     on mutation and by a style recompute, cleared only by
//     `ensure_semantic` (core/semantic.goose) when a consumer asks.
//     Observed today only through the batch-16 semantic-count reads,
//     which rebuild (and therefore clear it) as a side effect of
//     answering — so they can never report a still-dirty document.
//   A trusted host driver composing both documents under one
//   selection cannot tell whether the OTHER document needs a
//   relayout, a restyle, or a semantic rebuild — e.g. to decide
//   whether painting chrome under page selection must relayout
//   first — without switching selection and probing, and probing
//   with a layout/semantic read consumes the very flag it meant to
//   observe. The three flags are one boolean each and ride the
//   batch-16 numeric document-state multiplex as three new ops
//   (no new export, no widening of any pinned op, no signature
//   change):
//       op 35 -> the named document's live `scene_dirty` (0/1)
//       op 36 -> the named document's live `style_dirty` (0/1)
//       op 37 -> the named document's live `semantic_dirty` (0/1)
//   Ops 35-37 are the next free slots after op 34 RECOMPUTE_HEIGHT
//   (pinned, batch 27); ops 0-34 keep their exact semantics
//   (pinned by the batch-16/19/27 judges and re-pinned here for
//   ops 0/8/20/29 and pointer ops 2/11/12). An unknown doc_id
//   answers 0 and an unknown op answers 0; neither mutates either
//   engine (reading a flag writes nothing — op 8's
//   ensure_semantic is NOT invoked here). Unlike the batch-41/42
//   flags, `dom_reset` STANDS all three true (a closed document
//   still needs its first style/layout/semantic pass), so a closed
//   document answers 1/1/1. No new legacy read export exists for
//   style/semantic dirtiness (scene dirtiness rides the
//   selection-bound needs_layout side effect), so nothing changes
//   semantics; the reads widen only the trusted C/Rust host
//   surface.
//
// WHAT
//   Loads disjoint documents side by side (page: <p id=pagebtn>,
//   chrome: <p id=chromebtn>), then requires, from EITHER selection:
//   - ops 35-37 name the requested document: after a full load
//     both documents stand at scene=0/style=0/semantic=1 (layout
//     cleared scene+style, semantic rebuild never ran yet), and
//     the pinned pointer op 2 agrees with op 35 in both documents;
//   - the tuple is live state, not config: a routed css-add
//     (text op 11) on page alone stands page at 1/1/0 while chrome
//     stands pinned at 0/0/1; a routed recompute (op 29) on page
//     alone consumes page to 0/0/1;
//   - a routed parse-only (lifecycle text op 1) on chrome alone
//     stands chrome at 1/1/1 — the only writer that dirties all
//     three flag columns at once besides reset;
//   - a DOM mutation (legacy set_attr on the chrome handle under
//     page selection) dirties only the handle's document to 1/1/1;
//   - `ensure_semantic` consumes only the semantic column: the
//     routed semantic count (op 8) on page clears page semantic to
//     0 and leaves scene/style and chrome untouched (pinning that
//     op 8 still rebuilds, and that ops 35-37 do not);
//   - `dom_reset` stands all three true: a routed reset of page
//     answers 1/1/1 there with accounted bytes clipping to 0 while
//     chrome stands pinned; the reload answers 0/0/1 (mirror image
//     for chrome);
//   - unknown doc_id / unknown op answer 0 and mutate nothing
//     (both tuples, both node counts and both accounted bytes
//     pinned across the refusal);
//   - legacy pin: the legacy selection-bound needs_layout, the
//     batch-17 pointer ops 2/11/12 and batch-40 focused-node reads
//     stand untouched.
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

// Batch-18 routed lifecycle text op used here: parse-only.
#define LIFE_TEXT_PARSE_ONLY 1u

// Batch-16 routed document-state ops re-pinned / extended here:
// 0 node count, 8 semantic count, 20 layout, 29 recompute-and-
// layout; 35 scene-dirty, 36 style-dirty, 37 semantic-dirty
// (batch 43).
#define DOC_NODE_COUNT     0u
#define DOC_SEMANTIC_COUNT 8u
#define DOC_LAYOUT         20u
#define DOC_RECOMPUTE      29u
#define DOC_SCENE_DIRTY    35u
#define DOC_STYLE_DIRTY    36u
#define DOC_SEM_DIRTY      37u

// Batch-16 routed text op used here: 11 css-add.
#define DOC_TEXT_CSS_ADD 11u

// Batch-17 pointer ops re-pinned here: 2 needs-layout (the pinned
// scene_dirty side effect), 11 selection-active (batch 41), 12
// hover-rules (batch 42).
#define PTR_NEEDS_LAYOUT     2u
#define PTR_SELECTION_ACTIVE 11u
#define PTR_HOVER_RULES      12u

// Batch-40 doc-mode op re-pinned here: 23 focused node.
#define MODE_FOCUSED_NODE 23u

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

// Legacy load of `html` into the selected document (fixture setup only).
static uint32_t legacy_load(const char *html) {
    hokka_doc_reset();
    return hokka_load_html(slice_of(html), 800.0f);
}

// Disjoint fixtures: each document carries one named paragraph.
static const char kPageHtml[] =
    "<!doctype html><html><head><title>page-dirty</title></head><body>"
    "<p id=pagebtn>PageBtn words here</p></body></html>";
static const char kChromeHtml[] =
    "<!doctype html><html><head><title>chrome-dirty</title></head><body>"
    "<p id=chromebtn>ChromeBtn words here</p></body></html>";
static const char kChromeCss[] = "p { color: #ff0000; }";

// Reads the (scene, style, semantic) dirty tuple of one document
// through ops 35-37. Pure reads: none of the three flags moves.
static void dirty_tuple(uint32_t doc_id, uint64_t *scene, uint64_t *style,
                        uint64_t *semantic) {
    *scene = hokka_doc_state_op(DOC_SCENE_DIRTY, doc_id, 0, 0, 0);
    *style = hokka_doc_state_op(DOC_STYLE_DIRTY, doc_id, 0, 0, 0);
    *semantic = hokka_doc_state_op(DOC_SEM_DIRTY, doc_id, 0, 0, 0);
}

// True when `doc_id` stands at the expected dirty tuple.
static int tuple_is(uint32_t doc_id, uint64_t scene, uint64_t style,
                    uint64_t semantic) {
    uint64_t s = 0, t = 0, m = 0;
    dirty_tuple(doc_id, &s, &t, &m);
    return s == scene && t == style && m == semantic;
}

int main(int argc, char **argv) {
    goose_init(argc, argv);
    const char *page_path = (argc > 1) ? argv[1] : "fixtures/welcome.html";
    (void)page_path;

    uint64_t page_btn = 0, chrome_btn = 0;

    // 1. Page and chrome side by side (legacy loads under each
    //    selection — fixture setup). A full load runs parse, style
    //    recompute and layout, so both documents stand at
    //    scene=0/style=0/semantic=1: the semantic rebuild has not
    //    run yet in either. Read ops 35-37 back from page
    //    selection; the pinned pointer op 2 agrees with op 35.
    {
        (void)hokka_doc_select(DOC_PAGE);
        check(legacy_load(kPageHtml) > 0, "page loads (setup)");
        page_btn = hokka_dom_doc_query(1, DOC_PAGE, slice_of("#pagebtn"), 0);
        check(page_btn != 0, "page #pagebtn resolves (setup)");

        (void)hokka_doc_select(DOC_CHROME);
        check(legacy_load(kChromeHtml) > 0, "chrome loads (setup)");
        chrome_btn = hokka_dom_doc_query(1, DOC_CHROME, slice_of("#chromebtn"), 0);
        check(chrome_btn != 0, "chrome #chromebtn resolves (setup)");
        check(page_btn != 0 && chrome_btn != 0 && page_btn != chrome_btn,
              "page/chrome button handles are distinct (setup)");

        (void)hokka_doc_select(DOC_PAGE);
        check(tuple_is(DOC_PAGE, 0, 0, 1),
              "page dirty tuple is scene=0/style=0/semantic=1 after load");
        check(tuple_is(DOC_CHROME, 0, 0, 1),
              "chrome dirty tuple is scene=0/style=0/semantic=1 after load");
        check(hokka_pointer_op(PTR_NEEDS_LAYOUT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_pointer_op(PTR_NEEDS_LAYOUT, DOC_CHROME, 0, 0, 0) == 0,
              "pointer op 2 agrees with op 35 in both documents (pinned)");
        check(hokka_dom_node_doc_id(page_btn) == DOC_PAGE &&
              hokka_dom_node_doc_id(chrome_btn) == DOC_CHROME,
              "button handles name their own documents (setup control)");
    }

    // 2. Mirror image from chrome selection: every tuple read
    //    still names its own document; repeated reads never write
    //    either engine (both tuples and both node counts pinned
    //    across the reads — in particular ops 35-37 do NOT run
    //    ensure_semantic, so semantic stays 1).
    {
        (void)hokka_doc_select(DOC_CHROME);
        uint64_t page_nodes0 = hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0);
        uint64_t chrome_nodes0 = hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0);
        check(tuple_is(DOC_PAGE, 0, 0, 1) && tuple_is(DOC_CHROME, 0, 0, 1),
              "ops 35-37 answer both tuples from chrome selection");
        check(tuple_is(DOC_PAGE, 0, 0, 1) && tuple_is(DOC_CHROME, 0, 0, 1) &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) == page_nodes0 &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) == chrome_nodes0,
              "repeated dirty reads never mutate either engine");
        (void)hokka_doc_select(DOC_PAGE);
    }

    // 3. A routed css-add (text op 11, batch 16) on page alone
    //    dirties page scene+style (its semantic flag was already
    //    1 from load, so the tuple reads 1/1/1) while chrome
    //    stands pinned; a routed recompute (op 29) on page alone
    //    consumes page scene+style back to 0/0/1. The legacy
    //    needs_layout side effect tracks op 35 throughout.
    {
        int64_t append_len_page = 0;
        (void)hokka_doc_state_op_text(DOC_TEXT_CSS_ADD, DOC_PAGE, 0,
                                      slice_of(kChromeCss), &append_len_page);
        check(tuple_is(DOC_PAGE, 1, 1, 1),
              "routed css-add stands page at scene=1/style=1/semantic=1");
        check(tuple_is(DOC_CHROME, 0, 0, 1) &&
              hokka_pointer_op(PTR_NEEDS_LAYOUT, DOC_CHROME, 0, 0, 0) == 0,
              "page css-add leaves chrome tuple and needs_layout pinned");
        check(hokka_doc_state_op(DOC_RECOMPUTE, DOC_PAGE, 800000, 0, 0) > 0,
              "routed recompute(page) lays out (pinned op 29)");
        check(tuple_is(DOC_PAGE, 0, 0, 1),
              "routed recompute consumes page to scene=0/style=0/semantic=1");
        check(hokka_pointer_op(PTR_NEEDS_LAYOUT, DOC_PAGE, 0, 0, 0) == 0,
              "pointer op 2 agrees after the recompute (pinned)");
    }

    // 4. A routed parse-only (lifecycle text op 1, batch 18) on
    //    chrome alone stands chrome at 1/1/1 — parse stamps all
    //    three — while page stands pinned; a routed layout
    //    (op 20) on chrome alone consumes chrome scene only
    //    (layout clears scene_dirty; style was never dirtied by
    //    the parse's own pass... chrome style reads 0 because
    //    parse_html_into_eng leaves style_dirty stamped and no
    //    style pass ran — layout_document does not clear
    //    style_dirty, so the tuple after layout is 0/1/1).
    {
        int64_t parse_len = 0;
        (void)hokka_doc_lifecycle_op_text(LIFE_TEXT_PARSE_ONLY, DOC_CHROME,
                                          0, 0, slice_of(kChromeHtml), &parse_len);
        check(tuple_is(DOC_CHROME, 1, 1, 1),
              "routed parse-only stands chrome at scene=1/style=1/semantic=1");
        check(tuple_is(DOC_PAGE, 0, 0, 1),
              "chrome parse-only leaves page tuple pinned");
        check(hokka_doc_state_op(DOC_LAYOUT, DOC_CHROME, 800000, 0, 0) > 0,
              "routed layout(chrome) lays out (pinned op 20)");
        check(tuple_is(DOC_CHROME, 0, 1, 1),
              "routed layout consumes chrome scene only (0/1/1)");
        check(tuple_is(DOC_PAGE, 0, 0, 1),
              "chrome layout leaves page tuple pinned");
    }

    // 5. A DOM mutation through the legacy handle-routed set_attr
    //    on the chrome paragraph (under PAGE selection) dirties
    //    only chrome, to 1/1/1. Then the routed semantic count
    //    (op 8) on page consumes only page's semantic column:
    //    page stands 0/0/0, scene/style untouched, chrome pinned.
    //    (Op 8 still rebuilds via ensure_semantic — pinned — which
    //    is exactly why ops 35-37 needed a non-consuming read.)
    {
        check(hokka_dom_set_attr(chrome_btn, slice_of("title"),
                                 slice_of("chrome-dirty")) == 1,
              "legacy set_attr on chrome handle returns 1 (setup)");
        check(tuple_is(DOC_CHROME, 1, 1, 1),
              "chrome mutation stands chrome at 1/1/1 from page selection");
        check(tuple_is(DOC_PAGE, 0, 0, 1),
              "chrome mutation leaves page tuple pinned");
        check(hokka_doc_state_op(DOC_SEMANTIC_COUNT, DOC_PAGE, 0, 0, 0) > 0,
              "routed semantic count(page) rebuilds (pinned op 8)");
        check(tuple_is(DOC_PAGE, 0, 0, 0),
              "semantic count consumes page semantic only (0/0/0)");
        check(tuple_is(DOC_CHROME, 1, 1, 1),
              "page semantic count leaves chrome tuple pinned");
    }

    // 6. `dom_reset` stands all three true: a routed reset of the
    //    page from page selection answers 1/1/1 there while its
    //    accounted bytes clip to 0; chrome stands pinned. The
    //    reload answers 0/0/1. Mirror image for chrome.
    {
        (void)hokka_doc_select(DOC_PAGE);
        uint64_t chrome_nodes0 = hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0);
        uint64_t w = hokka_doc_lifecycle_op(LIFE_RESET, DOC_PAGE, 0, 0, 0);
        check(w == 1, "routed RESET return stays 1 (pinned)");
        check(tuple_is(DOC_PAGE, 1, 1, 1),
              "page tuple stands 1/1/1 after its routed reset (closed document)");
        check(hokka_ledger_doc_bytes(DOC_PAGE) == 0,
              "accounted page bytes clip to 0 after the routed reset (pinned)");
        check(tuple_is(DOC_CHROME, 1, 1, 1) &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) == chrome_nodes0,
              "page reset leaves chrome tuple and nodes pinned");
        check(legacy_load(kPageHtml) > 0 && tuple_is(DOC_PAGE, 0, 0, 1),
              "reloaded page tuple answers 0/0/1");
        page_btn = hokka_dom_doc_query(1, DOC_PAGE, slice_of("#pagebtn"), 0);
        check(page_btn != 0, "reloaded page resolves (setup)");
    }
    {
        (void)hokka_doc_select(DOC_CHROME);
        uint64_t w = hokka_doc_lifecycle_op(LIFE_RESET, DOC_CHROME, 0, 0, 0);
        check(w == 1, "routed chrome RESET return stays 1 (pinned)");
        check(tuple_is(DOC_CHROME, 1, 1, 1),
              "chrome tuple stands 1/1/1 after its routed reset");
        check(legacy_load(kChromeHtml) > 0 && tuple_is(DOC_CHROME, 0, 0, 1),
              "reloaded chrome tuple answers 0/0/1");
        chrome_btn = hokka_dom_doc_query(1, DOC_CHROME, slice_of("#chromebtn"), 0);
        check(chrome_btn != 0 && tuple_is(DOC_PAGE, 0, 0, 1),
              "reloaded chrome resolves; page tuple pinned");
        (void)hokka_doc_select(DOC_PAGE);
    }

    // 7. Unknown doc_id / unknown op answer 0 and mutate nothing
    //    (both tuples, both node counts and both accounted bytes
    //    pinned across the refusal).
    {
        uint64_t page_nodes = hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0);
        uint64_t chrome_nodes = hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0);
        uint64_t page_bytes = hokka_ledger_doc_bytes(DOC_PAGE);
        uint64_t chrome_bytes = hokka_ledger_doc_bytes(DOC_CHROME);
        check(hokka_doc_state_op(DOC_SCENE_DIRTY, DOC_UNKNOWN, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_STYLE_DIRTY, DOC_UNKNOWN, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_SEM_DIRTY, DOC_UNKNOWN, 0, 0, 0) == 0,
              "ops 35-37 with unknown doc_id answer 0");
        int unknown_op_zero =
            hokka_doc_state_op(99, DOC_PAGE, 0, 0, 0) == 0 &&
            hokka_doc_state_op(99, DOC_CHROME, 0, 0, 0) == 0;
        check(unknown_op_zero, "doc_state_op with unknown op answers 0");
        check(tuple_is(DOC_PAGE, 0, 0, 1) && tuple_is(DOC_CHROME, 0, 0, 1) &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) == page_nodes &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) == chrome_nodes &&
              hokka_ledger_doc_bytes(DOC_PAGE) == page_bytes &&
              hokka_ledger_doc_bytes(DOC_CHROME) == chrome_bytes,
              "unknown-doc/op dirty reads mutate no tuples, nodes or bytes");
    }

    // 8. Legacy pin: the legacy selection-bound needs_layout and
    //    batch-41/42 pointer flags and batch-40 focused-node reads
    //    stand untouched on both documents.
    {
        (void)hokka_doc_select(DOC_PAGE);
        check(hokka_pointer_needs_layout() == 0,
              "legacy needs_layout under page answers 0 (pinned)");
        check(hokka_pointer_op(PTR_SELECTION_ACTIVE, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_pointer_op(PTR_HOVER_RULES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_mode_op(MODE_FOCUSED_NODE, DOC_PAGE) == 0,
              "batch-41/42/40 reads still answer 0 in page (pinned)");
        (void)hokka_doc_select(DOC_CHROME);
        check(hokka_pointer_needs_layout() == 0 &&
              hokka_pointer_op(PTR_SELECTION_ACTIVE, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_pointer_op(PTR_HOVER_RULES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_mode_op(MODE_FOCUSED_NODE, DOC_CHROME) == 0,
              "legacy needs_layout and batch-41/42/40 reads still answer 0 in chrome (pinned)");
        (void)hokka_doc_select(DOC_PAGE);
    }

    if (g_fail) {
        printf("RESULT FAIL\n");
        return 1;
    }
    printf("RESULT PASS\n");
    return 0;
}
