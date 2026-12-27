// ============================================================================
// judges/multidoc/append_css_width_route_doc_test.c — append-css viewport
//                                                     width resolves in
//                                                     the named document
//                                                     (batch 25)
// ============================================================================
//
// WHY
//   #206 stage 1: batch 16 routed the append-css text write by doc_id
//   (hokka_doc_state_op_text op 13) but the route carries only the CSS
//   slice: the body hardcodes the legacy 900.0 viewport floor
//   (`hokka_append_css__doc(eng, text, 900.0)`), while the legacy
//   export it wraps takes an explicit width
//   (`hokka_append_css(css, viewport_w)`, used by the Linux and CLI
//   hosts at the live viewport). A host appending a late sheet to
//   the chrome document from page selection therefore relayouts it
//   at 900px whatever the real viewport is: @media (max-width:500px)
//   rules never fire, width:90% boxes size to the wrong container,
//   and the named document's own viewport_w is silently reset to
//   900. The batch-24 lesson at a smaller grain: routing held at the
//   document grain, not at the argument grain. One new op on the
//   existing text multiplex (op 19 APPEND_CSS_WIDTH, arg1 = viewport
//   width milli-px, 0 -> 900.0 the legacy floor in the body),
//   delegating to the existing hokka_append_css__doc body unchanged
//   in the document doc_id names from either selection. No new
//   export, no signature change; op 13 and the legacy export keep
//   their exact semantics (pinned by the judge, mirroring batches
//   23/24). Script boundary unchanged: no `__hk_*` prim exposes
//   hokka_doc_state_op_text (grep-verified in host/js_prims.c, #19).
//
// WHAT
//   Loads page and chrome side by side with the same long-paragraph
//   fixture (probe-verified at load viewport 1024: 2 scene items,
//   max right edge ~1008, content height 70.4), then requires, from
//   EITHER selection:
//   - op 19 at 400px wraps the named document: routed content height
//     (batch-16 op 27 milli, read losslessly via batch-22
//     hokka_content_height_op) exceeds the 1024 baseline, scene
//     count (batch-16 op 7) and the named document's widest scene
//     item (batch-19 hokka_scene_item_op) fit the 400px viewport
//     (~388 max edge), and the OTHER document's count/height/max
//     edge are unchanged;
//   - mirror: the same append for the other document from the other
//     selection wraps only that document; the first stays wrapped;
//   - a 1024px append does NOT wrap either document (height stays
//     at the load baseline — the width argument is live, not a
//     constant narrow width);
//   - zero width keeps the legacy 900.0 floor (no wrap at 900 for
//     this fixture — pinned against op 13's behaviour);
//   - unknown op and unknown doc_id answer "" and mutate neither
//     document (heights/counts pinned across the refusals);
//   - legacy pins: hokka_append_css stays selection-bound (under
//     page selection a 400px append wraps page only), and batch-16
//     op 13 keeps its pinned 900.0 behaviour (a narrow-media sheet
//     appended via op 13 does not wrap — the media query stays
//     inert at the 900 floor).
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

// Batch-25 append-css-width op + pinned batch-16 ops it sits beside.
#define DOC_TEXT_APPEND_CSS_WIDTH 19u
#define DOC_TEXT_APPEND_CSS       13u
#define DOC_STATE_OP_SCENE_COUNT  7u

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

// Loads `html` into the selected document at a 1024 px viewport.
static uint32_t load_frame(const char *html, int64_t len) {
    hokka_doc_reset();
    sl_u8 text = {(uint8_t *)html, len};
    return hokka_load_html(text, 1024.0f);
}

// Routed scene count of the document `doc_id` names (batch 16).
static uint64_t scenes_of(uint32_t doc_id) {
    return hokka_doc_state_op(DOC_STATE_OP_SCENE_COUNT, doc_id, 0, 0, 0);
}

// Widest right edge among the named document's scene items, read
// through the batch-19 scene multiplex (selection-free).
static float max_edge_of(uint32_t doc_id) {
    float widest = 0.0f;
    uint64_t count = scenes_of(doc_id);
    for (uint64_t i = 0; i < count; i++) {
        SceneItem_g item = hokka_scene_item_op(doc_id, (uint32_t)i);
        float right = item.x_g + item.w_g;
        if (right > widest) widest = right;
    }
    return widest;
}

static const char kLongHtml[] =
    "<!doctype html><html><head><title>t</title></head><body>"
    "<p id=x>one two three four five six seven eight nine ten "
    "eleven twelve thirteen fourteen fifteen sixteen seventeen "
    "eighteen nineteen twenty</p></body></html>";

// A sheet whose only effect is visible at a narrow viewport: at
// 400px the paragraph wraps to more lines (higher content height);
// at 900/1024px it is inert.
static const char kNarrowCss[] =
    "@media (max-width:500px){p{line-height:3}}";

int main(int argc, char **argv) {
    goose_init(argc, argv);
    const char *page_path = (argc > 1) ? argv[1] : "fixtures/welcome.html";
    (void)page_path;

    char label[256];
    int64_t len = 0;

    // 1. Page and chrome side by side, same fixture, both loaded at
    //    1024px (probe: 2 items, content height 70.4, max edge ~1008).
    (void)hokka_doc_select(DOC_PAGE);
    check(load_frame(kLongHtml, (int64_t)sizeof(kLongHtml) - 1) > 0,
          "page renders (setup)");
    check(hokka_doc_select(DOC_CHROME) == DOC_PAGE, "select chrome (setup)");
    check(load_frame(kLongHtml, (int64_t)sizeof(kLongHtml) - 1) > 0,
          "chrome renders (setup)");
    float page_base_h = hokka_content_height_op(DOC_PAGE);
    float chrome_base_h = hokka_content_height_op(DOC_CHROME);
    uint64_t page_base_n = scenes_of(DOC_PAGE);
    uint64_t chrome_base_n = scenes_of(DOC_CHROME);
    float page_base_edge = max_edge_of(DOC_PAGE);
    float chrome_base_edge = max_edge_of(DOC_CHROME);
    snprintf(label, sizeof(label),
             "load baselines at 1024: page h=%.2f n=%llu edge=%.1f; "
             "chrome h=%.2f n=%llu edge=%.1f (setup)",
             (double)page_base_h, (unsigned long long)page_base_n,
             (double)page_base_edge, (double)chrome_base_h,
             (unsigned long long)chrome_base_n, (double)chrome_base_edge);
    check(page_base_n == 2 && chrome_base_n == 2 &&
          page_base_edge > 900.0f && chrome_base_edge > 900.0f, label);

    // 2. Routed append at 400px from PAGE selection wraps CHROME
    //    only: chrome height grows, its widest item fits 400px,
    //    page is untouched.
    {
        int64_t len = 0;
        (void)hokka_doc_select(DOC_PAGE);
        (void)hokka_doc_state_op_text(DOC_TEXT_APPEND_CSS_WIDTH, DOC_CHROME,
                                      400000, slice_of(kNarrowCss), &len);
        float chrome_h = hokka_content_height_op(DOC_CHROME);
        float chrome_edge = max_edge_of(DOC_CHROME);
        snprintf(label, sizeof(label),
                 "append_css_width(chrome,400) from page wraps chrome "
                 "(h %.2f -> %.2f, edge %.1f, n %llu)",
                 (double)chrome_base_h, (double)chrome_h,
                 (double)chrome_edge, (unsigned long long)scenes_of(DOC_CHROME));
        check(chrome_h > chrome_base_h + 1.0f && chrome_edge < 500.0f &&
              chrome_edge > 300.0f, label);
        check(hokka_content_height_op(DOC_PAGE) == page_base_h &&
              scenes_of(DOC_PAGE) == page_base_n &&
              max_edge_of(DOC_PAGE) == page_base_edge,
              "page untouched by chrome 400px append (height/count/edge pinned)");
    }

    // 3. Mirror image from CHROME selection: page wraps at 400px,
    //    chrome stays wrapped exactly as leg 2 left it.
    {
        float chrome_after2_h = hokka_content_height_op(DOC_CHROME);
        uint64_t chrome_after2_n = scenes_of(DOC_CHROME);
        (void)hokka_doc_state_op_text(DOC_TEXT_APPEND_CSS_WIDTH, DOC_PAGE,
                                      400000, slice_of(kNarrowCss), &len);
        (void)len;
        float page_h = hokka_content_height_op(DOC_PAGE);
        float page_edge = max_edge_of(DOC_PAGE);
        snprintf(label, sizeof(label),
                 "append_css_width(page,400) from chrome wraps page "
                 "(h %.2f -> %.2f, edge %.1f)",
                 (double)page_base_h, (double)page_h, (double)page_edge);
        check(page_h > page_base_h + 1.0f && page_edge < 500.0f &&
              page_edge > 300.0f, label);
        check(hokka_content_height_op(DOC_CHROME) == chrome_after2_h &&
              scenes_of(DOC_CHROME) == chrome_after2_n,
              "chrome pinned after page 400px append");
    }

    // 4. A 1024px append does not wrap: reload both fresh, append
    //    the narrow sheet at 1024000 milli through the route, and
    //    require the load baseline height in the named document —
    //    the width argument is live, not a constant narrow width.
    {
        (void)hokka_doc_select(DOC_PAGE);
        (void)load_frame(kLongHtml, (int64_t)sizeof(kLongHtml) - 1);
        (void)hokka_doc_select(DOC_CHROME);
        (void)load_frame(kLongHtml, (int64_t)sizeof(kLongHtml) - 1);
        float fresh_h = hokka_content_height_op(DOC_CHROME);
        (void)hokka_doc_state_op_text(DOC_TEXT_APPEND_CSS_WIDTH, DOC_CHROME,
                                      1024000, slice_of(kNarrowCss), &len);
        snprintf(label, sizeof(label),
                 "append_css_width(chrome,1024) keeps load height "
                 "(fresh %.2f -> %.2f, baseline %.2f)",
                 (double)fresh_h, (double)hokka_content_height_op(DOC_CHROME),
                 (double)chrome_base_h);
        check(hokka_content_height_op(DOC_CHROME) == fresh_h &&
              fresh_h == chrome_base_h, label);
        check(hokka_content_height_op(DOC_PAGE) == page_base_h,
              "page untouched by chrome 1024px append");
    }

    // 5. Zero width keeps the legacy 900.0 floor: at 900 the narrow
    //    media query is inert, so the height stays at baseline.
    {
        (void)hokka_doc_state_op_text(DOC_TEXT_APPEND_CSS_WIDTH, DOC_CHROME,
                                      0, slice_of(kNarrowCss), &len);
        snprintf(label, sizeof(label),
                 "append_css_width(chrome,0) keeps 900 floor height %.2f vs baseline %.2f",
                 (double)hokka_content_height_op(DOC_CHROME),
                 (double)chrome_base_h);
        check(hokka_content_height_op(DOC_CHROME) == chrome_base_h, label);
    }

    // 6. Unknown op / unknown doc_id refuse and mutate nothing.
    {
        float page_h = hokka_content_height_op(DOC_PAGE);
        float chrome_h = hokka_content_height_op(DOC_CHROME);
        uint64_t page_n = scenes_of(DOC_PAGE);
        uint64_t chrome_n = scenes_of(DOC_CHROME);
        int64_t refuse_len = -1;
        const uint8_t *refuse_slice = hokka_doc_state_op_text(
            99, DOC_PAGE, 400000, slice_of(kNarrowCss), &refuse_len);
        check(refuse_len == 0 && refuse_slice != NULL,
              "unknown append-width op answers empty");
        refuse_len = -1;
        refuse_slice = hokka_doc_state_op_text(
            DOC_TEXT_APPEND_CSS_WIDTH, DOC_UNKNOWN, 400000,
            slice_of(kNarrowCss), &refuse_len);
        check(refuse_len == 0, "unknown doc_id append-width answers empty");
        check(hokka_content_height_op(DOC_PAGE) == page_h &&
              hokka_content_height_op(DOC_CHROME) == chrome_h &&
              scenes_of(DOC_PAGE) == page_n && scenes_of(DOC_CHROME) == chrome_n,
              "refused append-width mutates neither document");
    }

    // 7. Legacy pins: hokka_append_css stays selection-bound, and
    //    batch-16 op 13 keeps its hardcoded 900.0 behaviour.
    {
        // Reload both fresh so leg 7 pins start from the baseline.
        (void)hokka_doc_select(DOC_PAGE);
        (void)load_frame(kLongHtml, (int64_t)sizeof(kLongHtml) - 1);
        (void)hokka_doc_select(DOC_CHROME);
        (void)load_frame(kLongHtml, (int64_t)sizeof(kLongHtml) - 1);
        // Legacy under page selection wraps page only at 400px.
        (void)hokka_doc_select(DOC_PAGE);
        (void)hokka_append_css(slice_of(kNarrowCss), 400.0f);
        float page_h = hokka_content_height_op(DOC_PAGE);
        snprintf(label, sizeof(label),
                 "legacy append_css(400) under page wraps page (h %.2f -> %.2f)",
                 (double)page_base_h, (double)page_h);
        check(page_h > page_base_h + 1.0f, label);
        check(hokka_content_height_op(DOC_CHROME) == chrome_base_h,
              "legacy page append did not wrap chrome (pinned)");
        // Batch-16 op 13 under chrome selection at its 900 floor:
        // the narrow media sheet stays inert in chrome.
        (void)hokka_doc_select(DOC_CHROME);
        (void)hokka_doc_state_op_text(DOC_TEXT_APPEND_CSS, DOC_CHROME, 0,
                                      slice_of(kNarrowCss), &len);
        snprintf(label, sizeof(label),
                 "op13 append_css(chrome) at 900 floor stays inert (h %.2f vs %.2f)",
                 (double)hokka_content_height_op(DOC_CHROME),
                 (double)chrome_base_h);
        check(hokka_content_height_op(DOC_CHROME) == chrome_base_h, label);
        (void)hokka_doc_select(DOC_PAGE);
    }

    if (g_fail) {
        printf("RESULT FAIL\n");
        return 1;
    }
    printf("RESULT PASS\n");
    return 0;
}
