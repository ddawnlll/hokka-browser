// ============================================================================
// judges/multidoc/root_font_size_route_doc_test.c — root font size
//                                                  resolves losslessly
//                                                  in the named document
//                                                  (batch 30)
// ============================================================================
//
// WHY
//   #206 stage 1: batches 21/22/29 gave the remaining per-document
//   scalar reads their own lossless routed exports (stage timings,
//   content height, the viewport pair). One f32 remains with no host
//   read at all: `Engine.root_font_size` (core/types.goose, default
//   16.0) — the live rem base `calc_units()` hands to length
//   resolution (core/css.goose:98) and `css_compute_styles` restamps
//   from the <html> style on every recompute (reset to 16.0 at
//   css.goose:2677, stamped from the root font-size at :2885). It is
//   per-document state an honest host needs symmetric with the
//   viewport pair: a trusted host composing page+chrome under one
//   selection cannot name either document's rem base without
//   switching selection and re-deriving it from a 2rem box's laid-out
//   height (the only observable today — probe: raw/probe-batch30.c).
//   Like content height (batch 22) it is a single f32 and cannot ride
//   the u64 numeric multiplex without loss (a milli-px u64 answer
//   would quantise 20.5 exactly but a root size such as 16.0009 px —
//   `font-size:16.0009px` is legal CSS — would truncate), so it gets
//   its own float-returning multiplex mirroring
//   `hokka_content_height_op`: `hokka_root_font_size_op(doc_id)`
//   returns the named document's exact stamped f32 — 16.0 for a
//   never-recomputed document, whose field still holds the default —
//   or 0.0 for an unknown doc_id. No legacy export exists for this
//   scalar, so nothing changes semantics; the read widens only the
//   trusted C/Rust host surface. Script boundary unchanged: no
//   `__hk_*` prim exposes the new export (grep-verified in
//   host/js_prims.c, 0 hits, #19).
//
// WHAT
//   Loads page and chrome documents side by side with disjoint root
//   sizes (page `html{font-size:20.5px}`, chrome
//   `html{font-size:9.25px}` — fractions a milli-px u64 CAN carry, so
//   the discriminator below pins the loss instead: the routed f32
//   must differ from the scene-JSON-width truncation AND from any
//   milli-quantised reconstruction of a sub-milli root), records both
//   roots via the 2rem-box side effect, then requires, from EITHER
//   selection:
//   - ROOT_FONT_OP names the requested document losslessly: the f32
//     compares exactly (== on float) against the stamped root,
//     incl. the sub-milli fraction of a third fixture
//     (`font-size:16.0009px` — the exact f32 of the parsed decimal;
//     a milli-px u64 route would answer 16.0 and fail);
//   - a width-only routed relayout (doc-state op 20, which never
//     restyles) leaves the stamped root standing;
//   - a routed reset closes the named document back to the 16.0
//     default (the routed read names the restored default after a
//     default-fixture reload, and the 2rem side effect agrees);
//   - unknown doc_id answers 0.0 and mutates nothing (both roots and
//     node counts pinned across the refusal);
//   - legacy pin: the batch-29 viewport pair is untouched by the new
//     read (page width still answers its stamped value).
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

// Batch-16 width-only layout op (never restyles; root must stand).
#define DOC_STATE_LAYOUT 20u
// Batch-18 routed reset.
#define LIFE_RESET       0u

static int g_fail = 0;

// Records one failed check.
static void check(int ok, const char *what) {
    if (!ok) { printf("FAIL %s\n", what); g_fail = 1; }
}

// Disjoint root-size fixtures: each carries a 2rem box whose height
// is the side-effect discriminator (2 x root).
static const char kPageHtml[] =
    "<!doctype html><html><head><title>page-root</title>"
    "<style>html{font-size:20.5px} div{height:2rem;width:10px;background:#f00}</style>"
    "</head><body><div></div></body></html>";
static const char kChromeHtml[] =
    "<!doctype html><html><head><title>chrome-root</title>"
    "<style>html{font-size:9.25px} div{height:2rem;width:10px;background:#00f}</style>"
    "</head><body><div></div></body></html>";
static const char kSubMilliHtml[] =
    "<!doctype html><html><head><title>submilli-root</title>"
    "<style>html{font-size:16.0009px} div{height:2rem;width:10px;background:#0f0}</style>"
    "</head><body><div></div></body></html>";
static const char kDefaultHtml[] =
    "<!doctype html><html><head><title>default-root</title>"
    "<style>div{height:2rem;width:10px;background:#ff0}</style>"
    "</head><body><div></div></body></html>";

// Legacy load of `html` into the selected document (fixture setup only).
static uint32_t legacy_load(const char *html) {
    sl_u8 s = {(uint8_t *)html, (int64_t)strlen(html)};
    hokka_doc_reset();
    return hokka_load_html(s, 800.0f);
}

// Height of the named document's first kind-1 (rect) item, or -1
// (the 2rem side-effect discriminator: 2 x root_font_size).
static float first_rect_height_of(uint32_t doc_id) {
    uint64_t count = hokka_doc_state_op(7, doc_id, 0, 0, 0);
    for (uint64_t i = 0; i < count; i++) {
        SceneItem_g item = hokka_scene_item_op(doc_id, (uint32_t)i);
        if (item.kind_g == 1) return item.h_g;
    }
    return -1.0f;
}

// True when two floats agree within a tenth of a pixel.
static int near_f(float a, float b) {
    float d = a - b;
    if (d < 0.0f) d = -d;
    return d < 0.1f;
}

int main(int argc, char **argv) {
    goose_init(argc, argv);
    const char *page_path = (argc > 1) ? argv[1] : "fixtures/welcome.html";
    (void)page_path;

    char label[256];

    // The sub-milli root as an f32: strtof parses the same decimal
    // the CSS parser consumed, so the exact-bits comparison below is
    // the f32 the document stamped (a milli-px u64 route answers
    // 16.0 and MUST fail leg 4).
    const float kSubMilliWant = strtof("16.0009", NULL);
    check(kSubMilliWant != 16.0f &&
          (float)(uint32_t)(kSubMilliWant * 1000.0f) / 1000.0f != kSubMilliWant,
          "sub-milli root discriminates the milli-px u64 route (setup)");

    // 1. Page and chrome side by side with disjoint roots (legacy
    //    loads under each selection — fixture setup).
    (void)hokka_doc_select(DOC_PAGE);
    check(legacy_load(kPageHtml) > 0, "page loads (setup)");
    (void)hokka_doc_select(DOC_CHROME);
    check(legacy_load(kChromeHtml) > 0, "chrome loads (setup)");
    check(near_f(first_rect_height_of(DOC_PAGE), 41.0f) &&
          near_f(first_rect_height_of(DOC_CHROME), 18.5f),
          "2rem boxes size from disjoint roots (setup)");
    uint64_t page_nodes = hokka_doc_state_op(0, DOC_PAGE, 0, 0, 0);
    uint64_t chrome_nodes = hokka_doc_state_op(0, DOC_CHROME, 0, 0, 0);
    check(page_nodes > 0 && chrome_nodes > 0,
          "both documents loaded (setup)");

    // 2. Routed ROOT_FONT_OP names the requested document losslessly
    //    from page selection.
    {
        float got_page = hokka_root_font_size_op(DOC_PAGE);
        snprintf(label, sizeof(label),
                 "root_font_size_op(page) from page selection is 20.5 "
                 "(got %f)", got_page);
        check(got_page == 20.5f, label);
        float got_chrome = hokka_root_font_size_op(DOC_CHROME);
        snprintf(label, sizeof(label),
                 "root_font_size_op(chrome) from page selection is 9.25 "
                 "(got %f)", got_chrome);
        check(got_chrome == 9.25f, label);
    }

    // 3. Mirror image from chrome selection.
    {
        (void)hokka_doc_select(DOC_CHROME);
        float got_chrome = hokka_root_font_size_op(DOC_CHROME);
        check(got_chrome == 9.25f,
              "root_font_size_op(chrome) from chrome selection is 9.25");
        float got_page = hokka_root_font_size_op(DOC_PAGE);
        snprintf(label, sizeof(label),
                 "root_font_size_op(page) from chrome selection is 20.5 "
                 "(got %f)", got_page);
        check(got_page == 20.5f, label);
        (void)hokka_doc_select(DOC_PAGE);
    }

    // 4. Sub-milli fraction: the exact f32 of `16.0009px` round-trips
    //    (the milli-px u64 route cannot answer it — setup-pinned).
    {
        (void)hokka_doc_select(DOC_PAGE);
        (void)legacy_load(kSubMilliHtml);
        float got = hokka_root_font_size_op(DOC_PAGE);
        snprintf(label, sizeof(label),
                 "root_font_size_op(page) keeps the sub-milli fraction "
                 "(got %.9g; want %.9g)", (double)got, (double)kSubMilliWant);
        check(got == kSubMilliWant, label);
        check(hokka_root_font_size_op(DOC_CHROME) == 9.25f,
              "chrome root untouched by page sub-milli load");
    }

    // 5. Width-only routed relayout (op 20 never restyles) leaves the
    //    stamped root standing in both documents.
    {
        (void)hokka_doc_state_op(DOC_STATE_LAYOUT, DOC_PAGE, 800000u, 0, 0);
        check(hokka_root_font_size_op(DOC_PAGE) == kSubMilliWant,
              "width-only relayout leaves the stamped root standing");
        check(hokka_root_font_size_op(DOC_CHROME) == 9.25f,
              "width-only relayout into page leaves chrome's root standing");
    }

    // 6. Unknown doc_id answers 0.0 and mutates nothing (counts
    //    snapshotted immediately before the refusal — leg 4 legitimately
    //    replaced the page document, so the leg-1 pins are stale here).
    {
        uint64_t page_nodes_now = hokka_doc_state_op(0, DOC_PAGE, 0, 0, 0);
        uint64_t chrome_nodes_now = hokka_doc_state_op(0, DOC_CHROME, 0, 0, 0);
        float zero = hokka_root_font_size_op(DOC_UNKNOWN);
        check(zero == 0.0f, "root_font_size_op with unknown doc_id is 0.0");
        check(hokka_root_font_size_op(DOC_PAGE) == kSubMilliWant &&
              hokka_root_font_size_op(DOC_CHROME) == 9.25f &&
              hokka_doc_state_op(0, DOC_PAGE, 0, 0, 0) == page_nodes_now &&
              hokka_doc_state_op(0, DOC_CHROME, 0, 0, 0) == chrome_nodes_now,
              "unknown-doc root_font_size_op mutates neither root nor nodes");
    }

    // 7. Routed reset closes the named document back to the 16.0
    //    default: after a default-fixture reload the routed read and
    //    the 2rem side effect both name 16.0, and chrome is pinned.
    {
        (void)hokka_doc_lifecycle_op(LIFE_RESET, DOC_PAGE, 0, 0, 0);
        (void)hokka_doc_select(DOC_PAGE);
        (void)legacy_load(kDefaultHtml);
        float got = hokka_root_font_size_op(DOC_PAGE);
        snprintf(label, sizeof(label),
                 "root_font_size_op(page) is the 16.0 default after reset "
                 "+ default reload (got %f)", got);
        check(got == 16.0f, label);
        check(near_f(first_rect_height_of(DOC_PAGE), 32.0f),
              "2rem box re-sizes from the restored 16.0 default");
        check(hokka_root_font_size_op(DOC_CHROME) == 9.25f &&
              hokka_doc_state_op(0, DOC_CHROME, 0, 0, 0) == chrome_nodes,
              "page reset + reload leaves chrome's root and nodes pinned");
    }

    // 8. Legacy pin: the batch-29 viewport pair is untouched by the
    //    new read (page width still answers its stamped 800.0).
    {
        ViewportSize_g vp = hokka_viewport_op(DOC_PAGE);
        check(vp.width_px_g == 800.0f,
              "legacy viewport_op(page) still answers the stamped width (pinned)");
    }

    if (g_fail) {
        printf("RESULT FAIL\n");
        return 1;
    }
    printf("RESULT PASS\n");
    return 0;
}
