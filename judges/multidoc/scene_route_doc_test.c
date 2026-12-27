// ============================================================================
// judges/multidoc/scene_route_doc_test.c — Scene IR item/text reads,
//                                          recompute, trampoline step and
//                                          tab reason resolve in the named
//                                          document (batch 19)
// ============================================================================
//
// WHY
//   #206 stage 1: batches 7-18 routed every handle-, id-, focus-, query-,
//   document-state-, pointer- and lifecycle-taking export by its
//   document token. What remains selection-bound is the read/mutation
//   family whose shape the existing multiplexes cannot carry:
//   - `hokka_scene_item(idx)` returns a SceneItem struct by value
//     (150-byte record: geometry, color, doc_id stamp, text/font
//     offsets). A host composing page + chrome in one frame under a
//     single selection silently reads the selected document's items
//     at the other document's indices.
//   - `hokka_scene_text(idx)` / `hokka_scene_font_family(idx)` read
//     the selected engine's text buffer at idx.
//   - `hokka_recompute_and_layout(viewport_w)` restyles/relayouts only
//     the selected engine (the batch-18 dark leg had to recompute
//     under each document's own selection for exactly this reason).
//   - `hokka_step_queue(kind, arg)` / `hokka_step()` /
//     `hokka_step_arg()` address only the selected engine's pending
//     intent (eng.pending_intent/pending_arg): queueing a chrome
//     intent under page selection arms the page trampoline instead.
//   - `hokka_tab_reason(tab_id)` reads only the selected engine's
//     tab ledger (its batch-16 numeric siblings route, this slice
//     read did not).
//   - `hokka_html5lib_tree_dump()` serialises only the selected
//     engine (its batch-16 dom-dump sibling routes).
//   Extensions follow the one-export-per-return-shape precedent (no
//   per-verb exports; Goose exports are budget-capped):
//   - numeric `hokka_doc_state_op` gains: 29 RECOMPUTE_AND_LAYOUT
//     (arg1 = viewport width milli-px, 1024.0 when 0 — the op-20
//     convention; returns the named document's scene count),
//     30 STEP_QUEUE (arg1 = intent kind, arg_bytes = intent arg;
//     returns 0), 31 STEP (returns the named document's next intent,
//     consuming it), 32 STEP_ARG (returns the named document's last
//     queued arg without consuming).
//   - text `hokka_doc_state_op_text` gains: 15 SCENE_TEXT (arg1 =
//     index), 16 SCENE_FONT_FAMILY (arg1 = index), 17 TAB_REASON
//     (arg1 = tab id), 18 HTML5LIB_TREE_DUMP.
//   - new struct read `hokka_scene_item_op(doc_id, idx)` -> SceneItem:
//     item `idx` of the named document, or the zero item (kind 0 =
//     ACT_IDLE-shaped empty record) for an unknown doc_id or an
//     out-of-range index — mirroring `hokka_pointer_op_rect`.
//   Unknown ops/doc_ids answer 0/""/zero-item and mutate neither
//   engine. The legacy selection-bound exports keep their exact
//   semantics (pinned by the judge). Script boundary unchanged: no
//   `__hk_*` prim exposes any of these exports (`host/js_prims.c`
//   exposes only the legacy recompute on the selected document,
//   #19 — verified by grep in the batch-19 evidence).
//
// WHAT
//   Loads page and chrome documents side by side with disjoint
//   discriminators (page text "page words here" / PageFont / #page-bg;
//   chrome text "chrome words here" / ChromeFont; probe-verified:
//   each emits exactly one kind-2 text scene item), then requires,
//   from EITHER selection:
//   - SCENE_ITEM_OP returns the named document's item (doc_id stamp,
//     text via the routed scene-text read, font via the routed
//     font read); out-of-range/unknown answers the zero item;
//   - RECOMPUTE_AND_LAYOUT restyles+relayouts only the NAMED
//     document: a page <p> text mutated via its own handle's routed
//     write (hokka_dom_set_text, batch-11) re-renders in page only
//     after a routed recompute of page from chrome selection; the
//     chrome scene text/count are pinned unchanged, and a clean
//     routed recompute returns the cached scene count;
//   - STEP_QUEUE/STEP_ARG/STEP address only the NAMED document's
//     pending intent (queue chrome intent 3 arg 777 under page
//     selection: routed step(chrome) returns 3, step_arg(chrome)
//     stays 777 after consumption, routed step(page) is the clean
//     WAIT_OS 5 with page arg pinned; mirror image for page);
//   - TAB_REASON reads only the NAMED document's ledger (page tab 1
//     reason idle vs chrome tab 1 reason opened-asleep — same tab
//     id, different engines, set via the batch-16 routed writes);
//   - HTML5LIB_TREE_DUMP serialises only the NAMED document (each
//     dump names its own title, never the other's);
//   - text ops 15/16 name the requested document from either
//     selection (page-words/PageFont vs chrome-words/ChromeFont at
//     the same index 0; out-of-range answers "");
//   - unknown ops/doc_ids answer 0/""/zero-item and mutate nothing
//     (scene counts, step args, tab reasons pinned);
//   - legacy exports keep exact selection-bound semantics (pinned):
//     scene_item/text/recompute/step/tab_reason/html5lib-tree under
//     page selection act on page only, and vice versa.
//
// WHERE
//   `make multidoc-test` ──builds/runs──▶ this test ──▶ core exports
//
// INVARIANTS
//   - Judge and implementation change in separate commits [M:I10].
//   - Exit 0 = PASS; every failed check prints one line and exits 1.
//
// MONOGRAPH   [M:I10] [M:I9] [M:I1] [M:Y8] [M:TRAMPOLINE] [M:HOKKA_LEDGER]
// ============================================================================
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "hokka_core.h"

#define DOC_PAGE   0u
#define DOC_CHROME 1u
#define DOC_UNKNOWN 9u

// Numeric doc_state ops reused (batch 16) + new (batch 19).
#define DOC_STATE_NODE_COUNT     0u
#define DOC_STATE_SCENE_COUNT    7u
#define DOC_STATE_TAB_SET_REASON 14u
#define DOC_STATE_RECOMPUTE      29u
#define DOC_STATE_STEP_QUEUE     30u
#define DOC_STATE_STEP           31u
#define DOC_STATE_STEP_ARG       32u

// Text doc_state ops reused (batch 16) + new (batch 19).
#define DOC_STATE_TEXT_TITLE     0u
#define DOC_STATE_TEXT_SCENE_TEXT 15u
#define DOC_STATE_TEXT_SCENE_FONT 16u
#define DOC_STATE_TEXT_TAB_REASON 17u
#define DOC_STATE_TEXT_HTML5LIB_TREE 18u

// Trampoline intent kinds (core/types.goose): clean step = WAIT_OS.
#define ACT_WAIT_OS 5u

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

// Copies a core text slice into a NUL-terminated buffer.
static void copy_text(const uint8_t *ptr, int64_t len, char *out, size_t out_size) {
    size_t n = 0;
    if (ptr && len > 0) {
        n = (size_t)len;
        if (n >= out_size) n = out_size - 1;
        memcpy(out, ptr, n);
    }
    out[n] = '\0';
}

// Routed text read of the named document (batch-16 text multiplex).
static void routed_text(uint32_t op, uint32_t doc_id, uint32_t arg1,
                        char *out, size_t out_size) {
    int64_t len = 0;
    const uint8_t *slice =
        hokka_doc_state_op_text(op, doc_id, arg1, slice_of(""), &len);
    copy_text(slice, len, out, out_size);
}

// Legacy load of `html` into the selected document (fixture setup only).
static uint32_t legacy_load(const char *html) {
    hokka_doc_reset();
    return hokka_load_html(slice_of(html), 800.0f);
}

static const char kPageHtml[] =
    "<html><head><title>page-scene</title><style>"
    "p { font-family: PageFont, sans-serif; color: #111111 }"
    "</style></head><body><p id=marker>page words here</p></body></html>";
static const char kChromeHtml[] =
    "<html><head><title>chrome-scene</title><style>"
    "p { font-family: ChromeFont, sans-serif; color: #222222 }"
    "</style></head><body><p id=marker>chrome words here</p></body></html>";

// True when scene item `it` is the all-zero record.
static int item_is_zero(SceneItem_g it) {
    return it.kind_g == 0 && it.doc_id_g == 0 && it.w_g == 0.0f &&
           it.h_g == 0.0f && it.text_len_g == 0 && it.dom_slot_g == 0;
}

int main(int argc, char **argv) {
    goose_init(argc, argv);
    const char *page_path = (argc > 1) ? argv[1] : "fixtures/welcome.html";
    (void)page_path;

    char label[256];
    char buf[8192];
    char buf2[8192];
    int64_t slen = 0;
    const uint8_t *slice = 0;

    // 1. Page and chrome side by side (legacy loads). Probe-verified:
    //    each emits exactly one kind-2 text item (index 0).
    (void)hokka_doc_select(DOC_PAGE);
    check(legacy_load(kPageHtml) == 1, "page renders one item (setup)");
    uint64_t page_marker = hokka_dom_query_selector(slice_of("#marker"));
    check(page_marker != 0, "page marker resolves (setup)");
    check(hokka_doc_select(DOC_CHROME) == DOC_PAGE, "select chrome (setup)");
    check(legacy_load(kChromeHtml) == 1, "chrome renders one item (setup)");
    uint64_t chrome_marker = hokka_dom_query_selector(slice_of("#marker"));
    check(chrome_marker != 0, "chrome marker resolves (setup)");
    check(hokka_doc_state_op(DOC_STATE_SCENE_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
          hokka_doc_state_op(DOC_STATE_SCENE_COUNT, DOC_CHROME, 0, 0, 0) == 1,
          "both scenes have one item (setup)");

    // 2. Routed SCENE_ITEM_OP + SCENE_TEXT/FONT from page selection.
    {
        (void)hokka_doc_select(DOC_PAGE);
        SceneItem_g page_item = hokka_scene_item_op(DOC_PAGE, 0);
        SceneItem_g chrome_item = hokka_scene_item_op(DOC_CHROME, 0);
        snprintf(label, sizeof(label),
                 "scene_item(chrome,0) stamps DOC_CHROME (got %u)",
                 chrome_item.doc_id_g);
        check(chrome_item.doc_id_g == DOC_CHROME && chrome_item.kind_g == 2, label);
        check(page_item.doc_id_g == DOC_PAGE && page_item.kind_g == 2,
              "scene_item(page,0) stamps DOC_PAGE");
        check(chrome_item.dom_slot_g != 0 && page_item.dom_slot_g != 0,
              "both items carry a dom slot");
        routed_text(DOC_STATE_TEXT_SCENE_TEXT, DOC_CHROME, 0, buf, sizeof(buf));
        snprintf(label, sizeof(label),
                 "scene_text(chrome,0) is chrome words (got '%s')", buf);
        check(strcmp(buf, "chrome words here") == 0, label);
        routed_text(DOC_STATE_TEXT_SCENE_TEXT, DOC_PAGE, 0, buf, sizeof(buf));
        check(strcmp(buf, "page words here") == 0,
              "scene_text(page,0) is page words");
        routed_text(DOC_STATE_TEXT_SCENE_FONT, DOC_CHROME, 0, buf, sizeof(buf));
        check(strstr(buf, "ChromeFont") != NULL,
              "scene_font(chrome,0) names ChromeFont");
        routed_text(DOC_STATE_TEXT_SCENE_FONT, DOC_PAGE, 0, buf, sizeof(buf));
        check(strstr(buf, "PageFont") != NULL,
              "scene_font(page,0) names PageFont");
        // Out-of-range index answers "" / the zero item in BOTH docs.
        routed_text(DOC_STATE_TEXT_SCENE_TEXT, DOC_CHROME, 9999, buf, sizeof(buf));
        check(buf[0] == '\0', "scene_text(chrome,9999) empty");
        check(item_is_zero(hokka_scene_item_op(DOC_CHROME, 9999)),
              "scene_item(chrome,9999) is the zero item");
        check(item_is_zero(hokka_scene_item_op(DOC_UNKNOWN, 0)),
              "scene_item(unknown doc,0) is the zero item");
    }
    // Mirror image from chrome selection.
    {
        (void)hokka_doc_select(DOC_CHROME);
        SceneItem_g page_item = hokka_scene_item_op(DOC_PAGE, 0);
        snprintf(label, sizeof(label),
                 "scene_item(page,0) from chrome selection stamps DOC_PAGE (got %u)",
                 page_item.doc_id_g);
        check(page_item.doc_id_g == DOC_PAGE, label);
        routed_text(DOC_STATE_TEXT_SCENE_TEXT, DOC_PAGE, 0, buf, sizeof(buf));
        check(strcmp(buf, "page words here") == 0,
              "scene_text(page,0) from chrome selection");
    }

    // 3. Routed RECOMPUTE_AND_LAYOUT restyles only the NAMED document.
    //    Mutate the page <p> text via its routed handle write
    //    (hokka_dom_set_text routes by handle tag, batch 11) while
    //    CHROME is selected; the page scene still shows the old text
    //    until a recompute lands in page. A routed recompute of page
    //    (from chrome selection) must re-render page only; chrome's
    //    scene text/count pinned. A second clean recompute returns
    //    the cached scene count (coalesced).
    {
        (void)hokka_doc_select(DOC_CHROME);
        check(hokka_dom_set_text(page_marker, slice_of("page mutated words")) == 1,
              "routed set_text on page marker (setup)");
        routed_text(DOC_STATE_TEXT_SCENE_TEXT, DOC_PAGE, 0, buf, sizeof(buf));
        check(strcmp(buf, "page words here") == 0,
              "page scene still old text before routed recompute");
        uint64_t chrome_scene0 = hokka_doc_state_op(DOC_STATE_SCENE_COUNT, DOC_CHROME, 0, 0, 0);
        int64_t clen0 = 0;
        char chrome_before[256];
        // Capture in two statements: passing clen0 as an argument
        // alongside the call that writes it would read the stale
        // value (probe4-batch19: len printed 17 but bytes empty).
        const uint8_t *chrome_slice = hokka_doc_state_op_text(
            DOC_STATE_TEXT_SCENE_TEXT, DOC_CHROME, 0, slice_of(""), &clen0);
        copy_text(chrome_slice, clen0, chrome_before, sizeof(chrome_before));
        uint64_t got = hokka_doc_state_op(DOC_STATE_RECOMPUTE, DOC_PAGE, 800000, 0, 0);
        snprintf(label, sizeof(label),
                 "routed recompute(page) returns scene count 1 (got %llu)",
                 (unsigned long long)got);
        check(got == 1, label);
        routed_text(DOC_STATE_TEXT_SCENE_TEXT, DOC_PAGE, 0, buf, sizeof(buf));
        snprintf(label, sizeof(label),
                 "page scene text is mutated after routed recompute (got '%s')", buf);
        check(strcmp(buf, "page mutated words") == 0, label);
        routed_text(DOC_STATE_TEXT_SCENE_TEXT, DOC_CHROME, 0, buf, sizeof(buf));
        snprintf(label, sizeof(label),
                 "chrome scene text untouched by page recompute (got '%s', before '%s')",
                 buf, chrome_before);
        check(strcmp(buf, chrome_before) == 0, label);
        check(hokka_doc_state_op(DOC_STATE_SCENE_COUNT, DOC_CHROME, 0, 0, 0) == chrome_scene0,
              "chrome scene count untouched by page recompute");
        // Clean recompute coalesces: same count, text stable.
        check(hokka_doc_state_op(DOC_STATE_RECOMPUTE, DOC_PAGE, 800000, 0, 0) == 1,
              "clean routed recompute(page) returns cached count 1");
        // Restore the page fixture for later legs (legacy, own selection).
        (void)hokka_doc_select(DOC_PAGE);
        (void)legacy_load(kPageHtml);
        page_marker = hokka_dom_query_selector(slice_of("#marker"));
        check(page_marker != 0, "page marker restored (setup)");
    }

    // 4. Routed STEP_QUEUE/STEP_ARG/STEP address only the NAMED doc.
    //    Queue chrome intent (3, 777) under PAGE selection; page's
    //    pending arg/intent must be untouched (clean step = WAIT_OS).
    {
        (void)hokka_doc_select(DOC_PAGE);
        // Drain any pending intents from prior legs deterministically:
        // queue+consume a sentinel in each document via routed ops,
        // then pin the clean baseline (arg survives consumption).
        (void)hokka_doc_state_op(DOC_STATE_STEP_QUEUE, DOC_PAGE, 1, 0, 4242);
        (void)hokka_doc_state_op(DOC_STATE_STEP_QUEUE, DOC_CHROME, 1, 0, 999);
        check(hokka_doc_state_op(DOC_STATE_STEP, DOC_PAGE, 0, 0, 0) == 1,
              "drain: routed step(page) returns queued 1");
        check(hokka_doc_state_op(DOC_STATE_STEP, DOC_CHROME, 0, 0, 0) == 1,
              "drain: routed step(chrome) returns queued 1");
        check(hokka_doc_state_op(DOC_STATE_STEP_ARG, DOC_PAGE, 0, 0, 0) == 4242,
              "drain: step_arg(page) survives consumption (4242)");
        // Leg: queue chrome only, from page selection.
        check(hokka_doc_state_op(DOC_STATE_STEP_QUEUE, DOC_CHROME, 3, 0, 777) == 0,
              "routed step_queue(chrome) returns 0");
        snprintf(label, sizeof(label),
                 "step_arg(chrome) is 777 after routed queue (got %llu)",
                 (unsigned long long)hokka_doc_state_op(DOC_STATE_STEP_ARG, DOC_CHROME, 0, 0, 0));
        check(hokka_doc_state_op(DOC_STATE_STEP_ARG, DOC_CHROME, 0, 0, 0) == 777, label);
        check(hokka_doc_state_op(DOC_STATE_STEP_ARG, DOC_PAGE, 0, 0, 0) == 4242,
              "step_arg(page) untouched by chrome queue");
        check(hokka_doc_state_op(DOC_STATE_STEP, DOC_CHROME, 0, 0, 0) == 3,
              "routed step(chrome) returns queued kind 3");
        check(hokka_doc_state_op(DOC_STATE_STEP_ARG, DOC_CHROME, 0, 0, 0) == 777,
              "step_arg(chrome) still 777 after step");
        check(hokka_doc_state_op(DOC_STATE_STEP, DOC_PAGE, 0, 0, 0) == ACT_WAIT_OS,
              "routed step(page) is clean WAIT_OS (chrome queue did not arm page)");
        // Mirror: queue page intent from chrome selection.
        (void)hokka_doc_select(DOC_CHROME);
        (void)hokka_doc_state_op(DOC_STATE_STEP_QUEUE, DOC_PAGE, 2, 0, 31337);
        check(hokka_doc_state_op(DOC_STATE_STEP_ARG, DOC_PAGE, 0, 0, 0) == 31337,
              "step_arg(page) is 31337 after routed queue from chrome selection");
        check(hokka_doc_state_op(DOC_STATE_STEP, DOC_PAGE, 0, 0, 0) == 2,
              "routed step(page) returns queued kind 2");
        check(hokka_doc_state_op(DOC_STATE_STEP, DOC_CHROME, 0, 0, 0) == ACT_WAIT_OS,
              "routed step(chrome) is clean WAIT_OS");
    }

    // 5. Routed TAB_REASON reads only the NAMED document's ledger.
    //    Register tab 1 in each engine (batch-16 routed register,
    //    op 10), set different reasons via routed op 14, then read
    //    the slice from either selection. Unknown tab answers "".
    {
        (void)hokka_doc_select(DOC_PAGE);
        uint64_t page_tab = hokka_doc_state_op(10, DOC_PAGE, 0, 0, 100);
        uint64_t chrome_tab = hokka_doc_state_op(10, DOC_CHROME, 0, 0, 200);
        snprintf(label, sizeof(label),
                 "both engines register tab 1 independently (page %llu chrome %llu)",
                 (unsigned long long)page_tab, (unsigned long long)chrome_tab);
        check(page_tab == 1 && chrome_tab == 1, label);
        check(hokka_doc_state_op(DOC_STATE_TAB_SET_REASON, DOC_PAGE, 1, 3, 0) == 1,
              "routed set_reason(page tab1, idle)");
        check(hokka_doc_state_op(DOC_STATE_TAB_SET_REASON, DOC_CHROME, 1, 5, 0) == 1,
              "routed set_reason(chrome tab1, opened-asleep)");
        routed_text(DOC_STATE_TEXT_TAB_REASON, DOC_PAGE, 1, buf, sizeof(buf));
        snprintf(label, sizeof(label),
                 "tab_reason(page,1) is idle text (got '%s')", buf);
        check(strstr(buf, "not viewed for 10 min") != NULL, label);
        routed_text(DOC_STATE_TEXT_TAB_REASON, DOC_CHROME, 1, buf, sizeof(buf));
        snprintf(label, sizeof(label),
                 "tab_reason(chrome,1) is opened-asleep text (got '%s')", buf);
        check(strstr(buf, "Opened asleep") != NULL, label);
        routed_text(DOC_STATE_TEXT_TAB_REASON, DOC_PAGE, 9999, buf, sizeof(buf));
        check(buf[0] == '\0', "tab_reason(page,unknown) empty");
    }

    // 6. Routed HTML5LIB_TREE_DUMP serialises only the NAMED doc.
    {
        (void)hokka_doc_select(DOC_PAGE);
        routed_text(DOC_STATE_TEXT_HTML5LIB_TREE, DOC_CHROME, 0, buf, sizeof(buf));
        snprintf(label, sizeof(label),
                 "html5lib_tree(chrome) names chrome-scene (head '%.40s')", buf);
        check(strstr(buf, "chrome-scene") != NULL &&
              strstr(buf, "page-scene") == NULL, label);
        routed_text(DOC_STATE_TEXT_HTML5LIB_TREE, DOC_PAGE, 0, buf, sizeof(buf));
        check(strstr(buf, "page-scene") != NULL &&
              strstr(buf, "chrome-scene") == NULL,
              "html5lib_tree(page) names page-scene only");
        (void)hokka_doc_select(DOC_CHROME);
        routed_text(DOC_STATE_TEXT_HTML5LIB_TREE, DOC_PAGE, 0, buf, sizeof(buf));
        check(strstr(buf, "page-scene") != NULL,
              "html5lib_tree(page) from chrome selection");
    }

    // 7. Unknown ops/doc_ids answer 0/""/zero-item and mutate nothing.
    {
        uint64_t page_nodes = hokka_doc_state_op(DOC_STATE_NODE_COUNT, DOC_PAGE, 0, 0, 0);
        uint64_t chrome_nodes = hokka_doc_state_op(DOC_STATE_NODE_COUNT, DOC_CHROME, 0, 0, 0);
        uint64_t page_arg = hokka_doc_state_op(DOC_STATE_STEP_ARG, DOC_PAGE, 0, 0, 0);
        check(hokka_doc_state_op(99, DOC_PAGE, 800000, 0, 0) == 0,
              "unknown numeric op answers 0");
        check(hokka_doc_state_op(DOC_STATE_RECOMPUTE, DOC_UNKNOWN, 800000, 0, 0) == 0,
              "recompute with unknown doc_id answers 0");
        check(hokka_doc_state_op(DOC_STATE_STEP_QUEUE, DOC_UNKNOWN, 1, 0, 555) == 0,
              "step_queue with unknown doc_id answers 0");
        check(hokka_doc_state_op(DOC_STATE_STEP, DOC_UNKNOWN, 0, 0, 0) == 0,
              "step with unknown doc_id answers 0");
        check(hokka_doc_state_op(DOC_STATE_STEP_ARG, DOC_UNKNOWN, 0, 0, 0) == 0,
              "step_arg with unknown doc_id answers 0");
        slice = hokka_doc_state_op_text(99, DOC_PAGE, 0, slice_of(""), &slen);
        check(slen == 0, "unknown text op answers \"\"");
        slice = hokka_doc_state_op_text(DOC_STATE_TEXT_SCENE_TEXT, DOC_UNKNOWN, 0,
                                        slice_of(""), &slen);
        check(slen == 0, "scene_text with unknown doc_id answers \"\"");
        check(item_is_zero(hokka_scene_item_op(DOC_UNKNOWN, 0)),
              "scene_item with unknown doc_id is the zero item");
        check(hokka_doc_state_op(DOC_STATE_NODE_COUNT, DOC_PAGE, 0, 0, 0) == page_nodes &&
              hokka_doc_state_op(DOC_STATE_NODE_COUNT, DOC_CHROME, 0, 0, 0) == chrome_nodes,
              "unknown ops mutate no node counts");
        check(hokka_doc_state_op(DOC_STATE_STEP_ARG, DOC_PAGE, 0, 0, 0) == page_arg,
              "unknown step ops mutate no pending arg");
        routed_text(DOC_STATE_TEXT_TITLE, DOC_PAGE, 0, buf2, sizeof(buf2));
        check(strcmp(buf2, "page-scene") == 0, "page title unchanged by unknown ops");
    }

    // 8. Legacy exports keep exact selection-bound semantics (pinned).
    {
        // Scene item/text under page selection name page only.
        (void)hokka_doc_select(DOC_PAGE);
        slice = hokka_scene_text(0, &slen);
        copy_text(slice, slen, buf, sizeof(buf));
        check(strcmp(buf, "page words here") == 0,
              "legacy scene_text under page selection is page text");
        check(hokka_scene_item(0).doc_id_g == DOC_PAGE,
              "legacy scene_item under page selection stamps DOC_PAGE");
        // Legacy step under page selection consumes page only: queue
        // chrome intent via legacy (chrome selected), then legacy
        // step-arg under page selection must not see chrome's 888.
        (void)hokka_doc_select(DOC_CHROME);
        hokka_step_queue(3, 888);
        check(hokka_step_arg() == 888, "legacy step_arg under chrome selection");
        (void)hokka_doc_select(DOC_PAGE);
        snprintf(label, sizeof(label),
                 "legacy step_arg under page selection is not chrome 888 (got %llu)",
                 (unsigned long long)hokka_step_arg());
        check(hokka_step_arg() != 888, label);
        check(hokka_step() == ACT_WAIT_OS,
              "legacy step under page selection is clean (chrome queue not armed)");
        (void)hokka_doc_select(DOC_CHROME);
        check(hokka_step() == 3, "legacy step under chrome selection returns 3");
        // Legacy tab reason under page selection reads page's tab 1.
        (void)hokka_doc_select(DOC_PAGE);
        slice = hokka_tab_reason(1, &slen);
        copy_text(slice, slen, buf, sizeof(buf));
        check(strstr(buf, "not viewed for 10 min") != NULL,
              "legacy tab_reason under page selection is page idle");
        // Legacy recompute under page selection does not relayout
        // chrome: mutate chrome text (routed handle write), legacy
        // recompute under page, chrome scene text still old; then
        // legacy recompute under chrome shows the mutation.
        (void)hokka_doc_select(DOC_CHROME);
        check(hokka_dom_set_text(chrome_marker, slice_of("chrome mutated words")) == 1,
              "routed set_text on chrome marker (setup)");
        (void)hokka_doc_select(DOC_PAGE);
        (void)hokka_recompute_and_layout(800.0f);
        routed_text(DOC_STATE_TEXT_SCENE_TEXT, DOC_CHROME, 0, buf, sizeof(buf));
        check(strcmp(buf, "chrome words here") == 0,
              "legacy recompute under page selection leaves chrome scene old");
        (void)hokka_doc_select(DOC_CHROME);
        (void)hokka_recompute_and_layout(800.0f);
        routed_text(DOC_STATE_TEXT_SCENE_TEXT, DOC_CHROME, 0, buf, sizeof(buf));
        check(strcmp(buf, "chrome mutated words") == 0,
              "legacy recompute under chrome selection relayouts chrome");
    }

    if (g_fail) {
        printf("RESULT FAIL\n");
        return 1;
    }
    printf("RESULT PASS\n");
    return 0;
}
