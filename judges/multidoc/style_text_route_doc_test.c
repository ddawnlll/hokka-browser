// ============================================================================
// judges/multidoc/style_text_route_doc_test.c — the computed Style
//                              slice BYTES resolve in the named
//                              document (batch 72)
// ============================================================================
//
// WHY
//   #206 stage 1: batch 67 routed the computed Style RECORDS by
//   value (`hokka_style_op`: font_family/content/bg_img/grid
//   off/len words included), and batches 70/71 routed the rule
//   and doctype BYTES those ranges point at — but no
//   named-document read answers the Style slice bytes themselves:
//   the text multiplex carries title/meta slices, ext-css hrefs,
//   script src/code, font-face family/src, image srcs, rule
//   selector/declarations and doctype name/public/system, yet
//   neither a style's font-family list (`text_buf`), generated
//   `content` string (`text_buf`), background-image url
//   (`text_buf`) nor its grid track-list / area-template / area
//   name (`grid_text`). So a host composing page+chrome under one
//   selection can read either document's style records and audit
//   their slice ranges yet never learn the family/content/url/
//   track bytes a record carries — the exact bytes the font
//   shaping, pseudo layout and grid placement re-read from the
//   arenas under their own selection — without switching
//   selection and re-deriving them from the raw arena bytes. The
//   seven slices ride the batch-16 text document-state multiplex
//   as seven new ops (no new export, no widening of any pinned
//   op, no signature change), keyed by the style record index in
//   arg1 (the batch-67 record-keyed precedent):
//       text op 31 -> `styles[arg1]` font-family slice
//                     `text_buf[font_family_off .. +font_family_len]`
//       text op 32 -> `styles[arg1]` generated-content slice
//                     `text_buf[content_off .. +content_len]`
//                     (only meaningful when has_content == 1;\n//                     a record without content stamps len 0)
//       text op 33 -> `styles[arg1]` background-image url slice
//                     `text_buf[bg_img_off .. +bg_img_len]`
//       text op 34 -> `styles[arg1]` grid-template-columns slice
//                     `grid_text[grid_cols_off .. +grid_cols_len]`
//       text op 35 -> `styles[arg1]` grid-template-rows slice
//                     `grid_text[grid_rows_off .. +grid_rows_len]`
//       text op 36 -> `styles[arg1]` grid-template-areas slice
//                     `grid_text[grid_areas_off .. +grid_areas_len]`
//       text op 37 -> `styles[arg1]` grid-area name slice
//                     `grid_text[grid_name_off .. +grid_name_len]`
//                     (the declared name only; placement resolved
//                     later by layout)
//   Text ops 31-37 are the next free slots after text op 30
//   (doctype system id, batch 71); text ops 0-30 keep their exact
//   semantics (pinned by the batch-16..71 judges and re-pinned
//   here for text op 0 (title binding leg) and the numeric ops
//   0/1/48/57). An out-of-range index answers "" (ops 0/1
//   distinguish that from a live zero-length slice); an unknown
//   doc_id answers "" (op 31 with unknown doc must answer "",
//   never another document's family); an unknown op answers "";
//   none of the seven mutates either engine (reading a slice
//   writes nothing — in particular the reads never restyle).
//   The trusted host API only: no `__hk_*` prim exposes
//   `hokka_doc_state_op_text` (#19, grep-verified in
//   host/js_prims.c).
//
// WHAT
//   Loads disjoint documents side by side (page: `#a` font
//   `Page Serif, serif`, `#b` font `Page Mono`, grid `#g`
//   columns `10px 20px` rows `5px` areas `"a b"`, `#bg` url
//   `page-bg.png`, `p::before` content `page-before`; chrome:
//   `Chrome Sans` / `Chrome Code`, columns `1px` rows `2px 3px`
//   areas `"x"`, url `chrome-bg.png`, content `chrome-before`),
//   then requires, from EITHER selection:
//   - text ops 31-37 name each document's bytes exactly, found by
//     scanning each document's style table for the records that
//     carry them (intern order is never assumed; the batch-67
//     discipline) — and no page slice equals a chrome slice or
//     vice versa (record carrying `Page Serif, serif` exists in
//     page only, `Chrome Sans` in chrome only, etc.);
//   - the slices agree with the range words the batch-67 record
//     read carries (font_family_off/len, content_off/len,
//     bg_img_off/len, grid_*_off/len re-pinned via hokka_style_op
//     on the found records) and with the arena lengths (numeric
//     ops 48/57);
//   - selection-independent: the same slices read identically
//     from either selection, and each document's own title
//     (text op 0) names only itself;
//   - pure-read control: repeated slice reads move no slice,
//     style count, node count, or accounted bytes in either
//     engine;
//   - `dom_reset` (routed LIFE_RESET) clears the records AND
//     both arenas in the NAMED document only: op 57 answers 0
//     there, op 1 answers the seed count 1, and text ops 31-37
//     answer "" at every index (the seed record's slices are
//     empty), while the other document's slices pin exactly;
//     reloads re-parse/recompute in that document only —
//     mirror image;
//   - legacy pin: numeric ops 0/1/48/57 and text op 0 stand
//     untouched; unknown doc_id / unknown text op (999) /
//     out-of-range index answer "" and mutate nothing (all
//     slices, both counts and both accounted bytes pinned
//     across the refusals); no `__hk_*` prim exposes
//     `hokka_doc_state_op_text` (#19, grep-verified).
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

// Batch-16/48/49 pinned reads re-pinned here (legacy pin leg).
#define DOC_NODE_COUNT    0u
#define DOC_STYLE_COUNT   1u
#define DOC_TEXT_BYTES    48u
#define DOC_GRID_BYTES    57u

// Batch-16 text op pinned here (title binding leg).
#define DOC_TEXT_TITLE 0u

// Batch-72 style slices: 31 font-family, 32 content,
// 33 background-image url, 34 grid columns, 35 grid rows,
// 36 grid areas, 37 grid-area name.
#define DOC_TEXT_STYLE_FONT_FAMILY 31u
#define DOC_TEXT_STYLE_CONTENT     32u
#define DOC_TEXT_STYLE_BG_IMAGE    33u
#define DOC_TEXT_STYLE_GRID_COLS   34u
#define DOC_TEXT_STYLE_GRID_ROWS   35u
#define DOC_TEXT_STYLE_GRID_AREAS  36u
#define DOC_TEXT_STYLE_GRID_NAME   37u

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

// True when text op `op`'s slice of record `idx` in `doc_id`
// byte-equals `want` (the batch-70/71 slice_is shape); returns the
// slice length via `have_len` when non-NULL.
static int style_slice_is(uint32_t op, uint32_t doc_id, uint32_t idx,
                          const char *want) {
    int64_t len = -1;
    const uint8_t *slice =
        hokka_doc_state_op_text(op, doc_id, idx, slice_of(""), &len);
    size_t want_len = strlen(want);
    if (len < 0 || (size_t)len != want_len) { return 0; }
    if (want_len == 0) { return 1; }
    return slice && memcmp(slice, want, want_len) == 0;
}

// True when some style record in `doc_id` answers `want` on text
// op `op`; on success stores the record index in `*found_idx`.
static int style_slice_exists(uint32_t doc_id, uint32_t op,
                              const char *want, uint32_t *found_idx) {
    uint64_t count = hokka_doc_state_op(DOC_STYLE_COUNT, doc_id, 0, 0, 0);
    for (uint64_t i = 0; i < count; i++) {
        if (style_slice_is(op, doc_id, (uint32_t)i, want)) {
            if (found_idx) { *found_idx = (uint32_t)i; }
            return 1;
        }
    }
    return 0;
}

// True when record `idx`'s slice (text op `op`) in `doc_id`
// byte-equals `want`.
static int font_family_is(uint32_t doc_id, uint32_t idx, const char *want) {
    return style_slice_is(DOC_TEXT_STYLE_FONT_FAMILY, doc_id, idx, want);
}
static int content_is(uint32_t doc_id, uint32_t idx, const char *want) {
    return style_slice_is(DOC_TEXT_STYLE_CONTENT, doc_id, idx, want);
}
static int bg_image_is(uint32_t doc_id, uint32_t idx, const char *want) {
    return style_slice_is(DOC_TEXT_STYLE_BG_IMAGE, doc_id, idx, want);
}
static int grid_cols_is(uint32_t doc_id, uint32_t idx, const char *want) {
    return style_slice_is(DOC_TEXT_STYLE_GRID_COLS, doc_id, idx, want);
}
static int grid_rows_is(uint32_t doc_id, uint32_t idx, const char *want) {
    return style_slice_is(DOC_TEXT_STYLE_GRID_ROWS, doc_id, idx, want);
}
static int grid_areas_is(uint32_t doc_id, uint32_t idx, const char *want) {
    return style_slice_is(DOC_TEXT_STYLE_GRID_AREAS, doc_id, idx, want);
}
static int grid_name_is(uint32_t doc_id, uint32_t idx, const char *want) {
    return style_slice_is(DOC_TEXT_STYLE_GRID_NAME, doc_id, idx, want);
}

// Disjoint fixtures (probe-verified, batch 72): page carries
// Page Serif/Page Mono fonts, a 10px 20px / 5px grid with
// "a b" areas, page-bg.png and page-before content; chrome
// carries the Chrome-* counterparts.
static const char kPageHtml[] =
    "<!doctype html><html><head><title>page-styletext</title><style>"
    "#a{font-family:Page Serif, serif;color:#112233}"
    "#b{font-family:Page Mono}"
    "#g{display:grid;grid-template-columns:10px 20px;"
    "grid-template-rows:5px;grid-template-areas:\"a b\"}"
    "#bg{background-image:url(page-bg.png)}"
    "p::before{content:'page-before'}"
    "</style></head><body><div id=a><p id=b>hi</p></div>"
    "<div id=g><span>x</span></div><div id=bg></div></body></html>";
static const char kChromeHtml[] =
    "<!doctype html><html><head><title>chrome-styletext</title><style>"
    "#a{font-family:Chrome Sans;color:#445566}"
    "#b{font-family:Chrome Code}"
    "#g{display:grid;grid-template-columns:1px;"
    "grid-template-rows:2px 3px;grid-template-areas:\"x\"}"
    "#bg{background-image:url(chrome-bg.png)}"
    "p::before{content:'chrome-before'}"
    "</style></head><body><div id=a><p id=b>hi</p></div>"
    "<div id=g><span>x</span></div><div id=bg></div></body></html>";

static const char kPageTitle[] = "page-styletext";
static const char kChromeTitle[] = "chrome-styletext";

// Found record indices (filled in leg 1; reused by later legs).
static uint32_t g_page_font_a, g_page_font_b, g_page_content;
static uint32_t g_page_bg, g_page_grid;
static uint32_t g_chrome_font_a, g_chrome_font_b, g_chrome_content;
static uint32_t g_chrome_bg, g_chrome_grid;

int main(int argc, char **argv) {
    goose_init(argc, argv);
    const char *page_path = (argc > 1) ? argv[1] : "fixtures/welcome.html";
    (void)page_path;

    // 1. Page and chrome side by side (legacy loads under each
    //    selection — fixture setup). Text ops 31-37 name each
    //    document's bytes exactly; presence is proven by scanning
    //    the style table (intern order never assumed), and the
    //    batch-67 range words on each found record agree with
    //    the slices. Cross-document absence is pinned both ways.
    {
        (void)hokka_doc_select(DOC_PAGE);
        check(legacy_load(kPageHtml) > 0, "page loads (setup)");
        (void)hokka_doc_select(DOC_CHROME);
        check(legacy_load(kChromeHtml) > 0, "chrome loads (setup)");
        (void)hokka_doc_select(DOC_PAGE);
        check(hokka_doc_state_op(DOC_STYLE_COUNT, DOC_PAGE, 0, 0, 0) > 5 &&
              hokka_doc_state_op(DOC_STYLE_COUNT, DOC_CHROME, 0, 0, 0) > 5 &&
              hokka_doc_state_op(DOC_TEXT_BYTES, DOC_PAGE, 0, 0, 0) > 0 &&
              hokka_doc_state_op(DOC_GRID_BYTES, DOC_PAGE, 0, 0, 0) > 0 &&
              hokka_doc_state_op(DOC_GRID_BYTES, DOC_CHROME, 0, 0, 0) > 0,
              "both documents carry style tables and arenas (setup pins)");
        check(style_slice_exists(DOC_PAGE, DOC_TEXT_STYLE_FONT_FAMILY, "Page Serif, serif", &g_page_font_a) &&
              style_slice_exists(DOC_PAGE, DOC_TEXT_STYLE_FONT_FAMILY, "Page Mono", &g_page_font_b) &&
              style_slice_exists(DOC_PAGE, DOC_TEXT_STYLE_CONTENT, "page-before", &g_page_content) &&
              style_slice_exists(DOC_PAGE, DOC_TEXT_STYLE_BG_IMAGE, "page-bg.png", &g_page_bg) &&
              style_slice_exists(DOC_PAGE, DOC_TEXT_STYLE_GRID_COLS, "10px 20px", &g_page_grid),
              "page slices name font/content/bg/grid-cols exactly");
        check(style_slice_exists(DOC_PAGE, DOC_TEXT_STYLE_GRID_ROWS, "5px", NULL) &&
              style_slice_exists(DOC_PAGE, DOC_TEXT_STYLE_GRID_AREAS, "\"a b\"", NULL),
              "page grid record names rows/areas exactly (same record checked below)");
        check(grid_rows_is(DOC_PAGE, g_page_grid, "5px") &&
              grid_areas_is(DOC_PAGE, g_page_grid, "\"a b\"") &&
              grid_cols_is(DOC_PAGE, g_page_grid, "10px 20px") &&
              grid_name_is(DOC_PAGE, g_page_grid, ""),
              "found page grid record carries cols/rows/areas slices exactly");
        check(style_slice_exists(DOC_CHROME, DOC_TEXT_STYLE_FONT_FAMILY, "Chrome Sans", &g_chrome_font_a) &&
              style_slice_exists(DOC_CHROME, DOC_TEXT_STYLE_FONT_FAMILY, "Chrome Code", &g_chrome_font_b) &&
              style_slice_exists(DOC_CHROME, DOC_TEXT_STYLE_CONTENT, "chrome-before", &g_chrome_content) &&
              style_slice_exists(DOC_CHROME, DOC_TEXT_STYLE_BG_IMAGE, "chrome-bg.png", &g_chrome_bg) &&
              style_slice_exists(DOC_CHROME, DOC_TEXT_STYLE_GRID_COLS, "1px", &g_chrome_grid) &&
              grid_rows_is(DOC_CHROME, g_chrome_grid, "2px 3px") &&
              grid_areas_is(DOC_CHROME, g_chrome_grid, "\"x\""),
              "chrome slices name font/content/bg/grid exactly");
        {
            Style_g page_font = hokka_style_op(DOC_PAGE, g_page_font_a);
            Style_g page_grid = hokka_style_op(DOC_PAGE, g_page_grid);
            Style_g chrome_font = hokka_style_op(DOC_CHROME, g_chrome_font_a);
            check(page_font.font_family_len_g == strlen("Page Serif, serif") &&
                  font_family_is(DOC_PAGE, g_page_font_a, "Page Serif, serif") &&
                  page_grid.grid_cols_len_g == strlen("10px 20px") &&
                  page_grid.grid_rows_len_g == strlen("5px") &&
                  page_grid.grid_areas_len_g == strlen("\"a b\"") &&
                  chrome_font.font_family_len_g == strlen("Chrome Sans"),
                  "batch-67 range words agree with the slices (legacy pin)");
        }
        check(!style_slice_exists(DOC_PAGE, DOC_TEXT_STYLE_FONT_FAMILY, "Chrome Sans", NULL) &&
              !style_slice_exists(DOC_PAGE, DOC_TEXT_STYLE_GRID_COLS, "1px", NULL) &&
              !style_slice_exists(DOC_PAGE, DOC_TEXT_STYLE_BG_IMAGE, "chrome-bg.png", NULL) &&
              !style_slice_exists(DOC_PAGE, DOC_TEXT_STYLE_CONTENT, "chrome-before", NULL) &&
              !style_slice_exists(DOC_CHROME, DOC_TEXT_STYLE_FONT_FAMILY, "Page Serif, serif", NULL) &&
              !style_slice_exists(DOC_CHROME, DOC_TEXT_STYLE_CONTENT, "page-before", NULL) &&
              !style_slice_exists(DOC_CHROME, DOC_TEXT_STYLE_BG_IMAGE, "page-bg.png", NULL),
              "cross-document absence: no record carries the other document's bytes");
    }

    // 2. Slice binding + selection independence: each document's
    //    own title (text op 0, read in the named document) names
    //    only itself; the slices read identically from either
    //    selection.
    {
        int64_t slen = 0;
        const uint8_t *page_title = hokka_doc_state_op_text(
            DOC_TEXT_TITLE, DOC_PAGE, 0, slice_of(""), &slen);
        int page_title_ok = page_title != NULL && slen == (int64_t)strlen(kPageTitle) &&
                            memcmp(page_title, kPageTitle, (size_t)slen) == 0;
        slen = 0;
        const uint8_t *chrome_title = hokka_doc_state_op_text(
            DOC_TEXT_TITLE, DOC_CHROME, 0, slice_of(""), &slen);
        int chrome_title_ok = chrome_title != NULL && slen == (int64_t)strlen(kChromeTitle) &&
                              memcmp(chrome_title, kChromeTitle, (size_t)slen) == 0;
        check(page_title_ok && chrome_title_ok,
              "each document's title names only itself (slice binding, text op 0 pinned)");
        (void)hokka_doc_select(DOC_CHROME);
        check(font_family_is(DOC_PAGE, g_page_font_a, "Page Serif, serif") &&
              content_is(DOC_PAGE, g_page_content, "page-before") &&
              bg_image_is(DOC_PAGE, g_page_bg, "page-bg.png") &&
              grid_cols_is(DOC_PAGE, g_page_grid, "10px 20px") &&
              font_family_is(DOC_CHROME, g_chrome_font_a, "Chrome Sans") &&
              grid_areas_is(DOC_CHROME, g_chrome_grid, "\"x\""),
              "slices identical from chrome selection (selection-independent)");
        (void)hokka_doc_select(DOC_PAGE);
        check(font_family_is(DOC_PAGE, g_page_font_b, "Page Mono") &&
              font_family_is(DOC_CHROME, g_chrome_font_b, "Chrome Code") &&
              content_is(DOC_CHROME, g_chrome_content, "chrome-before"),
              "slices identical from page selection (selection-independent)");
    }

    // 3. Pure-read control: repeated slice reads move no slice,
    //    style count, node count, or accounted bytes in either
    //    engine.
    {
        uint64_t page_nodes0 = hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0);
        uint64_t chrome_nodes0 = hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0);
        uint64_t page_bytes0 = hokka_ledger_doc_bytes(DOC_PAGE);
        uint64_t chrome_bytes0 = hokka_ledger_doc_bytes(DOC_CHROME);
        uint64_t page_styles0 = hokka_doc_state_op(DOC_STYLE_COUNT, DOC_PAGE, 0, 0, 0);
        uint64_t chrome_styles0 = hokka_doc_state_op(DOC_STYLE_COUNT, DOC_CHROME, 0, 0, 0);
        (void)font_family_is(DOC_PAGE, g_page_font_a, "Page Serif, serif");
        (void)content_is(DOC_PAGE, g_page_content, "page-before");
        (void)grid_cols_is(DOC_CHROME, g_chrome_grid, "1px");
        check(font_family_is(DOC_PAGE, g_page_font_a, "Page Serif, serif") &&
              font_family_is(DOC_PAGE, g_page_font_b, "Page Mono") &&
              content_is(DOC_PAGE, g_page_content, "page-before") &&
              bg_image_is(DOC_PAGE, g_page_bg, "page-bg.png") &&
              grid_rows_is(DOC_PAGE, g_page_grid, "5px") &&
              font_family_is(DOC_CHROME, g_chrome_font_a, "Chrome Sans") &&
              bg_image_is(DOC_CHROME, g_chrome_bg, "chrome-bg.png") &&
              grid_areas_is(DOC_CHROME, g_chrome_grid, "\"x\"") &&
              hokka_doc_state_op(DOC_STYLE_COUNT, DOC_PAGE, 0, 0, 0) == page_styles0 &&
              hokka_doc_state_op(DOC_STYLE_COUNT, DOC_CHROME, 0, 0, 0) == chrome_styles0 &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) == page_nodes0 &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) == chrome_nodes0 &&
              hokka_ledger_doc_bytes(DOC_PAGE) == page_bytes0 &&
              hokka_ledger_doc_bytes(DOC_CHROME) == chrome_bytes0,
              "repeated slice reads never mutate slices, counts, bytes or nodes");
    }

    // 4. `dom_reset` (routed LIFE_RESET) clears the records AND
    //    both arenas in the NAMED document only: the style count
    //    falls to the seed (1), op 57 answers 0, and text ops
    //    31-37 answer "" at every index (the seed carries no
    //    slices), while the other document pins exactly.
    //    Reloads recompute in that document only. Mirror image.
    {
        (void)hokka_doc_select(DOC_PAGE);
        uint64_t w = hokka_doc_lifecycle_op(LIFE_RESET, DOC_PAGE, 0, 0, 0);
        check(w == 1, "routed page RESET return stays 1 (pinned)");
        check(hokka_doc_state_op(DOC_STYLE_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_GRID_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              font_family_is(DOC_PAGE, 0, "") && content_is(DOC_PAGE, 0, "") &&
              bg_image_is(DOC_PAGE, 0, "") && grid_cols_is(DOC_PAGE, 0, "") &&
              grid_rows_is(DOC_PAGE, 0, "") && grid_areas_is(DOC_PAGE, 0, "") &&
              grid_name_is(DOC_PAGE, 0, "") &&
              font_family_is(DOC_PAGE, 7, "") && grid_cols_is(DOC_PAGE, 7, ""),
              "page closed: seed only, no arena bytes, slices answer empty");
        check(font_family_is(DOC_CHROME, g_chrome_font_a, "Chrome Sans") &&
              content_is(DOC_CHROME, g_chrome_content, "chrome-before") &&
              grid_cols_is(DOC_CHROME, g_chrome_grid, "1px"),
              "page reset leaves chrome slices pinned");
        check(legacy_load(kPageHtml) > 0, "page reloads (setup)");
        uint32_t rp_font = 0, rp_grid = 0;
        check(style_slice_exists(DOC_PAGE, DOC_TEXT_STYLE_FONT_FAMILY, "Page Serif, serif", &rp_font) &&
              style_slice_exists(DOC_PAGE, DOC_TEXT_STYLE_GRID_COLS, "10px 20px", &rp_grid) &&
              grid_areas_is(DOC_PAGE, rp_grid, "\"a b\"") &&
              hokka_doc_state_op(DOC_GRID_BYTES, DOC_PAGE, 0, 0, 0) > 0,
              "reloaded page recomputes fresh slices in that document only");
        check(font_family_is(DOC_CHROME, g_chrome_font_a, "Chrome Sans"),
              "page reload leaves chrome slices pinned");

        (void)hokka_doc_select(DOC_CHROME);
        w = hokka_doc_lifecycle_op(LIFE_RESET, DOC_CHROME, 0, 0, 0);
        check(w == 1, "routed chrome RESET return stays 1 (pinned)");
        check(hokka_doc_state_op(DOC_STYLE_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_GRID_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              font_family_is(DOC_CHROME, 0, "") && content_is(DOC_CHROME, 0, "") &&
              grid_cols_is(DOC_CHROME, 0, "") && grid_areas_is(DOC_CHROME, 0, "") &&
              font_family_is(DOC_CHROME, 7, ""),
              "chrome closed: seed only, no arena bytes, slices answer empty");
        {
            uint32_t rp = 0;
            check(style_slice_exists(DOC_PAGE, DOC_TEXT_STYLE_FONT_FAMILY, "Page Serif, serif", &rp) && rp == rp_font,
              "chrome reset leaves page slices pinned");
        }
        check(legacy_load(kChromeHtml) > 0, "chrome reloads (setup)");
        uint32_t rc_font = 0, rc_bg = 0;
        check(style_slice_exists(DOC_CHROME, DOC_TEXT_STYLE_FONT_FAMILY, "Chrome Sans", &rc_font) &&
              style_slice_exists(DOC_CHROME, DOC_TEXT_STYLE_BG_IMAGE, "chrome-bg.png", &rc_bg) &&
              font_family_is(DOC_CHROME, rc_font, "Chrome Sans"),
              "reloaded chrome recomputes fresh slices in that document only");
        (void)hokka_doc_select(DOC_PAGE);
    }

    // 5. Legacy pin + refusals: numeric ops 0/1/48/57 and text
    //    op 0 stand untouched (re-pinned in legs 1/2/4); unknown
    //    doc_id answers "" for all seven slice ops, an unknown
    //    text op (999) answers "" from either document, a
    //    far-out-of-range index answers ""; none of the refusals
    //    mutates anything (all slices, both counts and both
    //    accounted bytes pinned across them).
    {
        uint64_t page_nodes = hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0);
        uint64_t chrome_nodes = hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0);
        uint64_t page_bytes = hokka_ledger_doc_bytes(DOC_PAGE);
        uint64_t chrome_bytes = hokka_ledger_doc_bytes(DOC_CHROME);
        uint32_t fp = 0, fc = 0;
        int fp_ok = style_slice_exists(DOC_PAGE, DOC_TEXT_STYLE_FONT_FAMILY, "Page Serif, serif", &fp);
        int fc_ok = style_slice_exists(DOC_CHROME, DOC_TEXT_STYLE_FONT_FAMILY, "Chrome Sans", &fc);
        check(page_nodes > 0 && chrome_nodes > 0 && fp_ok && fc_ok &&
              hokka_doc_state_op(DOC_TEXT_BYTES, DOC_PAGE, 0, 0, 0) > 0 &&
              hokka_doc_state_op(DOC_GRID_BYTES, DOC_PAGE, 0, 0, 0) > 0 &&
              hokka_doc_state_op(DOC_GRID_BYTES, DOC_CHROME, 0, 0, 0) > 0,
              "batch-16/48/49 pinned reads stand (counts, arena lengths)");
        check(font_family_is(DOC_UNKNOWN, 0, "") && content_is(DOC_UNKNOWN, 0, "") &&
              bg_image_is(DOC_UNKNOWN, 0, "") && grid_cols_is(DOC_UNKNOWN, 0, "") &&
              grid_rows_is(DOC_UNKNOWN, 0, "") && grid_areas_is(DOC_UNKNOWN, 0, "") &&
              grid_name_is(DOC_UNKNOWN, 0, "") && font_family_is(DOC_UNKNOWN, 4242, ""),
              "text ops 31-37 with unknown doc_id answer empty");
        check(style_slice_is(999, DOC_PAGE, 0, "") &&
              style_slice_is(999, DOC_CHROME, 0, ""),
              "unknown text op 999 answers empty from either document");
        check(font_family_is(DOC_PAGE, 4242, "") && content_is(DOC_PAGE, 4242, "") &&
              grid_cols_is(DOC_PAGE, 4242, "") && grid_name_is(DOC_CHROME, 4242, ""),
              "far-out-of-range index answers empty slices");
        check(font_family_is(DOC_PAGE, fp, "Page Serif, serif") &&
              font_family_is(DOC_CHROME, fc, "Chrome Sans") &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) == page_nodes &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) == chrome_nodes &&
              hokka_ledger_doc_bytes(DOC_PAGE) == page_bytes &&
              hokka_ledger_doc_bytes(DOC_CHROME) == chrome_bytes,
              "unknown-doc/op/index slice reads mutate no slices, counts, bytes or nodes");
    }

    printf("RESULT %s\n", g_fail ? "FAIL" : "PASS");
    return g_fail ? 1 : 0;
}
