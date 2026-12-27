// ============================================================================
// judges/multidoc/selection_active_route_doc_test.c — the per-document
//                                              selection-active flag
//                                              resolves in the named
//                                              document (batch 41)
// ============================================================================
//
// WHY
//   #206 stage 1: batches 7-40 routed every handle-, id-, focus-,
//   query-, document-state-, pointer- and mode-taking export by its
//   document token. The pointer family (batch 17) routes every
//   selection WRITE (SELECT_CLICK / BEGIN_SELECT / EXTEND_SELECT /
//   SELECTION_ALL / SELECTION_CLEAR) and reads the rect count
//   (op 8) and the selected text (text op 3), but whether a
//   selection is ACTIVE at all has no named-document read:
//   - `Engine.sel_active` (`bool`, core/types.goose) — the text
//     selection flag, stamped true by every selection-begin body
//     (`hokka_pointer_select_click__doc`, `select_word_at`,
//     `select_section_at`, `hokka_selection_all__doc`,
//     core/pointer.goose) and cleared by `selection_clear` on a
//     reflow, a miss-click or a routed SELECTION_CLEAR — is
//     observable under one selection only as a side effect: the
//     rect count answers 0 for an active zero-width caret
//     (`rebuild_sel_rects` pushes no rect when `e <= s`), and the
//     text answers "" for an empty-but-active selection. A trusted
//     host driver composing page+chrome under one selection cannot
//     tell whether the chrome document holds an active selection
//     (e.g. to enable Copy, or to preserve it across a reflow) —
//     it must switch selection and probe rect count/text, which
//     cannot distinguish "no selection" from "active caret".
//     The flag is one boolean and rides the batch-17 numeric
//     pointer multiplex as one new op (no new export, no widening
//     of any pinned op, no signature change):
//       op 11 -> the named document's live `sel_active` (0/1)
//   Op 11 is the next free slot after op 10 HIT_TEST_OWNER (pinned);
//   ops 0-10 keep their exact batch-17/39 semantics (pinned by the
//   batch-17/39 judges and re-pinned here for ops 8/9). An unknown
//   doc_id answers 0 and an unknown op answers 0; neither mutates
//   either engine (reading the flag writes nothing). `dom_reset`
//   clears the selection state beside hover/focus (batch-39 fix),
//   so a closed document answers 0. No legacy read export exists
//   for this flag — only the legacy selection-bound writes — so
//   nothing changes semantics; the read widens only the trusted
//   C/Rust host surface.
//
// WHAT
//   Loads disjoint text documents side by side (page: <p id=pagebtn>
//   "PageBtn words"; chrome: <p id=chromebtn> "ChromeBtn words"),
//   begins a selection in each through the routed BEGIN_SELECT,
//   then requires, from EITHER selection:
//   - op 11 names the requested document: it answers 1 for that
//     document (active caret included — rect count may still
//     answer 0) while the companion batch-17 rect-count op 8 and
//     batch-39 hover op 9 answer their pinned values;
//   - a routed SELECTION_CLEAR clears only the named document's
//     flag: the other document's flag, text and node counts stand
//     pinned (mirror image for chrome);
//   - a routed begin-select MISS clears only the named document's
//     flag (the pinned click-miss body clears the selection);
//   - destroying the selected text's owner node still answers 1
//     (the flag is document state, not a node gate — the host
//     clears on reflow; only reset/clear/miss clear it);
//   - `dom_reset` clears the flag: a routed reset of the page
//     answers 0 there while its accounted bytes clip to 0, and
//     the reload answers 0 until the next begin-select — chrome's
//     flag stands pinned (mirror image from chrome selection on
//     chrome reset);
//   - unknown doc_id / unknown op answer 0 and mutate nothing
//     (both flags, both texts, both node counts and both accounted
//     bytes pinned across the refusal);
//   - legacy pin: the legacy selection-bound writes, the batch-17
//     routed ops, batch-39 hover op 9 and batch-40 focused-node
//     mode op 23 stand untouched.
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

// Batch-17 pointer ops re-pinned here: 4 BEGIN_SELECT, 7
// SELECTION_CLEAR, 8 rect count; 9 the hovered node (batch 39);
// 11 the selection-active flag (batch 41).
#define PTR_BEGIN_SELECT         4u
#define PTR_SELECTION_CLEAR      7u
#define PTR_SELECTION_RECT_COUNT 8u
#define PTR_HOVER_NODE           9u
#define PTR_SELECTION_ACTIVE     11u

// Batch-17 pointer text op re-pinned here: 3 SELECTION_TEXT.
#define PTR_TEXT_SELECTION 3u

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

// Compares a core slice against a C string.
static int slice_eq(const uint8_t *p, int64_t len, const char *want) {
    if (!p) return len == 0;
    size_t wl = strlen(want);
    if ((size_t)len != wl) return 0;
    return memcmp(p, want, wl) == 0;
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

// Disjoint fixtures: each document carries one named paragraph of
// text the routed selection can begin on.
static const char kPageHtml[] =
    "<!doctype html><html><head><title>page-sel</title></head><body>"
    "<p id=pagebtn>PageBtn words here</p></body></html>";
static const char kChromeHtml[] =
    "<!doctype html><html><head><title>chrome-sel</title></head><body>"
    "<p id=chromebtn>ChromeBtn words here</p></body></html>";

int main(int argc, char **argv) {
    goose_init(argc, argv);
    const char *page_path = (argc > 1) ? argv[1] : "fixtures/welcome.html";
    (void)page_path;

    uint64_t page_btn = 0, chrome_btn = 0;
    uint32_t page_x = 0, page_y = 0, chrome_x = 0, chrome_y = 0;

    // 1. Page and chrome side by side (legacy loads under each
    //    selection — fixture setup). Before any selection both
    //    flags answer 0; a routed BEGIN_SELECT in each (a plain
    //    click: an active zero-width caret whose rect count
    //    answers 0) raises each document's own flag only. Read
    //    op 11 back from page selection.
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
        check(hokka_pointer_op(PTR_SELECTION_ACTIVE, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_pointer_op(PTR_SELECTION_ACTIVE, DOC_CHROME, 0, 0, 0) == 0,
              "op 11 answers 0 in both documents before any selection");
        check((page_x || page_y) &&
              hokka_pointer_op(PTR_BEGIN_SELECT, DOC_PAGE, page_x, page_y, 0) == 1,
              "routed BEGIN_SELECT(page text)=1 (setup)");
        check(hokka_pointer_op(PTR_BEGIN_SELECT, DOC_CHROME, chrome_x, chrome_y, 0) == 1,
              "routed BEGIN_SELECT(chrome text)=1 (setup)");
        check(hokka_pointer_op(PTR_SELECTION_ACTIVE, DOC_PAGE, 0, 0, 0) == 1,
              "pointer_op(sel_active, page) is 1 from page selection");
        check(hokka_pointer_op(PTR_SELECTION_ACTIVE, DOC_CHROME, 0, 0, 0) == 1,
              "pointer_op(sel_active, chrome) is 1 from page selection");
        check(hokka_dom_node_doc_id(page_btn) == DOC_PAGE &&
              hokka_dom_node_doc_id(chrome_btn) == DOC_CHROME,
              "button handles name their own documents (setup control)");
        // The active caret is zero-width: the pinned rect count
        // answers 0 in both documents, which is exactly why the
        // flag needs its own read. Hover (batch-39 op 9) has not
        // been stamped by a routed move here, so it answers 0.
        check(hokka_pointer_op(PTR_SELECTION_RECT_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_pointer_op(PTR_SELECTION_RECT_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_pointer_op(PTR_HOVER_NODE, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_pointer_op(PTR_HOVER_NODE, DOC_CHROME, 0, 0, 0) == 0,
              "rect count and hover still answer 0 (pinned ops 8/9)");
        check(hokka_doc_mode_op(MODE_FOCUSED_NODE, DOC_PAGE) == 0 &&
              hokka_doc_mode_op(MODE_FOCUSED_NODE, DOC_CHROME) == 0,
              "batch-40 focused nodes still answer 0 (pinned op 23)");
    }

    // 2. Mirror image from chrome selection: every flag read still
    //    names its own document; repeated reads never write either
    //    engine (both flags and both node counts pinned across
    //    the reads).
    {
        (void)hokka_doc_select(DOC_CHROME);
        uint64_t page_nodes0 = hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0);
        uint64_t chrome_nodes0 = hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0);
        check(hokka_pointer_op(PTR_SELECTION_ACTIVE, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_pointer_op(PTR_SELECTION_ACTIVE, DOC_CHROME, 0, 0, 0) == 1,
              "op 11 answers 1 in each document from chrome selection");
        check(hokka_pointer_op(PTR_SELECTION_ACTIVE, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_pointer_op(PTR_SELECTION_ACTIVE, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) == page_nodes0 &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) == chrome_nodes0,
              "repeated sel_active reads never mutate either engine");
        (void)hokka_doc_select(DOC_PAGE);
    }

    // 3. A routed SELECTION_CLEAR clears only the named document's
    //    flag: clear page, chrome's flag stands pinned. Mirror
    //    image for chrome. Then a routed BEGIN_SELECT miss (far
    //    below content) clears only the named document's flag —
    //    the pinned click-miss body.
    {
        (void)hokka_doc_select(DOC_PAGE);
        uint64_t chrome_nodes0 = hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0);
        check(hokka_pointer_op(PTR_SELECTION_CLEAR, DOC_PAGE, 0, 0, 0) == 0,
              "routed SELECTION_CLEAR(page) return stays 0 (pinned)");
        check(hokka_pointer_op(PTR_SELECTION_ACTIVE, DOC_PAGE, 0, 0, 0) == 0,
              "page flag answers 0 after its routed clear");
        check(hokka_pointer_op(PTR_SELECTION_ACTIVE, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) == chrome_nodes0,
              "page clear leaves chrome flag and nodes pinned");
        check(hokka_pointer_op(PTR_BEGIN_SELECT, DOC_PAGE, page_x, page_y, 0) == 1 &&
              hokka_pointer_op(PTR_SELECTION_ACTIVE, DOC_PAGE, 0, 0, 0) == 1,
              "page flag restores on routed begin-select (pinned)");

        (void)hokka_doc_select(DOC_CHROME);
        check(hokka_pointer_op(PTR_SELECTION_CLEAR, DOC_CHROME, 0, 0, 0) == 0,
              "routed SELECTION_CLEAR(chrome) return stays 0 (pinned)");
        check(hokka_pointer_op(PTR_SELECTION_ACTIVE, DOC_CHROME, 0, 0, 0) == 0,
              "chrome flag answers 0 after its routed clear");
        check(hokka_pointer_op(PTR_SELECTION_ACTIVE, DOC_PAGE, 0, 0, 0) == 1,
              "chrome clear leaves page flag pinned");
        check(hokka_pointer_op(PTR_BEGIN_SELECT, DOC_CHROME, chrome_x, chrome_y, 0) == 1 &&
              hokka_pointer_op(PTR_SELECTION_ACTIVE, DOC_CHROME, 0, 0, 0) == 1,
              "chrome flag restores on routed begin-select (pinned)");

        (void)hokka_doc_select(DOC_PAGE);
        check(hokka_pointer_op(PTR_BEGIN_SELECT, DOC_PAGE, 5000, 600000, 0) == 0,
              "routed BEGIN_SELECT(page miss) returns 0 (pinned)");
        check(hokka_pointer_op(PTR_SELECTION_ACTIVE, DOC_PAGE, 0, 0, 0) == 0,
              "page flag answers 0 after its routed miss");
        check(hokka_pointer_op(PTR_SELECTION_ACTIVE, DOC_CHROME, 0, 0, 0) == 1,
              "page miss leaves chrome flag pinned");
        check(hokka_pointer_op(PTR_BEGIN_SELECT, DOC_PAGE, page_x, page_y, 0) == 1 &&
              hokka_pointer_op(PTR_SELECTION_ACTIVE, DOC_PAGE, 0, 0, 0) == 1,
              "page flag restores after the miss (pinned)");
        (void)hokka_doc_select(DOC_PAGE);
    }

    // 4. Destroying the selected text's owner node still answers
    //    1: the flag is document state, not a node gate (the host
    //    clears on reflow). Chrome's flag stands pinned, and the
    //    destroy tells the truth: the handle is dead afterwards.
    {
        (void)hokka_doc_select(DOC_PAGE);
        check(hokka_dom_destroy(page_btn) == 1, "trusted destroy of selected owner returns 1 (setup)");
        check(hokka_pointer_op(PTR_SELECTION_ACTIVE, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_pointer_op(PTR_SELECTION_RECT_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_dom_is_alive(page_btn) == 0,
              "destroyed owner leaves the flag at 1 (document state, no node gate)");
        check(hokka_pointer_op(PTR_SELECTION_ACTIVE, DOC_CHROME, 0, 0, 0) == 1,
              "page destroy leaves chrome flag pinned");
    }

    // 5. `dom_reset` clears the flag: a routed reset of the page
    //    from page selection answers 0 there while its accounted
    //    bytes clip to 0; chrome stands pinned. The reload answers
    //    0 until the next begin-select. Mirror image from chrome
    //    selection on chrome reset/reload.
    {
        (void)hokka_doc_select(DOC_PAGE);
        uint64_t chrome_nodes0 = hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0);
        uint64_t w = hokka_doc_lifecycle_op(LIFE_RESET, DOC_PAGE, 0, 0, 0);
        check(w == 1, "routed RESET return stays 1 (pinned)");
        check(hokka_pointer_op(PTR_SELECTION_ACTIVE, DOC_PAGE, 0, 0, 0) == 0,
              "page flag answers 0 after its routed reset (closed document)");
        check(hokka_ledger_doc_bytes(DOC_PAGE) == 0,
              "accounted page bytes clip to 0 after the routed reset (pinned)");
        check(hokka_pointer_op(PTR_SELECTION_ACTIVE, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) == chrome_nodes0,
              "page reset leaves chrome flag and nodes pinned");
        check(legacy_load(kPageHtml) > 0 &&
              hokka_pointer_op(PTR_SELECTION_ACTIVE, DOC_PAGE, 0, 0, 0) == 0,
              "reloaded page flag answers 0 until the next begin-select");
        page_btn = hokka_dom_doc_query(1, DOC_PAGE, slice_of("#pagebtn"), 0);
        int page_item = find_text_item("PageBtn");
        if (page_item >= 0) item_point((uint32_t)page_item, &page_x, &page_y);
        check(page_btn != 0 && (page_x || page_y) &&
              hokka_pointer_op(PTR_BEGIN_SELECT, DOC_PAGE, page_x, page_y, 0) == 1 &&
              hokka_pointer_op(PTR_SELECTION_ACTIVE, DOC_PAGE, 0, 0, 0) == 1,
              "reloaded page flag answers 1 after a routed begin-select");
    }
    {
        (void)hokka_doc_select(DOC_CHROME);
        uint64_t w = hokka_doc_lifecycle_op(LIFE_RESET, DOC_CHROME, 0, 0, 0);
        check(w == 1, "routed chrome RESET return stays 1 (pinned)");
        check(hokka_pointer_op(PTR_SELECTION_ACTIVE, DOC_CHROME, 0, 0, 0) == 0,
              "chrome flag answers 0 after its routed reset");
        check(legacy_load(kChromeHtml) > 0 &&
              hokka_pointer_op(PTR_SELECTION_ACTIVE, DOC_CHROME, 0, 0, 0) == 0,
              "reloaded chrome flag answers 0 until the next begin-select");
        chrome_btn = hokka_dom_doc_query(1, DOC_CHROME, slice_of("#chromebtn"), 0);
        int chrome_item = find_text_item("ChromeBtn");
        if (chrome_item >= 0) item_point((uint32_t)chrome_item, &chrome_x, &chrome_y);
        check(chrome_btn != 0 && (chrome_x || chrome_y) &&
              hokka_pointer_op(PTR_BEGIN_SELECT, DOC_CHROME, chrome_x, chrome_y, 0) == 1 &&
              hokka_pointer_op(PTR_SELECTION_ACTIVE, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_pointer_op(PTR_SELECTION_ACTIVE, DOC_PAGE, 0, 0, 0) == 1,
              "reloaded chrome flag answers 1; page flag pinned");
        (void)hokka_doc_select(DOC_PAGE);
    }

    // 6. Unknown doc_id / unknown op answer 0 and mutate nothing
    //    (both flags, both texts, both node counts and both
    //    accounted bytes pinned across the refusal).
    {
        uint64_t page_nodes = hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0);
        uint64_t chrome_nodes = hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0);
        uint64_t page_bytes = hokka_ledger_doc_bytes(DOC_PAGE);
        uint64_t chrome_bytes = hokka_ledger_doc_bytes(DOC_CHROME);
        int64_t plen = 0, qlen = 0;
        const uint8_t *pp = hokka_pointer_op_text(PTR_TEXT_SELECTION, DOC_PAGE, 0, 0, slice_of(""), &plen);
        char pval[64], qval[64];
        snprintf(pval, sizeof(pval), "%.*s", (int)(plen > 63 ? 63 : plen), pp ? (const char *)pp : "");
        (void)plen; (void)qlen;
        check(hokka_pointer_op(PTR_SELECTION_ACTIVE, DOC_UNKNOWN, 0, 0, 0) == 0,
              "pointer_op(sel_active) with unknown doc_id answers 0");
        int unknown_op_zero =
            hokka_pointer_op(99, DOC_PAGE, page_x, page_y, 0) == 0 &&
            hokka_pointer_op(99, DOC_CHROME, chrome_x, chrome_y, 0) == 0;
        check(unknown_op_zero, "pointer_op with unknown op answers 0");
        const uint8_t *qp = hokka_pointer_op_text(PTR_TEXT_SELECTION, DOC_CHROME, 0, 0, slice_of(""), &qlen);
        snprintf(qval, sizeof(qval), "%.*s", (int)(qlen > 63 ? 63 : qlen), qp ? (const char *)qp : "");
        check(hokka_pointer_op(PTR_SELECTION_ACTIVE, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_pointer_op(PTR_SELECTION_ACTIVE, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) == page_nodes &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) == chrome_nodes &&
              hokka_ledger_doc_bytes(DOC_PAGE) == page_bytes &&
              hokka_ledger_doc_bytes(DOC_CHROME) == chrome_bytes &&
              strcmp(pval, qval) == 0,
              "unknown-doc/op sel_active reads mutate no flags, nodes or bytes");
    }

    // 7. Legacy pin: the legacy selection-bound writes, the
    //    batch-17 routed ops, batch-39 hover op 9 and batch-40
    //    focused-node mode op 23 stand untouched on both
    //    documents.
    {
        (void)hokka_doc_select(DOC_PAGE);
        check(hokka_pointer_begin_select(page_x / 1000.0f, page_y / 1000.0f) == 1 &&
              hokka_pointer_op(PTR_SELECTION_ACTIVE, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_pointer_op(PTR_SELECTION_ACTIVE, DOC_CHROME, 0, 0, 0) == 1,
              "legacy begin_select under page raises page flag; chrome pinned");
        hokka_selection_clear();
        check(hokka_pointer_op(PTR_SELECTION_ACTIVE, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_pointer_op(PTR_SELECTION_ACTIVE, DOC_CHROME, 0, 0, 0) == 1,
              "legacy clear under page clears only page flag (pinned)");
        check(hokka_pointer_op(PTR_BEGIN_SELECT, DOC_PAGE, page_x, page_y, 0) == 1,
              "page flag restores for the mirror leg (pinned)");
        (void)hokka_doc_select(DOC_CHROME);
        check(hokka_pointer_begin_select(chrome_x / 1000.0f, chrome_y / 1000.0f) == 1 &&
              hokka_pointer_op(PTR_SELECTION_ACTIVE, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_pointer_op(PTR_SELECTION_ACTIVE, DOC_PAGE, 0, 0, 0) == 1,
              "legacy begin_select under chrome raises chrome flag; page pinned");
        hokka_selection_clear();
        check(hokka_pointer_op(PTR_SELECTION_ACTIVE, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_pointer_op(PTR_SELECTION_ACTIVE, DOC_PAGE, 0, 0, 0) == 1,
              "legacy clear under chrome clears only chrome flag (pinned)");
        check(hokka_pointer_op(PTR_BEGIN_SELECT, DOC_CHROME, chrome_x, chrome_y, 0) == 1 &&
              hokka_pointer_op(PTR_HOVER_NODE, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_mode_op(MODE_FOCUSED_NODE, DOC_CHROME) == 0 &&
              hokka_doc_mode_op(MODE_FOCUSED_NODE, DOC_PAGE) == 0,
              "chrome flag restores; batch-39/40 reads still answer 0 (pinned)");
        (void)hokka_doc_select(DOC_PAGE);
    }

    if (g_fail) {
        printf("RESULT FAIL\n");
        return 1;
    }
    printf("RESULT PASS\n");
    return 0;
}
