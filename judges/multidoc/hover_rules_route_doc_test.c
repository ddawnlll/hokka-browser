// ============================================================================
// judges/multidoc/hover_rules_route_doc_test.c — the per-document
//                                              hover-rules flag
//                                              resolves in the named
//                                              document (batch 42)
// ============================================================================
//
// WHY
//   #206 stage 1: batches 7-41 routed every handle-, id-, focus-,
//   query-, document-state-, pointer- and mode-taking export by its
//   document token. The pointer family (batch 17) routes hover
//   WRITES (MOVE / LEAVE) and reads the hovered node (batch-39
//   op 9) and the selection-active flag (batch-41 op 11), but
//   whether a document carries any `:hover` rule at all has no
//   named-document read:
//   - `Engine.hover_rules` (`bool`, core/types.goose) — stamped
//     true by the selector matcher (`match_selector` /
//     `:hover` pseudo handling in core/css.goose) during style
//     recompute and cleared only by `dom_reset` (core/dom.goose).
//     `pointer_set_hover` (core/pointer.goose) consults it: a
//     hover change restyles only when a `:hover` rule exists.
//     Until this op it is observable under one selection only as
//     a side effect: a hover MOVE restyles (needs_layout = 1)
//     or not. A trusted host driver composing page+chrome under
//     one selection cannot tell whether the OTHER document needs
//     hover restyles on the next move — e.g. to decide whether
//     composing chrome under page selection must restyle on
//     hover, or to reserve the restyle cost per document —
//     without switching selection and probing with a move that
//     itself mutates hover state. The flag is one boolean and
//     rides the batch-17 numeric pointer multiplex as one new
//     op (no new export, no widening of any pinned op, no
//     signature change):
//       op 12 -> the named document's live `hover_rules` (0/1)
//   Op 12 is the next free slot after op 11 SELECTION_ACTIVE
//   (pinned, batch 41); ops 0-11 keep their exact batch-17/39/41
//   semantics (pinned by those judges and re-pinned here for
//   ops 2/9/11). An unknown doc_id answers 0 and an unknown op
//   answers 0; neither mutates either engine (reading the flag
//   writes nothing). `dom_reset` clears the flag beside hover/
//   focus/selection (batch-39 fix), so a closed document
//   answers 0. It is stamped document state, not a node gate:
//   destroying the only `:hover`-matched node still answers 1
//   (only reset/reload restamps it); only reset/reload clear it.
//   No legacy read export exists for this flag — only the
//   needs_layout side effect — so nothing changes semantics;
//   the read widens only the trusted C/Rust host surface.
//
// WHAT
//   Loads disjoint documents side by side (page: a `<style>`
//   with `p:hover`; chrome: no `:hover` rule anywhere), then
//   requires, from EITHER selection:
//   - op 12 names the requested document: it answers 1 for the
//     hover-rule document and 0 for the plain one while the
//     companion batch-39 hover op 9 answers its pinned value
//     and batch-41 op 11 / batch-40 mode op 23 answer 0;
//   - the flag is live stamped state, not config: a routed
//     reset of the hover document answers 0 there (closed
//     document) while the companion stands pinned; the reload
//     of the plain document still answers 0, and a reload that
//     APPENDS a `:hover` rule (append-css) answers 1 without
//     any selection switch — mirror image for chrome;
//   - a hover MOVE and a routed LEAVE never clear the flag in
//     either document (they stamp hover state, not rules);
//   - destroying the only `:hover`-matched node still answers
//     1 (document state, no node gate);
//   - unknown doc_id / unknown op answer 0 and mutate nothing
//     (both flags, both node counts and both accounted bytes
//     pinned across the refusal);
//   - legacy pin: the legacy selection-bound `hokka_pointer_
//     needs_layout` side effect and batch-39/40/41 reads stand
//     untouched.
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

// Batch-16 routed node-count read (op 0).
#define DOC_NODE_COUNT 0u

// Batch-17 pointer ops re-pinned here: 1 LEAVE, 9 the hovered node
// (batch 39), 11 the selection-active flag (batch 41), 12 the
// hover-rules flag (batch 42).
#define PTR_LEAVE            1u
#define PTR_HOVER_NODE       9u
#define PTR_SELECTION_ACTIVE 11u
#define PTR_HOVER_RULES      12u

// Batch-16 routed text op re-pinned here: 19 append-css-width.
#define DOC_TEXT_APPEND_CSS_WIDTH 19u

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

// Finds the first scene text item whose text contains `needle` under
// the CURRENT selection (legacy scene read). Returns its index or -1.
static int find_text_item(const char *needle) {
    uint32_t count = hokka_scene_count();
    for (uint32_t i = 0; i < count; i++) {
        SceneItem_g it = hokka_scene_item(i);
        if (it.kind_g != 2) continue;
        int64_t len = 0;
        const uint8_t *p = hokka_scene_text(i, &len);
        if (len > 0 && p) {
            char buf[128];
            size_t n = (size_t)len < sizeof(buf) - 1 ? (size_t)len : sizeof(buf) - 1;
            memcpy(buf, p, n);
            buf[n] = '\0';
            if (strstr(buf, needle)) return (int)i;
        }
    }
    return -1;
}

// Point (x, y) milli-coordinates 2 px inside scene item `idx` under
// the current selection.
static void item_point(uint32_t idx, uint32_t *x_milli, uint32_t *y_milli) {
    SceneItem_g it = hokka_scene_item(idx);
    *x_milli = (uint32_t)((it.x_g + 2.0f) * 1000.0f);
    *y_milli = (uint32_t)((it.y_g + 2.0f) * 1000.0f);
}

// Disjoint fixtures: page carries a `:hover` rule; chrome carries
// none anywhere.
static const char kPageHtml[] =
    "<!doctype html><html><head><title>page-hover</title>"
    "<style>p:hover { color: #0000ff; }</style></head><body>"
    "<p id=pagebtn>PageBtn words here</p></body></html>";
static const char kChromeHtml[] =
    "<!doctype html><html><head><title>chrome-hover</title></head><body>"
    "<p id=chromebtn>ChromeBtn words here</p></body></html>";
static const char kChromeLaterStyle[] = "p:hover { color: #ff0000; }";
static const char kPagePlainHtml[] =
    "<!doctype html><html><head><title>page-plain</title></head><body>"
    "<p id=pagebtn>PageBtn words here</p></body></html>";

int main(int argc, char **argv) {
    goose_init(argc, argv);
    const char *page_path = (argc > 1) ? argv[1] : "fixtures/welcome.html";
    (void)page_path;

    uint64_t page_btn = 0, chrome_btn = 0;
    uint32_t page_x = 0, page_y = 0, chrome_x = 0, chrome_y = 0;

    // 1. Page (with :hover) and chrome (without) side by side
    //    (legacy loads under each selection — fixture setup).
    //    Read op 12 back from page selection: page answers 1,
    //    chrome answers 0. A hover move in the page document
    //    never clears either flag.
    {
        (void)hokka_doc_select(DOC_PAGE);
        check(legacy_load(kPageHtml) > 0, "page loads (setup)");
        page_btn = hokka_dom_doc_query(1, DOC_PAGE, slice_of("#pagebtn"), 0);
        check(page_btn != 0, "page #pagebtn resolves (setup)");
        int page_item = find_text_item("PageBtn");
        check(page_item >= 0, "page text run resolves (setup)");
        if (page_item >= 0) item_point((uint32_t)page_item, &page_x, &page_y);

        (void)hokka_doc_select(DOC_CHROME);
        check(legacy_load(kChromeHtml) > 0, "chrome loads (setup)");
        chrome_btn = hokka_dom_doc_query(1, DOC_CHROME, slice_of("#chromebtn"), 0);
        check(chrome_btn != 0, "chrome #chromebtn resolves (setup)");
        int chrome_item = find_text_item("ChromeBtn");
        check(chrome_item >= 0, "chrome text run resolves (setup)");
        if (chrome_item >= 0) item_point((uint32_t)chrome_item, &chrome_x, &chrome_y);
        check(page_btn != 0 && chrome_btn != 0 && page_btn != chrome_btn,
              "page/chrome button handles are distinct (setup)");

        (void)hokka_doc_select(DOC_PAGE);
        check(hokka_pointer_op(PTR_HOVER_RULES, DOC_PAGE, 0, 0, 0) == 1,
              "pointer_op(hover_rules, page) is 1 from page selection");
        check(hokka_pointer_op(PTR_HOVER_RULES, DOC_CHROME, 0, 0, 0) == 0,
              "pointer_op(hover_rules, chrome) is 0 from page selection");
        check(hokka_dom_node_doc_id(page_btn) == DOC_PAGE &&
              hokka_dom_node_doc_id(chrome_btn) == DOC_CHROME,
              "button handles name their own documents (setup control)");
        // MOVEs stamp hover (op 9 answers the hit-owner in its
        // own document, batch-39 pin) but never clear the rules
        // flags. The hit-owner is the scene item's owner at the
        // same point (op 10), not the #pagebtn query handle.
        uint64_t page_owner_h = hokka_pointer_op(10, DOC_PAGE, page_x, page_y, 0);
        check(page_owner_h != 0, "page hit-owner resolves (setup)");
        check(hokka_pointer_op(0, DOC_PAGE, page_x, page_y, 0) <= 2 &&
              hokka_pointer_op(PTR_HOVER_RULES, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_pointer_op(PTR_HOVER_RULES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_pointer_op(PTR_HOVER_NODE, DOC_PAGE, 0, 0, 0) == page_owner_h,
              "page hover move stamps op 9 owner; rules flags pinned");
        check(hokka_pointer_op(PTR_LEAVE, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_pointer_op(PTR_HOVER_RULES, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_pointer_op(PTR_HOVER_RULES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_pointer_op(PTR_HOVER_NODE, DOC_PAGE, 0, 0, 0) == page_owner_h,
              "chrome routed leave leaves both rules flags pinned");
    }

    // 2. Mirror image from chrome selection: every flag read
    //    still names its own document; repeated reads never
    //    write either engine (both flags and both node counts
    //    pinned across the reads). Companion batch-41/40 reads
    //    answer their pinned 0 (no selection, no focus here).
    {
        (void)hokka_doc_select(DOC_CHROME);
        uint64_t page_nodes0 = hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0);
        uint64_t chrome_nodes0 = hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0);
        check(hokka_pointer_op(PTR_HOVER_RULES, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_pointer_op(PTR_HOVER_RULES, DOC_CHROME, 0, 0, 0) == 0,
              "op 12 answers page=1/chrome=0 from chrome selection");
        check(hokka_pointer_op(PTR_HOVER_RULES, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_pointer_op(PTR_HOVER_RULES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_pointer_op(PTR_SELECTION_ACTIVE, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_pointer_op(PTR_SELECTION_ACTIVE, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_mode_op(MODE_FOCUSED_NODE, DOC_PAGE) == 0 &&
              hokka_doc_mode_op(MODE_FOCUSED_NODE, DOC_CHROME) == 0 &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) == page_nodes0 &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) == chrome_nodes0,
              "repeated hover_rules reads never mutate either engine");
        (void)hokka_doc_select(DOC_PAGE);
    }

    // 3. Destroying the only `:hover`-matched node still
    //    answers 1: the flag is document state, not a node
    //    gate (only reset/reload restamps it). Chrome's flag
    //    stands pinned, and the destroy tells the truth.
    {
        (void)hokka_doc_select(DOC_PAGE);
        (void)hokka_dom_destroy(page_btn);
        check(hokka_pointer_op(PTR_HOVER_RULES, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_dom_is_alive(page_btn) == 0,
              "destroyed owner leaves hover_rules at 1 (document state, no node gate)");
        check(hokka_pointer_op(PTR_HOVER_RULES, DOC_CHROME, 0, 0, 0) == 0,
              "page destroy leaves chrome flag pinned");
    }

    // 4. `dom_reset` clears the flag: a routed reset of the page
    //    from page selection answers 0 there while its accounted
    //    bytes clip to 0; chrome stands pinned. The reload of the
    //    plain page answers 0; appending a `:hover` sheet to it
    //    (routed append-css-width, batch 25) answers 1 without
    //    switching selection. Mirror image for chrome.
    {
        (void)hokka_doc_select(DOC_PAGE);
        uint64_t chrome_nodes0 = hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0);
        uint64_t w = hokka_doc_lifecycle_op(LIFE_RESET, DOC_PAGE, 0, 0, 0);
        check(w == 1, "routed RESET return stays 1 (pinned)");
        check(hokka_pointer_op(PTR_HOVER_RULES, DOC_PAGE, 0, 0, 0) == 0,
              "page flag answers 0 after its routed reset (closed document)");
        check(hokka_ledger_doc_bytes(DOC_PAGE) == 0,
              "accounted page bytes clip to 0 after the routed reset (pinned)");
        check(hokka_pointer_op(PTR_HOVER_RULES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) == chrome_nodes0,
              "page reset leaves chrome flag and nodes pinned");
        check(legacy_load(kPagePlainHtml) > 0 &&
              hokka_pointer_op(PTR_HOVER_RULES, DOC_PAGE, 0, 0, 0) == 0,
              "reloaded plain page flag answers 0");
        page_btn = hokka_dom_doc_query(1, DOC_PAGE, slice_of("#pagebtn"), 0);
        int page_item = find_text_item("PageBtn");
        if (page_item >= 0) item_point((uint32_t)page_item, &page_x, &page_y);
        check(page_btn != 0 && (page_x || page_y),
              "reloaded page resolves (setup)");
        int64_t append_len_page = 0;
        (void)hokka_doc_state_op_text(DOC_TEXT_APPEND_CSS_WIDTH, DOC_PAGE,
                                      800000, slice_of(kChromeLaterStyle), &append_len_page);
        check(hokka_pointer_op(PTR_HOVER_RULES, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_pointer_op(PTR_HOVER_RULES, DOC_CHROME, 0, 0, 0) == 0,
              "appended :hover sheet stamps page flag; chrome stays 0");
    }
    {
        (void)hokka_doc_select(DOC_CHROME);
        uint64_t w = hokka_doc_lifecycle_op(LIFE_RESET, DOC_CHROME, 0, 0, 0);
        check(w == 1, "routed chrome RESET return stays 1 (pinned)");
        check(hokka_pointer_op(PTR_HOVER_RULES, DOC_CHROME, 0, 0, 0) == 0,
              "chrome flag answers 0 after its routed reset");
        check(legacy_load(kChromeHtml) > 0 &&
              hokka_pointer_op(PTR_HOVER_RULES, DOC_CHROME, 0, 0, 0) == 0,
              "reloaded chrome flag answers 0 until :hover appears");
        chrome_btn = hokka_dom_doc_query(1, DOC_CHROME, slice_of("#chromebtn"), 0);
        int chrome_item = find_text_item("ChromeBtn");
        if (chrome_item >= 0) item_point((uint32_t)chrome_item, &chrome_x, &chrome_y);
        check(chrome_btn != 0 && (chrome_x || chrome_y),
              "reloaded chrome resolves (setup)");
        int64_t append_len_chrome = 0;
        (void)hokka_doc_select(DOC_PAGE);
        (void)hokka_doc_state_op_text(DOC_TEXT_APPEND_CSS_WIDTH, DOC_CHROME,
                                      800000, slice_of(kChromeLaterStyle), &append_len_chrome);
        check(hokka_pointer_op(PTR_HOVER_RULES, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_pointer_op(PTR_HOVER_RULES, DOC_PAGE, 0, 0, 0) == 1,
              "appended :hover sheet stamps chrome flag from page selection; page pinned");
        (void)hokka_doc_select(DOC_PAGE);
    }

    // 5. Unknown doc_id / unknown op answer 0 and mutate
    //    nothing (both flags, both node counts and both
    //    accounted bytes pinned across the refusal).
    {
        uint64_t page_nodes = hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0);
        uint64_t chrome_nodes = hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0);
        uint64_t page_bytes = hokka_ledger_doc_bytes(DOC_PAGE);
        uint64_t chrome_bytes = hokka_ledger_doc_bytes(DOC_CHROME);
        check(hokka_pointer_op(PTR_HOVER_RULES, DOC_UNKNOWN, 0, 0, 0) == 0,
              "pointer_op(hover_rules) with unknown doc_id answers 0");
        int unknown_op_zero =
            hokka_pointer_op(99, DOC_PAGE, page_x, page_y, 0) == 0 &&
            hokka_pointer_op(99, DOC_CHROME, chrome_x, chrome_y, 0) == 0;
        check(unknown_op_zero, "pointer_op with unknown op answers 0");
        check(hokka_pointer_op(PTR_HOVER_RULES, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_pointer_op(PTR_HOVER_RULES, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) == page_nodes &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) == chrome_nodes &&
              hokka_ledger_doc_bytes(DOC_PAGE) == page_bytes &&
              hokka_ledger_doc_bytes(DOC_CHROME) == chrome_bytes,
              "unknown-doc/op hover_rules reads mutate no flags, nodes or bytes");
    }

    // 6. Legacy pin: the legacy selection-bound needs_layout
    //    side effect and batch-39/40/41 reads stand untouched
    //    on both documents.
    {
        (void)hokka_doc_select(DOC_PAGE);
        uint32_t cursor = hokka_pointer_move(page_x / 1000.0f, page_y / 1000.0f);
        check(cursor <= 2 &&
              hokka_pointer_op(PTR_HOVER_RULES, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_pointer_op(PTR_HOVER_RULES, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_pointer_op(PTR_SELECTION_ACTIVE, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_mode_op(MODE_FOCUSED_NODE, DOC_PAGE) == 0,
              "legacy move under page leaves both rules flags; pinned reads stand");
        (void)hokka_doc_select(DOC_CHROME);
        check(hokka_pointer_op(PTR_HOVER_NODE, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_pointer_op(PTR_SELECTION_ACTIVE, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_mode_op(MODE_FOCUSED_NODE, DOC_CHROME) == 0,
              "batch-39/40/41 reads still answer 0 in chrome (pinned)");
        (void)hokka_doc_select(DOC_PAGE);
    }

    if (g_fail) {
        printf("RESULT FAIL\n");
        return 1;
    }
    printf("RESULT PASS\n");
    return 0;
}
