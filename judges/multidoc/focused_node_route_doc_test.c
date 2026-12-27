// ============================================================================
// judges/multidoc/focused_node_route_doc_test.c — the per-document
//                                              focused node resolves in
//                                              the named document (batch 40)
// ============================================================================
//
// WHY
//   #206 stage 1: batches 7-39 routed every handle-, id-, focus-, query-,
//   document-state-, pointer- and mode-taking export by its document
//   token. The batch-15 focus family routes focus WRITES (AT_IN_DOC /
//   KEY_IN_DOC / SUBMIT_IN_DOC) and reads only whether A live editable
//   control is focused (op 1 FOCUSED) plus its VALUE — but the focused
//   NODE ITSELF has no named-document read at all:
//   - `Engine.focus_dense` (`u32` dense index, core/types.goose) —
//     the editable control holding keyboard focus, stamped by
//     `hokka_input_at__doc` (core/form.goose) on a click and cleared
//     on a miss, read by the keyboard/value/submit bodies
//     (`hokka_input_key__doc`, `hokka_input_value__doc`,
//     `hokka_form_submit__doc`) — is observable only as a boolean
//     (batch-15 op 1) or through its value. A trusted host driver
//     composing page+chrome under one selection cannot tell WHICH
//     control in the other document holds focus, or address it by
//     handle for a routed read/write, without switching selection.
//     The handle is one u64 and rides the batch-15 numeric focus
//     multiplex as one new op (no new export, no widening of any
//     pinned op, no signature change):
//       op 7 -> the named document's focused node as a
//               generational handle minted in that document
//               (0 when nothing live/editable is focused)
//   Ops 0/1/3/5/6 keep their exact batch-15/20 semantics (pinned by
//   the batch-15/20 judges and re-pinned here for ops 1/5/6). An
//   unknown doc_id answers 0 and an unknown op answers 0; neither
//   mutates either engine (reading the focused node writes
//   nothing). A stale dense index (node destroyed/unlinked, or a
//   closed document whose nodes are gone) answers 0 through the
//   same `is_live` + `is_editable` gate the op-1 boolean uses,
//   never a neighbouring document's handle. No legacy read export
//   exists for this field — only the legacy
//   `hokka_input_focused` boolean and the selection-bound keyboard
//   writes — so nothing changes semantics; the read widens only
//   the trusted C/Rust host surface.
//
// WHAT
//   Loads disjoint form documents side by side (page: input
//   #page-q value q0; chrome: input #chrome-q value qq0), clicks
//   each input through the routed AT_IN_DOC, then requires, from
//   EITHER selection:
//   - op 7 names the requested document: it answers that
//     document's focused handle exactly (page == its #page-q
//     handle, chrome == its #chrome-q handle, both minted in their
//     own document and resolving there) while the companion
//     batch-15 FOCUSED op 1 answers 1 for that document;
//   - a routed AT_IN_DOC miss in page clears only page's focus:
//     the other document's focused handle, value and node counts
//     stand pinned (mirror image for chrome);
//   - a routed KEY_IN_DOC edits only the named document's focused
//     control (pinned write) and moves no focus;
//   - `dom_reset` clears the focused read: a routed reset of the
//     page answers 0 there (FOCUSED 0) while its accounted bytes
//     clip to 0, and the reload answers 0 until the next click —
//     chrome's focus stands pinned (mirror image from chrome
//     selection on chrome reset);
//   - destroying the focused node answers 0 (the stale gate): a
//     trusted destroy of page's #page-q answers 0 there while
//     chrome's focus stands pinned;
//   - unknown doc_id / unknown op answer 0 and mutate nothing
//     (both focused handles, both values, both node counts and
//     both accounted bytes pinned across the refusal);
//   - legacy pin: the legacy selection-bound focus writes, the
//     batch-15/20 routed ops, and batch-39 pointer op 9 stand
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

// Batch-15/20 focus ops re-pinned here: 1 FOCUSED, 5 AT_IN_DOC,
// 6 KEY_IN_DOC; 7 the focused node (batch 40).
#define FOCUS_FOCUSED       1u
#define FOCUS_AT_IN_DOC     5u
#define FOCUS_KEY_IN_DOC    6u
#define FOCUS_FOCUSED_NODE  7u

// Batch-20 focus text op re-pinned here: 5 SUBMIT_IN_DOC (and 2
// VALUE via the text multiplex).
#define FOCUS_TEXT_VALUE        2u
#define FOCUS_TEXT_SUBMIT_IN_DOC 5u

// Batch-17 pointer op re-pinned here: 9 hovered node (batch 39).
#define PTR_HOVER_NODE 9u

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

// Finds the first scene item whose text contains `needle` under the
// CURRENT selection (legacy scene read). Returns its index or -1.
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

// Disjoint fixtures: each document's form carries one named text
// input with a known initial value.
static const char kPageHtml[] =
    "<!doctype html><html><head><title>page-form</title></head><body>"
    "<form action=/search><input id=page-q name=q value=q0></form>"
    "</body></html>";
static const char kChromeHtml[] =
    "<!doctype html><html><head><title>chrome-form</title></head><body>"
    "<form action=/chrome-search><input id=chrome-q name=cq value=qq0></form>"
    "</body></html>";

int main(int argc, char **argv) {
    goose_init(argc, argv);
    const char *page_path = (argc > 1) ? argv[1] : "fixtures/welcome.html";
    (void)page_path;

    uint64_t page_q = 0, chrome_q = 0;
    uint32_t page_x = 0, page_y = 0, chrome_x = 0, chrome_y = 0;

    // 1. Page and chrome side by side (legacy loads under each
    //    selection — fixture setup). Record each #q handle via the
    //    batch-15 routed query, click each input at its scene
    //    point through AT_IN_DOC, then read op 7 back from page
    //    selection.
    {
        (void)hokka_doc_select(DOC_PAGE);
        check(legacy_load(kPageHtml) > 0, "page loads (setup)");
        page_q = hokka_dom_doc_query(1, DOC_PAGE, slice_of("#page-q"), 0);
        check(page_q != 0, "page #page-q resolves (setup)");
        int page_item = find_text_item("q0");
        check(page_item >= 0, "page input text run resolves (setup)");
        if (page_item >= 0) item_point((uint32_t)page_item, &page_x, &page_y);
        check((page_x || page_y) &&
              hokka_dom_focus_op(FOCUS_AT_IN_DOC, DOC_PAGE, page_x, page_y) == 1,
              "routed AT_IN_DOC(page input)=1 (setup)");

        (void)hokka_doc_select(DOC_CHROME);
        check(legacy_load(kChromeHtml) > 0, "chrome loads (setup)");
        chrome_q = hokka_dom_doc_query(1, DOC_CHROME, slice_of("#chrome-q"), 0);
        check(chrome_q != 0, "chrome #chrome-q resolves (setup)");
        int chrome_item = find_text_item("qq0");
        check(chrome_item >= 0, "chrome input text run resolves (setup)");
        if (chrome_item >= 0) item_point((uint32_t)chrome_item, &chrome_x, &chrome_y);
        check((chrome_x || chrome_y) &&
              hokka_dom_focus_op(FOCUS_AT_IN_DOC, DOC_CHROME, chrome_x, chrome_y) == 1,
              "routed AT_IN_DOC(chrome input)=1 (setup)");
        check(page_q != 0 && chrome_q != 0 && page_q != chrome_q,
              "page/chrome input handles are distinct (setup)");

        (void)hokka_doc_select(DOC_PAGE);
        uint64_t focused = hokka_dom_focus_op(FOCUS_FOCUSED_NODE, DOC_PAGE, 0, 0);
        check(focused == page_q,
              "focus_op(focused_node, page) is page input from page selection");
        focused = hokka_dom_focus_op(FOCUS_FOCUSED_NODE, DOC_CHROME, 0, 0);
        check(focused == chrome_q,
              "focus_op(focused_node, chrome) is chrome input from page selection");
        check(hokka_dom_node_doc_id(page_q) == DOC_PAGE &&
              hokka_dom_node_doc_id(chrome_q) == DOC_CHROME,
              "focused handles name their own documents (setup control)");
        check(hokka_dom_focus_op(FOCUS_FOCUSED, DOC_PAGE, 0, 0) == 1 &&
              hokka_dom_focus_op(FOCUS_FOCUSED, DOC_CHROME, 0, 0) == 1,
              "routed FOCUSED answers 1 in both documents (pinned op 1)");
        check(hokka_pointer_op(PTR_HOVER_NODE, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_pointer_op(PTR_HOVER_NODE, DOC_CHROME, 0, 0, 0) == 0,
              "batch-39 hover nodes still answer 0 (pinned)");
    }

    // 2. Mirror image from chrome selection: every focused read
    //    still names each document's own node; repeated reads
    //    never write either engine (both focused handles and both
    //    node counts pinned across the reads).
    {
        (void)hokka_doc_select(DOC_CHROME);
        uint64_t page_nodes0 = hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0);
        uint64_t chrome_nodes0 = hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0);
        uint64_t page_focused = hokka_dom_focus_op(FOCUS_FOCUSED_NODE, DOC_PAGE, 0, 0);
        uint64_t chrome_focused = hokka_dom_focus_op(FOCUS_FOCUSED_NODE, DOC_CHROME, 0, 0);
        check(page_focused == page_q && chrome_focused == chrome_q,
              "focused_node op names each document from chrome selection");
        check(hokka_dom_focus_op(FOCUS_FOCUSED_NODE, DOC_PAGE, 0, 0) == page_q &&
              hokka_dom_focus_op(FOCUS_FOCUSED_NODE, DOC_CHROME, 0, 0) == chrome_q &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) == page_nodes0 &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) == chrome_nodes0 &&
              hokka_dom_focus_op(FOCUS_FOCUSED, DOC_PAGE, 0, 0) == 1 &&
              hokka_dom_focus_op(FOCUS_FOCUSED, DOC_CHROME, 0, 0) == 1,
              "repeated focused_node reads never mutate either engine");
        (void)hokka_doc_select(DOC_PAGE);
    }

    // 3. A routed AT_IN_DOC miss clears only the named document's
    //    focus: miss page (far below content), chrome's focused
    //    handle and value stand pinned. Mirror image for chrome.
    //    Then a routed KEY_IN_DOC edits only page's focused control.
    {
        (void)hokka_doc_select(DOC_PAGE);
        uint64_t chrome_nodes0 = hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0);
        check(hokka_dom_focus_op(FOCUS_AT_IN_DOC, DOC_PAGE, 5000, 600000) == 0,
              "routed AT_IN_DOC(page miss) returns 0 (pinned)");
        check(hokka_dom_focus_op(FOCUS_FOCUSED_NODE, DOC_PAGE, 0, 0) == 0 &&
              hokka_dom_focus_op(FOCUS_FOCUSED, DOC_PAGE, 0, 0) == 0,
              "page focus answers 0 after its routed miss");
        check(hokka_dom_focus_op(FOCUS_FOCUSED_NODE, DOC_CHROME, 0, 0) == chrome_q &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) == chrome_nodes0,
              "page miss leaves chrome focus and nodes pinned");
        {
            int64_t vlen = 0;
            const uint8_t *vp = hokka_dom_focus_op_text(FOCUS_TEXT_VALUE, DOC_CHROME, 0, 0, &vlen);
            check(slice_eq(vp, vlen, "qq0"), "chrome focused value stands pinned (pinned)");
        }
        // Restore page focus, then type into page only (pinned write).
        check(hokka_dom_focus_op(FOCUS_AT_IN_DOC, DOC_PAGE, page_x, page_y) == 1 &&
              hokka_dom_focus_op(FOCUS_FOCUSED_NODE, DOC_PAGE, 0, 0) == page_q,
              "page focus restores on routed click (pinned)");
        check(hokka_dom_focus_op(FOCUS_KEY_IN_DOC, DOC_PAGE, 0, 'x') == 0,
              "routed KEY_IN_DOC printable key returns 0 (pinned)");
        {
            int64_t plen = 0, qlen = 0;
            const uint8_t *pp = hokka_dom_focus_op_text(FOCUS_TEXT_VALUE, DOC_PAGE, 0, 0, &plen);
            const uint8_t *qp = hokka_dom_focus_op_text(FOCUS_TEXT_VALUE, DOC_CHROME, 0, 0, &qlen);
            check(slice_eq(pp, plen, "q0x") && slice_eq(qp, qlen, "qq0"),
                  "routed key edits only the named document's value (pinned)");
            check(hokka_dom_focus_op(FOCUS_FOCUSED_NODE, DOC_PAGE, 0, 0) == page_q &&
                  hokka_dom_focus_op(FOCUS_FOCUSED_NODE, DOC_CHROME, 0, 0) == chrome_q,
                  "routed key moves no focus (pinned)");
        }

        (void)hokka_doc_select(DOC_CHROME);
        check(hokka_dom_focus_op(FOCUS_AT_IN_DOC, DOC_CHROME, 5000, 600000) == 0,
              "routed AT_IN_DOC(chrome miss) returns 0 (pinned)");
        check(hokka_dom_focus_op(FOCUS_FOCUSED_NODE, DOC_CHROME, 0, 0) == 0 &&
              hokka_dom_focus_op(FOCUS_FOCUSED, DOC_CHROME, 0, 0) == 0,
              "chrome focus answers 0 after its routed miss");
        check(hokka_dom_focus_op(FOCUS_FOCUSED_NODE, DOC_PAGE, 0, 0) == page_q,
              "chrome miss leaves page focus pinned");
        check(hokka_dom_focus_op(FOCUS_AT_IN_DOC, DOC_CHROME, chrome_x, chrome_y) == 1 &&
              hokka_dom_focus_op(FOCUS_FOCUSED_NODE, DOC_CHROME, 0, 0) == chrome_q,
              "chrome focus restores on routed click (pinned)");
        (void)hokka_doc_select(DOC_PAGE);
    }

    // 4. Destroying the focused node answers 0 (the stale gate): a
    //    trusted destroy of page's #page-q answers 0 there while
    //    chrome's focus stands pinned. The destroy also tells the
    //    truth: the handle is dead afterwards.
    {
        (void)hokka_doc_select(DOC_PAGE);
        check(hokka_dom_destroy(page_q) == 1, "trusted destroy of focused input returns 1 (setup)");
        check(hokka_dom_focus_op(FOCUS_FOCUSED_NODE, DOC_PAGE, 0, 0) == 0 &&
              hokka_dom_focus_op(FOCUS_FOCUSED, DOC_PAGE, 0, 0) == 0 &&
              hokka_dom_is_alive(page_q) == 0,
              "destroyed focused node answers 0 (stale gate)");
        check(hokka_dom_focus_op(FOCUS_FOCUSED_NODE, DOC_CHROME, 0, 0) == chrome_q &&
              hokka_dom_focus_op(FOCUS_FOCUSED, DOC_CHROME, 0, 0) == 1,
              "page destroy leaves chrome focus pinned");
    }

    // 5. `dom_reset` clears the focused read: a routed reset of the
    //    page from page selection answers 0 there (FOCUSED 0) while
    //    its accounted bytes clip to 0; chrome stands pinned. Mirror
    //    image from chrome selection on chrome reset/reload.
    {
        (void)hokka_doc_select(DOC_PAGE);
        uint64_t chrome_nodes0 = hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0);
        uint64_t w = hokka_doc_lifecycle_op(LIFE_RESET, DOC_PAGE, 0, 0, 0);
        check(w == 1, "routed RESET return stays 1 (pinned)");
        check(hokka_dom_focus_op(FOCUS_FOCUSED_NODE, DOC_PAGE, 0, 0) == 0 &&
              hokka_dom_focus_op(FOCUS_FOCUSED, DOC_PAGE, 0, 0) == 0,
              "page focus answers 0 after its routed reset (closed document)");
        check(hokka_ledger_doc_bytes(DOC_PAGE) == 0,
              "accounted page bytes clip to 0 after the routed reset (pinned)");
        check(hokka_dom_focus_op(FOCUS_FOCUSED_NODE, DOC_CHROME, 0, 0) == chrome_q &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) == chrome_nodes0,
              "page reset leaves chrome focus and nodes pinned");
        check(legacy_load(kPageHtml) > 0 &&
              hokka_dom_focus_op(FOCUS_FOCUSED_NODE, DOC_PAGE, 0, 0) == 0 &&
              hokka_dom_focus_op(FOCUS_FOCUSED, DOC_PAGE, 0, 0) == 0,
              "reloaded page focus answers 0 until the next click");
        page_q = hokka_dom_doc_query(1, DOC_PAGE, slice_of("#page-q"), 0);
        int page_item = find_text_item("q0");
        if (page_item >= 0) item_point((uint32_t)page_item, &page_x, &page_y);
        check(page_q != 0 && (page_x || page_y) &&
              hokka_dom_focus_op(FOCUS_AT_IN_DOC, DOC_PAGE, page_x, page_y) == 1 &&
              hokka_dom_focus_op(FOCUS_FOCUSED_NODE, DOC_PAGE, 0, 0) == page_q,
              "reloaded page focus names its input after a routed click");
    }
    {
        (void)hokka_doc_select(DOC_CHROME);
        uint64_t w = hokka_doc_lifecycle_op(LIFE_RESET, DOC_CHROME, 0, 0, 0);
        check(w == 1, "routed chrome RESET return stays 1 (pinned)");
        check(hokka_dom_focus_op(FOCUS_FOCUSED_NODE, DOC_CHROME, 0, 0) == 0 &&
              hokka_dom_focus_op(FOCUS_FOCUSED, DOC_CHROME, 0, 0) == 0,
              "chrome focus answers 0 after its routed reset");
        check(legacy_load(kChromeHtml) > 0 &&
              hokka_dom_focus_op(FOCUS_FOCUSED_NODE, DOC_CHROME, 0, 0) == 0,
              "reloaded chrome focus answers 0 until the next click");
        chrome_q = hokka_dom_doc_query(1, DOC_CHROME, slice_of("#chrome-q"), 0);
        int chrome_item = find_text_item("qq0");
        if (chrome_item >= 0) item_point((uint32_t)chrome_item, &chrome_x, &chrome_y);
        check(chrome_q != 0 && (chrome_x || chrome_y) &&
              hokka_dom_focus_op(FOCUS_AT_IN_DOC, DOC_CHROME, chrome_x, chrome_y) == 1 &&
              hokka_dom_focus_op(FOCUS_FOCUSED_NODE, DOC_CHROME, 0, 0) == chrome_q &&
              hokka_dom_focus_op(FOCUS_FOCUSED_NODE, DOC_PAGE, 0, 0) == page_q,
              "reloaded chrome focus names its input; page focus pinned");
        (void)hokka_doc_select(DOC_PAGE);
    }

    // 6. Unknown doc_id / unknown op answer 0 and mutate nothing
    //    (both focused handles, both values, both node counts and
    //    both accounted bytes pinned across the refusal).
    {
        uint64_t page_nodes = hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0);
        uint64_t chrome_nodes = hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0);
        uint64_t page_bytes = hokka_ledger_doc_bytes(DOC_PAGE);
        uint64_t chrome_bytes = hokka_ledger_doc_bytes(DOC_CHROME);
        int64_t plen = 0, qlen = 0;
        const uint8_t *pp = hokka_dom_focus_op_text(FOCUS_TEXT_VALUE, DOC_PAGE, 0, 0, &plen);
        char pval[64], qval[64];
        snprintf(pval, sizeof(pval), "%.*s", (int)(plen > 63 ? 63 : plen), pp ? (const char *)pp : "");
        const uint8_t *qp = hokka_dom_focus_op_text(FOCUS_TEXT_VALUE, DOC_CHROME, 0, 0, &qlen);
        snprintf(qval, sizeof(qval), "%.*s", (int)(qlen > 63 ? 63 : qlen), qp ? (const char *)qp : "");
        check(hokka_dom_focus_op(FOCUS_FOCUSED_NODE, DOC_UNKNOWN, 0, 0) == 0,
              "focus_op(focused_node) with unknown doc_id answers 0");
        int unknown_op_zero =
            hokka_dom_focus_op(99, DOC_PAGE, page_x, page_y) == 0 &&
            hokka_dom_focus_op(99, DOC_CHROME, chrome_x, chrome_y) == 0;
        check(unknown_op_zero, "focus_op with unknown op answers 0");
        check(hokka_dom_focus_op(FOCUS_FOCUSED_NODE, DOC_PAGE, 0, 0) == page_q &&
              hokka_dom_focus_op(FOCUS_FOCUSED_NODE, DOC_CHROME, 0, 0) == chrome_q &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) == page_nodes &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) == chrome_nodes &&
              hokka_ledger_doc_bytes(DOC_PAGE) == page_bytes &&
              hokka_ledger_doc_bytes(DOC_CHROME) == chrome_bytes &&
              strcmp(pval, "q0") == 0 && strcmp(qval, "qq0") == 0,
              "unknown-doc/op focused reads mutate no focus, values, nodes or bytes");
    }

    // 7. Legacy pin: the legacy selection-bound focus writes and the
    //    batch-15/20 routed ops plus batch-39 op 9 stand untouched
    //    on both documents; SUBMIT_IN_DOC names each form.
    {
        (void)hokka_doc_select(DOC_PAGE);
        check(hokka_input_at(page_x / 1000.0f, page_y / 1000.0f) == 1 &&
              hokka_dom_focus_op(FOCUS_FOCUSED_NODE, DOC_PAGE, 0, 0) == page_q &&
              hokka_dom_focus_op(FOCUS_FOCUSED_NODE, DOC_CHROME, 0, 0) == chrome_q,
              "legacy input_at under page focuses page input; chrome pinned");
        {
            int64_t plen = 0;
            const uint8_t *pp = hokka_dom_focus_op_text(FOCUS_TEXT_SUBMIT_IN_DOC, DOC_PAGE, 0, 0, &plen);
            check(plen >= 0 && slice_eq(pp, plen, "/search?q=q0"),
                  "SUBMIT_IN_DOC(page) names page form URL (pinned)");
        }
        (void)hokka_doc_select(DOC_CHROME);
        check(hokka_input_at(chrome_x / 1000.0f, chrome_y / 1000.0f) == 1 &&
              hokka_dom_focus_op(FOCUS_FOCUSED_NODE, DOC_CHROME, 0, 0) == chrome_q &&
              hokka_dom_focus_op(FOCUS_FOCUSED_NODE, DOC_PAGE, 0, 0) == page_q,
              "legacy input_at under chrome focuses chrome input; page pinned");
        {
            int64_t qlen = 0;
            const uint8_t *qp = hokka_dom_focus_op_text(FOCUS_TEXT_SUBMIT_IN_DOC, DOC_CHROME, 0, 0, &qlen);
            check(qlen >= 0 && slice_eq(qp, qlen, "/chrome-search?cq=qq0"),
                  "SUBMIT_IN_DOC(chrome) names chrome form URL (pinned)");
        }
        (void)hokka_doc_select(DOC_PAGE);
    }

    if (g_fail) {
        printf("RESULT FAIL\n");
        return 1;
    }
    printf("RESULT PASS\n");
    return 0;
}
