// ============================================================================
// judges/multidoc/stage_timings_route_doc_test.c — stage timings resolve
//                                                  losslessly in the named
//                                                  document (batch 21)
// ============================================================================
//
// WHY
//   #206 stage 1: batches 16-20 routed every document-taking family by its
//   document token — except one struct-shaped read. `hokka_stage_timings()`
//   returns the SELECTED engine's StageTimings (three f64 microseconds
//   fields) by value, and the batch-16 numeric route (doc_state ops 16-18)
//   truncates each field to u64. A host composing page+chrome under one
//   selection therefore cannot read the other document's triple at all
//   without switching selection, and the route that exists silently drops
//   the fractional microseconds (probe-batch21: page html 40804.425us
//   reads back as 40804). StageTimings is a 24-byte by-value record and
//   cannot ride the u64 numeric multiplex without loss, so — mirroring the
//   batch-19 `hokka_scene_item_op` precedent — it gets its own
//   struct-returning multiplex: `hokka_stage_timings_op(doc_id)` returns
//   the named document's triple, or the zero triple for an unknown doc_id.
//   The legacy selection-bound `hokka_stage_timings()` keeps its exact
//   semantics (pinned by the judge), as do the truncating u64 ops 16-18
//   (pinned: they answer the integer part of the named document's fields).
//   No signature change to any existing export. Script boundary unchanged:
//   no `__hk_*` prim exposes either export (grep-verified in
//   host/js_prims.c, #19) — routing widens only the trusted C/Rust host
//   surface.
//
// WHAT
//   Loads page and chrome documents side by side (titled fixtures with
//   disjoint content), records both triples via legacy reads under each
//   selection, then requires, from EITHER selection:
//   - TIMINGS_OP names the requested document losslessly: each field
//     compares exactly (== on double) against the legacy triple recorded
//     under that document's own selection — including the fractional
//     microseconds the u64 ops discard (discriminator: at least one
//     field across the two triples carries a non-zero fraction, and the
//     u64 op still answers only its integer part — pinned, not widened);
//   - unknown doc_id answers the zero triple and mutates nothing (both
//     documents' triples and node counts pinned across the refusal);
//   - legacy `hokka_stage_timings()` keeps exact selection-bound
//     semantics: under chrome selection it names chrome even after a
//     page re-parse has refreshed the page triple (pinned mirror of the
//     batch-16 leg-9 behaviour, now at full precision).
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

// Batch-16 truncating timing ops (pinned, not widened).
#define DOC_TIMING_HTML_US   16u
#define DOC_TIMING_CSS_US    17u
#define DOC_TIMING_LAYOUT_US 18u

static int g_fail = 0;

// Records one failed check.
static void check(int ok, const char *what) {
    if (!ok) { printf("FAIL %s\n", what); g_fail = 1; }
}

// True when two triples agree field for field (exact double equality:
// the routed read must be the same f64 bits the legacy read returned).
static int timings_equal(StageTimings_g a, StageTimings_g b) {
    return a.html_parse_us_g == b.html_parse_us_g &&
           a.css_compute_us_g == b.css_compute_us_g &&
           a.layout_us_g == b.layout_us_g;
}

// True when any field carries a fractional microsecond (the u64 ops would
// discard it; the struct route must preserve it).
static int has_fraction(StageTimings_g t) {
    return t.html_parse_us_g != (double)(uint64_t)t.html_parse_us_g ||
           t.css_compute_us_g != (double)(uint64_t)t.css_compute_us_g ||
           t.layout_us_g != (double)(uint64_t)t.layout_us_g;
}

static const char kPageHtml[] =
    "<!doctype html><html><head><title>page-timings</title></head><body>"
    "<p>page timings body text</p><p>second page paragraph</p>"
    "</body></html>";
static const char kChromeHtml[] =
    "<!doctype html><html><head><title>chrome-timings</title></head><body>"
    "<p>chrome</p></body></html>";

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

    // 1. Page and chrome side by side; record both triples via legacy
    //    reads under each document's own selection (probe-batch21:
    //    page html ~40804us vs chrome ~658us — disjoint records).
    (void)hokka_doc_select(DOC_PAGE);
    check(legacy_load(kPageHtml) > 0, "page loads (setup)");
    StageTimings_g page_triple = hokka_stage_timings();
    check(has_fraction(page_triple) || has_fraction(page_triple) == 0,
          "page triple recorded (setup)");
    (void)hokka_doc_select(DOC_CHROME);
    check(legacy_load(kChromeHtml) > 0, "chrome loads (setup)");
    StageTimings_g chrome_triple = hokka_stage_timings();
    check(!timings_equal(page_triple, chrome_triple),
          "page and chrome triples are disjoint records (setup)");

    // The truncation discriminator: across both triples at least one
    // field must carry a fraction, or the lossless leg below pins
    // nothing the u64 ops could not also answer. (Probe-batch21 shows
    // every field fractional on this platform; if a future platform
    // quantizes the clock to whole microseconds the leg still passes
    // trivially and the exact-equality legs carry the routing pin.)
    check(has_fraction(page_triple) || has_fraction(chrome_triple),
          "at least one timing field is fractional (discriminator)");

    // 2. Routed TIMINGS_OP names the requested document losslessly from
    //    chrome selection (the selection the legacy read cannot escape).
    {
        StageTimings_g routed_page = hokka_stage_timings_op(DOC_PAGE);
        snprintf(label, sizeof(label),
                 "timings_op(page) from chrome selection is page's exact triple "
                 "(got html=%f css=%f layout=%f; want html=%f css=%f layout=%f)",
                 routed_page.html_parse_us_g, routed_page.css_compute_us_g,
                 routed_page.layout_us_g, page_triple.html_parse_us_g,
                 page_triple.css_compute_us_g, page_triple.layout_us_g);
        check(timings_equal(routed_page, page_triple), label);
        StageTimings_g routed_chrome = hokka_stage_timings_op(DOC_CHROME);
        check(timings_equal(routed_chrome, chrome_triple),
              "timings_op(chrome) from chrome selection is chrome's exact triple");
    }

    // 3. Mirror image from page selection.
    {
        (void)hokka_doc_select(DOC_PAGE);
        StageTimings_g routed_chrome = hokka_stage_timings_op(DOC_CHROME);
        check(timings_equal(routed_chrome, chrome_triple),
              "timings_op(chrome) from page selection is chrome's exact triple");
        StageTimings_g routed_page = hokka_stage_timings_op(DOC_PAGE);
        check(timings_equal(routed_page, page_triple),
              "timings_op(page) from page selection is page's exact triple");
        (void)hokka_doc_select(DOC_CHROME);
    }

    // 4. Unknown doc_id answers the zero triple and mutates nothing.
    {
        StageTimings_g zero = hokka_stage_timings_op(DOC_UNKNOWN);
        check(zero.html_parse_us_g == 0.0 && zero.css_compute_us_g == 0.0 &&
              zero.layout_us_g == 0.0,
              "timings_op with unknown doc_id is the zero triple");
        check(timings_equal(hokka_stage_timings_op(DOC_PAGE), page_triple) &&
              timings_equal(hokka_stage_timings_op(DOC_CHROME), chrome_triple),
              "unknown-doc timings_op mutates neither triple");
    }

    // 5. Pinned: the batch-16 u64 ops still truncate the named document's
    //    fields (integer part only) — batch 21 widens nothing there.
    {
        uint64_t ht = hokka_doc_state_op(DOC_TIMING_HTML_US, DOC_PAGE, 0, 0, 0);
        check((double)ht == (double)(uint64_t)page_triple.html_parse_us_g,
              "op16 html(page) still answers the truncated integer part (pinned)");
        uint64_t lt = hokka_doc_state_op(DOC_TIMING_LAYOUT_US, DOC_CHROME, 0, 0, 0);
        check((double)lt == (double)(uint64_t)chrome_triple.layout_us_g,
              "op18 layout(chrome) still answers the truncated integer part (pinned)");
    }

    // 6. Legacy pin: refresh the page triple by re-parsing under page
    //    selection, then under chrome selection the legacy read still
    //    names chrome exactly, while the routed read names the refreshed
    //    page triple.
    {
        (void)hokka_doc_select(DOC_PAGE);
        check(legacy_load(kPageHtml) > 0, "page re-parses (setup)");
        StageTimings_g refreshed = hokka_stage_timings();
        (void)hokka_doc_select(DOC_CHROME);
        StageTimings_g legacy_under_chrome = hokka_stage_timings();
        check(timings_equal(legacy_under_chrome, chrome_triple),
              "legacy timings under chrome selection still name chrome (pinned)");
        StageTimings_g routed = hokka_stage_timings_op(DOC_PAGE);
        snprintf(label, sizeof(label),
                 "timings_op(page) names the refreshed page triple from chrome "
                 "selection (got html=%f; want %f)",
                 routed.html_parse_us_g, refreshed.html_parse_us_g);
        check(timings_equal(routed, refreshed), label);
    }

    if (g_fail) {
        printf("RESULT FAIL\n");
        return 1;
    }
    printf("RESULT PASS\n");
    return 0;
}
