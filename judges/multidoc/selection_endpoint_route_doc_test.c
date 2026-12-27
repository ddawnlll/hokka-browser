// ============================================================================
// judges/multidoc/selection_endpoint_route_doc_test.c — the per-document
//                                              selection endpoints
//                                              resolve in the named
//                                              document (batch 44)
// ============================================================================
//
// WHY
//   #206 stage 1: batches 7-43 routed every handle-, id-, focus-,
//   query-, document-state-, pointer- and mode-taking export by its
//   document token, and batch 41 gave the pointer family a
//   named-document read of the selection-active flag. The pointer
//   family (batch 17) routes every selection WRITE (SELECT_CLICK /
//   BEGIN_SELECT / EXTEND_SELECT / SELECTION_ALL / SELECTION_CLEAR)
//   and reads the rect count (op 8), the selected text (text op 3)
//   and the active flag (op 11), but the selection ENDPOINTS
//   themselves have no named-document read:
//   - `Engine.sel_anchor_item / sel_anchor_off` and
//     `Engine.sel_focus_item / sel_focus_off` (`u32` each,
//     core/types.goose) — the scene-item index and byte offset of
//     each end of the selection, stamped by
//     `hokka_pointer_select_click__doc` (anchor=focus=click point),
//     `select_word_at` / `select_section_at` (expanded ends),
//     `hokka_selection_all__doc` (first/last text item, full ends)
//     and `hokka_pointer_extend_select__doc` (focus follows the
//     drag; core/pointer.goose) — are observable today only through
//     the derived rects/text, which normalize the pair (start/end
//     swapped when focus precedes anchor), drop zero-width carets
//     (rect count 0), and lose direction entirely. A trusted host
//     driver composing page+chrome under one selection cannot
//     tell WHERE the other document's selection starts or ends,
//     which end is the anchor (the fixed end when extending), or
//     whether a drag landed backwards — e.g. to restore or extend
//     the chrome selection while the page is selected — without
//     switching selection and re-deriving it from rects/text that
//     cannot represent a caret or a reversed drag. The four fields
//     are small integers and ride the batch-17 numeric pointer
//     multiplex as four new ops (no new export, no widening of any
//     pinned op, no signature change):
//       op 13 -> the named document's live `sel_anchor_item`
//       op 14 -> the named document's live `sel_anchor_off`
//       op 15 -> the named document's live `sel_focus_item`
//       op 16 -> the named document's live `sel_focus_off`
//   Ops 13-16 are the next free slots after op 12 HOVER_RULES
//   (pinned, batch 42); ops 0-12 keep their exact semantics
//   (pinned by the batch-17/39/41/42 judges and re-pinned here for
//   ops 4/5/6/8/11). An unknown doc_id answers 0 and an unknown op
//   answers 0; neither mutates either engine (reading an endpoint
//   writes nothing). Unlike the batch-41 active flag, the raw
//   endpoint fields are NOT gated on `sel_active`: `selection_clear`
//   clears only the flag and the rects and leaves the last
//   endpoints standing, and `dom_reset` restamps them to
//   NONE_U32/0 (core/dom.goose), so a closed document answers
//   4294967295/0/4294967295/0 while a cleared-but-loaded document
//   still reports where its selection last stood (the host reads
//   op 11 for liveness). No new legacy read export exists for the
//   endpoints (only the derived rect/text reads), so nothing
//   changes semantics; the reads widen only the trusted C/Rust
//   host surface.
//
// WHAT
//   Loads disjoint text documents side by side (page: <p id=pagebtn>
//   "PageBtn words here"; chrome: <p id=chromebtn> "ChromeBtn words
//   here"), then requires, from EITHER selection:
//   - ops 13-16 name the requested document: before any selection
//     both documents stand at the reset stamp (NONE/0/NONE/0); a
//     routed BEGIN_SELECT on each text run stands anchor=focus at
//     that run's (item, caret offset), each document's tuple
//     naming its own values while the other stands pinned;
//   - the tuple tracks EXTEND_SELECT: dragging the focus within
//     the run moves only the focus pair (anchor pinned), and a
//     reversed drag (focus before anchor) is reported as stamped,
//     not normalized (direction readable — the derived text/rects
//     cannot show it);
//   - SELECTION_ALL stands anchor at the first text item offset 0
//     and focus at the last text item's full text length, per
//     document;
//   - a routed SELECTION_CLEAR clears the active flag (op 11) and
//     the rects but leaves the last endpoints standing (raw-field
//     read, pinned here so a host never mistakes a clear for a
//     reset stamp);
//   - `dom_reset` restamps the endpoints: a routed reset of the
//     page answers NONE/0/NONE/0 there with accounted bytes
//     clipping to 0 while chrome stands pinned; the reload answers
//     the stamp until the next begin-select (mirror image);
//   - unknown doc_id / unknown op answer 0 (op 99) and mutate
//     nothing (both tuples, both node counts and both accounted
//     bytes pinned across the refusal; note unknown doc answers 0,
//     which is NOT the closed-document NONE stamp);
//   - legacy pin: the legacy selection-bound writes, the batch-17
//     routed ops, batch-39 hover op 9, batch-40 focused-node mode
//     op 23, batch-41 sel-active op 11 and batch-42 hover-rules
//     op 12 stand untouched.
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

#define NONE_U32_C 4294967295u

// Batch-18 routed lifecycle op used here: reset (numeric).
#define LIFE_RESET 0u

// Batch-16 routed node-count read (op 0).
#define DOC_NODE_COUNT 0u

// Batch-17 pointer ops used / re-pinned here: 4 BEGIN_SELECT,
// 5 EXTEND_SELECT, 6 SELECTION_ALL, 7 SELECTION_CLEAR, 8 rect
// count; 9 hovered node (batch 39); 11 selection-active (batch
// 41); 12 hover-rules (batch 42); 13-16 selection endpoints
// (batch 44): anchor item, anchor off, focus item, focus off.
#define PTR_BEGIN_SELECT         4u
#define PTR_EXTEND_SELECT        5u
#define PTR_SELECTION_ALL        6u
#define PTR_SELECTION_CLEAR      7u
#define PTR_SELECTION_RECT_COUNT 8u
#define PTR_HOVER_NODE           9u
#define PTR_SELECTION_ACTIVE     11u
#define PTR_HOVER_RULES          12u
#define PTR_SEL_ANCHOR_ITEM      13u
#define PTR_SEL_ANCHOR_OFF       14u
#define PTR_SEL_FOCUS_ITEM       15u
#define PTR_SEL_FOCUS_OFF        16u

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

// Point (x, y) milli-coordinates `inset` px inside scene item `idx`
// under the current selection.
static void item_point(uint32_t idx, float inset, uint32_t *x_milli, uint32_t *y_milli) {
    SceneItem_g it = hokka_scene_item(idx);
    *x_milli = (uint32_t)((it.x_g + inset) * 1000.0f);
    *y_milli = (uint32_t)((it.y_g + 2.0f) * 1000.0f);
}

// Disjoint fixtures: each document carries one named paragraph of
// text the routed selection can begin on.
static const char kPageHtml[] =
    "<!doctype html><html><head><title>page-endpoint</title></head><body>"
    "<p id=pagebtn>PageBtn words here</p></body></html>";
static const char kChromeHtml[] =
    "<!doctype html><html><head><title>chrome-endpoint</title></head><body>"
    "<p id=chromebtn>ChromeBtn words here</p></body></html>";

// Reads the (anchor item, anchor off, focus item, focus off) tuple
// of one document through ops 13-16. Pure reads: no field moves.
static void endpoint_tuple(uint32_t doc_id, uint64_t *anchor_item,
                           uint64_t *anchor_off, uint64_t *focus_item,
                           uint64_t *focus_off) {
    *anchor_item = hokka_pointer_op(PTR_SEL_ANCHOR_ITEM, doc_id, 0, 0, 0);
    *anchor_off = hokka_pointer_op(PTR_SEL_ANCHOR_OFF, doc_id, 0, 0, 0);
    *focus_item = hokka_pointer_op(PTR_SEL_FOCUS_ITEM, doc_id, 0, 0, 0);
    *focus_off = hokka_pointer_op(PTR_SEL_FOCUS_OFF, doc_id, 0, 0, 0);
}

// True when `doc_id` stands at the expected endpoint tuple.
static int tuple_is(uint32_t doc_id, uint64_t anchor_item, uint64_t anchor_off,
                    uint64_t focus_item, uint64_t focus_off) {
    uint64_t a = 0, b = 0, c = 0, d = 0;
    endpoint_tuple(doc_id, &a, &b, &c, &d);
    return a == anchor_item && b == anchor_off && c == focus_item && d == focus_off;
}

int main(int argc, char **argv) {
    goose_init(argc, argv);
    const char *page_path = (argc > 1) ? argv[1] : "fixtures/welcome.html";
    (void)page_path;

    uint64_t page_btn = 0, chrome_btn = 0;
    uint32_t page_item = 0, chrome_item = 0;
    uint32_t page_x = 0, page_y = 0, chrome_x = 0, chrome_y = 0;
    uint32_t page_far_x = 0, page_far_y = 0;
    uint64_t page_caret_off = 0, chrome_caret_off = 0;
    uint32_t page_text_len = 0, chrome_text_len = 0;

    // 1. Page and chrome side by side (legacy loads under each
    //    selection — fixture setup). Before any selection both
    //    tuples stand at the reset stamp (NONE/0/NONE/0) — the
    //    `dom_reset` restamp in core/dom.goose. A routed
    //    BEGIN_SELECT (a plain click inside each text run) stands
    //    anchor=focus at that run's (item, caret offset). Read
    //    ops 13-16 back from page selection.
    {
        (void)hokka_doc_select(DOC_PAGE);
        check(legacy_load(kPageHtml) > 0, "page loads (setup)");
        page_btn = hokka_dom_doc_query(1, DOC_PAGE, slice_of("#pagebtn"), 0);
        check(page_btn != 0, "page #pagebtn resolves (setup)");
        int pi = find_text_item("PageBtn");
        check(pi >= 0, "page text run resolves (setup)");
        if (pi >= 0) {
            page_item = (uint32_t)pi;
            SceneItem_g it = hokka_scene_item(page_item);
            page_text_len = (uint32_t)it.text_len_g;
            item_point(page_item, 2.0f, &page_x, &page_y);
            item_point(page_item, 20.0f, &page_far_x, &page_far_y);
        }

        (void)hokka_doc_select(DOC_CHROME);
        check(legacy_load(kChromeHtml) > 0, "chrome loads (setup)");
        chrome_btn = hokka_dom_doc_query(1, DOC_CHROME, slice_of("#chromebtn"), 0);
        check(chrome_btn != 0, "chrome #chromebtn resolves (setup)");
        int ci = find_text_item("ChromeBtn");
        check(ci >= 0, "chrome text run resolves (setup)");
        if (ci >= 0) {
            chrome_item = (uint32_t)ci;
            SceneItem_g it = hokka_scene_item(chrome_item);
            chrome_text_len = (uint32_t)it.text_len_g;
            item_point(chrome_item, 2.0f, &chrome_x, &chrome_y);
        }
        check(page_btn != 0 && chrome_btn != 0 && page_btn != chrome_btn,
              "page/chrome button handles are distinct (setup)");
        check(page_text_len > 8 && chrome_text_len > 8,
              "both text runs are long enough to drag within (setup)");

        (void)hokka_doc_select(DOC_PAGE);
        check(tuple_is(DOC_PAGE, NONE_U32_C, 0, NONE_U32_C, 0) &&
              tuple_is(DOC_CHROME, NONE_U32_C, 0, NONE_U32_C, 0),
              "ops 13-16 stand at the reset stamp (NONE/0/NONE/0) before any selection");
        check(hokka_pointer_op(PTR_BEGIN_SELECT, DOC_PAGE, page_x, page_y, 0) == 1,
              "routed BEGIN_SELECT(page text)=1 (setup)");
        check(hokka_pointer_op(PTR_BEGIN_SELECT, DOC_CHROME, chrome_x, chrome_y, 0) == 1,
              "routed BEGIN_SELECT(chrome text)=1 (setup)");
        // Capture each caret offset through the new reads, then pin
        // anchor=focus=item/caret in each document.
        page_caret_off = hokka_pointer_op(PTR_SEL_ANCHOR_OFF, DOC_PAGE, 0, 0, 0);
        chrome_caret_off = hokka_pointer_op(PTR_SEL_ANCHOR_OFF, DOC_CHROME, 0, 0, 0);
        check(tuple_is(DOC_PAGE, page_item, page_caret_off, page_item, page_caret_off) &&
              hokka_pointer_op(PTR_SEL_FOCUS_OFF, DOC_PAGE, 0, 0, 0) == page_caret_off,
              "page tuple is anchor=focus at its caret after BEGIN_SELECT");
        check(tuple_is(DOC_CHROME, chrome_item, chrome_caret_off, chrome_item, chrome_caret_off),
              "chrome tuple is anchor=focus at its caret after BEGIN_SELECT");
        check(page_caret_off < page_text_len && chrome_caret_off < chrome_text_len,
              "caret offsets land inside their text runs (setup)");
        check(hokka_pointer_op(PTR_SELECTION_ACTIVE, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_pointer_op(PTR_SELECTION_ACTIVE, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_pointer_op(PTR_SELECTION_RECT_COUNT, DOC_PAGE, 0, 0, 0) == 0,
              "batch-41 flag answers 1; caret rect count still 0 (pinned ops 11/8)");
        check(hokka_dom_node_doc_id(page_btn) == DOC_PAGE &&
              hokka_dom_node_doc_id(chrome_btn) == DOC_CHROME,
              "button handles name their own documents (setup control)");
    }

    // 2. Mirror image from chrome selection: every tuple read
    //    still names its own document; repeated reads never write
    //    either engine (both tuples and both node counts pinned
    //    across the reads).
    {
        (void)hokka_doc_select(DOC_CHROME);
        uint64_t page_nodes0 = hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0);
        uint64_t chrome_nodes0 = hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0);
        check(tuple_is(DOC_PAGE, page_item, page_caret_off, page_item, page_caret_off) &&
              tuple_is(DOC_CHROME, chrome_item, chrome_caret_off, chrome_item, chrome_caret_off),
              "ops 13-16 answer both tuples from chrome selection");
        check(tuple_is(DOC_PAGE, page_item, page_caret_off, page_item, page_caret_off) &&
              tuple_is(DOC_CHROME, chrome_item, chrome_caret_off, chrome_item, chrome_caret_off) &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) == page_nodes0 &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) == chrome_nodes0,
              "repeated endpoint reads never mutate either engine");
        (void)hokka_doc_select(DOC_PAGE);
    }

    // 3. EXTEND_SELECT moves only the focus pair. A far drag
    //    inside the page run moves page focus past the anchor
    //    (anchor pinned, chrome pinned); a drag back to the near
    //    point moves focus before/at the anchor — reported as
    //    stamped, not normalized. (The focus offset is read back
    //    and used only relatively: greater after the far drag,
    //    and the anchor never moves.)
    {
        (void)hokka_doc_select(DOC_PAGE);
        uint64_t far_off = 0;
        check(hokka_pointer_op(PTR_EXTEND_SELECT, DOC_PAGE, page_far_x, page_far_y, 0) == 1,
              "routed EXTEND_SELECT(page far)=1 (pinned op 5)");
        (void)hokka_pointer_op(PTR_SEL_FOCUS_OFF, DOC_PAGE, 0, 0, 0);
        far_off = hokka_pointer_op(PTR_SEL_FOCUS_OFF, DOC_PAGE, 0, 0, 0);
        check(tuple_is(DOC_PAGE, page_item, page_caret_off, page_item, far_off) &&
              far_off > page_caret_off && far_off <= page_text_len,
              "far drag moves page focus only (anchor pinned, forward)");
        check(tuple_is(DOC_CHROME, chrome_item, chrome_caret_off, chrome_item, chrome_caret_off),
              "page drag leaves chrome tuple pinned");
        check(hokka_pointer_op(PTR_EXTEND_SELECT, DOC_PAGE, page_x, page_y, 0) == 1,
              "routed EXTEND_SELECT(page back)=1 (pinned op 5)");
        check(hokka_pointer_op(PTR_SEL_ANCHOR_ITEM, DOC_PAGE, 0, 0, 0) == page_item &&
              hokka_pointer_op(PTR_SEL_ANCHOR_OFF, DOC_PAGE, 0, 0, 0) == page_caret_off &&
              hokka_pointer_op(PTR_SEL_FOCUS_ITEM, DOC_PAGE, 0, 0, 0) == page_item,
              "back drag keeps page anchor pinned (focus reported raw)");
        check(tuple_is(DOC_CHROME, chrome_item, chrome_caret_off, chrome_item, chrome_caret_off),
              "page back-drag leaves chrome tuple pinned");
    }

    // 4. SELECTION_ALL stands anchor at the first text item
    //    (offset 0) and focus at the last text item's full text
    //    length, per document. With one text run per document the
    //    tuple is (item, 0, item, text_len); chrome is untouched
    //    by the page select-all (and vice versa below).
    {
        (void)hokka_doc_select(DOC_PAGE);
        check(hokka_pointer_op(PTR_SELECTION_ALL, DOC_PAGE, 0, 0, 0) == 1,
              "routed SELECTION_ALL(page)=1 (pinned op 6)");
        check(tuple_is(DOC_PAGE, page_item, 0, page_item, page_text_len),
              "page select-all stands anchor=(item,0), focus=(item,len)");
        check(tuple_is(DOC_CHROME, chrome_item, chrome_caret_off, chrome_item, chrome_caret_off),
              "page select-all leaves chrome tuple pinned");
        check(hokka_pointer_op(PTR_SELECTION_ALL, DOC_CHROME, 0, 0, 0) == 1,
              "routed SELECTION_ALL(chrome)=1 (pinned op 6)");
        check(tuple_is(DOC_CHROME, chrome_item, 0, chrome_item, chrome_text_len) &&
              tuple_is(DOC_PAGE, page_item, 0, page_item, page_text_len),
              "chrome select-all stands its own ends; page pinned");
    }

    // 5. SELECTION_CLEAR clears the active flag and rects but
    //    leaves the last endpoints standing (raw fields; `dom_reset`
    //    is the only restamp). The host reads op 11 for liveness.
    {
        (void)hokka_doc_select(DOC_PAGE);
        check(hokka_pointer_op(PTR_SELECTION_CLEAR, DOC_PAGE, 0, 0, 0) == 0,
              "routed SELECTION_CLEAR(page) return stays 0 (pinned)");
        check(hokka_pointer_op(PTR_SELECTION_ACTIVE, DOC_PAGE, 0, 0, 0) == 0 &&
              tuple_is(DOC_PAGE, page_item, 0, page_item, page_text_len),
              "clear drops the flag but leaves page endpoints standing");
        check(hokka_pointer_op(PTR_SELECTION_ACTIVE, DOC_CHROME, 0, 0, 0) == 1 &&
              tuple_is(DOC_CHROME, chrome_item, 0, chrome_item, chrome_text_len),
              "page clear leaves chrome flag and endpoints pinned");
        check(hokka_pointer_op(PTR_BEGIN_SELECT, DOC_PAGE, page_x, page_y, 0) == 1 &&
              tuple_is(DOC_PAGE, page_item, page_caret_off, page_item, page_caret_off),
              "page endpoints restamp to the caret on begin-select (pinned)");
    }

    // 6. `dom_reset` restamps the endpoints: a routed reset of the
    //    page from page selection answers NONE/0/NONE/0 there
    //    with accounted bytes clipping to 0; chrome stands pinned.
    //    The reload answers the stamp until the next begin-select.
    //    Mirror image for chrome.
    {
        (void)hokka_doc_select(DOC_PAGE);
        uint64_t chrome_nodes0 = hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0);
        uint64_t w = hokka_doc_lifecycle_op(LIFE_RESET, DOC_PAGE, 0, 0, 0);
        check(w == 1, "routed RESET return stays 1 (pinned)");
        check(tuple_is(DOC_PAGE, NONE_U32_C, 0, NONE_U32_C, 0),
              "page endpoints stand at the reset stamp (closed document)");
        check(hokka_ledger_doc_bytes(DOC_PAGE) == 0,
              "accounted page bytes clip to 0 after the routed reset (pinned)");
        check(tuple_is(DOC_CHROME, chrome_item, 0, chrome_item, chrome_text_len) &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) == chrome_nodes0,
              "page reset leaves chrome tuple and nodes pinned");
        check(legacy_load(kPageHtml) > 0 &&
              tuple_is(DOC_PAGE, NONE_U32_C, 0, NONE_U32_C, 0),
              "reloaded page endpoints stand at the stamp until begin-select");
        page_btn = hokka_dom_doc_query(1, DOC_PAGE, slice_of("#pagebtn"), 0);
        int pi = find_text_item("PageBtn");
        if (pi >= 0) {
            page_item = (uint32_t)pi;
            SceneItem_g it = hokka_scene_item(page_item);
            page_text_len = (uint32_t)it.text_len_g;
            item_point(page_item, 2.0f, &page_x, &page_y);
        }
        check(page_btn != 0 && hokka_pointer_op(PTR_BEGIN_SELECT, DOC_PAGE, page_x, page_y, 0) == 1,
              "reloaded page resolves; begin-select restamps (setup)");
        page_caret_off = hokka_pointer_op(PTR_SEL_ANCHOR_OFF, DOC_PAGE, 0, 0, 0);
        check(tuple_is(DOC_PAGE, page_item, page_caret_off, page_item, page_caret_off),
              "reloaded page tuple is anchor=focus at its caret");
    }
    {
        (void)hokka_doc_select(DOC_CHROME);
        uint64_t w = hokka_doc_lifecycle_op(LIFE_RESET, DOC_CHROME, 0, 0, 0);
        check(w == 1, "routed chrome RESET return stays 1 (pinned)");
        check(tuple_is(DOC_CHROME, NONE_U32_C, 0, NONE_U32_C, 0),
              "chrome endpoints stand at the reset stamp");
        check(legacy_load(kChromeHtml) > 0 &&
              tuple_is(DOC_CHROME, NONE_U32_C, 0, NONE_U32_C, 0),
              "reloaded chrome endpoints stand at the stamp");
        chrome_btn = hokka_dom_doc_query(1, DOC_CHROME, slice_of("#chromebtn"), 0);
        int ci = find_text_item("ChromeBtn");
        if (ci >= 0) {
            chrome_item = (uint32_t)ci;
            SceneItem_g it = hokka_scene_item(chrome_item);
            chrome_text_len = (uint32_t)it.text_len_g;
            item_point(chrome_item, 2.0f, &chrome_x, &chrome_y);
        }
        check(chrome_btn != 0 && hokka_pointer_op(PTR_BEGIN_SELECT, DOC_CHROME, chrome_x, chrome_y, 0) == 1,
              "reloaded chrome resolves; begin-select restamps (setup)");
        chrome_caret_off = hokka_pointer_op(PTR_SEL_ANCHOR_OFF, DOC_CHROME, 0, 0, 0);
        check(tuple_is(DOC_CHROME, chrome_item, chrome_caret_off, chrome_item, chrome_caret_off) &&
              tuple_is(DOC_PAGE, page_item, page_caret_off, page_item, page_caret_off),
              "reloaded chrome tuple is its caret; page tuple pinned");
        (void)hokka_doc_select(DOC_PAGE);
    }

    // 7. Unknown doc_id answers 0 (NOT the closed-document NONE
    //    stamp) and an unknown op answers 0; neither mutates
    //    anything (both tuples, both node counts and both
    //    accounted bytes pinned across the refusal).
    {
        uint64_t page_nodes = hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0);
        uint64_t chrome_nodes = hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0);
        uint64_t page_bytes = hokka_ledger_doc_bytes(DOC_PAGE);
        uint64_t chrome_bytes = hokka_ledger_doc_bytes(DOC_CHROME);
        check(hokka_pointer_op(PTR_SEL_ANCHOR_ITEM, DOC_UNKNOWN, 0, 0, 0) == 0 &&
              hokka_pointer_op(PTR_SEL_ANCHOR_OFF, DOC_UNKNOWN, 0, 0, 0) == 0 &&
              hokka_pointer_op(PTR_SEL_FOCUS_ITEM, DOC_UNKNOWN, 0, 0, 0) == 0 &&
              hokka_pointer_op(PTR_SEL_FOCUS_OFF, DOC_UNKNOWN, 0, 0, 0) == 0,
              "ops 13-16 with unknown doc_id answer 0 (not the NONE stamp)");
        int unknown_op_zero =
            hokka_pointer_op(99, DOC_PAGE, page_x, page_y, 0) == 0 &&
            hokka_pointer_op(99, DOC_CHROME, chrome_x, chrome_y, 0) == 0;
        check(unknown_op_zero, "pointer_op with unknown op answers 0");
        check(tuple_is(DOC_PAGE, page_item, page_caret_off, page_item, page_caret_off) &&
              tuple_is(DOC_CHROME, chrome_item, chrome_caret_off, chrome_item, chrome_caret_off) &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) == page_nodes &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) == chrome_nodes &&
              hokka_ledger_doc_bytes(DOC_PAGE) == page_bytes &&
              hokka_ledger_doc_bytes(DOC_CHROME) == chrome_bytes,
              "unknown-doc/op endpoint reads mutate no tuples, nodes or bytes");
    }

    // 8. Legacy pin: the legacy selection-bound writes, the
    //    batch-17 routed ops, batch-39 hover op 9, batch-40
    //    focused-node mode op 23, batch-41 sel-active op 11 and
    //    batch-42 hover-rules op 12 stand untouched on both
    //    documents.
    {
        (void)hokka_doc_select(DOC_PAGE);
        check(hokka_pointer_begin_select(page_x / 1000.0f, page_y / 1000.0f) == 1 &&
              hokka_pointer_op(PTR_SELECTION_ACTIVE, DOC_PAGE, 0, 0, 0) == 1 &&
              tuple_is(DOC_PAGE, page_item, page_caret_off, page_item, page_caret_off),
              "legacy begin_select under page stamps page caret endpoints");
        hokka_selection_clear();
        check(hokka_pointer_op(PTR_SELECTION_ACTIVE, DOC_PAGE, 0, 0, 0) == 0 &&
              tuple_is(DOC_PAGE, page_item, page_caret_off, page_item, page_caret_off) &&
              hokka_pointer_op(PTR_SELECTION_ACTIVE, DOC_CHROME, 0, 0, 0) == 1,
              "legacy clear under page clears only page flag; endpoints stand (pinned)");
        check(hokka_pointer_op(PTR_BEGIN_SELECT, DOC_PAGE, page_x, page_y, 0) == 1,
              "page endpoints restore for the mirror leg (pinned)");
        (void)hokka_doc_select(DOC_CHROME);
        check(hokka_pointer_begin_select(chrome_x / 1000.0f, chrome_y / 1000.0f) == 1 &&
              hokka_pointer_op(PTR_SELECTION_ACTIVE, DOC_CHROME, 0, 0, 0) == 1 &&
              tuple_is(DOC_CHROME, chrome_item, chrome_caret_off, chrome_item, chrome_caret_off),
              "legacy begin_select under chrome stamps chrome caret endpoints");
        hokka_selection_clear();
        check(hokka_pointer_op(PTR_SELECTION_ACTIVE, DOC_CHROME, 0, 0, 0) == 0 &&
              tuple_is(DOC_CHROME, chrome_item, chrome_caret_off, chrome_item, chrome_caret_off) &&
              hokka_pointer_op(PTR_SELECTION_ACTIVE, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_pointer_op(PTR_HOVER_NODE, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_pointer_op(PTR_HOVER_RULES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_mode_op(MODE_FOCUSED_NODE, DOC_CHROME) == 0 &&
              hokka_doc_mode_op(MODE_FOCUSED_NODE, DOC_PAGE) == 0,
              "legacy clear under chrome clears only chrome flag; batch-39/40/42 reads pinned");
        check(hokka_pointer_op(PTR_BEGIN_SELECT, DOC_CHROME, chrome_x, chrome_y, 0) == 1 &&
              tuple_is(DOC_CHROME, chrome_item, chrome_caret_off, chrome_item, chrome_caret_off),
              "chrome endpoints restore (pinned)");
        (void)hokka_doc_select(DOC_PAGE);
    }

    if (g_fail) {
        printf("RESULT FAIL\n");
        return 1;
    }
    printf("RESULT PASS\n");
    return 0;
}
