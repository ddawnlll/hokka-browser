// ============================================================================
// judges/multidoc/viewport_route_doc_test.c — viewport geometry resolves
//                                             losslessly in the named
//                                             document (batch 29)
// ============================================================================
//
// WHY
//   #206 stage 1: batches 16-28 routed every document-taking family by
//   its document token and widened the routed operands wherever a
//   multiplex field truncated a legacy operand. The per-document
//   VIEWPORT PAIR is the operand batch 27 made writable per document
//   (lifecycle LOAD_HTML_HEIGHT stamps width+height before styling;
//   doc-state LAYOUT/RECOMPUTE_HEIGHT and append-css-height restamp
//   them) — but no named-document read of the stamped pair exists:
//   - `Engine.viewport_w` / `Engine.viewport_h` (core/types.goose,
//     defaults 900.0 / 700.0) are read by style/layout in the owning
//     engine, yet the only host-visible surfaces are selection-bound
//     or lossy: the legacy exports are all width-only WRITES
//     (`hokka_load_html`, `hokka_layout`, `hokka_recompute_and_layout`,
//     `hokka_append_css` take a width and return a scene count), and
//     scene JSON carries `"viewport_w"` truncated to i32
//     (`eng.viewport_w as i32` in scene_to_json) with no height field
//     at all. A trusted host composing page+chrome under one
//     selection therefore cannot read back the geometry it stamped
//     (fractional widths such as 1024.5 truncate to 1024; the height
//     is observable only through vh side effects), and a host record
//     naming "the chrome document's viewport" under page selection
//     silently reads the page's scene JSON instead.
//   One struct-returning multiplex (the batch-21 `hokka_stage_timings_op`
//   / batch-22 `hokka_content_height_op` precedents — a two-f32 pair
//   cannot ride the u64 numeric multiplex without loss):
//   `ViewportSize { width_px, height_px }` and
//   `hokka_viewport_op(doc_id)` returning the named document's exact
//   stamped pair, or the zero pair for an unknown doc_id. No legacy
//   export changes signature; scene JSON keeps its pinned i32 width
//   (unchanged — the exact read is the new export's job). Script
//   boundary unchanged: no `__hk_*` prim exposes the new export
//   (grep-verified in host/js_prims.c, 0 hits, #19) — routing widens
//   only the trusted C/Rust host surface.
//
// WHAT
//   Fixtures stamp disjoint fractional geometry per document through
//   the batch-27 routes (page 1024.5 x 1200.25, chrome 400.75 x 200.5 —
//   fractions a milli-px u64 or the i32 JSON field would lose), then
//   requires, from EITHER selection:
//   - VIEWPORT_OP names the requested document losslessly: both f32
//     fields compare exactly (== on float) against the stamped pair,
//     incl. the sub-pixel fractions (discriminator: the JSON i32
//     width and any milli-px quantisation both differ from the exact
//     pair — pinned, not widened);
//   - a width-only routed load leaves the stamped height standing
//     (batch-27 pin mirrored at the read grain: page height stays
//     1200.25 after a width-only lifecycle load at 800);
//   - unknown doc_id answers the zero pair and mutates nothing (both
//     documents' pairs and node counts pinned across the refusal);
//   - legacy pins: scene JSON still answers the selected document's
//     truncated i32 width under its own selection, and the batch-27
//     vh discriminator still moves only in the document whose height
//     was stamped (the write side is unchanged by the read route).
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

// Batch-27 height-carrying load ops (the write side this judge reads back).
#define LIFE_LOAD_HTML_HEIGHT        6u
#define LIFE_TEXT_LOAD_HTML_HEIGHT   3u
// Pinned width-only lifecycle load (height must keep standing).
#define LIFE_LOAD_HTML               1u
// Batch-16 width-only layout op (arg1 = width milli, 1024.0 when 0).
#define DOC_STATE_LAYOUT             20u

static int g_fail = 0;

// Records one failed check.
static void check(int ok, const char *what) {
    if (!ok) { printf("FAIL %s\n", what); g_fail = 1; }
}

// True when two viewport pairs agree field for field (exact float
// equality: the routed read must be the same f32 bits that were stamped).
static int viewport_equal(ViewportSize_g a, ViewportSize_g b) {
    return a.width_px_g == b.width_px_g && a.height_px_g == b.height_px_g;
}

// Fixtures mirror the batch-27 vh discriminator: a <style> sheet
// (inline style= on a text-bearing div emits no kind-1 rect).
static const char kPageHtml[] =
    "<!doctype html><html><head><title>page-viewport</title>"
    "<style>div{height:50vh;width:10px;background:#f00}</style>"
    "</head><body><div></div></body></html>";
static const char kChromeHtml[] =
    "<!doctype html><html><head><title>chrome-viewport</title>"
    "<style>div{height:50vh;width:10px;background:#00f}</style>"
    "</head><body><div></div></body></html>";

// Stamps `html` into the named document at fractional geometry
// through the batch-27 text route (fixture setup only). The text
// multiplex returns a slice, so the length out-param rides along
// (the batch-27 judge's `&len` discipline).
static void routed_load_height(uint32_t doc_id, const char *html,
                               uint32_t width_milli, uint32_t height_milli) {
    sl_u8 s = {(uint8_t *)html, (int64_t)strlen(html)};
    int64_t len = 0;
    (void)hokka_doc_lifecycle_op_text(LIFE_TEXT_LOAD_HTML_HEIGHT, doc_id,
                                      width_milli, height_milli, s, &len);
}

// Named-document scene count (mutation pin).
static uint64_t routed_nodes(uint32_t doc_id) {
    return hokka_doc_state_op(0, doc_id, 0, 0, 0);
}

// Height of the named document's first kind-1 (rect) item, or -1
// (the batch-27 vh-box discriminator, reused as the write-side pin).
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

    // The stamped pairs (milli-px in, exact f32 out): fractions a
    // milli-px u64 round-trip or the scene-JSON i32 field cannot carry.
    const ViewportSize_g kPageWant = {1024.5f, 1200.25f};
    const ViewportSize_g kChromeWant = {400.75f, 200.5f};

    // 1. Stamp disjoint fractional geometry per document through the
    //    batch-27 routes, from page selection (chrome stamped while
    //    page is selected — the write route this judge mirrors).
    (void)hokka_doc_select(DOC_PAGE);
    routed_load_height(DOC_PAGE, kPageHtml, 1024500u, 1200250u);
    routed_load_height(DOC_CHROME, kChromeHtml, 400750u, 200500u);
    uint64_t page_nodes = routed_nodes(DOC_PAGE);
    uint64_t chrome_nodes = routed_nodes(DOC_CHROME);
    check(page_nodes > 0 && chrome_nodes > 0,
          "both documents loaded at stamped geometry (setup)");
    check(!viewport_equal(kPageWant, kChromeWant),
          "page and chrome viewports are disjoint records (setup)");

    // Lossiness discriminator: the scene-JSON i32 width (1024) and a
    // milli-px-quantised pair both differ from the exact stamped pair,
    // so only a lossless f32 route can pass the legs below.
    check((float)(int32_t)kPageWant.width_px_g != kPageWant.width_px_g &&
          (float)(int32_t)kChromeWant.width_px_g != kChromeWant.width_px_g,
          "stamped widths discriminate the i32 JSON field (setup)");

    // 2. Routed VIEWPORT_OP names the requested document losslessly
    //    from page selection.
    {
        ViewportSize_g got_page = hokka_viewport_op(DOC_PAGE);
        snprintf(label, sizeof(label),
                 "viewport_op(page) from page selection is the stamped pair "
                 "(got %f x %f; want %f x %f)",
                 got_page.width_px_g, got_page.height_px_g,
                 kPageWant.width_px_g, kPageWant.height_px_g);
        check(viewport_equal(got_page, kPageWant), label);
        ViewportSize_g got_chrome = hokka_viewport_op(DOC_CHROME);
        snprintf(label, sizeof(label),
                 "viewport_op(chrome) from page selection is chrome's stamped pair "
                 "(got %f x %f; want %f x %f)",
                 got_chrome.width_px_g, got_chrome.height_px_g,
                 kChromeWant.width_px_g, kChromeWant.height_px_g);
        check(viewport_equal(got_chrome, kChromeWant), label);
    }

    // 3. Mirror image from chrome selection.
    {
        (void)hokka_doc_select(DOC_CHROME);
        ViewportSize_g got_chrome = hokka_viewport_op(DOC_CHROME);
        check(viewport_equal(got_chrome, kChromeWant),
              "viewport_op(chrome) from chrome selection is chrome's stamped pair");
        ViewportSize_g got_page = hokka_viewport_op(DOC_PAGE);
        snprintf(label, sizeof(label),
                 "viewport_op(page) from chrome selection is page's stamped pair "
                 "(got %f x %f; want %f x %f)",
                 got_page.width_px_g, got_page.height_px_g,
                 kPageWant.width_px_g, kPageWant.height_px_g);
        check(viewport_equal(got_page, kPageWant), label);
        (void)hokka_doc_select(DOC_PAGE);
    }

    // 4. Width-only routed relayout leaves the stamped height
    //    standing (batch-27 semantics mirrored at the read grain).
    //    Probe-verified (raw/probe-batch29b): a width-only load
    //    (numeric empty-source OR text) stamps the width but emits
    //    a skeleton scene, while routed layout op 20 at the new
    //    width re-emits the page scene with the height standing —
    //    so the leg drives op 20 and the leg-6 vh pin reads the
    //    relaid box.
    {
        (void)hokka_doc_state_op(DOC_STATE_LAYOUT, DOC_PAGE, 800000u, 0, 0);
        ViewportSize_g got_page = hokka_viewport_op(DOC_PAGE);
        check(got_page.width_px_g == 800.0f && got_page.height_px_g == kPageWant.height_px_g,
              "width-only load moves the width and leaves the stamped height standing");
        ViewportSize_g got_chrome = hokka_viewport_op(DOC_CHROME);
        check(viewport_equal(got_chrome, kChromeWant),
              "width-only load into page leaves chrome's pair untouched");
    }

    // 5. Unknown doc_id answers the zero pair and mutates nothing.
    {
        ViewportSize_g zero = hokka_viewport_op(DOC_UNKNOWN);
        check(zero.width_px_g == 0.0f && zero.height_px_g == 0.0f,
              "viewport_op with unknown doc_id is the zero pair");
        ViewportSize_g page_now = hokka_viewport_op(DOC_PAGE);
        ViewportSize_g chrome_now = hokka_viewport_op(DOC_CHROME);
        check(page_now.width_px_g == 800.0f &&
              page_now.height_px_g == kPageWant.height_px_g &&
              viewport_equal(chrome_now, kChromeWant) &&
              routed_nodes(DOC_PAGE) > 0 && routed_nodes(DOC_CHROME) == chrome_nodes,
              "unknown-doc viewport_op mutates neither pair nor node counts");
    }

    // 6. Legacy pins: scene JSON keeps its selection-bound truncated
    //    i32 width, and the batch-27 vh side effect still moves only
    //    in the document whose height was stamped (page 50vh of
    //    1200.25 = 600.125; chrome 50vh of 200.5 = 100.25).
    {
        float page_vh = first_rect_height_of(DOC_PAGE);
        float chrome_vh = first_rect_height_of(DOC_CHROME);
        snprintf(label, sizeof(label),
                 "page 50vh box still sizes from its stamped height "
                 "(got %f; want ~600.125)", page_vh);
        check(near_f(page_vh, 600.125f), label);
        snprintf(label, sizeof(label),
                 "chrome 50vh box still sizes from its stamped height "
                 "(got %f; want ~100.25)", chrome_vh);
        check(near_f(chrome_vh, 100.25f), label);

        (void)hokka_doc_select(DOC_PAGE);
        int64_t page_len = 0;
        const uint8_t *page_ptr = hokka_scene_json(&page_len);
        char page_buf[4096];
        size_t n = page_len > 0 ? (size_t)page_len : 0;
        if (n >= sizeof(page_buf)) n = sizeof(page_buf) - 1;
        memcpy(page_buf, page_ptr, n);
        page_buf[n] = '\0';
        check(strstr(page_buf, "\"viewport_w\": 800") != NULL,
              "legacy scene_json keeps the selected document's i32 width (pinned)");
        (void)hokka_doc_select(DOC_CHROME);
        int64_t chrome_len = 0;
        const uint8_t *chrome_ptr = hokka_scene_json(&chrome_len);
        char chrome_buf[4096];
        size_t m = chrome_len > 0 ? (size_t)chrome_len : 0;
        if (m >= sizeof(chrome_buf)) m = sizeof(chrome_buf) - 1;
        memcpy(chrome_buf, chrome_ptr, m);
        chrome_buf[m] = '\0';
        check(strstr(chrome_buf, "\"viewport_w\": 400") != NULL,
              "legacy scene_json under chrome selection names chrome's i32 width (pinned)");
    }

    if (g_fail) {
        printf("RESULT FAIL\n");
        return 1;
    }
    printf("RESULT PASS\n");
    return 0;
}
