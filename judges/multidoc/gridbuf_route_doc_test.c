// ============================================================================
// judges/multidoc/gridbuf_route_doc_test.c — the GRID-TEXT ARENA
//                            bytes resolve in the named
//                            document (batch 83)
// ============================================================================
//
// WHY
//   #206 stage 1: batch 49 routed the LENGTH of the grid
//   track-list/area-name arena (`eng.grid_text.len`, numeric
//   op 57), batch 67 the Style RECORD words (`grid_*_off/len`)
//   into it, and batch 72 the per-record grid SLICES (text ops
//   34-37) — but no named-document read answers the whole
//   `grid_text` arena itself. `store_grid_text` appends the
//   trimmed value bytes of every applied grid declaration
//   (columns, rows, areas, area name) during each cascade
//   (`css_compute_styles`, core/css.goose) with NO separator,
//   so the arena stands holding the exact concatenation of
//   every stored grid value in declaration order — the single
//   arena every routed grid slice indexes and grid placement
//   re-reads. A host composing page+chrome under one selection
//   can measure either document's arena (op 57), audit every
//   record's off/len and read each slice one at a time, yet
//   never learn the arena's bytes — declaration order and
//   tiling included — without switching selection and
//   re-deriving them slice by slice. The bytes ride the
//   batch-16 text document-state multiplex as one new op (no
//   new export, no widening of any pinned op, no signature
//   change), keyed by nothing (arg1 unused — the arena is a
//   whole-buffer slice, the text-op-0 whole-document
//   precedent):
//       text op 54 -> `grid_text[..]` of the document
//                     `doc_id` names
//   Text op 54 is the next free slot after text op 53
//   (css_buf arena, batch 82); text ops 0-53 keep their exact
//   semantics (pinned by the batch-16..82 judges and re-pinned
//   here for text op 0 (title binding leg), text ops 34-37
//   (grid slice legs) and the numeric ops 0/1/57). Unlike
//   `sem_text` (batch 80), no build gate stands in front of
//   `grid_text` in the sense of a lazy build — a freshly
//   loaded document has already cascaded during its load, so
//   it answers its standing arena (the length is op 57,
//   checked equal here) and the read never restyles; an
//   unknown doc_id answers ""; an unknown op answers "";
//   none of the answers mutates either engine (reading the
//   arena writes nothing — nothing is re-styled).
//
// WHAT
//   Loads disjoint grid fixtures side by side (page: #g
//   columns `10px 20px`, rows `5px`, areas `"a b"` — the
//   batch-72 fixture verbatim; chrome: columns `1px`, rows
//   `2px 3px`, areas `"x"`), then requires, from EITHER
//   selection:
//   - on a FRESH load (the load's own cascade already stored
//     the grid values) text op 54 answers each document's
//     standing arena bytes exactly (page 17 bytes, chrome 13
//     bytes; byte length == numeric op 57), and cross-document
//     absence holds by full-buffer equality + substring
//     checks (an arena is a whole-buffer family — no count op
//     indexes it, so there is no scan helper; absence is
//     pinned by full-buffer equality + length): the page
//     arena carries page track lists only, never chrome's,
//     and vice versa (probe-verified: page
//     `10px 20px5px"a b"`, chrome `1px2px 3px"x"`);
//   - selection-independent: the same arenas read identically
//     from either selection, and each document's own title
//     (text op 0) names only itself;
//   - slice binding: every routed grid slice re-pinned here
//     (columns via text op 34, rows via text op 35, areas via
//     text op 36, name via text op 37) occurs at exactly its
//     batch-67 record offset (`grid_*_off` via
//     `hokka_style_op`) in its own document's op-54 arena —
//     the slices and the arena they index agree, and the
//     three non-empty slices tile the page/chrome arenas
//     exactly in declaration order (probe-verified offsets
//     0/9/12 page, 0/3/10 chrome);
//   - recompute leg: a routed recompute (numeric op 29) in
//     the NAMED document re-stores its grid values, so its
//     arena restands exactly (same bytes, op 57 equal) while
//     the other document pins exactly — mirror image;
//   - pure-read control: repeated slice reads move no arena,
//     op-57 length, style/node counts, or accounted bytes in
//     either engine;
//   - reset pin: `dom_reset` (routed LIFE_RESET) CLEARS
//     `grid_text` outright (core/dom.goose), so a closed
//     document answers "" (op 57 at 0, style count at the
//     seed 1) while the other document pins exactly; a reload
//     restamps only that document. Mirror image;
//   - legacy pin: numeric ops 0/1/57 and text ops 0/34-37
//     stand untouched; unknown doc_id / unknown text op (999)
//     answer "" and mutate nothing (arenas, counts and both
//     accounted bytes pinned across the refusals); arg1 is
//     IGNORED (whole-arena slice — a far-out-of-range arg1
//     still answers the whole arena, never a record); no
//     `__hk_*` prim exposes `hokka_doc_state_op_text` (#19,
//     grep-verified in host/js_prims.c).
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

// Batch-16/48/49 pinned reads re-pinned here (legacy pin leg):
// 0 nodes, 1 styles, 57 grid_text bytes.
#define DOC_NODE_COUNT   0u
#define DOC_STYLE_COUNT  1u
#define DOC_GRID_BYTES   57u

// Batch-19 routed recompute (judged mutation): 29 recompute
// (arg1 = viewport width milli-px; 800000 matches the load).
#define DOC_RECOMPUTE      29u
#define RECOMPUTE_WIDTH_MILLI 800000u

// Batch-16 text op pinned here (title binding leg).
#define DOC_TEXT_TITLE 0u

// Batch-72 grid slices re-pinned here: 34 columns, 35 rows,
// 36 areas, 37 area name.
#define DOC_TEXT_GRID_COLS  34u
#define DOC_TEXT_GRID_ROWS  35u
#define DOC_TEXT_GRID_AREAS 36u
#define DOC_TEXT_GRID_NAME  37u

// Batch-83 grid_text whole arena: 54 grid_text.
#define DOC_TEXT_GRIDBUF 54u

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

// Legacy load of `html` into the selected document (fixture
// setup only).
static uint32_t legacy_load(const char *html) {
    hokka_doc_reset();
    return hokka_load_html(slice_of(html), 800.0f);
}

// True when text op `op`'s slice in `doc_id` (arg1 = 0)
// byte-equals `want`[0..`want_len`). With `want_len` == 0 the
// slice must be empty.
static int slice_equals(uint32_t op, uint32_t doc_id, uint32_t arg1,
                        const uint8_t *want, size_t want_len) {
    int64_t len = -1;
    const uint8_t *slice =
        hokka_doc_state_op_text(op, doc_id, arg1, slice_of(""), &len);
    if (len < 0 || (size_t)len != want_len) { return 0; }
    if (want_len == 0) { return 1; }
    return slice && memcmp(slice, want, want_len) == 0;
}

// Length of text op `op`'s slice in `doc_id` (arg1 as given),
// or -1 on refusal.
static int64_t slice_len(uint32_t op, uint32_t doc_id, uint32_t arg1) {
    int64_t len = -1;
    (void)hokka_doc_state_op_text(op, doc_id, arg1, slice_of(""), &len);
    return len;
}

// True when the batch-83 grid_text slice (text op 54) of
// `doc_id` with the given `arg1` byte-equals
// `want`[0..`want_len`?).
// (arg1 must be ignored — the arena is a whole-buffer slice).
// NOTE: the arena is NOT a record family — no count op indexes
// it — so there is no scan helper; absence is pinned by
// full-buffer equality + length.
static int gridbuf_is(uint32_t doc_id, uint32_t arg1,
                      const uint8_t *want, size_t want_len) {
    return slice_equals(DOC_TEXT_GRIDBUF, doc_id, arg1, want, want_len);
}

// True when text op `op` record `idx`'s slice in `doc_id`
// byte-equals `want` (the batch-72 grid_slice_is shape).
static int grid_slice_is(uint32_t op, uint32_t doc_id, uint32_t idx,
                         const char *want) {
    int64_t len = -1;
    const uint8_t *slice =
        hokka_doc_state_op_text(op, doc_id, idx, slice_of(""), &len);
    size_t want_len = strlen(want);
    if (len < 0 || (size_t)len != want_len) { return 0; }
    if (want_len == 0) { return 1; }
    return slice && memcmp(slice, want, want_len) == 0;
}

// True when some style record in `doc_id` answers `want` on
// grid-columns text op 34; on success stores the index.
static int grid_cols_exists(uint32_t doc_id, const char *want,
                            uint32_t *found_idx) {
    uint64_t count = hokka_doc_state_op(DOC_STYLE_COUNT, doc_id, 0, 0, 0);
    for (uint64_t i = 0; i < count; i++) {
        if (grid_slice_is(DOC_TEXT_GRID_COLS, doc_id, (uint32_t)i, want)) {
            if (found_idx) { *found_idx = (uint32_t)i; }
            return 1;
        }
    }
    return 0;
}

// True when the batch-83 slice of `doc_id` contains `needle`.
static int gridbuf_contains(uint32_t doc_id, const char *needle) {
    int64_t len = -1;
    const uint8_t *slice =
        hokka_doc_state_op_text(DOC_TEXT_GRIDBUF, doc_id, 0,
                                slice_of(""), &len);
    if (!slice || len <= 0) { return 0; }
    size_t hay_len = (size_t)len;
    size_t nl = strlen(needle);
    if (nl == 0 || hay_len < nl) { return 0; }
    for (size_t i = 0; i + nl <= hay_len; i++) {
        if (memcmp(slice + i, needle, nl) == 0) { return 1; }
    }
    return 0;
}

// Copies text op 54's slice of `doc_id` into `out` (cap-bounded);
// returns byte length, or (size_t)-1 on refusal/overflow.
static size_t gridbuf_copy(uint32_t doc_id, uint8_t *out, size_t cap) {
    int64_t len = -1;
    const uint8_t *slice =
        hokka_doc_state_op_text(DOC_TEXT_GRIDBUF, doc_id, 0,
                                slice_of(""), &len);
    if (!slice || len < 0 || (size_t)len > cap) { return (size_t)-1; }
    if (len > 0) { memcpy(out, slice, (size_t)len); }
    return (size_t)len;
}

// Disjoint fixtures (probe-verified, batch 72 verbatim): page
// grid columns `10px 20px` rows `5px` areas `"a b"`; chrome
// columns `1px` rows `2px 3px` areas `"x"`.
static const char kPageHtml[] =
    "<!doctype html><html><head><title>page-gridbuf</title><style>"
    "#a{font-family:Page Serif, serif;color:#112233}"
    "#b{font-family:Page Mono}"
    "#g{display:grid;grid-template-columns:10px 20px;"
    "grid-template-rows:5px;grid-template-areas:\"a b\"}"
    "#bg{background-image:url(page-bg.png)}"
    "p::before{content:'page-before'}"
    "</style></head><body><div id=a><p id=b>hi</p></div>"
    "<div id=g><span>x</span></div><div id=bg></div></body></html>";
static const char kChromeHtml[] =
    "<!doctype html><html><head><title>chrome-gridbuf</title><style>"
    "#a{font-family:Chrome Sans;color:#445566}"
    "#b{font-family:Chrome Code}"
    "#g{display:grid;grid-template-columns:1px;"
    "grid-template-rows:2px 3px;grid-template-areas:\"x\"}"
    "#bg{background-image:url(chrome-bg.png)}"
    "p::before{content:'chrome-before'}"
    "</style></head><body><div id=a><p id=b>hi</p></div>"
    "<div id=g><span>x</span></div><div id=bg></div></body></html>";

// Standing arenas after the load cascade (probe-verified:
// store_grid_text appends with no separator, in declaration
// order — columns, rows, areas; page 17 bytes, chrome 13).
static const char kPageGridArena[] = "10px 20px5px\"a b\"";
static const char kChromeGridArena[] = "1px2px 3px\"x\"";

static const char kPageTitle[] = "page-gridbuf";
static const char kChromeTitle[] = "chrome-gridbuf";

// Found grid record indices (filled in leg 1; reused later).
static uint32_t g_page_grid, g_chrome_grid;

int main(int argc, char **argv) {
    goose_init(argc, argv);
    const char *page_path = (argc > 1) ? argv[1] : "fixtures/welcome.html";
    (void)page_path;

    uint64_t page_len = 0, chrome_len = 0;
    static uint8_t page_arena[262144];
    static uint8_t chrome_arena[262144];
    size_t page_arena_len = 0, chrome_arena_len = 0;
    uint64_t page_nodes = 0, chrome_nodes = 0;

    // 1. Fresh-load standing arena: page and chrome side by
    //    side (legacy loads under each selection — fixture
    //    setup). Text op 54 answers each document's standing
    //    arena bytes exactly (byte length == numeric op 57) —
    //    the load's own cascade stored the grid values.
    //    Cross-document absence by full-buffer inequality +
    //    substrings. Grid records found by scanning (batch-72
    //    discipline: intern order never assumed).
    {
        (void)hokka_doc_select(DOC_PAGE);
        check(legacy_load(kPageHtml) > 0, "page loads (setup)");
        (void)hokka_doc_select(DOC_CHROME);
        check(legacy_load(kChromeHtml) > 0, "chrome loads (setup)");
        (void)hokka_doc_select(DOC_PAGE);
        page_nodes = hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0);
        chrome_nodes = hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0);
        check(page_nodes > 0 && chrome_nodes > 0 &&
              hokka_doc_state_op(DOC_STYLE_COUNT, DOC_PAGE, 0, 0, 0) > 5 &&
              hokka_doc_state_op(DOC_STYLE_COUNT, DOC_CHROME, 0, 0, 0) > 5,
              "both documents carry nodes and styles (setup pins)");
        page_len = hokka_doc_state_op(DOC_GRID_BYTES, DOC_PAGE, 0, 0, 0);
        chrome_len = hokka_doc_state_op(DOC_GRID_BYTES, DOC_CHROME, 0, 0, 0);
        check(page_len == 17 && chrome_len == 13,
              "freshly loaded arenas stand at 17/13 bytes (setup pins, op 57)");
        check(grid_cols_exists(DOC_PAGE, "10px 20px", &g_page_grid) &&
              grid_cols_exists(DOC_CHROME, "1px", &g_chrome_grid),
              "grid records found in each document (setup pins, text op 34)");
        page_arena_len = gridbuf_copy(DOC_PAGE, page_arena, sizeof(page_arena));
        chrome_arena_len = gridbuf_copy(DOC_CHROME, chrome_arena, sizeof(chrome_arena));
        check(page_arena_len != (size_t)-1 && chrome_arena_len != (size_t)-1 &&
              page_arena_len == (size_t)page_len &&
              chrome_arena_len == (size_t)chrome_len,
              "text op 54 byte lengths equal numeric op 57 (setup pins)");
        check(gridbuf_is(DOC_PAGE, 0, (const uint8_t *)kPageGridArena,
                         strlen(kPageGridArena)) &&
              gridbuf_is(DOC_CHROME, 0, (const uint8_t *)kChromeGridArena,
                        strlen(kChromeGridArena)),
              "text op 54 answers each document's grid_text bytes exactly");
        check(!gridbuf_is(DOC_PAGE, 0, (const uint8_t *)kChromeGridArena,
                         strlen(kChromeGridArena)) &&
              !gridbuf_is(DOC_CHROME, 0, (const uint8_t *)kPageGridArena,
                         strlen(kPageGridArena)) &&
              !gridbuf_is(DOC_PAGE, 0, NULL, 0) &&
              !gridbuf_is(DOC_CHROME, 0, NULL, 0),
              "cross-document absence: no arena equals the other document's arena, nor empty");
        check(gridbuf_contains(DOC_PAGE, "10px 20px") &&
              gridbuf_contains(DOC_PAGE, "5px") &&
              gridbuf_contains(DOC_PAGE, "\"a b\"") &&
              gridbuf_contains(DOC_CHROME, "1px") &&
              gridbuf_contains(DOC_CHROME, "2px 3px") &&
              gridbuf_contains(DOC_CHROME, "\"x\"") &&
              !gridbuf_contains(DOC_PAGE, "2px 3px") &&
              !gridbuf_contains(DOC_PAGE, "\"x\"") &&
              !gridbuf_contains(DOC_CHROME, "10px 20px") &&
              !gridbuf_contains(DOC_CHROME, "\"a b\""),
              "arenas carry own track lists only (probe-verified substrings)");
    }

    // 2. Slice binding + selection independence: each
    //    document's own title (text op 0) names only itself;
    //    every routed grid slice (ops 34-37) stands at exactly
    //    its batch-67 record offset in its own document's
    //    op-54 arena, and the three non-empty slices tile each
    //    arena exactly in declaration order; the arenas read
    //    identically from either selection.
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
        {
            Style_g pg = hokka_style_op(DOC_PAGE, g_page_grid);
            Style_g cg = hokka_style_op(DOC_CHROME, g_chrome_grid);
            check(pg.grid_cols_off_g == 0 && pg.grid_cols_len_g == 9 &&
                  pg.grid_rows_off_g == 9 && pg.grid_rows_len_g == 3 &&
                  pg.grid_areas_off_g == 12 && pg.grid_areas_len_g == 5 &&
                  pg.grid_name_len_g == 0 &&
                  cg.grid_cols_off_g == 0 && cg.grid_cols_len_g == 3 &&
                  cg.grid_rows_off_g == 3 && cg.grid_rows_len_g == 7 &&
                  cg.grid_areas_off_g == 10 && cg.grid_areas_len_g == 3 &&
                  cg.grid_name_len_g == 0,
                  "batch-67 grid range words pin probe-verified offsets (legacy pin)");
            check(grid_slice_is(DOC_TEXT_GRID_COLS, DOC_PAGE, g_page_grid, "10px 20px") &&
                  grid_slice_is(DOC_TEXT_GRID_ROWS, DOC_PAGE, g_page_grid, "5px") &&
                  grid_slice_is(DOC_TEXT_GRID_AREAS, DOC_PAGE, g_page_grid, "\"a b\"") &&
                  grid_slice_is(DOC_TEXT_GRID_NAME, DOC_PAGE, g_page_grid, "") &&
                  grid_slice_is(DOC_TEXT_GRID_COLS, DOC_CHROME, g_chrome_grid, "1px") &&
                  grid_slice_is(DOC_TEXT_GRID_ROWS, DOC_CHROME, g_chrome_grid, "2px 3px") &&
                  grid_slice_is(DOC_TEXT_GRID_AREAS, DOC_CHROME, g_chrome_grid, "\"x\"") &&
                  grid_slice_is(DOC_TEXT_GRID_NAME, DOC_CHROME, g_chrome_grid, ""),
                  "every grid slice names its record bytes exactly (ops 34-37 pinned)");
            // Slices stand at their record offsets inside the
            // op-54 arenas, and tile them exactly: cols+rows+
            // areas lengths sum to the arena length at
            // contiguous offsets 0/cols/cols+rows.
            int tiling = 1;
            if (page_arena_len != (size_t)(pg.grid_cols_len_g +
                                           pg.grid_rows_len_g +
                                           pg.grid_areas_len_g) ||
                chrome_arena_len != (size_t)(cg.grid_cols_len_g +
                                             cg.grid_rows_len_g +
                                             cg.grid_areas_len_g)) { tiling = 0; }
            if (pg.grid_cols_off_g != 0 || pg.grid_rows_off_g != pg.grid_cols_len_g ||
                pg.grid_areas_off_g != pg.grid_cols_len_g + pg.grid_rows_len_g ||
                cg.grid_cols_off_g != 0 || cg.grid_rows_off_g != cg.grid_cols_len_g ||
                cg.grid_areas_off_g != cg.grid_cols_len_g + cg.grid_rows_len_g) { tiling = 0; }
            if (memcmp(page_arena + pg.grid_cols_off_g, "10px 20px", 9) != 0 ||
                memcmp(page_arena + pg.grid_rows_off_g, "5px", 3) != 0 ||
                memcmp(page_arena + pg.grid_areas_off_g, "\"a b\"", 5) != 0 ||
                memcmp(chrome_arena + cg.grid_cols_off_g, "1px", 3) != 0 ||
                memcmp(chrome_arena + cg.grid_rows_off_g, "2px 3px", 7) != 0 ||
                memcmp(chrome_arena + cg.grid_areas_off_g, "\"x\"", 3) != 0) { tiling = 0; }
            check(tiling == 1,
                  "grid slices tile each arena exactly at their record offsets (declaration order)");
        }
        (void)hokka_doc_select(DOC_CHROME);
        check(gridbuf_is(DOC_PAGE, 0, page_arena, page_arena_len) &&
              gridbuf_is(DOC_CHROME, 0, chrome_arena, chrome_arena_len),
              "arenas identical from chrome selection (selection-independent)");
        (void)hokka_doc_select(DOC_PAGE);
        check(gridbuf_is(DOC_PAGE, 0, page_arena, page_arena_len) &&
              gridbuf_is(DOC_CHROME, 0, chrome_arena, chrome_arena_len),
              "arenas identical from page selection (selection-independent)");
    }

    // 3. Recompute leg: a routed recompute (numeric op 29) in
    //    the NAMED document re-stores its grid values (the
    //    cascade clears then re-appends grid_text), so its
    //    arena restands exactly (same bytes, op 57 equal)
    //    while the other document pins exactly. Mirror image.
    {
        (void)hokka_doc_select(DOC_PAGE);
        uint64_t w = hokka_doc_state_op(DOC_RECOMPUTE, DOC_PAGE,
                                        RECOMPUTE_WIDTH_MILLI, 0, 0);
        check(w > 0, "routed page recompute returns a scene count (pinned)");
        check(hokka_doc_state_op(DOC_GRID_BYTES, DOC_PAGE, 0, 0, 0) == 17 &&
              gridbuf_is(DOC_PAGE, 0, (const uint8_t *)kPageGridArena,
                         strlen(kPageGridArena)),
              "page recompute restands its arena exactly (17 bytes)");
        check(gridbuf_is(DOC_CHROME, 0, chrome_arena, chrome_arena_len) &&
              hokka_doc_state_op(DOC_GRID_BYTES, DOC_CHROME, 0, 0, 0) == chrome_len,
              "page recompute leaves chrome arena pinned");
        w = hokka_doc_state_op(DOC_RECOMPUTE, DOC_CHROME,
                               RECOMPUTE_WIDTH_MILLI, 0, 0);
        check(w > 0, "routed chrome recompute returns a scene count (pinned)");
        check(hokka_doc_state_op(DOC_GRID_BYTES, DOC_CHROME, 0, 0, 0) == 13 &&
              gridbuf_is(DOC_CHROME, 0, (const uint8_t *)kChromeGridArena,
                         strlen(kChromeGridArena)),
              "chrome recompute restands its arena exactly (13 bytes)");
        check(gridbuf_is(DOC_PAGE, 0, (const uint8_t *)kPageGridArena,
                         strlen(kPageGridArena)) &&
              hokka_doc_state_op(DOC_GRID_BYTES, DOC_PAGE, 0, 0, 0) == 17,
              "chrome recompute leaves page arena pinned");
    }

    // 4. Pure-read control: repeated slice reads move no
    //    arena, op-57 length, style/node counts, or accounted
    //    bytes in either engine.
    {
        uint64_t page_bytes0 = hokka_ledger_doc_bytes(DOC_PAGE);
        uint64_t chrome_bytes0 = hokka_ledger_doc_bytes(DOC_CHROME);
        uint64_t page_styles0 = hokka_doc_state_op(DOC_STYLE_COUNT, DOC_PAGE, 0, 0, 0);
        uint64_t chrome_styles0 = hokka_doc_state_op(DOC_STYLE_COUNT, DOC_CHROME, 0, 0, 0);
        (void)gridbuf_is(DOC_PAGE, 0, page_arena, page_arena_len);
        (void)gridbuf_contains(DOC_CHROME, "2px 3px");
        check(grid_slice_is(DOC_TEXT_GRID_COLS, DOC_PAGE, g_page_grid, "10px 20px") &&
              grid_slice_is(DOC_TEXT_GRID_AREAS, DOC_PAGE, g_page_grid, "\"a b\"") &&
              grid_slice_is(DOC_TEXT_GRID_COLS, DOC_CHROME, g_chrome_grid, "1px") &&
              grid_slice_is(DOC_TEXT_GRID_ROWS, DOC_CHROME, g_chrome_grid, "2px 3px") &&
              hokka_doc_state_op(DOC_GRID_BYTES, DOC_PAGE, 0, 0, 0) == 17 &&
              hokka_doc_state_op(DOC_GRID_BYTES, DOC_CHROME, 0, 0, 0) == 13 &&
              hokka_doc_state_op(DOC_STYLE_COUNT, DOC_PAGE, 0, 0, 0) == page_styles0 &&
              hokka_doc_state_op(DOC_STYLE_COUNT, DOC_CHROME, 0, 0, 0) == chrome_styles0 &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) == page_nodes &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) == chrome_nodes &&
              hokka_ledger_doc_bytes(DOC_PAGE) == page_bytes0 &&
              hokka_ledger_doc_bytes(DOC_CHROME) == chrome_bytes0,
              "repeated slice reads never mutate arenas, counts, bytes or nodes");
    }

    // 5. Reset pin: `dom_reset` (routed LIFE_RESET) CLEARS
    //    `grid_text` in the NAMED document only (core/dom.goose
    //    clears it outright): text op 54 answers "" there (op
    //    57 at 0, style count at the seed 1), the other
    //    document pins exactly; a reload restamps only that
    //    document. Mirror image.
    {
        (void)hokka_doc_select(DOC_PAGE);
        uint64_t w = hokka_doc_lifecycle_op(LIFE_RESET, DOC_PAGE, 0, 0, 0);
        check(w == 1, "routed page RESET return remains 1 (pinned)");
        check(hokka_doc_state_op(DOC_GRID_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_STYLE_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              gridbuf_is(DOC_PAGE, 0, NULL, 0) &&
              grid_slice_is(DOC_TEXT_GRID_COLS, DOC_PAGE, 0, "") &&
              grid_slice_is(DOC_TEXT_GRID_ROWS, DOC_PAGE, 0, ""),
              "page closed: grid_text CLEARED (op 57 at 0 — dom_reset clears the arena)");
        check(gridbuf_is(DOC_CHROME, 0, chrome_arena, chrome_arena_len),
              "page reset leaves chrome arena pinned");
        check(legacy_load(kPageHtml) > 0, "page reloads (setup)");
        check(hokka_doc_state_op(DOC_GRID_BYTES, DOC_PAGE, 0, 0, 0) == 17 &&
              gridbuf_is(DOC_PAGE, 0, (const uint8_t *)kPageGridArena,
                         strlen(kPageGridArena)) &&
              grid_cols_exists(DOC_PAGE, "10px 20px", &g_page_grid),
              "reloaded page arena restands exactly (fresh cascade)");
        check(gridbuf_is(DOC_CHROME, 0, chrome_arena, chrome_arena_len),
              "page reload leaves chrome arena pinned");

        (void)hokka_doc_select(DOC_CHROME);
        w = hokka_doc_lifecycle_op(LIFE_RESET, DOC_CHROME, 0, 0, 0);
        check(w == 1, "routed chrome RESET return remains 1 (pinned)");
        check(hokka_doc_state_op(DOC_GRID_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_STYLE_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              gridbuf_is(DOC_CHROME, 0, NULL, 0) &&
              grid_slice_is(DOC_TEXT_GRID_COLS, DOC_CHROME, 0, ""),
              "chrome closed: grid_text CLEARED (op 57 at 0 — dom_reset clears the arena)");
        check(gridbuf_is(DOC_PAGE, 0, (const uint8_t *)kPageGridArena,
                         strlen(kPageGridArena)),
              "chrome reset leaves page arena pinned");
        check(legacy_load(kChromeHtml) > 0, "chrome reloads (setup)");
        check(hokka_doc_state_op(DOC_GRID_BYTES, DOC_CHROME, 0, 0, 0) == 13 &&
              gridbuf_is(DOC_CHROME, 0, (const uint8_t *)kChromeGridArena,
                         strlen(kChromeGridArena)) &&
              grid_cols_exists(DOC_CHROME, "1px", &g_chrome_grid),
              "reloaded chrome arena restands exactly (fresh cascade)");
        check(gridbuf_is(DOC_PAGE, 0, (const uint8_t *)kPageGridArena,
                         strlen(kPageGridArena)),
              "chrome reload leaves page arena pinned");
        (void)hokka_doc_select(DOC_PAGE);
    }

    // 6. Legacy pin + refusals: numeric ops 0/1/57 and text
    //    ops 0/34-37 stand untouched (re-pinned in legs
    //    1/2/5); unknown doc_id answers "" for the slice op,
    //    an unknown text op (999) answers "" from either
    //    document, arg1 is IGNORED (whole-arena slice — a
    //    far-out-of-range arg1 still answers the whole arena,
    //    never a record); none of the refusals mutates
    //    anything (arenas, counts and both accounted bytes
    //    pinned across them).
    {
        uint64_t page_nodes2 = hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0);
        uint64_t chrome_nodes2 = hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0);
        uint64_t page_bytes = hokka_ledger_doc_bytes(DOC_PAGE);
        uint64_t chrome_bytes = hokka_ledger_doc_bytes(DOC_CHROME);
        check(page_nodes2 == page_nodes && chrome_nodes2 == chrome_nodes &&
              hokka_doc_state_op(DOC_GRID_BYTES, DOC_PAGE, 0, 0, 0) == 17 &&
              hokka_doc_state_op(DOC_GRID_BYTES, DOC_CHROME, 0, 0, 0) == 13,
              "batch-16/49 pinned reads stand (counts, grid_text lengths)");
        check(grid_slice_is(DOC_TEXT_GRID_COLS, DOC_PAGE, g_page_grid, "10px 20px") &&
              grid_slice_is(DOC_TEXT_GRID_ROWS, DOC_CHROME, g_chrome_grid, "2px 3px"),
              "batch-72 grid slices stand untouched (legacy pin)");
        check(gridbuf_is(DOC_UNKNOWN, 0, NULL, 0),
              "text op 54 with unknown doc_id answers empty");
        check(slice_equals(999, DOC_PAGE, 0, NULL, 0) &&
              slice_equals(999, DOC_CHROME, 0, NULL, 0) &&
              slice_len(999, DOC_PAGE, 0) == 0,
              "unknown text op 999 answers empty from either document");
        check(gridbuf_is(DOC_PAGE, 4242, (const uint8_t *)kPageGridArena,
                         strlen(kPageGridArena)) &&
              gridbuf_is(DOC_CHROME, 4242, (const uint8_t *)kChromeGridArena,
                         strlen(kChromeGridArena)),
              "arg1 ignored: far-out-of-range arg1 still answers the whole arena (never a record)");
        check(gridbuf_is(DOC_PAGE, 0, (const uint8_t *)kPageGridArena,
                         strlen(kPageGridArena)) &&
              gridbuf_is(DOC_CHROME, 0, (const uint8_t *)kChromeGridArena,
                         strlen(kChromeGridArena)) &&
              grid_slice_is(DOC_TEXT_GRID_COLS, DOC_PAGE, g_page_grid, "10px 20px") &&
              grid_slice_is(DOC_TEXT_GRID_COLS, DOC_CHROME, g_chrome_grid, "1px") &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) == page_nodes2 &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) == chrome_nodes2 &&
              hokka_doc_state_op(DOC_GRID_BYTES, DOC_PAGE, 0, 0, 0) == 17 &&
              hokka_doc_state_op(DOC_GRID_BYTES, DOC_CHROME, 0, 0, 0) == 13 &&
              hokka_ledger_doc_bytes(DOC_PAGE) == page_bytes &&
              hokka_ledger_doc_bytes(DOC_CHROME) == chrome_bytes,
              "unknown-doc/op and ignored-arg1 slice reads mutate no arenas, counts, bytes or nodes");
    }

    printf("RESULT %s\n", g_fail ? "FAIL" : "PASS");
    return g_fail ? 1 : 0;
}
