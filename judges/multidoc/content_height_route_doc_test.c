// ============================================================================
// judges/multidoc/content_height_route_doc_test.c — content height resolves
//                                                   losslessly in the named
//                                                   document (batch 22)
// ============================================================================
//
// WHY
//   #206 stage 1: batches 16-21 routed every document-taking family by its
//   document token — except one float scalar read. `hokka_content_height()`
//   returns the SELECTED engine's f32 laid-out height, and the batch-16
//   numeric route (doc_state op 27) answers it in milli-pixels as u64
//   (`(eng.content_height * 1000.0) as u64`), so a height below 0.001 px (or
//   one whose milli-pixel quantisation differs from the f32) cannot be read
//   back from the named document without switching selection, and the route
//   that exists silently truncates the sub-milli fraction. Content height
//   is a single f32 (4 bytes) and cannot ride the u64 multiplex without
//   loss, so — mirroring the batch-21 `hokka_stage_timings_op` scalar
//   precedent — it gets its own float-returning multiplex:
//   `hokka_content_height_op(doc_id)` returns the named document's exact
//   f32, or 0.0 for an unknown doc_id. The legacy selection-bound
//   `hokka_content_height()` keeps its exact semantics (pinned by the
//   judge), as does the milli-pixel u64 op 27 (pinned: it still answers
//   the truncated milli-px of the named document). No signature change to
//   any existing export. Script boundary unchanged: no `__hk_*` prim
//   exposes either export (grep-verified in host/js_prims.c, #19) —
//   routing widens only the trusted C/Rust host surface.
//
// WHAT
//   Loads page and chrome documents side by side (disjoint tall/short
//   fixtures so the two heights are distinct records), records both heights
//   via legacy reads under each selection, then requires, from EITHER
//   selection:
//   - HEIGHT_OP names the requested document losslessly: the f32 compares
//     exactly (== on float) against the legacy height recorded under that
//     document's own selection — including any sub-milli-pixel fraction the
//     u64 op discards (discriminator: at least one routed height differs
//     from its milli-px u64 read divided by 1000, or the two documents'
//     heights are at least 1 px apart so the routing pin still carries;
//     pinned, not widened);
//   - unknown doc_id answers 0.0 and mutates nothing (both documents'
//     heights and node counts pinned across the refusal);
//   - legacy `hokka_content_height()` keeps exact selection-bound
//     semantics: under chrome selection it names chrome even after a page
//     re-parse has refreshed the page height (pinned mirror of the
//     batch-21 leg-6 behaviour, now for the height scalar).
//
// WHERE
//   `make multidoc-test` ──builds/runs──▶ this test ──▶ core exports
//
// INVARIANTS
//   - Judge and implementation change in separate commits [M:I10].
//   - Exit 0 = PASS; every failed check prints one line and exits 1.
//
// MONOGRAPH   [M:I10] [M:I9] [M:I1] [M:Y8] [M:M1c]
// ============================================================================
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "hokka_core.h"

#define DOC_PAGE    0u
#define DOC_CHROME  1u
#define DOC_UNKNOWN 9u

// Batch-16 milli-pixel height op (pinned, not widened).
#define DOC_CONTENT_HEIGHT_MILLI 27u

static int g_fail = 0;

// Records one failed check.
static void check(int ok, const char *what) {
    if (!ok) { printf("FAIL %s\n", what); g_fail = 1; }
}

static const char kPageHtml[] =
    "<!doctype html><html><head><title>page-height</title></head><body>"
    "<div style=\"height:300px\">page tall body</div>"
    "</body></html>";
static const char kChromeHtml[] =
    "<!doctype html><html><head><title>chrome-height</title></head><body>"
    "<p>chrome short</p></body></html>";

// Legacy load of `html` into the selected document (fixture setup only).
static uint32_t legacy_load(const char *html) {
    sl_u8 s = {(uint8_t *)html, (int64_t)strlen(html)};
    hokka_doc_reset();
    return hokka_load_html(s, 1024.0f);
}

int main(int argc, char **argv) {
    goose_init(argc, argv);
    const char *page_path = (argc > 1) ? argv[1] : "fixtures/welcome.html";
    (void)page_path;

    char label[256];

    // 1. Page and chrome side by side; record both heights via legacy
    //    reads under each document's own selection (disjoint fixtures:
    //    tall page vs short chrome).
    (void)hokka_doc_select(DOC_PAGE);
    check(legacy_load(kPageHtml) > 0, "page loads (setup)");
    float page_height = hokka_content_height();
    check(page_height > 0.0f, "page height recorded (setup)");
    uint32_t page_nodes = hokka_dom_node_count();
    (void)hokka_doc_select(DOC_CHROME);
    check(legacy_load(kChromeHtml) > 0, "chrome loads (setup)");
    float chrome_height = hokka_content_height();
    check(chrome_height > 0.0f, "chrome height recorded (setup)");
    uint32_t chrome_nodes = hokka_dom_node_count();
    check(page_height != chrome_height,
          "page and chrome heights are disjoint records (setup)");

    // The lossy-route discriminator: at least one routed height must be
    // pinned at full f32 precision beyond what op 27's milli-px u64 can
    // answer. A sub-milli fraction (`height * 1000` truncated then divided
    // back) discriminates directly; otherwise the >= 1 px separation
    // between the two documents' heights still pins the routing (the u64
    // op answers the named document, so a cross-wired or selection-bound
    // route fails the exact legs below either way).
    float page_milli = (float)hokka_doc_state_op(DOC_CONTENT_HEIGHT_MILLI, DOC_PAGE, 0, 0, 0) / 1000.0f;
    float chrome_milli = (float)hokka_doc_state_op(DOC_CONTENT_HEIGHT_MILLI, DOC_CHROME, 0, 0, 0) / 1000.0f;
    int sub_milli = (page_milli != page_height) || (chrome_milli != chrome_height);
    float separation = page_height > chrome_height ? page_height - chrome_height
                                                   : chrome_height - page_height;
    check(sub_milli || separation >= 1.0f,
          "height route discriminated from the milli-px u64 op (setup)");

    // 2. Routed HEIGHT_OP names the requested document losslessly from
    //    chrome selection (the selection the legacy read cannot escape).
    {
        float routed_page = hokka_content_height_op(DOC_PAGE);
        snprintf(label, sizeof(label),
                 "content_height_op(page) from chrome selection is page's exact height "
                 "(got %f; want %f)",
                 routed_page, page_height);
        check(routed_page == page_height, label);
        float routed_chrome = hokka_content_height_op(DOC_CHROME);
        check(routed_chrome == chrome_height,
              "content_height_op(chrome) from chrome selection is chrome's exact height");
    }

    // 3. Mirror image from page selection.
    {
        (void)hokka_doc_select(DOC_PAGE);
        float routed_chrome = hokka_content_height_op(DOC_CHROME);
        check(routed_chrome == chrome_height,
              "content_height_op(chrome) from page selection is chrome's exact height");
        float routed_page = hokka_content_height_op(DOC_PAGE);
        check(routed_page == page_height,
              "content_height_op(page) from page selection is page's exact height");
        (void)hokka_doc_select(DOC_CHROME);
    }

    // 4. Unknown doc_id answers 0.0 and mutates nothing.
    {
        float zero = hokka_content_height_op(DOC_UNKNOWN);
        check(zero == 0.0f, "content_height_op with unknown doc_id is 0.0");
        check(hokka_content_height_op(DOC_PAGE) == page_height &&
              hokka_content_height_op(DOC_CHROME) == chrome_height &&
              hokka_doc_state_op(0, DOC_PAGE, 0, 0, 0) == page_nodes &&
              hokka_doc_state_op(0, DOC_CHROME, 0, 0, 0) == chrome_nodes,
              "unknown-doc content_height_op mutates neither height nor nodes");
    }

    // 5. Pinned: the batch-16 milli-px u64 op still truncates the named
    //    document's height (batch 22 widens nothing there).
    {
        uint64_t pm = hokka_doc_state_op(DOC_CONTENT_HEIGHT_MILLI, DOC_PAGE, 0, 0, 0);
        check(pm == (uint64_t)(page_height * 1000.0f),
              "op27 milli-px(page) still answers the truncated milli value (pinned)");
        uint64_t cm = hokka_doc_state_op(DOC_CONTENT_HEIGHT_MILLI, DOC_CHROME, 0, 0, 0);
        check(cm == (uint64_t)(chrome_height * 1000.0f),
              "op27 milli-px(chrome) still answers the truncated milli value (pinned)");
    }

    // 6. Legacy pin: refresh the page height by re-parsing under page
    //    selection, then under chrome selection the legacy read still
    //    names chrome exactly, while the routed read names the refreshed
    //    page height.
    {
        (void)hokka_doc_select(DOC_PAGE);
        check(legacy_load(kPageHtml) > 0, "page re-parses (setup)");
        float refreshed = hokka_content_height();
        (void)hokka_doc_select(DOC_CHROME);
        float legacy_under_chrome = hokka_content_height();
        check(legacy_under_chrome == chrome_height,
              "legacy content height under chrome selection still names chrome (pinned)");
        float routed = hokka_content_height_op(DOC_PAGE);
        snprintf(label, sizeof(label),
                 "content_height_op(page) names the refreshed page height from chrome "
                 "selection (got %f; want %f)",
                 routed, refreshed);
        check(routed == refreshed, label);
    }

    if (g_fail) {
        printf("RESULT FAIL\n");
        return 1;
    }
    printf("RESULT PASS\n");
    return 0;
}
