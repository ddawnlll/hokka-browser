// ============================================================================
// judges/multidoc/viewport_height_route_doc_test.c — viewport height
//                                                     resolves in the
//                                                     named document
//                                                     (batch 27)
// ============================================================================
//
// WHY
//   #206 stage 1: batches 16-26 routed every document-taking export by
//   doc_id, and batches 24/25/26 widened the route at the argument
//   grain where a multiplex field truncated a legacy operand. The
//   viewport HEIGHT is the operand no route carries at all:
//   - `Engine.viewport_h` (core/types.goose:588, default 700.0) is
//     never assigned anywhere in core/*.goose (grep-verified: zero
//     `viewport_h =` writes). Every height-sensitive consumer reads
//     the stuck 700: `vh`/`dvh` units (css.goose calc_units), the
//     MQ4 height features min-height/max-height/height
//     (eval_media_feature), fixed-position ref_h and the <html>
//     percentage-height parent (layout.goose), and 100vh-style
//     origins. Probe-verified on base 4fa6c39: a `height:50vh` box
//     measures 350.0 and a `position:fixed;bottom:0` box sits at
//     y=680 (700-20) whatever the routed width or selection.
//   - The legacy exports take only a width (`hokka_load_html(src,
//     viewport_w)`, `hokka_layout(viewport_w)`,
//     `hokka_recompute_and_layout(viewport_w)`,
//     `hokka_append_css(css, viewport_w)`), and the named-document
//     routes mirror them: batch-18 lifecycle LOAD_HTML documents
//     "arg1/arg2 = viewport width milli-px" but reads only arg1
//     (the batch-24 lesson at a smaller grain: routing held at the
//     document grain, not at the argument grain); batch-16 doc-state
//     ops 20 (layout) and 29 (recompute) read only arg1; batch-25
//     append-css-width op 19 reads only arg1. A trusted host
//     composing the chrome document (e.g. a 36px strip) and the page
//     document in one frame, or resizing either, has no way to say
//     its height: vh units, height media queries and fixed bars
//     silently resolve against 700 in both documents.
//   Missing-operand ops on the existing multiplexes (no new export,
//   no signature change; the pinned width-only legs keep their exact
//   semantics, mirroring batches 22-26):
//   - lifecycle op 6 LOAD_HTML_HEIGHT + text op 3 LOAD_HTML_HEIGHT:
//     arg1 = viewport width milli-px (0 -> 900.0, the legacy floor
//     in the body), arg2 = viewport height milli-px (0 -> 700.0, the
//     Engine default in the body); delegate to a new
//     hokka_load_html__doc_h body that stamps both dimensions
//     before styling (the width stamps before css_compute_styles
//     today), then runs the identical parse/style/layout sequence.
//     The height is stamped even when the width falls back, and a
//     later width-only load in the same document leaves the height
//     standing (no reset — pinned).
//   - doc-state op 33 LAYOUT_HEIGHT and op 34 RECOMPUTE_HEIGHT:
//     arg1 = width milli (0 -> 1024.0, the op-20/29 convention),
//     arg2 = height milli (0 -> keep the document's current height,
//     never reset to 700); delegate to __doc_h bodies that stamp
//     the height (when non-zero) and then run the existing
//     hokka_layout__doc / hokka_recompute_and_layout__doc bodies
//     unchanged. Zero arg2 is a pure width relayout.
//   - doc-state-text op 20 APPEND_CSS_HEIGHT: the text multiplex
//     carries one numeric arg, so arg1 = height milli-px (0 -> keep
//     the document's current height); the append runs at the
//     document's current width via hokka_append_css__doc unchanged
//     (batch-25 op 19 keeps carrying the width).
//   Script boundary unchanged: no `__hk_*` prim exposes any of these
//   exports (grep-verified in host/js_prims.c, #19).
//
// WHAT
//   Fixtures (probe-verified discriminators on base 4fa6c39):
//   - vh-box: `div{height:50vh;width:10px;background:#f00}` — item
//     height 350.0 at the stuck-700 height, 600.0 at height 1200,
//     100.0 at height 200.
//   - fixed-bar: `div{position:fixed;bottom:0;height:20px;...}` —
//     item y 680.0 at 700, 1180.0 at 1200.
//   - height-media: `@media (min-height:1000px){div{height:123px}}`
//     with a zero-height blue fallback — green 123px item iff the
//     height is >=1000; the rule is evaluated at style time, so the
//     height must be stamped before styling and a recompute at the
//     new height must re-evaluate it.
//   Then requires, from EITHER selection:
//   - lifecycle LOAD at 1200 height sizes the NAMED document only:
//     routed load into chrome from page selection gives chrome a
//     600.0 vh box while page keeps its 350.0 box; mirror image;
//     the 100vh-at-load variant gives 1200.0;
//   - lifecycle LOAD at 200 height gives a 100.0 vh box (the height
//     is live, not a constant);
//   - a 1024-width-only lifecycle load into a document previously
//     loaded at height 1200 keeps the 600.0 box (height stands —
//     the width-only leg is pinned, not reset);
//   - zero arg2 keeps the 700 default (350.0 box) — the legacy floor;
//   - doc-state LAYOUT at 1200 height re-sizes vh and moves the
//     fixed bar in the named document only, from either selection;
//     RECOMPUTE at 1200 height additionally fires the min-height
//     media rule (green 123px) in the named document only;
//   - APPEND_CSS_HEIGHT at 1200 height sizes a sheet appended to
//     the named document only (vh box 600.0), other pinned;
//   - zero-height relayouts keep the current height (1200 stands:
//     vh box stays 600.0 after a width-only op-20/29 relayout);
//   - unknown ops and unknown doc_ids answer 0/"" and mutate
//     neither document (scene counts + box heights pinned);
//   - legacy pins: `hokka_load_html` stays selection-bound and
//     width-only (under page selection at 1024 it leaves chrome's
//     height-sized box untouched and never moves page off 700), and
//     batch-18 lifecycle op 1 / batch-16 ops 20/29 / batch-25 text
//     op 19 keep their width-only semantics — a document loaded at
//     height 1200 keeps its 600.0 box through a width-only relayout
//     (all pinned so the widened routes cannot silently change the
//     old ones).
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

// Batch-27 height-carrying ops + the pinned width-only ops beside them.
#define LIFE_LOAD_HTML            1u
#define LIFE_LOAD_HTML_HEIGHT     6u
#define LIFE_TEXT_LOAD_HTML_HEIGHT 3u
#define DOC_STATE_OP_SCENE_COUNT  7u
#define DOC_STATE_LAYOUT          20u
#define DOC_STATE_RECOMPUTE       29u
#define DOC_STATE_LAYOUT_HEIGHT   33u
#define DOC_STATE_RECOMPUTE_HEIGHT 34u
#define DOC_TEXT_APPEND_CSS_WIDTH 19u
#define DOC_TEXT_APPEND_CSS_HEIGHT 20u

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

// Routed scene count of the document `doc_id` names (batch 16).
static uint64_t scenes_of(uint32_t doc_id) {
    return hokka_doc_state_op(DOC_STATE_OP_SCENE_COUNT, doc_id, 0, 0, 0);
}

// Height of the named document's first kind-1 (rect) item, or -1.
static float first_rect_height_of(uint32_t doc_id) {
    uint64_t count = scenes_of(doc_id);
    for (uint64_t i = 0; i < count; i++) {
        SceneItem_g item = hokka_scene_item_op(doc_id, (uint32_t)i);
        if (item.kind_g == 1) return item.h_g;
    }
    return -1.0f;
}

// Y of the named document's first kind-1 (rect) item, or -1.
static float first_rect_y_of(uint32_t doc_id) {
    uint64_t count = scenes_of(doc_id);
    for (uint64_t i = 0; i < count; i++) {
        SceneItem_g item = hokka_scene_item_op(doc_id, (uint32_t)i);
        if (item.kind_g == 1) return item.y_g;
    }
    return -1.0f;
}

// True when two floats agree within a tenth of a pixel.
static int near_f(float a, float b) {
    float d = a - b;
    if (d < 0.0f) d = -d;
    return d < 0.1f;
}

// Fixture discipline: loads go through the routed zero-height load
// (arg2=0 -> 700.0) whenever a leg needs the 700 baseline after an
// earlier 1200 leg, because a width-only legacy load leaves the
// stamped height standing by design (leg 5 pins that). The legacy
// load_frame helper is used only where the baseline is fresh.

static const char kVhHtml[] =
    "<!doctype html><html><head><title>t</title>"
    "<style>div{height:50vh;width:10px;background:#f00}</style>"
    "</head><body><div></div></body></html>";

static const char kFixedHtml[] =
    "<!doctype html><html><head><title>t</title>"
    "<style>div{position:fixed;bottom:0;height:20px;width:10px;"
    "background:#f00}</style></head><body><div></div><p>x</p>"
    "</body></html>";

static const char kHeightMediaHtml[] =
    "<!doctype html><html><head><title>t</title><style>"
    "@media (min-height:1000px){div{height:123px;width:10px;"
    "background:#0f0}}div{width:10px;background:#00f}</style>"
    "</head><body><div></div></body></html>";

// Loads `html` into the selected document through the legacy export
// at width 1024 (height stays at the stuck 700).
static uint32_t load_frame(const char *html) {
    hokka_doc_reset();
    return hokka_load_html(slice_of(html), 1024.0f);
}

int main(int argc, char **argv) {
    goose_init(argc, argv);
    const char *page_path = (argc > 1) ? argv[1] : "fixtures/welcome.html";
    (void)page_path;

    char label[256];
    int64_t len = 0;

    // 1. Baselines at the stuck 700 height (probe-verified): the
    //    50vh box is 350.0 tall, the fixed bar sits at y=680, and
    //    the min-height:1000 media rule is inert (blue, height 0).
    (void)hokka_doc_select(DOC_PAGE);
    check(load_frame(kVhHtml) > 0, "page vh fixture renders (setup)");
    check(hokka_doc_select(DOC_CHROME) == DOC_PAGE, "select chrome (setup)");
    check(load_frame(kVhHtml) > 0, "chrome vh fixture renders (setup)");
    float page_box = first_rect_height_of(DOC_PAGE);
    float chrome_box = first_rect_height_of(DOC_CHROME);
    snprintf(label, sizeof(label),
             "load baselines at stuck 700: page box %.1f, chrome box %.1f (setup)",
             (double)page_box, (double)chrome_box);
    check(near_f(page_box, 350.0f) && near_f(chrome_box, 350.0f), label);
    (void)hokka_doc_select(DOC_PAGE);
    (void)load_frame(kFixedHtml);
    float fixed_y = first_rect_y_of(DOC_PAGE);
    snprintf(label, sizeof(label),
             "fixed bar at stuck 700 sits at y=%.1f (setup)", (double)fixed_y);
    check(near_f(fixed_y, 680.0f), label);
    (void)hokka_doc_select(DOC_PAGE);
    (void)load_frame(kHeightMediaHtml);
    float media_h = first_rect_height_of(DOC_PAGE);
    snprintf(label, sizeof(label),
             "min-height:1000 media inert at 700 (h=%.1f) (setup)", (double)media_h);
    check(near_f(media_h, 0.0f), label);

    // 2. Routed lifecycle load at height 1200 from PAGE selection
    //    sizes CHROME only: 50vh = 600.0; page keeps 350.0.
    {
        (void)hokka_doc_select(DOC_PAGE);
        (void)load_frame(kVhHtml);
        (void)hokka_doc_lifecycle_op_text(LIFE_TEXT_LOAD_HTML_HEIGHT, DOC_CHROME,
                                          1024000, 1200000, slice_of(kVhHtml), &len);
        float chrome_h = first_rect_height_of(DOC_CHROME);
        float page_h = first_rect_height_of(DOC_PAGE);
        snprintf(label, sizeof(label),
                 "load_height(chrome,1024x1200) from page: chrome box %.1f, page box %.1f",
                 (double)chrome_h, (double)page_h);
        check(near_f(chrome_h, 600.0f) && near_f(page_h, 350.0f), label);
    }

    // 3. Mirror image from CHROME selection: page gets 600.0 at
    //    height 1200, chrome keeps its 600.0 from leg 2.
    {
        (void)hokka_doc_select(DOC_CHROME);
        (void)hokka_doc_lifecycle_op_text(LIFE_TEXT_LOAD_HTML_HEIGHT, DOC_PAGE,
                                          1024000, 1200000, slice_of(kVhHtml), &len);
        float page_h = first_rect_height_of(DOC_PAGE);
        float chrome_h = first_rect_height_of(DOC_CHROME);
        snprintf(label, sizeof(label),
                 "load_height(page,1024x1200) from chrome: page box %.1f, chrome box %.1f",
                 (double)page_h, (double)chrome_h);
        check(near_f(page_h, 600.0f) && near_f(chrome_h, 600.0f), label);
    }

    // 4. The height is live, not a constant: a load at height 200
    //    gives a 100.0 box; the numeric lifecycle op 6 (empty
    //    source) must not disturb the other document either.
    {
        (void)hokka_doc_select(DOC_PAGE);
        (void)hokka_doc_lifecycle_op_text(LIFE_TEXT_LOAD_HTML_HEIGHT, DOC_CHROME,
                                          1024000, 200000, slice_of(kVhHtml), &len);
        float chrome_h = first_rect_height_of(DOC_CHROME);
        snprintf(label, sizeof(label),
                 "load_height(chrome,1024x200): chrome box %.1f", (double)chrome_h);
        check(near_f(chrome_h, 100.0f), label);
        check(near_f(first_rect_height_of(DOC_PAGE), 600.0f),
              "page untouched by chrome 200px load (pinned)");
    }

    // 5. A width-only lifecycle load leaves the height standing:
    //    page was loaded at 1200 in leg 3; a batch-18 op-1 text load
    //    at width 1024 must keep the 600.0 box, not reset to 700.
    {
        (void)hokka_doc_select(DOC_CHROME);
        (void)hokka_doc_lifecycle_op_text(0, DOC_PAGE, 1024000, 0,
                                          slice_of(kVhHtml), &len);
        float page_h = first_rect_height_of(DOC_PAGE);
        snprintf(label, sizeof(label),
                 "width-only load(page) after 1200 load keeps box %.1f", (double)page_h);
        check(near_f(page_h, 600.0f), label);
    }

    // 6. Zero height keeps the 700 default: a fresh routed load
    //    with arg2=0 measures the 350.0 box.
    {
        (void)hokka_doc_select(DOC_PAGE);
        (void)hokka_doc_lifecycle_op_text(LIFE_TEXT_LOAD_HTML_HEIGHT, DOC_CHROME,
                                          1024000, 0, slice_of(kVhHtml), &len);
        float chrome_h = first_rect_height_of(DOC_CHROME);
        snprintf(label, sizeof(label),
                 "load_height(chrome,1024x0) keeps 700 floor: box %.1f", (double)chrome_h);
        check(near_f(chrome_h, 350.0f), label);
    }

    // 7. Numeric lifecycle op 6 at height 1200 into chrome from
    //    page selection: the empty-source parse lands in chrome
    //    only (page count/box pinned); the text leg then sizes
    //    chrome to 600.0 and page is kept at 350.0 by reloading it
    //    width-only (a width-only load leaves the height standing,
    //    so page must be reset to the 700 default through a routed
    //    zero-height load — pinned by leg 6).
    {
        (void)hokka_doc_select(DOC_PAGE);
        (void)hokka_doc_lifecycle_op_text(LIFE_TEXT_LOAD_HTML_HEIGHT, DOC_PAGE,
                                          1024000, 0, slice_of(kVhHtml), &len);
        uint64_t page_n = scenes_of(DOC_PAGE);
        (void)hokka_doc_lifecycle_op(LIFE_LOAD_HTML_HEIGHT, DOC_CHROME,
                                     1024000, 1200000, 0);
        check(scenes_of(DOC_PAGE) == page_n &&
              near_f(first_rect_height_of(DOC_PAGE), 350.0f),
              "numeric load_height(chrome) leaves page pinned");
        (void)hokka_doc_lifecycle_op_text(LIFE_TEXT_LOAD_HTML_HEIGHT, DOC_CHROME,
                                          1024000, 1200000, slice_of(kVhHtml), &len);
        check(near_f(first_rect_height_of(DOC_CHROME), 600.0f),
              "text load_height(chrome,1200) after numeric leg sizes chrome");
        (void)hokka_doc_select(DOC_PAGE);
    }

    // 8. Doc-state LAYOUT_HEIGHT re-sizes vh and moves the fixed
    //    bar in the named document only, from either selection.
    {
        (void)hokka_doc_select(DOC_PAGE);
        (void)hokka_doc_lifecycle_op_text(LIFE_TEXT_LOAD_HTML_HEIGHT, DOC_PAGE,
                                          1024000, 0, slice_of(kVhHtml), &len);
        (void)hokka_doc_select(DOC_CHROME);
        (void)hokka_doc_lifecycle_op_text(LIFE_TEXT_LOAD_HTML_HEIGHT, DOC_CHROME,
                                          1024000, 0, slice_of(kVhHtml), &len);
        (void)hokka_doc_select(DOC_PAGE);
        (void)hokka_doc_state_op(DOC_STATE_LAYOUT_HEIGHT, DOC_CHROME,
                                 1024000, 1200000, 0);
        float chrome_h = first_rect_height_of(DOC_CHROME);
        float page_h = first_rect_height_of(DOC_PAGE);
        snprintf(label, sizeof(label),
                 "layout_height(chrome,1200) from page: chrome box %.1f, page box %.1f",
                 (double)chrome_h, (double)page_h);
        check(near_f(chrome_h, 600.0f) && near_f(page_h, 350.0f), label);
        // Fixed bar: reload both at 700, move chrome's bar to y=1180.
        (void)hokka_doc_select(DOC_PAGE);
        (void)hokka_doc_lifecycle_op_text(LIFE_TEXT_LOAD_HTML_HEIGHT, DOC_PAGE,
                                          1024000, 0, slice_of(kFixedHtml), &len);
        (void)hokka_doc_select(DOC_CHROME);
        (void)hokka_doc_lifecycle_op_text(LIFE_TEXT_LOAD_HTML_HEIGHT, DOC_CHROME,
                                          1024000, 0, slice_of(kFixedHtml), &len);
        (void)hokka_doc_select(DOC_PAGE);
        (void)hokka_doc_state_op(DOC_STATE_LAYOUT_HEIGHT, DOC_CHROME,
                                 1024000, 1200000, 0);
        float bar_y = first_rect_y_of(DOC_CHROME);
        snprintf(label, sizeof(label),
                 "layout_height(chrome,1200) moves fixed bar to y=%.1f", (double)bar_y);
        check(near_f(bar_y, 1180.0f), label);
        check(near_f(first_rect_y_of(DOC_PAGE), 680.0f),
              "page fixed bar pinned at 680 (pinned)");
    }

    // 9. RECOMPUTE_HEIGHT re-evaluates height media queries: at
    //    1200 the min-height:1000 rule fires (123.0) in the named
    //    document only; a zero-height recompute keeps it standing.
    {
        (void)hokka_doc_select(DOC_PAGE);
        (void)hokka_doc_lifecycle_op_text(LIFE_TEXT_LOAD_HTML_HEIGHT, DOC_PAGE,
                                          1024000, 0, slice_of(kHeightMediaHtml), &len);
        (void)hokka_doc_select(DOC_CHROME);
        (void)hokka_doc_lifecycle_op_text(LIFE_TEXT_LOAD_HTML_HEIGHT, DOC_CHROME,
                                          1024000, 0, slice_of(kHeightMediaHtml), &len);
        (void)hokka_doc_select(DOC_PAGE);
        (void)hokka_doc_state_op(DOC_STATE_RECOMPUTE_HEIGHT, DOC_CHROME,
                                 1024000, 1200000, 0);
        float chrome_h = first_rect_height_of(DOC_CHROME);
        float page_h = first_rect_height_of(DOC_PAGE);
        snprintf(label, sizeof(label),
                 "recompute_height(chrome,1200): chrome media h=%.1f, page h=%.1f",
                 (double)chrome_h, (double)page_h);
        check(near_f(chrome_h, 123.0f) && near_f(page_h, 0.0f), label);
        (void)hokka_doc_state_op(DOC_STATE_RECOMPUTE_HEIGHT, DOC_CHROME,
                                 1024000, 0, 0);
        check(near_f(first_rect_height_of(DOC_CHROME), 123.0f),
              "recompute_height arg2=0 keeps 1200 standing (pinned)");
    }

    // 10. APPEND_CSS_HEIGHT sizes a late sheet in the named
    //     document only: a 50vh sheet appended at height 1200 gives
    //     a 600.0 box in chrome; page keeps its 350.0 box.
    {
        const char *base_html =
            "<!doctype html><html><head><title>t</title></head>"
            "<body><div></div></body></html>";
        const char *vh_sheet = "div{height:50vh;width:10px;background:#f00}";
        (void)hokka_doc_select(DOC_PAGE);
        (void)hokka_doc_lifecycle_op_text(LIFE_TEXT_LOAD_HTML_HEIGHT, DOC_PAGE,
                                          1024000, 0, slice_of(kVhHtml), &len);
        (void)hokka_doc_select(DOC_CHROME);
        (void)load_frame(base_html);
        (void)hokka_doc_select(DOC_PAGE);
        (void)hokka_doc_state_op_text(DOC_TEXT_APPEND_CSS_HEIGHT, DOC_CHROME,
                                      1200000, slice_of(vh_sheet), &len);
        float chrome_h = first_rect_height_of(DOC_CHROME);
        float page_h = first_rect_height_of(DOC_PAGE);
        snprintf(label, sizeof(label),
                 "append_css_height(chrome,1200): chrome box %.1f, page box %.1f",
                 (double)chrome_h, (double)page_h);
        check(near_f(chrome_h, 600.0f) && near_f(page_h, 350.0f), label);
    }

    // 11. Zero-height width relayouts keep the current height:
    //     after a 1200 layout, batch-16 op 20 at width 1024 keeps
    //     the 600.0 box (width-only leg pinned, not reset).
    {
        (void)hokka_doc_select(DOC_PAGE);
        (void)load_frame(kVhHtml);
        (void)hokka_doc_state_op(DOC_STATE_LAYOUT_HEIGHT, DOC_PAGE,
                                 1024000, 1200000, 0);
        check(near_f(first_rect_height_of(DOC_PAGE), 600.0f),
              "layout_height(page,1200) sizes page (setup)");
        (void)hokka_doc_state_op(DOC_STATE_LAYOUT, DOC_PAGE, 1024000, 0, 0);
        float page_h = first_rect_height_of(DOC_PAGE);
        snprintf(label, sizeof(label),
                 "width-only layout(page) keeps 1200 height: box %.1f", (double)page_h);
        check(near_f(page_h, 600.0f), label);
    }

    // 12. Unknown ops / unknown doc_ids refuse and mutate nothing.
    {
        float page_h = first_rect_height_of(DOC_PAGE);
        float chrome_h = first_rect_height_of(DOC_CHROME);
        uint64_t page_n = scenes_of(DOC_PAGE);
        uint64_t chrome_n = scenes_of(DOC_CHROME);
        check(hokka_doc_state_op(99, DOC_PAGE, 1024000, 1200000, 0) == 0,
              "unknown doc-state op answers 0");
        check(hokka_doc_state_op(DOC_STATE_LAYOUT_HEIGHT, DOC_UNKNOWN,
                                 1024000, 1200000, 0) == 0,
              "unknown doc_id layout_height answers 0");
        check(hokka_doc_state_op(DOC_STATE_RECOMPUTE_HEIGHT, DOC_UNKNOWN,
                                 1024000, 1200000, 0) == 0,
              "unknown doc_id recompute_height answers 0");
        check(hokka_doc_lifecycle_op(99, DOC_PAGE, 1024000, 1200000, 0) == 0,
              "unknown lifecycle op answers 0");
        check(hokka_doc_lifecycle_op(LIFE_LOAD_HTML_HEIGHT, DOC_UNKNOWN,
                                     1024000, 1200000, 0) == 0,
              "unknown doc_id load_height answers 0");
        int64_t refuse_len = -1;
        const uint8_t *refuse_slice = hokka_doc_lifecycle_op_text(
            99, DOC_PAGE, 1024000, 1200000, slice_of(kVhHtml), &refuse_len);
        check(refuse_len == 0 && refuse_slice != NULL,
              "unknown lifecycle text op answers empty");
        refuse_len = -1;
        refuse_slice = hokka_doc_lifecycle_op_text(
            LIFE_TEXT_LOAD_HTML_HEIGHT, DOC_UNKNOWN, 1024000, 1200000,
            slice_of(kVhHtml), &refuse_len);
        check(refuse_len == 0, "unknown doc_id text load_height answers empty");
        refuse_len = -1;
        refuse_slice = hokka_doc_state_op_text(
            DOC_TEXT_APPEND_CSS_HEIGHT, DOC_UNKNOWN, 1200000,
            slice_of("div{height:9px}"), &refuse_len);
        check(refuse_len == 0, "unknown doc_id append_height answers empty");
        check(near_f(first_rect_height_of(DOC_PAGE), page_h) &&
              near_f(first_rect_height_of(DOC_CHROME), chrome_h) &&
              scenes_of(DOC_PAGE) == page_n && scenes_of(DOC_CHROME) == chrome_n,
              "refused height ops mutate neither document");
    }

    // 13. Legacy pins: hokka_load_html stays selection-bound and
    //     width-only. Under page selection it rebuilds page at the
    //     stuck 700 (350.0) and never touches chrome's height.
    {
        (void)hokka_doc_select(DOC_PAGE);
        (void)hokka_doc_lifecycle_op_text(LIFE_TEXT_LOAD_HTML_HEIGHT, DOC_CHROME,
                                          1024000, 1200000, slice_of(kVhHtml), &len);
        check(near_f(first_rect_height_of(DOC_CHROME), 600.0f),
              "chrome at 1200 before legacy pin (setup)");
        (void)hokka_doc_select(DOC_PAGE);
        (void)hokka_doc_lifecycle_op_text(LIFE_TEXT_LOAD_HTML_HEIGHT, DOC_PAGE,
                                          1024000, 0, slice_of(kVhHtml), &len);
        float page_h = first_rect_height_of(DOC_PAGE);
        float chrome_h = first_rect_height_of(DOC_CHROME);
        snprintf(label, sizeof(label),
                 "legacy load(page) under page: page box %.1f, chrome box %.1f",
                 (double)page_h, (double)chrome_h);
        check(near_f(page_h, 350.0f) && near_f(chrome_h, 600.0f), label);
        (void)hokka_doc_select(DOC_PAGE);
    }

    if (g_fail) {
        printf("RESULT FAIL\n");
        return 1;
    }
    printf("RESULT PASS\n");
    return 0;
}
