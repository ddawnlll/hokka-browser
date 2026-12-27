// ============================================================================
// judges/multidoc/hover_node_route_doc_test.c — the per-document
//                                              hovered node resolves in
//                                              the named document (batch 39)
// ============================================================================
//
// WHY
//   #206 stage 1: batches 7-38 routed every handle-, id-, focus-,
//   query-, document-state-, pointer- and mode-taking export by its
//   document token. The pointer family (batch 17) routes the hover
//   WRITES (`hokka_pointer_op` MOVE/LEAVE) and every selection read,
//   but the hovered node ITSELF has no named-document read at all:
//   - `Engine.hover_dense` (`u32` dense index, core/types.goose) —
//     the element under the pointer, stamped by
//     `pointer_set_hover` (core/pointer.goose) on every routed or
//     legacy move/leave and read by the `:hover` selector walk
//     (`in_hover_chain`, core/dom.goose) — is observable only by
//     switching selection and re-deriving it from a restyle.
//     A trusted host driver composing page+chrome under one
//     selection cannot tell whether the chrome document's `:hover`
//     chain is live, which element it names, or whether a routed
//     LEAVE cleared it — it must switch selection and guess from
//     the painted scene. The handle is one u64 and rides the
//     batch-17 numeric pointer multiplex as one new op (no new
//     export, no widening of any pinned op, no signature change):
//       op 9 -> the named document's hovered node as a
//               generational handle minted in that document
//               (0 when nothing is hovered)
//   Op 9 is the one gap in the batch-17 numbering (8
//   SELECTION_RECT_COUNT, 10 HIT_TEST_OWNER are pinned). Ops 0-8 and
//   10 keep their exact batch-17 semantics (pinned by the batch-17
//   judge and re-pinned here for MOVE/LEAVE/RECT_COUNT/OWNER). An
//   unknown doc_id answers 0 and an unknown op answers 0; neither
//   mutates either engine (reading the hover writes nothing). A
//   stale dense index (node destroyed/compacted away, or a closed
//   document whose nodes are gone) answers 0 through
//   `node_handle`, never a neighbouring document's handle. No
//   legacy read export exists for this field — only the legacy
//   selection-bound hover writes — so nothing changes semantics;
//   the read widens only the trusted C/Rust host surface.
//
// WHAT
//   Loads disjoint documents side by side (page: <p id=pagebtn>
//   "page words"; chrome: <p id=chromebtn> "chrome words"), hovers
//   each through the routed MOVE, then requires, from EITHER
//   selection:
//   - op 9 names the requested document: it answers that
//     document's hovered handle exactly (page == its pagebtn
//     handle, chrome == its chromebtn handle, both minted in their
//     own document and resolving there) while the companion
//     batch-17 rect-count op 8 answers that document's selection
//     count;
//   - a routed LEAVE clears only the named document's hover: the
//     other document's hover and node counts stand pinned;
//   - a routed reset of the page answers 0 there while its
//     accounted bytes clip to 0, and the reload answers 0 until
//     the next hover — chrome's hover stands pinned (mirror image
//     from chrome selection on chrome reset);
//   - unknown doc_id / unknown op answer 0 and mutate nothing
//     (both hovers, both node counts and both accounted bytes
//     pinned across the refusal);
//   - legacy pin: the legacy selection-bound hover writes, the
//     batch-17 routed MOVE/LEAVE/RECT_COUNT/OWNER ops, and
//     batch-38 mode op 22 stand untouched.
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

// Batch-18 routed lifecycle ops used here: reset (numeric).
#define LIFE_RESET 0u

// Batch-16 routed node-count read (op 0).
#define DOC_NODE_COUNT 0u

// Batch-17 pointer ops re-pinned here: 0 MOVE, 1 LEAVE, 8 rect
// count, 10 hit-test owner; 9 the hovered node (batch 39).
#define PTR_MOVE                 0u
#define PTR_LEAVE                1u
#define PTR_SELECTION_RECT_COUNT 8u
#define PTR_HOVER_NODE           9u
#define PTR_HIT_TEST_OWNER       10u

// Cursor kind (core/pointer.goose): TEXT over a text run.
#define CURSOR_TEXT 2u

// Batch-38 doc-mode op re-pinned here: 22 canvas-background origin.
#define MODE_CANVAS_BG_NODE 22u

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

// Disjoint fixtures: page button id pagebtn, chrome button id
// chromebtn, each with its own :hover rule so hover state is live.
static const char kPageHtml[] =
    "<!doctype html><html><head><title>page-hover</title><style>"
    "p:hover{color:#0000ff}</style></head><body>"
    "<p id=pagebtn>PageBtn words</p></body></html>";
static const char kChromeHtml[] =
    "<!doctype html><html><head><title>chrome-hover</title><style>"
    "p:hover{color:#ffff00}</style></head><body>"
    "<p id=chromebtn>ChromeBtn words</p></body></html>";

int main(int argc, char **argv) {
    goose_init(argc, argv);
    const char *page_path = (argc > 1) ? argv[1] : "fixtures/welcome.html";
    (void)page_path;

    uint64_t page_owner_h = 0, chrome_owner_h = 0;
    uint32_t page_x = 0, page_y = 0, chrome_x = 0, chrome_y = 0;

    // 1. Page and chrome side by side (legacy loads under each
    //    selection — fixture setup). Record each document's own
    //    button handle and a point inside its text run, then route
    //    a hover move in each document and read op 9 back from
    //    page selection.
    {
        (void)hokka_doc_select(DOC_PAGE);
        check(legacy_load(kPageHtml) > 0, "page loads (setup)");
        int page_item = find_text_item("PageBtn");
        check(page_item >= 0, "page text run resolves (setup)");
        if (page_item >= 0) item_point((uint32_t)page_item, &page_x, &page_y);
        // Hover names owner_dense of the hit text item (slot 10), not
        // the #pagebtn query handle (slot 9, the text child) — pin
        // hover against the batch-17 hit-owner at the same point.
        page_owner_h = hokka_pointer_op(PTR_HIT_TEST_OWNER, DOC_PAGE, page_x, page_y, 0);
        check(page_owner_h != 0, "page hit-owner resolves (setup)");
        check(hokka_doc_mode_op(MODE_CANVAS_BG_NODE, DOC_PAGE) == 0,
              "page canvas origin answers 0 (setup control; no canvas bg)");
        if (page_x || page_y) {
            check(hokka_pointer_op(PTR_MOVE, DOC_PAGE, page_x, page_y, 0) == CURSOR_TEXT,
                  "routed move(page text)=TEXT (setup)");
        }

        (void)hokka_doc_select(DOC_CHROME);
        check(legacy_load(kChromeHtml) > 0, "chrome loads (setup)");
        int chrome_item = find_text_item("ChromeBtn");
        check(chrome_item >= 0, "chrome text run resolves (setup)");
        if (chrome_item >= 0) item_point((uint32_t)chrome_item, &chrome_x, &chrome_y);
        chrome_owner_h = hokka_pointer_op(PTR_HIT_TEST_OWNER, DOC_CHROME, chrome_x, chrome_y, 0);
        check(chrome_owner_h != 0, "chrome hit-owner resolves (setup)");
        if (chrome_x || chrome_y) {
            check(hokka_pointer_op(PTR_MOVE, DOC_CHROME, chrome_x, chrome_y, 0) == CURSOR_TEXT,
                  "routed move(chrome text)=TEXT (setup)");
        }
        check(page_owner_h != 0 && chrome_owner_h != 0 && page_owner_h != chrome_owner_h,
              "page/chrome hover handles are distinct (setup)");

        (void)hokka_doc_select(DOC_PAGE);
        uint64_t hover = hokka_pointer_op(PTR_HOVER_NODE, DOC_PAGE, 0, 0, 0);
        check(hover == page_owner_h,
              "pointer_op(hover_node, page) is page button from page selection");
        hover = hokka_pointer_op(PTR_HOVER_NODE, DOC_CHROME, 0, 0, 0);
        check(hover == chrome_owner_h,
              "pointer_op(hover_node, chrome) is chrome button from page selection");
        check(hokka_dom_node_doc_id(page_owner_h) == DOC_PAGE &&
              hokka_dom_node_doc_id(chrome_owner_h) == DOC_CHROME,
              "hover handles name their own documents (setup control)");
        check(hokka_pointer_op(PTR_SELECTION_RECT_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_pointer_op(PTR_SELECTION_RECT_COUNT, DOC_CHROME, 0, 0, 0) == 0,
              "routed rect counts answer 0 in both documents (pinned op 8)");
    }

    // 2. Mirror image from chrome selection: every hover read still
    //    names each document's own node; repeated reads never write
    //    either engine (both hovers and both node counts pinned
    //    across the reads).
    {
        (void)hokka_doc_select(DOC_CHROME);
        uint64_t page_nodes0 = hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0);
        uint64_t chrome_nodes0 = hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0);
        uint64_t page_hover = hokka_pointer_op(PTR_HOVER_NODE, DOC_PAGE, 0, 0, 0);
        uint64_t chrome_hover = hokka_pointer_op(PTR_HOVER_NODE, DOC_CHROME, 0, 0, 0);
        check(page_hover == page_owner_h && chrome_hover == chrome_owner_h,
              "hover_node op names each document from chrome selection");
        check(hokka_pointer_op(PTR_HOVER_NODE, DOC_PAGE, 0, 0, 0) == page_owner_h &&
              hokka_pointer_op(PTR_HOVER_NODE, DOC_CHROME, 0, 0, 0) == chrome_owner_h &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) == page_nodes0 &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) == chrome_nodes0,
              "repeated hover_node reads never mutate either engine");
        (void)hokka_doc_select(DOC_PAGE);
    }

    // 3. A routed LEAVE clears only the named document's hover:
    //    leave page, chrome's hover (and both node counts) stand
    //    pinned. Mirror image for chrome from chrome selection.
    {
        (void)hokka_doc_select(DOC_PAGE);
        uint64_t chrome_nodes0 = hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0);
        check(hokka_pointer_op(PTR_LEAVE, DOC_PAGE, 0, 0, 0) == 0,
              "routed LEAVE(page) return stays 0 (pinned)");
        check(hokka_pointer_op(PTR_HOVER_NODE, DOC_PAGE, 0, 0, 0) == 0,
              "page hover answers 0 after its routed leave");
        check(hokka_pointer_op(PTR_HOVER_NODE, DOC_CHROME, 0, 0, 0) == chrome_owner_h &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) == chrome_nodes0,
              "page leave leaves chrome hover and nodes pinned");
        // Restore page hover for the legs below.
        check(hokka_pointer_op(PTR_MOVE, DOC_PAGE, page_x, page_y, 0) == CURSOR_TEXT &&
              hokka_pointer_op(PTR_HOVER_NODE, DOC_PAGE, 0, 0, 0) == page_owner_h,
              "page hover restores on routed move (pinned)");

        (void)hokka_doc_select(DOC_CHROME);
        check(hokka_pointer_op(PTR_LEAVE, DOC_CHROME, 0, 0, 0) == 0,
              "routed LEAVE(chrome) return stays 0 (pinned)");
        check(hokka_pointer_op(PTR_HOVER_NODE, DOC_CHROME, 0, 0, 0) == 0,
              "chrome hover answers 0 after its routed leave");
        check(hokka_pointer_op(PTR_HOVER_NODE, DOC_PAGE, 0, 0, 0) == page_owner_h,
              "chrome leave leaves page hover pinned");
        check(hokka_pointer_op(PTR_MOVE, DOC_CHROME, chrome_x, chrome_y, 0) == CURSOR_TEXT &&
              hokka_pointer_op(PTR_HOVER_NODE, DOC_CHROME, 0, 0, 0) == chrome_owner_h,
              "chrome hover restores on routed move (pinned)");
        (void)hokka_doc_select(DOC_PAGE);
    }

    // 4. `dom_reset` clears the hover read: a routed reset of the
    //    page from page selection answers 0 there while its
    //    accounted bytes clip to 0; chrome stands pinned. The
    //    reload answers 0 until the next hover move. Mirror image
    //    from chrome selection: a routed reset of chrome answers 0
    //    there, page's hover standing pinned.
    {
        (void)hokka_doc_select(DOC_PAGE);
        uint64_t chrome_nodes0 = hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0);
        uint64_t w = hokka_doc_lifecycle_op(LIFE_RESET, DOC_PAGE, 0, 0, 0);
        check(w == 1, "routed RESET return stays 1 (pinned)");
        check(hokka_pointer_op(PTR_HOVER_NODE, DOC_PAGE, 0, 0, 0) == 0,
              "page hover answers 0 after its routed reset (closed document)");
        check(hokka_ledger_doc_bytes(DOC_PAGE) == 0,
              "accounted page bytes clip to 0 after the routed reset (pinned)");
        check(hokka_pointer_op(PTR_HOVER_NODE, DOC_CHROME, 0, 0, 0) == chrome_owner_h &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) == chrome_nodes0,
              "page reset leaves chrome hover and nodes pinned");
        check(legacy_load(kPageHtml) > 0 &&
              hokka_pointer_op(PTR_HOVER_NODE, DOC_PAGE, 0, 0, 0) == 0,
              "reloaded page hover answers 0 until the next move");
        int page_item = find_text_item("PageBtn");
        if (page_item >= 0) item_point((uint32_t)page_item, &page_x, &page_y);
        page_owner_h = hokka_pointer_op(PTR_HIT_TEST_OWNER, DOC_PAGE, page_x, page_y, 0);
        check((page_x || page_y) &&
              hokka_pointer_op(PTR_MOVE, DOC_PAGE, page_x, page_y, 0) == CURSOR_TEXT &&
              hokka_pointer_op(PTR_HOVER_NODE, DOC_PAGE, 0, 0, 0) == page_owner_h,
              "reloaded page hover names its button after a routed move");
    }
    {
        (void)hokka_doc_select(DOC_CHROME);
        uint64_t w = hokka_doc_lifecycle_op(LIFE_RESET, DOC_CHROME, 0, 0, 0);
        check(w == 1, "routed chrome RESET return stays 1 (pinned)");
        check(hokka_pointer_op(PTR_HOVER_NODE, DOC_CHROME, 0, 0, 0) == 0,
              "chrome hover answers 0 after its routed reset");
        check(hokka_ledger_doc_bytes(DOC_CHROME) == 0,
              "accounted chrome bytes clip to 0 after the routed reset (pinned)");
        check(legacy_load(kChromeHtml) > 0 &&
              hokka_pointer_op(PTR_HOVER_NODE, DOC_CHROME, 0, 0, 0) == 0,
              "reloaded chrome hover answers 0 until the next move");
        int chrome_item = find_text_item("ChromeBtn");
        if (chrome_item >= 0) item_point((uint32_t)chrome_item, &chrome_x, &chrome_y);
        chrome_owner_h = hokka_pointer_op(PTR_HIT_TEST_OWNER, DOC_CHROME, chrome_x, chrome_y, 0);
        check((chrome_x || chrome_y) &&
              hokka_pointer_op(PTR_MOVE, DOC_CHROME, chrome_x, chrome_y, 0) == CURSOR_TEXT &&
              hokka_pointer_op(PTR_HOVER_NODE, DOC_CHROME, 0, 0, 0) == chrome_owner_h &&
              hokka_pointer_op(PTR_HOVER_NODE, DOC_PAGE, 0, 0, 0) == page_owner_h,
              "reloaded chrome hover names its button; page hover pinned");
        (void)hokka_doc_select(DOC_PAGE);
    }

    // 5. Unknown doc_id / unknown op answer 0 and mutate nothing
    //    (both hovers snapshotted immediately before, node counts
    //    and accounted bytes pinned across the refusal).
    {
        uint64_t page_nodes = hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0);
        uint64_t chrome_nodes = hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0);
        uint64_t page_bytes = hokka_ledger_doc_bytes(DOC_PAGE);
        uint64_t chrome_bytes = hokka_ledger_doc_bytes(DOC_CHROME);
        check(hokka_pointer_op(PTR_HOVER_NODE, DOC_UNKNOWN, 0, 0, 0) == 0,
              "pointer_op(hover_node) with unknown doc_id answers 0");
        int unknown_op_zero =
            hokka_pointer_op(99, DOC_PAGE, page_x, page_y, 0) == 0 &&
            hokka_pointer_op(99, DOC_CHROME, chrome_x, chrome_y, 0) == 0;
        check(unknown_op_zero, "pointer_op with unknown op answers 0");
        check(hokka_pointer_op(PTR_HOVER_NODE, DOC_PAGE, 0, 0, 0) == page_owner_h &&
              hokka_pointer_op(PTR_HOVER_NODE, DOC_CHROME, 0, 0, 0) == chrome_owner_h &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) == page_nodes &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) == chrome_nodes &&
              hokka_ledger_doc_bytes(DOC_PAGE) == page_bytes &&
              hokka_ledger_doc_bytes(DOC_CHROME) == chrome_bytes,
              "unknown-doc/op hover reads mutate no hover, nodes or bytes");
    }

    // 6. Legacy pin: the legacy selection-bound hover writes, the
    //    batch-17 routed ops, and batch-38 mode op 22 stand
    //    untouched on both documents.
    {
        (void)hokka_doc_select(DOC_PAGE);
        check(hokka_pointer_move(page_x / 1000.0f, page_y / 1000.0f) == CURSOR_TEXT &&
              hokka_pointer_op(PTR_HOVER_NODE, DOC_PAGE, 0, 0, 0) == page_owner_h,
              "legacy move under page hovers page button (pinned)");
        check(hokka_pointer_op(PTR_HIT_TEST_OWNER, DOC_PAGE, page_x, page_y, 0) == page_owner_h &&
              hokka_pointer_op(PTR_HIT_TEST_OWNER, DOC_CHROME, chrome_x, chrome_y, 0) == chrome_owner_h &&
              hokka_doc_mode_op(MODE_CANVAS_BG_NODE, DOC_PAGE) == 0 &&
              hokka_doc_mode_op(MODE_CANVAS_BG_NODE, DOC_CHROME) == 0,
              "batch-17 owner op and batch-38 canvas origin stand untouched (pinned)");
        (void)hokka_doc_select(DOC_CHROME);
        check(hokka_pointer_move(chrome_x / 1000.0f, chrome_y / 1000.0f) == CURSOR_TEXT &&
              hokka_pointer_op(PTR_HOVER_NODE, DOC_CHROME, 0, 0, 0) == chrome_owner_h &&
              hokka_pointer_op(PTR_HOVER_NODE, DOC_PAGE, 0, 0, 0) == page_owner_h,
              "legacy move under chrome hovers chrome button; page pinned");
        (void)hokka_doc_select(DOC_PAGE);
    }

    if (g_fail) {
        printf("RESULT FAIL\n");
        return 1;
    }
    printf("RESULT PASS\n");
    return 0;
}
