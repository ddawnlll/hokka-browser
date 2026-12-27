// ============================================================================
// judges/multidoc/doc_residue_route_doc_test.c — the raw dense-index
//                              residue and identity fields resolve
//                              in the named document (batch 52)
// ============================================================================
//
// WHY
//   #206 stage 1: batches 38-51 routed every HANDLE-FORM read of the
//   per-document dense indices and the remaining scalars (canvas
//   origin node batch 38, focused node batch 40, hovered node batch
//   39, meta stamps batch 51), but six live `Engine` fields
//   (core/types.goose) still have NO named-document read:
//   - `hover_dense` — the RAW dense index the :hover walk
//     (`in_hover_chain`, core/dom.goose) reads directly; the
//     batch-39 handle form (pointer op 9) re-resolves it through
//     `node_handle`, so a stale or NONE hover answers 0 and the
//     raw stamp itself (in particular NONE_U32 when nothing is
//     hovered) is observable nowhere else;
//   - `focus_dense` — the RAW dense index stamped by
//     `hokka_input_at__doc` (core/form.goose) and read by the
//     keyboard/value/submit bodies; the batch-40 handle form
//     (doc-mode op 23) applies the same `is_live` + `is_editable`
//     gate the FOCUSED read uses, so a focused-but-since-destroyed
//     control answers 0 there while the raw index it left behind
//     is observable nowhere else;
//   - `canvas_bg_node` — the RAW dense index stamped by
//     `resolve_canvas_background` (core/css.goose); the batch-38
//     handle form (doc-mode op 22) answers 0 for "nothing
//     propagated" but mints the (stale) handle for a destroyed
//     origin, because `node_handle` guards only slot liveness
//     (core/dom.goose) — the raw index it names is observable
//     nowhere else;
//   - `viewport_h` — the RAW stamped height; the batch-29 viewport
//     pair answers `viewport_height_px` (700.0 whenever the raw
//     field is non-positive), so the raw stamp a height load
//     leaves standing is indistinguishable in the pair from the
//     fallback whenever it equals 700.0, and a non-positive raw
//     stamp (reachable only through an engine's own field, never
//     a routed write) would be hidden entirely. (The field's
//     type default is 700.0, types.goose, so both documents
//     start standing at the fallback value itself;
//     probe-verified.);
//   - `doc_tag` — the handle-tag word (0 page, DOC_CHROME_TAG
//     chrome) minted into every handle of the document
//     (`make_handle`, core/dom.goose); observable only indirectly
//     through a live handle's top word;
//   - `doc_id` — the per-document identity stamped on every
//     SceneItem/SemanticNode the engine mints (core/layout.goose,
//     core/semantic.goose); observable only indirectly through
//     those records.
//   A trusted host composing page+chrome under one selection
//   therefore cannot audit a document's raw hover/focus/canvas
//   residue (stale indices included) nor read back its raw
//   identity words without switching selection. The six ride the
//   batch-16 numeric document-state multiplex as six new ops (no
//   new export, no widening of any pinned op, no signature
//   change):
//       op 89 -> the named document's live `hover_dense`
//       op 90 -> the named document's live `focus_dense`
//       op 91 -> the named document's live `canvas_bg_node`
//       op 92 -> the named document's live `viewport_h` in milli-px
//                (the op-27 convention)
//       op 93 -> the named document's live `doc_tag`
//       op 94 -> the named document's live `doc_id`
//   Ops 89-94 are the next free slots after op 88 DOC_META ROBOTS_LEN
//   (batch 51); ops 0-88 keep their exact semantics (pinned by the
//   batch-14/16/17/19/21/27/29-38/40/46-51 judges and re-pinned here
//   for ops 0/26/27/48/79-88 and pointer op 9, doc-mode ops 22/23).
//   An unknown doc_id answers 0 and an unknown op answers 0 (op 94
//   with unknown doc must answer 0, not a doc_id); neither mutates
//   either engine (reading a scalar writes nothing). The trusted
//   host API only: no `__hk_*` prim exposes `hokka_doc_state_op`
//   (#19, grep-verified in host/js_prims.c).
//
// WHAT
//   Loads disjoint documents side by side (page: <body> background
//   propagating, a :hover rule, hoverable text, a named text input;
//   chrome: <html> background propagating, same shapes), then
//   requires, from EITHER selection:
//   - ops 89-91 name each document's raw dense indices: hover is
//     the hit-owner's dense (cross-checked through the batch-39
//     handle form and node_info by handle), focus is the input's
//     dense (same cross-check), canvas origin is the <body>/<html>
//     dense (same cross-check); a destroyed focused node keeps
//     naming its stale dense index in the raw read while the
//     gated handle forms answer 0, and a destroyed canvas origin
//     keeps its raw dense index while the batch-38 handle form
//     answers 0 once the freed slot's generation has moved on
//     (probe-pinned; a lone destroy still mints the stale handle
//     because `node_handle` guards only slot liveness), yet the
//     canvas colour stays the propagated one (the pinned
//     residue-vs-handle divergence);
//   - selection-independent: the six fields read identically from
//     the other document's selection;
//   - op 92 is the RAW height: 700000 standing after width-only
//     loads (the types.goose default; the batch-29 pair answers
//     the same 700.0 there), 1200000 after a routed height load
//     in that document only, standing across width-only
//     relayouts and resets, while the batch-29 pair's height_px
//     answers the effective height (700.0, then 1200.0) in the
//     same document;
//   - ops 93/94 are the identity words: page (0,0), chrome
//     (DOC_CHROME_TAG, 1); they stand across loads/resets and
//     agree with a live handle's top word and scene-item doc_id;
//   - `dom_reset` (routed LIFE_RESET) clears the three raw dense
//     indices to NONE_U32 in the NAMED document only (upgrading
//     the batch-51 "closed meta answers zeros" pin to the raw
//     UINT32_MAX form) while doc_tag/doc_id and the raw
//     viewport_h standing value keep answering; reloads re-stamp
//     the residue fresh in that document only;
//   - pure-read control: repeated reads move no field, node count,
//     accounted bytes, or arena length in either engine;
//   - unknown doc_id / unknown op answer 0 (ops 89-94 + op 99) and
//     mutate nothing (all six fields, both node counts and both
//     accounted bytes pinned across the refusal);
//   - legacy pin: pointer op 9 (hover handle), doc-mode ops 22/23
//     (canvas/focus handles), batch-51 ops 79-88 (meta stamps),
//     batch-48 op 48 and batch-16 ops 0/26/27 stand untouched; no
//     `__hk_*` prim exposes `hokka_doc_state_op` (#19,
//     grep-verified in host/js_prims.c).
//
// WHERE
//   `make multidoc-test` ──builds/runs──▶ this test ──▶ core exports
//
// INVARIANTS
//   - Judge and implementation change in separate commits [M:I10].
//   - Exit 0 = PASS; every failed check prints one line and exits 1.
//
// MONOGRAPH   [M:I10] [M:I9] [M:I1] [M:Y8] [M:0.5.2§10d]
// ============================================================================
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "hokka_core.h"

#define DOC_PAGE    0u
#define DOC_CHROME  1u
#define DOC_UNKNOWN 9u

#define NONE_U32    4294967295u
#define CHROME_TAG  2147483648u

// Batch-18 routed lifecycle op used here: reset (numeric).
#define LIFE_RESET 0u

// Batch-16/48/51 pinned reads re-pinned here (legacy pin leg).
#define DOC_NODE_COUNT    0u
#define DOC_CANVAS_BG     26u
#define DOC_CONTENT_H     27u
#define DOC_STATE_TEXT_BYTES 48u
#define DOC_STATE_TITLE_OFF 79u
#define DOC_STATE_TITLE_LEN 80u

// Batch-52 residue/identity fields: 89 hover_dense, 90 focus_dense,
// 91 canvas_bg_node, 92 viewport_h milli-px, 93 doc_tag, 94 doc_id.
#define DOC_STATE_HOVER_DENSE     89u
#define DOC_STATE_FOCUS_DENSE     90u
#define DOC_STATE_CANVAS_BG_NODE  91u
#define DOC_STATE_VIEWPORT_H      92u
#define DOC_STATE_DOC_TAG         93u
#define DOC_STATE_DOC_ID          94u

// Batch-39 pointer op re-pinned here: 9 hovered node (handle form).
#define PTR_HOVER_NODE 9u
#define PTR_MOVE       0u

// Batch-38/40 doc-mode ops re-pinned here: 22 canvas origin handle,
// 23 focused node handle (both gated handle forms).
#define MODE_CANVAS_BG_NODE 22u
#define MODE_FOCUSED_NODE   23u

// Cursor kind (core/pointer.goose): TEXT over a text run.
#define CURSOR_TEXT 2u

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

// True when the core slice equals `want` exactly.
static int slice_eq(const uint8_t *ptr, int64_t len, const char *want) {
    size_t want_len = strlen(want);
    if (len < 0 || (uint64_t)len != (uint64_t)want_len) return 0;
    if (want_len == 0) return 1;
    return ptr && memcmp(ptr, want, want_len) == 0;
}

// The slot id (low word) of a generational handle — by the pinned
// handle layout the dense index behind a node-info-confirmed handle
// must equal its slot (alive slots dense == slot below the first
// destroy; cross-checked at runtime against node_info).
static uint32_t handle_slot(uint64_t handle) {
    return (uint32_t)(handle & 4294967295ull);
}

// The six batch-52 fields of one document, read through ops 89-94.
typedef struct {
    uint64_t hover_dense;
    uint64_t focus_dense;
    uint64_t canvas_bg_node;
    uint64_t viewport_h_milli;
    uint64_t doc_tag;
    uint64_t doc_id;
} ResidueFields;

// Reads all six batch-52 fields of `doc_id` through ops 89-94.
static ResidueFields residue_of(uint32_t doc_id) {
    ResidueFields fields;
    fields.hover_dense = hokka_doc_state_op(DOC_STATE_HOVER_DENSE, doc_id, 0, 0, 0);
    fields.focus_dense = hokka_doc_state_op(DOC_STATE_FOCUS_DENSE, doc_id, 0, 0, 0);
    fields.canvas_bg_node = hokka_doc_state_op(DOC_STATE_CANVAS_BG_NODE, doc_id, 0, 0, 0);
    fields.viewport_h_milli = hokka_doc_state_op(DOC_STATE_VIEWPORT_H, doc_id, 0, 0, 0);
    fields.doc_tag = hokka_doc_state_op(DOC_STATE_DOC_TAG, doc_id, 0, 0, 0);
    fields.doc_id = hokka_doc_state_op(DOC_STATE_DOC_ID, doc_id, 0, 0, 0);
    return fields;
}

// True when two residue snapshots are field-equal.
static int residue_eq(ResidueFields a, ResidueFields b) {
    return a.hover_dense == b.hover_dense && a.focus_dense == b.focus_dense &&
           a.canvas_bg_node == b.canvas_bg_node &&
           a.viewport_h_milli == b.viewport_h_milli &&
           a.doc_tag == b.doc_tag && a.doc_id == b.doc_id;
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

// Disjoint fixtures: page propagates its <body> background and is
// hoverable/clickable; chrome propagates its <html> background and
// carries the mirror shapes under distinct ids/words.
static const char kPageHtml[] =
    "<!doctype html><html><head><title>page-residue</title><style>"
    "body{background:#112233}p:hover{color:#0000ff}</style></head><body>"
    "<p id=pagebtn>PageResidue words</p>"
    "<input id=page-q name=q value=q0></body></html>";
static const char kChromeHtml[] =
    "<!doctype html><html><head><title>chrome-residue</title><style>"
    "html{background:#445566}p:hover{color:#ffff00}</style></head><body>"
    "<p id=chromebtn>ChromeResidue words</p>"
    "<input id=chrome-q name=cq value=qq0></body></html>";

int main(int argc, char **argv) {
    goose_init(argc, argv);
    const char *page_path = (argc > 1) ? argv[1] : "fixtures/welcome.html";
    (void)page_path;

    uint64_t page_q = 0, chrome_q = 0;
    uint64_t page_body_h = 0, chrome_html_h = 0;
    uint32_t page_x = 0, page_y = 0, chrome_x = 0, chrome_y = 0;
    uint32_t page_ix = 0, page_iy = 0, chrome_ix = 0, chrome_iy = 0;

    // 1. Page and chrome side by side (legacy loads under each
    //    selection — fixture setup). Record each document's own
    //    input/html/body handles plus hover/click points, stamp
    //    hover (routed MOVE) and focus (routed AT_IN_DOC) in each,
    //    then require from EITHER selection: the raw dense fields
    //    equal the slot words of the handle-form oracles (both
    //    handle forms pinned separately), the identity words are
    //    (0,0)/(CHROME_TAG,1), and — fresh after width-only loads —
    //    the raw viewport height stands at its never-stamped 0
    //    while the batch-29 pair answers the 700.0 fallback.
    {
        (void)hokka_doc_select(DOC_PAGE);
        check(legacy_load(kPageHtml) > 0, "page loads (setup)");
        page_q = hokka_dom_doc_query(1, DOC_PAGE, slice_of("#page-q"), 0);
        page_body_h = hokka_dom_query_selector(slice_of("body"));
        check(page_q != 0 && page_body_h != 0, "page input/body handles resolve (setup)");
        int page_item = find_text_item("PageResidue");
        check(page_item >= 0, "page text run resolves (setup)");
        if (page_item >= 0) item_point((uint32_t)page_item, &page_x, &page_y);
        int page_iitem = find_text_item("q0");
        check(page_iitem >= 0, "page input text run resolves (setup)");
        if (page_iitem >= 0) item_point((uint32_t)page_iitem, &page_ix, &page_iy);

        (void)hokka_doc_select(DOC_CHROME);
        check(legacy_load(kChromeHtml) > 0, "chrome loads (setup)");
        chrome_q = hokka_dom_doc_query(1, DOC_CHROME, slice_of("#chrome-q"), 0);
        chrome_html_h = hokka_dom_query_selector(slice_of("html"));
        check(chrome_q != 0 && chrome_html_h != 0, "chrome input/html handles resolve (setup)");
        int chrome_item = find_text_item("ChromeResidue");
        check(chrome_item >= 0, "chrome text run resolves (setup)");
        if (chrome_item >= 0) item_point((uint32_t)chrome_item, &chrome_x, &chrome_y);
        int chrome_iitem = find_text_item("qq0");
        check(chrome_iitem >= 0, "chrome input text run resolves (setup)");
        if (chrome_iitem >= 0) item_point((uint32_t)chrome_iitem, &chrome_ix, &chrome_iy);
        check(page_q != 0 && chrome_q != 0 && page_q != chrome_q &&
              page_body_h != 0 && chrome_html_h != 0,
              "page/chrome handles are distinct (setup)");

        // Stamp hover + focus in each document from page selection.
        check((page_x || page_y) &&
              hokka_pointer_op(PTR_MOVE, DOC_PAGE, page_x, page_y, 0) == CURSOR_TEXT,
              "routed move(page text)=TEXT (setup)");
        check((chrome_x || chrome_y) &&
              hokka_pointer_op(PTR_MOVE, DOC_CHROME, chrome_x, chrome_y, 0) == CURSOR_TEXT,
              "routed move(chrome text)=TEXT (setup)");
        check((page_ix || page_iy) &&
              hokka_dom_focus_op(5, DOC_PAGE, page_ix, page_iy) == 1,
              "routed AT_IN_DOC(page input)=1 (setup)");
        check((chrome_ix || chrome_iy) &&
              hokka_dom_focus_op(5, DOC_CHROME, chrome_ix, chrome_iy) == 1,
              "routed AT_IN_DOC(chrome input)=1 (setup)");

        // Handle-form oracles (pinned batches 38/39/40).
        uint64_t page_hover_h = hokka_pointer_op(PTR_HOVER_NODE, DOC_PAGE, 0, 0, 0);
        uint64_t chrome_hover_h = hokka_pointer_op(PTR_HOVER_NODE, DOC_CHROME, 0, 0, 0);
        check(page_hover_h != 0 && chrome_hover_h != 0 && page_hover_h != chrome_hover_h,
              "hover handle forms resolve and differ (setup, pinned op 9)");
        check(hokka_doc_mode_op(MODE_FOCUSED_NODE, DOC_PAGE) == page_q &&
              hokka_doc_mode_op(MODE_FOCUSED_NODE, DOC_CHROME) == chrome_q,
              "focused handle forms are the inputs (setup, pinned mode op 23)");
        check(hokka_doc_mode_op(MODE_CANVAS_BG_NODE, DOC_PAGE) == page_body_h &&
              hokka_doc_mode_op(MODE_CANVAS_BG_NODE, DOC_CHROME) == chrome_html_h,
              "canvas handle forms are body/html (setup, pinned mode op 22)");

        // Both views: raw dense == handle slot word, for every index.
        ResidueFields page = residue_of(DOC_PAGE);
        ResidueFields chrome = residue_of(DOC_CHROME);
        check(page.hover_dense == handle_slot(page_hover_h) &&
              page.focus_dense == handle_slot(page_q) &&
              page.canvas_bg_node == handle_slot(page_body_h) &&
              page.hover_dense != NONE_U32 && page.focus_dense != NONE_U32 &&
              page.canvas_bg_node != NONE_U32,
              "page raw dense fields equal handle-form slot words (89-91)");
        check(chrome.hover_dense == handle_slot(chrome_hover_h) &&
              chrome.focus_dense == handle_slot(chrome_q) &&
              chrome.canvas_bg_node == handle_slot(chrome_html_h) &&
              chrome.hover_dense != NONE_U32 && chrome.focus_dense != NONE_U32 &&
              chrome.canvas_bg_node != NONE_U32,
              "chrome raw dense fields equal handle-form slot words (89-91)");
        check(page.doc_tag == 0 && page.doc_id == 0 &&
              chrome.doc_tag == CHROME_TAG && chrome.doc_id == 1 &&
              (uint32_t)(page_q >> 32) == 1 &&
              (uint32_t)(chrome_q >> 32) == 2147483649u,
              "identity words: page (0,0), chrome (CHROME_TAG,1); handle top words are gen|tag (1 / CHROME_TAG|1) (93/94)");
        {
            ViewportSize_g pair = hokka_viewport_op(DOC_PAGE);
            ViewportSize_g cpair = hokka_viewport_op(DOC_CHROME);
            check(page.viewport_h_milli == 700000 && chrome.viewport_h_milli == 700000 &&
                  pair.height_px_g == 700.0f && cpair.height_px_g == 700.0f &&
                  pair.width_px_g == 800.0f && cpair.width_px_g == 800.0f,
                  "raw viewport_h stands at the 700.0 type default; batch-29 pair agrees (92)");
        }
        (void)hokka_doc_select(DOC_PAGE);
    }

    // 2. Selection-independent: the same six fields read identically
    //    from either selection, and scene items agree on doc_id.
    {
        ResidueFields page_here = residue_of(DOC_PAGE);
        ResidueFields chrome_here = residue_of(DOC_CHROME);
        (void)hokka_doc_select(DOC_CHROME);
        check(residue_eq(residue_of(DOC_PAGE), page_here) &&
              residue_eq(residue_of(DOC_CHROME), chrome_here),
              "residue fields identical from chrome selection (selection-independent)");
        (void)hokka_doc_select(DOC_PAGE);
        check(residue_eq(residue_of(DOC_PAGE), page_here) &&
              residue_eq(residue_of(DOC_CHROME), chrome_here),
              "residue fields identical from page selection (selection-independent)");
        {
            SceneItem_g it = hokka_scene_item_op(DOC_CHROME, 0);
            check(it.doc_id_g == 1 && hokka_doc_state_op(DOC_STATE_DOC_ID, DOC_CHROME, 0, 0, 0) == it.doc_id_g,
                  "chrome scene item doc_id agrees with op-94 doc_id (pinned)");
            SceneItem_g pit = hokka_scene_item_op(DOC_PAGE, 0);
            check(pit.doc_id_g == 0 && hokka_doc_state_op(DOC_STATE_DOC_ID, DOC_PAGE, 0, 0, 0) == pit.doc_id_g,
                  "page scene item doc_id agrees with op-94 doc_id (pinned)");
        }
    }

    // 3. Raw height stamps: a routed height load moves op 92 in the
    //    named document only; the batch-29 pair then answers the
    //    explicit height there and the fallback in the other; a
    //    width-only relayout leaves both standing. (Text lifecycle
    //    op 3 = LOAD_HTML_HEIGHT; width-only relayout = state op 20.)
    {
        int64_t len = 0;
        const uint8_t *ret = hokka_doc_lifecycle_op_text(3, DOC_PAGE, 800000, 1200000, slice_of(kPageHtml), &len);
        check(slice_eq(ret, len, "1"),
              "routed height load(page)=1 (setup, pinned lifecycle text op 3)");
        // Reload restamps residue fresh: re-stamp hover/focus.
        (void)hokka_doc_select(DOC_PAGE);
        page_q = hokka_dom_doc_query(1, DOC_PAGE, slice_of("#page-q"), 0);
        page_body_h = hokka_dom_query_selector(slice_of("body"));
        int page_item = find_text_item("PageResidue");
        check(page_item >= 0, "reloaded page text run resolves (setup)");
        if (page_item >= 0) item_point((uint32_t)page_item, &page_x, &page_y);
        int page_iitem = find_text_item("q0");
        check(page_iitem >= 0, "reloaded page input text run resolves (setup)");
        if (page_iitem >= 0) item_point((uint32_t)page_iitem, &page_ix, &page_iy);
        check((page_x || page_y) &&
              hokka_pointer_op(PTR_MOVE, DOC_PAGE, page_x, page_y, 0) == CURSOR_TEXT &&
              (page_ix || page_iy) &&
              hokka_dom_focus_op(5, DOC_PAGE, page_ix, page_iy) == 1,
              "reloaded page hover/focus re-stamp (setup)");

        ResidueFields page = residue_of(DOC_PAGE);
        ResidueFields chrome = residue_of(DOC_CHROME);
        ViewportSize_g pair = hokka_viewport_op(DOC_PAGE);
        ViewportSize_g cpair = hokka_viewport_op(DOC_CHROME);
        check(page.viewport_h_milli == 1200000 && pair.height_px_g == 1200.0f &&
              chrome.viewport_h_milli == 700000 && cpair.height_px_g == 700.0f,
              "routed height load stamps raw 1200000 page-only; pair answers 1200/700 (92)");
        check(page.focus_dense == handle_slot(page_q) &&
              page.canvas_bg_node == handle_slot(page_body_h) &&
              hokka_doc_mode_op(MODE_FOCUSED_NODE, DOC_PAGE) == page_q &&
              hokka_doc_mode_op(MODE_CANVAS_BG_NODE, DOC_PAGE) == page_body_h,
              "reloaded page residue fresh and handle forms agree (setup control)");
        (void)hokka_doc_state_op(20, DOC_PAGE, 800000, 0, 0);
        check(hokka_doc_state_op(DOC_STATE_VIEWPORT_H, DOC_PAGE, 0, 0, 0) == 1200000 &&
              hokka_doc_state_op(DOC_STATE_VIEWPORT_H, DOC_CHROME, 0, 0, 0) == 700000,
              "width-only relayout leaves raw heights standing (pinned)");
        (void)hokka_doc_state_op(20, DOC_PAGE, 800000, 0, 0);
        // Restore width-only baseline for the raw-0 legs below? No:
        // page intentionally keeps 1200000 to the end (pinned standing).
    }

    // 4. The pinned divergence: destroying the focused node (or a
    //    canvas origin) leaves the RAW dense index standing while
    //    the gated handle forms answer 0. Chrome/pinned fields of
    //    the other document stand throughout.
    {
        uint64_t chrome_focus = hokka_doc_state_op(DOC_STATE_FOCUS_DENSE, DOC_CHROME, 0, 0, 0);
        uint64_t chrome_canvas = hokka_doc_state_op(DOC_STATE_CANVAS_BG_NODE, DOC_CHROME, 0, 0, 0);
        uint64_t page_focus0 = hokka_doc_state_op(DOC_STATE_FOCUS_DENSE, DOC_PAGE, 0, 0, 0);
        check(page_focus0 == handle_slot(page_q) && page_focus0 != NONE_U32,
              "page focus_dense live before destroy (setup)");
        check(hokka_dom_destroy(page_q) == 1, "trusted destroy of focused input returns 1 (setup)");
        check(hokka_doc_state_op(DOC_STATE_FOCUS_DENSE, DOC_PAGE, 0, 0, 0) == page_focus0 &&
              hokka_doc_mode_op(MODE_FOCUSED_NODE, DOC_PAGE) == 0 &&
              hokka_dom_focus_op(1, DOC_PAGE, 0, 0) == 0,
              "destroyed focus: raw op-90 keeps stale dense, gated forms answer 0 (divergence)");
        check(hokka_doc_state_op(DOC_STATE_FOCUS_DENSE, DOC_CHROME, 0, 0, 0) == chrome_focus &&
              hokka_doc_state_op(DOC_STATE_CANVAS_BG_NODE, DOC_CHROME, 0, 0, 0) == chrome_canvas,
              "page focus destroy leaves chrome raw dense fields pinned");

        uint64_t page_canvas0 = hokka_doc_state_op(DOC_STATE_CANVAS_BG_NODE, DOC_PAGE, 0, 0, 0);
        check(page_canvas0 == handle_slot(page_body_h) && page_canvas0 != NONE_U32,
              "page canvas_bg_node live before destroy (setup)");
        check(hokka_dom_destroy(page_body_h) == 1, "trusted destroy of canvas origin returns 1 (setup)");
        check(hokka_doc_state_op(DOC_STATE_CANVAS_BG_NODE, DOC_PAGE, 0, 0, 0) == page_canvas0 &&
              hokka_doc_mode_op(MODE_CANVAS_BG_NODE, DOC_PAGE) == 0 &&
              hokka_doc_state_op(DOC_CANVAS_BG, DOC_PAGE, 0, 0, 0) == 0xFF112233ULL,
              "destroyed canvas origin: raw op-91 keeps stale dense; batch-38 handle form answers 0 (slot reused, gen moved on — probe-pinned); propagated colour stands (divergence)");
        check(hokka_doc_state_op(DOC_STATE_CANVAS_BG_NODE, DOC_CHROME, 0, 0, 0) == chrome_canvas,
              "page canvas destroy leaves chrome raw canvas dense pinned");
    }

    // 5. Pure-read control: repeated reads move no field, node
    //    count, accounted bytes, or arena length in either engine.
    {
        ResidueFields page0 = residue_of(DOC_PAGE);
        ResidueFields chrome0 = residue_of(DOC_CHROME);
        uint64_t page_nodes0 = hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0);
        uint64_t chrome_nodes0 = hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0);
        uint64_t page_bytes0 = hokka_ledger_doc_bytes(DOC_PAGE);
        uint64_t chrome_bytes0 = hokka_ledger_doc_bytes(DOC_CHROME);
        uint64_t page_text0 = hokka_doc_state_op(DOC_STATE_TEXT_BYTES, DOC_PAGE, 0, 0, 0);
        uint64_t chrome_text0 = hokka_doc_state_op(DOC_STATE_TEXT_BYTES, DOC_CHROME, 0, 0, 0);
        (void)residue_of(DOC_PAGE);
        (void)residue_of(DOC_CHROME);
        (void)residue_of(DOC_PAGE);
        check(residue_eq(residue_of(DOC_PAGE), page0) &&
              residue_eq(residue_of(DOC_CHROME), chrome0) &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) == page_nodes0 &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) == chrome_nodes0 &&
              hokka_ledger_doc_bytes(DOC_PAGE) == page_bytes0 &&
              hokka_ledger_doc_bytes(DOC_CHROME) == chrome_bytes0 &&
              hokka_doc_state_op(DOC_STATE_TEXT_BYTES, DOC_PAGE, 0, 0, 0) == page_text0 &&
              hokka_doc_state_op(DOC_STATE_TEXT_BYTES, DOC_CHROME, 0, 0, 0) == chrome_text0,
              "repeated residue reads never mutate fields, nodes, bytes or arena lengths");
    }

    // 6. `dom_reset` clears the three raw dense indices to NONE_U32
    //    in the NAMED document only; identity words and the raw
    //    viewport height standing value keep answering; reloads
    //    re-stamp fresh residue in that document only.
    {
        (void)hokka_doc_select(DOC_PAGE);
        ResidueFields chrome0 = residue_of(DOC_CHROME);
        uint64_t w = hokka_doc_lifecycle_op(LIFE_RESET, DOC_PAGE, 0, 0, 0);
        check(w == 1, "routed page RESET return stays 1 (pinned)");
        ResidueFields page_post = residue_of(DOC_PAGE);
        check(page_post.hover_dense == NONE_U32 && page_post.focus_dense == NONE_U32 &&
              page_post.canvas_bg_node == NONE_U32 &&
              page_post.doc_tag == 0 && page_post.doc_id == 0 &&
              page_post.viewport_h_milli == 1200000,
              "page reset: raw dense fields NONE_U32; identity + standing raw height kept");
        check(residue_eq(residue_of(DOC_CHROME), chrome0),
              "page reset leaves chrome residue fully pinned");
        check(hokka_doc_state_op(DOC_STATE_TITLE_OFF, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_STATE_TITLE_LEN, DOC_PAGE, 0, 0, 0) == 0,
              "page reset restamps meta stamps to 0 (pinned batch 51)");
        check(legacy_load(kPageHtml) > 0, "page reloads (setup)");
        page_q = hokka_dom_doc_query(1, DOC_PAGE, slice_of("#page-q"), 0);
        page_body_h = hokka_dom_query_selector(slice_of("body"));
        ResidueFields page_re = residue_of(DOC_PAGE);
        check(page_re.canvas_bg_node == handle_slot(page_body_h) &&
              page_re.canvas_bg_node != NONE_U32 &&
              page_re.focus_dense == NONE_U32 && page_re.hover_dense == NONE_U32 &&
              page_re.viewport_h_milli == 1200000 &&
              page_re.doc_tag == 0 && page_re.doc_id == 0 &&
              hokka_doc_mode_op(MODE_CANVAS_BG_NODE, DOC_PAGE) == page_body_h,
              "reloaded page re-stamps canvas residue fresh; focus/hover await interaction; height stands");
        check(residue_eq(residue_of(DOC_CHROME), chrome0),
              "page reload leaves chrome residue pinned");

        (void)hokka_doc_select(DOC_CHROME);
        ResidueFields page1 = residue_of(DOC_PAGE);
        w = hokka_doc_lifecycle_op(LIFE_RESET, DOC_CHROME, 0, 0, 0);
        check(w == 1, "routed chrome RESET return stays 1 (pinned)");
        ResidueFields chrome_post = residue_of(DOC_CHROME);
        check(chrome_post.hover_dense == NONE_U32 && chrome_post.focus_dense == NONE_U32 &&
              chrome_post.canvas_bg_node == NONE_U32 &&
              chrome_post.doc_tag == CHROME_TAG && chrome_post.doc_id == 1 &&
              chrome_post.viewport_h_milli == 700000,
              "chrome reset: raw dense fields NONE_U32; identity kept; raw height still stands at the 700.0 default");
        check(residue_eq(residue_of(DOC_PAGE), page1),
              "chrome reset leaves page residue fully pinned");
        check(legacy_load(kChromeHtml) > 0, "chrome reloads (setup)");
        chrome_q = hokka_dom_doc_query(1, DOC_CHROME, slice_of("#chrome-q"), 0);
        chrome_html_h = hokka_dom_query_selector(slice_of("html"));
        ResidueFields chrome_re = residue_of(DOC_CHROME);
        check(chrome_re.canvas_bg_node == handle_slot(chrome_html_h) &&
              chrome_re.canvas_bg_node != NONE_U32 &&
              chrome_re.focus_dense == NONE_U32 && chrome_re.hover_dense == NONE_U32 &&
              chrome_re.doc_tag == CHROME_TAG && chrome_re.doc_id == 1 &&
              hokka_doc_mode_op(MODE_CANVAS_BG_NODE, DOC_CHROME) == chrome_html_h,
              "reloaded chrome re-stamps canvas residue fresh; identity kept");
        check(residue_eq(residue_of(DOC_PAGE), page1),
              "chrome reload leaves page residue pinned");
        (void)hokka_doc_select(DOC_PAGE);
    }

    // 7. Legacy pin: pointer op 9, doc-mode ops 22/23, batch-51 ops
    //    79/80, batch-48 op 48, batch-16 ops 0/26/27 and the
    //    selection-bound reads stand untouched. Unknown doc_id
    //    answers 0 for all six ops and an unknown op answers 0 from
    //    either document; neither mutates anything (all six fields,
    //    both node counts and both accounted bytes pinned).
    {
        check(hokka_doc_state_op(DOC_STATE_TITLE_OFF, DOC_PAGE, 0, 0, 0) != 0 &&
              hokka_doc_state_op(DOC_STATE_TITLE_LEN, DOC_PAGE, 0, 0, 0) == 12 &&
              hokka_doc_state_op(DOC_STATE_TITLE_OFF, DOC_CHROME, 0, 0, 0) != 0 &&
              hokka_doc_state_op(DOC_STATE_TITLE_LEN, DOC_CHROME, 0, 0, 0) == 14 &&
              hokka_doc_state_op(DOC_STATE_TEXT_BYTES, DOC_PAGE, 0, 0, 0) > 0 &&
              hokka_doc_state_op(DOC_CANVAS_BG, DOC_PAGE, 0, 0, 0) == 0xFF112233ULL &&
              hokka_doc_state_op(DOC_CANVAS_BG, DOC_CHROME, 0, 0, 0) == 0xFF445566ULL &&
              hokka_pointer_op(PTR_HOVER_NODE, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_pointer_op(PTR_HOVER_NODE, DOC_CHROME, 0, 0, 0) == 0,
              "batch-16/38/39/40/48/51 pinned reads stand (meta stamps, canvas colours, post-reload empty hovers)");
        check(hokka_doc_mode_op(MODE_CANVAS_BG_NODE, DOC_PAGE) == page_body_h &&
              hokka_doc_mode_op(MODE_CANVAS_BG_NODE, DOC_CHROME) == chrome_html_h &&
              hokka_doc_mode_op(MODE_FOCUSED_NODE, DOC_PAGE) == 0 &&
              hokka_doc_mode_op(MODE_FOCUSED_NODE, DOC_CHROME) == 0 &&
              hokka_dom_node_count() == hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0),
              "doc-mode handle forms + legacy node count stand (pinned)");

        ResidueFields page0 = residue_of(DOC_PAGE);
        ResidueFields chrome0 = residue_of(DOC_CHROME);
        uint64_t page_nodes = hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0);
        uint64_t chrome_nodes = hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0);
        uint64_t page_bytes = hokka_ledger_doc_bytes(DOC_PAGE);
        uint64_t chrome_bytes = hokka_ledger_doc_bytes(DOC_CHROME);
        check(hokka_doc_state_op(DOC_STATE_HOVER_DENSE, DOC_UNKNOWN, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_STATE_FOCUS_DENSE, DOC_UNKNOWN, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_STATE_CANVAS_BG_NODE, DOC_UNKNOWN, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_STATE_VIEWPORT_H, DOC_UNKNOWN, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_STATE_DOC_TAG, DOC_UNKNOWN, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_STATE_DOC_ID, DOC_UNKNOWN, 0, 0, 0) == 0,
              "ops 89-94 with unknown doc_id answer 0");
        check(hokka_doc_state_op(99, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(99, DOC_CHROME, 0, 0, 0) == 0,
              "doc_state_op with unknown op answers 0");
        check(residue_eq(residue_of(DOC_PAGE), page0) &&
              residue_eq(residue_of(DOC_CHROME), chrome0) &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) == page_nodes &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) == chrome_nodes &&
              hokka_ledger_doc_bytes(DOC_PAGE) == page_bytes &&
              hokka_ledger_doc_bytes(DOC_CHROME) == chrome_bytes,
              "unknown-doc/op residue reads mutate no fields, nodes or bytes");
    }

    if (g_fail) {
        printf("RESULT FAIL\n");
        return 1;
    }
    printf("RESULT PASS\n");
    return 0;
}
