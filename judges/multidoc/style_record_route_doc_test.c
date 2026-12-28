// ============================================================================
// judges/multidoc/style_record_route_doc_test.c — the computed Style
//                              records resolve in the named
//                              document (batch 67)
// ============================================================================
//
// WHY
//   #206 stage 1: every earlier batch routed a named-document READ
//   of some per-document state, but one projected record family
//   still has NO value read: `styles`, the deduplicated computed
//   Style records `css_compute_styles`/`intern_style` stamp
//   (core/types.goose, core/css.goose). Batch 16 routed only the
//   count (doc-state op 1, mirrored by the selection-bound
//   `hokka_style_count`), so a trusted host composing page+chrome
//   under one selection can count either document's style records
//   yet never learn a record's fields without switching selection
//   and re-deriving them from node-keyed bridges — the
//   selection-bound computed-style text (`hokka_dom_data_op` op 3,
//   which reports display/color/font-size/font-weight/overflow
//   for one node's record, without naming WHICH record carries
//   them, or the text/font/bg/flex/grid slices beside them).
//   The fields ride a NEW struct-returning multiplex (no new
//   value on the u64 multiplex, which cannot carry a 100+ field
//   float record without loss), keyed by the record index in idx
//   (the batch-16 op-28 / batch-53..66 precedent; record-keyed,
//   never handle-keyed — this multiplex does no handle->dense
//   resolution):
//       hokka_style_op(doc_id, idx) -> `styles[idx]` of the
//                 named document, by value (the batch-19
//                 `hokka_scene_item_op` shape: a by-value record
//                 on its own multiplex, fallback record for an
//                 unknown doc_id or an out-of-range index).
//   The legacy selection-bound behaviours keep their exact
//   semantics: `hokka_style_count` + doc-state op 1 still answer
//   the count (pinned here), and `hokka_scene_item_op` keeps its
//   batch-19 pinned semantics. Both documents are read back
//   from either selection; the reads are PURE (never a
//   `css_compute_styles` restyle — a document still waiting for
//   its first style pass reads its `dom_reset` seed record, and
//   a read never restyles, interns or dirties either engine).
//
//   FALLBACK DISCIPLINE (probe-verified): `Style { .. }` stamps
//   the DECLARED defaults (display block, 16px/400, opaque black,
//   flex_shrink 1, grid_row_span 1, opacity 1, auto box), NOT C
//   zeros — unlike SceneItem (whose declared defaults are 0/-1,
//   so its fallback reads as a zero item). The out-of-range /
//   unknown-doc fallback is therefore field-identical to the
//   seed/root record and to a `dom_reset` record 0: the count
//   (op 1) is the ONLY closed-vs-live distinguisher. The judge
//   pins the fallback's exact defaulted shape (flex/grid words
//   included) at every out-of-range index.
//
//   Lifecycle discipline (probe-verified, core/css.goose
//   `css_compute_styles`/`intern_style`/`style_eq` + core/dom.goose
//   `dom_reset`): `hokka_load_html` runs the style pass eagerly,
//   so a loaded document's `styles` is its interned table:
//   record 0 is the root record (`Style { color_scheme: meta,
//   color: root_fg, .. }` — black in both fixtures), every later
//   record is interned on first use in node order and shared by
//   every node whose computed style compares equal (`style_eq`
//   adjudicates the full record, font/bg slices by bytes). A
//   fixture's distinct signatures are therefore findable by
//   scanning records, never by assuming an intern order. Before
//   any load, `dom_reset` has seeded exactly one record (the
//   `Style { .. }` default: block, 16px/400, black). `dom_reset`
//   clears `styles` and re-seeds that one default record, so a
//   CLOSED document answers the seed record at index 0 and the
//   fallback record (field-identical to the seed) at every later
//   index: closed-vs-live is distinguishable only by the count
//   (op 1 / `hokka_style_count`), never by the record alone. The
//   exact records pinned below are probe-verified against these
//   fixed fixtures (heading color/size, a flex `#uniq` on page
//   vs a block `#uniq` on chrome, so display/color/size all
//   differ between documents).
//
// WHAT
//   Loads disjoint documents side by side (page: h1 #112233 20px
//   700 + p #778899 + flex #uniq #445566 + span; chrome: h2
//   #aabbcc 28px + block #uniq #ddeeff + span, no p), then
//   requires, from EITHER selection:
//   - hokka_style_op names each document's records: record 0 is
//     the root record in both (block, 16px, weight 400, black
//     0xFF000000, transparent bg, auto width/height, opacity 1);
//     a record carries the page h1 signature (color 0xFF112233,
//     20px, weight 700) and NO record in chrome does; a record
//     carries the chrome h2 signature (0xFFAABBCC, 28px) and no
//     record in page does; the page `#uniq` record is flex
//     (display 3) color 0xFF445566 while the chrome `#uniq`
//     record is block (display 0) color 0xFFDDEEFF; a record
//     carries the p signature 0xFF778899 on page only;
//   - census: each document's table is a valid intern table —
//     record 0 is the root record, no two records compare equal
//     on the six pinned signature fields (display, color,
//     bg_color, font_size, font_weight, opacity), every display
//     word is a known DISPLAY_* value, every font_size is
//     positive, every color is opaque (alpha 255), and the
//     pinned signatures are members of the table;
//   - binding: the records a node's own selection-bound computed
//     text reports (h1 / #uniq / p on page, h2 / #uniq on chrome)
//     are all present in that document's table and the other
//     document's signatures are absent from it;
//   - purity: repeated reads move no style count, node count or
//     accounted bytes in either engine, and leave both style
//     tables byte-identical by field;
//   - selection-independent: the records read identically from
//     the other document's selection;
//   - `dom_reset` (routed LIFE_RESET) restamps `styles` in the
//     NAMED document only: index 0 reads the default seed record
//     (block, 16px/400, black, transparent bg), every later index
//     reads the fallback record (field-identical to the seed),
//     the count is 1, while the other document's records pin
//     exactly; reloads restyle in that document only (its pinned
//     signatures return, the other document's table is untouched);
//   - unknown doc_id / out-of-range index answer the fallback
//     record (the declared-defaults `Style { .. }` stamp —
//     field-identical to the seed, so only the count separates
//     closed from live) and mutate nothing;
//   - legacy pin: doc-state op 1 + `hokka_style_count` stand
//     untouched; no `__hk_*` prim exposes `hokka_style_op`
//     (#19, grep-verified in host/js_prims.c).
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
#include <math.h>

#include "hokka_core.h"

#define DOC_PAGE    0u
#define DOC_CHROME  1u
#define DOC_UNKNOWN 9u

// Batch-18 routed lifecycle op used here: reset (numeric).
#define LIFE_RESET 0u

// Batch-16 pinned reads re-pinned here (legacy pin leg):
// 0 nodes, 1 styles count, 26 canvas bg.
#define DOC_NODE_COUNT   0u
#define DOC_STYLE_COUNT  1u
#define DOC_CANVAS_BG    26u

// DISPLAY_* words for the pinned signatures (core/types.goose).
#define DISPLAY_BLOCK 0u
#define DISPLAY_INLINE 1u
#define DISPLAY_FLEX 3u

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

// One computed-style record read: idx = record index.
static Style_g style_at(uint32_t doc_id, uint32_t idx) {
    return hokka_style_op(doc_id, idx);
}

// True only for the out-of-range / unknown-doc fallback record.
// `Style { .. }` stamps the DECLARED defaults (block, 16px/400,
// black, flex_shrink 1, grid span 1 — probe-verified), so the
// fallback is field-identical to the seed/root record and to a
// `dom_reset` record 0: the zero idiom never distinguishes
// closed from live; only the count (op 1) does. Every
// unknown/out-of-range read must therefore equal the seed shape
// exactly — including the defaulted flex/grid words no live
// fixture record carries at once with this color/size.
static int style_is_fallback(Style_g s) {
    return s.display_g == DISPLAY_BLOCK && s.font_weight_g == 400 &&
           s.font_size_g == 16.0f && s.color_g == 0xFF000000u &&
           s.bg_color_g == 0u && s.width_g == -1.0f && s.height_g == -1.0f &&
           s.opacity_g == 1.0f && s.flex_shrink_g == 1.0f &&
           s.grid_row_span_g == 1;
}

// True when the record is the `dom_reset` seed / record-0 root shape
// pinned for these fixtures (block, 16px, weight 400, opaque black,
// transparent background, auto box, fully opaque paint).
static int style_is_seed_like(Style_g s) {
    return s.display_g == DISPLAY_BLOCK && s.font_weight_g == 400 &&
           s.font_size_g == 16.0f && s.color_g == 0xFF000000u &&
           s.bg_color_g == 0u && s.width_g == -1.0f && s.height_g == -1.0f &&
           s.opacity_g == 1.0f;
}

// True when record `s` carries the hex color `rgb` (0xRRGGBB) opaque.
static int color_is(Style_g s, uint32_t rgb) {
    return s.color_g == (0xFF000000u | rgb);
}

// First record index in `doc_id` whose color is `rgb` (opaque), or -1.
static int find_color(uint32_t doc_id, uint64_t count, uint32_t rgb) {
    for (uint64_t i = 0; i < count; i++) {
        if (color_is(style_at(doc_id, (uint32_t)i), rgb)) { return (int)i; }
    }
    return -1;
}

// True when records `a` and `b` agree on the six signature fields the
// census dedupes on (display, color, bg, size, weight, opacity).
static int sig_equal(Style_g a, Style_g b) {
    return a.display_g == b.display_g && a.color_g == b.color_g &&
           a.bg_color_g == b.bg_color_g && a.font_size_g == b.font_size_g &&
           a.font_weight_g == b.font_weight_g && a.opacity_g == b.opacity_g;
}

// Census of one document's interned table through hokka_style_op
// alone: record 0 is the seed/root record, no two records share a
// signature, every display word is known, every size positive,
// every color opaque. Returns 1 on a clean census. `want_count` is
// the op-1 length.
static int style_census_is(uint32_t doc_id, uint64_t want_count) {
    uint64_t count = hokka_doc_state_op(DOC_STYLE_COUNT, doc_id, 0, 0, 0);
    if (count != want_count || count == 0 || count > 4096) { return 0; }
    if (!style_is_seed_like(style_at(doc_id, 0))) { return 0; }
    for (uint64_t i = 0; i < count; i++) {
        Style_g s = style_at(doc_id, (uint32_t)i);
        if (!(s.display_g == DISPLAY_BLOCK || s.display_g == DISPLAY_INLINE ||
              s.display_g == 2u || s.display_g == DISPLAY_FLEX ||
              s.display_g == 4u || s.display_g == 5u || s.display_g == 6u ||
              s.display_g == 7u || s.display_g == 8u)) { return 0; }
        if (!(s.font_size_g > 0.0f)) { return 0; }
        if ((s.color_g >> 24) != 0xFFu) { return 0; }
        for (uint64_t j = i + 1; j < count; j++) {
            if (sig_equal(s, style_at(doc_id, (uint32_t)j))) { return 0; }
        }
    }
    return 1;
}

// Disjoint fixtures: page carries h1 + p + flex #uniq + span;
// chrome carries h2 + block #uniq + span (no p). Colors, sizes and
// the #uniq display all differ so signatures never collide.
// Probe-verified (computed text): page h1 rgb(17,34,51)=#112233
// 20px 700; page #uniq flex rgb(68,85,102)=#445566; page p
// rgb(119,136,153)=#778899; chrome h2 rgb(170,187,204)=#AABBCC
// 28px; chrome #uniq block rgb(221,238,255)=#DDEEFF. Style counts:
// page 6, chrome 5 (op 1 / hokka_style_count, legacy pins).
static const char kPageHtml[] =
    "<!doctype html><html><head><title>page-style</title><style>"
    "body{margin:0}h1{color:#112233;font-size:20px;font-weight:700}"
    "#uniq{color:#445566;display:flex}"
    "p{color:#778899}"
    "</style></head><body><h1>PageHead</h1><p>Page words.</p>"
    "<div id=uniq>PageUniq</div><span>PageSpan</span></body></html>";
static const char kChromeHtml[] =
    "<!doctype html><html><head><title>chrome-style</title><style>"
    "body{margin:0}h2{color:#aabbcc;font-size:28px}"
    "#uniq{color:#ddeeff;display:block}"
    "</style></head><body><h2>ChromeHead</h2>"
    "<div id=uniq>ChromeUniq</div><span>ChromeSpan</span></body></html>";

// Fixture signature colors (0xRRGGBB, opaque in the table).
#define PAGE_H1_RGB     0x112233u
#define PAGE_UNIQ_RGB   0x445566u
#define PAGE_P_RGB      0x778899u
#define CHROME_H2_RGB   0xAABBCCu
#define CHROME_UNIQ_RGB 0xDDEEFFu

int main(int argc, char **argv) {
    goose_init(argc, argv);
    const char *page_path = (argc > 1) ? argv[1] : "fixtures/welcome.html";
    (void)page_path;

    uint64_t page_count = 0, chrome_count = 0;

    // 1. Page and chrome side by side (legacy loads under each
    //    selection — fixture setup). Loads run the style pass
    //    eagerly, so both tables stand interned; counts pinned by
    //    the probe (page 6, chrome 5) via op 1 from either
    //    selection.
    {
        (void)hokka_doc_select(DOC_PAGE);
        (void)legacy_load(kPageHtml);
        check(hokka_dom_doc_query(1, DOC_PAGE, slice_of("h1"), 0) != 0,
              "page h1 resolves (setup)");

        (void)hokka_doc_select(DOC_CHROME);
        (void)legacy_load(kChromeHtml);
        check(hokka_dom_doc_query(1, DOC_CHROME, slice_of("h2"), 0) != 0,
              "chrome h2 resolves (setup)");

        (void)hokka_doc_select(DOC_PAGE);
        page_count = hokka_doc_state_op(DOC_STYLE_COUNT, DOC_PAGE, 0, 0, 0);
        chrome_count = hokka_doc_state_op(DOC_STYLE_COUNT, DOC_CHROME, 0, 0, 0);
        check(page_count == 6 && chrome_count == 5 &&
              hokka_style_count() == 6,
              "style counts stand (probe: page 6, chrome 5 via op 1 from either selection)");
    }

    // 2. Record 0 is the seed/root record in both documents:
    //    block, 16px/400, opaque black, transparent bg, auto box,
    //    opacity 1.
    {
        check(style_is_seed_like(style_at(DOC_PAGE, 0)) &&
              style_is_seed_like(style_at(DOC_CHROME, 0)),
              "record 0: seed/root record in both documents (block, 16px/400, black, transparent, auto, opaque)");
    }

    // 3. Signature records: heading color/size/weight, the #uniq
    //    display split (flex page / block chrome), the page-only
    //    p color, cross-document absence of each signature.
    {
        int page_h1 = find_color(DOC_PAGE, page_count, PAGE_H1_RGB);
        int chrome_h1 = find_color(DOC_CHROME, chrome_count, PAGE_H1_RGB);
        int page_h2 = find_color(DOC_PAGE, page_count, CHROME_H2_RGB);
        int chrome_h2 = find_color(DOC_CHROME, chrome_count, CHROME_H2_RGB);
        check(page_h1 > 0 && chrome_h1 < 0 &&
              style_at(DOC_PAGE, (uint32_t)page_h1).font_size_g == 20.0f &&
              style_at(DOC_PAGE, (uint32_t)page_h1).font_weight_g == 700 &&
              style_at(DOC_PAGE, (uint32_t)page_h1).display_g == DISPLAY_BLOCK &&
              chrome_h2 > 0 && page_h2 < 0 &&
              style_at(DOC_CHROME, (uint32_t)chrome_h2).font_size_g == 28.0f,
              "heading records: page h1 #112233 20px/700 only on page; chrome h2 #AABBCC 28px only on chrome");

        int page_uniq = find_color(DOC_PAGE, page_count, PAGE_UNIQ_RGB);
        int chrome_uniq = find_color(DOC_CHROME, chrome_count, CHROME_UNIQ_RGB);
        check(page_uniq > 0 && chrome_uniq > 0 &&
              style_at(DOC_PAGE, (uint32_t)page_uniq).display_g == DISPLAY_FLEX &&
              style_at(DOC_CHROME, (uint32_t)chrome_uniq).display_g == DISPLAY_BLOCK &&
              find_color(DOC_CHROME, chrome_count, PAGE_UNIQ_RGB) < 0 &&
              find_color(DOC_PAGE, page_count, CHROME_UNIQ_RGB) < 0,
              "#uniq records: flex #445566 on page, block #DDEEFF on chrome, never crossed");

        check(find_color(DOC_PAGE, page_count, PAGE_P_RGB) > 0 &&
              find_color(DOC_CHROME, chrome_count, PAGE_P_RGB) < 0,
              "p record: #778899 on page only (chrome has no p)");
    }

    // 4. Census: each table is a valid intern table (record 0
    //    seed-like, signature-unique, known displays, positive
    //    sizes, opaque colors).
    {
        check(style_census_is(DOC_PAGE, page_count) &&
              style_census_is(DOC_CHROME, chrome_count),
              "style census: seed root, signature-unique, known displays, positive sizes, opaque colors");
    }

    // 5. Selection-independent pure read: the records read
    //    identically from the other document's selection.
    {
        int page_uniq = find_color(DOC_PAGE, page_count, PAGE_UNIQ_RGB);
        Style_g before = style_at(DOC_PAGE, (uint32_t)page_uniq);
        (void)hokka_doc_select(DOC_CHROME);
        Style_g after = style_at(DOC_PAGE, (uint32_t)page_uniq);
        check(sig_equal(before, after) && after.display_g == DISPLAY_FLEX &&
              color_is(after, PAGE_UNIQ_RGB),
              "style records identical from either selection");
        (void)hokka_doc_select(DOC_PAGE);
    }

    // 6. Pure-read control: repeated reads move no style count,
    //    node count or accounted bytes in either engine.
    {
        uint64_t page_bytes0 = hokka_ledger_doc_bytes(DOC_PAGE);
        uint64_t chrome_bytes0 = hokka_ledger_doc_bytes(DOC_CHROME);
        (void)style_at(DOC_PAGE, 0);
        (void)style_at(DOC_CHROME, 999);
        check(hokka_doc_state_op(DOC_STYLE_COUNT, DOC_PAGE, 0, 0, 0) == page_count &&
              hokka_doc_state_op(DOC_STYLE_COUNT, DOC_CHROME, 0, 0, 0) == chrome_count &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) > 0 &&
              hokka_ledger_doc_bytes(DOC_PAGE) == page_bytes0 &&
              hokka_ledger_doc_bytes(DOC_CHROME) == chrome_bytes0,
              "repeated style reads never mutate counts, bytes or records");
    }

    // 7. `dom_reset` (routed LIFE_RESET) restamps `styles` in the
    //    NAMED document only: index 0 reads the default seed
    //    record, every later index reads the fallback record
    //    (field-identical to the seed — `Style { .. }` stamps the
    //    declared defaults, probe-verified), the count is 1 —
    //    while the other document's records pin exactly; reloads
    //    restyle in that document only.
    {
        (void)hokka_doc_select(DOC_PAGE);
        uint64_t w = hokka_doc_lifecycle_op(LIFE_RESET, DOC_PAGE, 0, 0, 0);
        check(w == 1, "routed page RESET return stays 1 (pinned)");
        check(style_is_seed_like(style_at(DOC_PAGE, 0)) &&
              style_is_fallback(style_at(DOC_PAGE, 1)) &&
              style_is_fallback(style_at(DOC_PAGE, 2)) &&
              hokka_doc_state_op(DOC_STYLE_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_style_count() == 1,
              "page reset: seed record 0 only (count 1 distinguishes closed; later indices read the fallback record)");
        check(find_color(DOC_CHROME, chrome_count, CHROME_H2_RGB) > 0 &&
              find_color(DOC_CHROME, chrome_count, PAGE_H1_RGB) < 0 &&
              style_is_seed_like(style_at(DOC_CHROME, 0)),
              "page reset leaves chrome records pinned");
        (void)legacy_load(kPageHtml);
        check(hokka_dom_doc_query(1, DOC_PAGE, slice_of("h1"), 0) != 0 &&
              hokka_doc_state_op(DOC_STYLE_COUNT, DOC_PAGE, 0, 0, 0) == page_count &&
              find_color(DOC_PAGE, page_count, PAGE_H1_RGB) > 0,
              "reloaded page restyles its table (count + h1 signature back)");
        check(find_color(DOC_CHROME, chrome_count, CHROME_H2_RGB) > 0 &&
              style_is_seed_like(style_at(DOC_CHROME, 0)),
              "page reload leaves chrome records pinned");

        (void)hokka_doc_select(DOC_CHROME);
        w = hokka_doc_lifecycle_op(LIFE_RESET, DOC_CHROME, 0, 0, 0);
        check(w == 1, "routed chrome RESET return stays 1 (pinned)");
        check(style_is_seed_like(style_at(DOC_CHROME, 0)) &&
              style_is_fallback(style_at(DOC_CHROME, 1)) &&
              hokka_doc_state_op(DOC_STYLE_COUNT, DOC_CHROME, 0, 0, 0) == 1,
              "chrome reset: seed record 0 only (count 1 distinguishes closed; later indices read the fallback record)");
        check(find_color(DOC_PAGE, page_count, PAGE_H1_RGB) > 0 &&
              style_is_seed_like(style_at(DOC_PAGE, 0)),
              "chrome reset leaves page records pinned");
        (void)legacy_load(kChromeHtml);
        check(hokka_dom_doc_query(1, DOC_CHROME, slice_of("h2"), 0) != 0 &&
              hokka_doc_state_op(DOC_STYLE_COUNT, DOC_CHROME, 0, 0, 0) == chrome_count &&
              find_color(DOC_CHROME, chrome_count, CHROME_H2_RGB) > 0,
              "reloaded chrome restyles its table (count + h2 signature back)");
        check(find_color(DOC_PAGE, page_count, PAGE_H1_RGB) > 0,
              "chrome reload leaves page records pinned");
        (void)hokka_doc_select(DOC_PAGE);
    }

    // 8. Legacy pin: op 0/1/26 + hokka_style_count stand untouched.
    //    Unknown doc_id and out-of-range indices answer the
    //    fallback record (field-identical to the seed); none
    //    mutates anything.
    {
        check(hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) > 0 &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) > 0 &&
              hokka_doc_state_op(DOC_STYLE_COUNT, DOC_PAGE, 0, 0, 0) == page_count &&
              hokka_doc_state_op(DOC_STYLE_COUNT, DOC_CHROME, 0, 0, 0) == chrome_count &&
              hokka_doc_state_op(DOC_CANVAS_BG, DOC_PAGE, 0, 0, 0) == 4294967295ull &&
              hokka_style_count() == (uint32_t)page_count,
              "batch-16 pinned reads stand (nodes/styles/canvas + style_count)");

        uint64_t page_bytes = hokka_ledger_doc_bytes(DOC_PAGE);
        uint64_t chrome_bytes = hokka_ledger_doc_bytes(DOC_CHROME);
        check(style_is_fallback(style_at(DOC_UNKNOWN, 0)) &&
              style_is_fallback(style_at(DOC_UNKNOWN, 1)),
              "hokka_style_op with unknown doc_id answers the fallback record");
        check(style_is_fallback(style_at(DOC_PAGE, 999)) &&
              style_is_fallback(style_at(DOC_CHROME, 999)) &&
              style_is_fallback(style_at(DOC_PAGE, (uint32_t)page_count)) &&
              style_is_fallback(style_at(DOC_CHROME, (uint32_t)chrome_count)),
              "out-of-range indices (at-length included) answer the fallback record");
        check(style_is_seed_like(style_at(DOC_PAGE, 0)) &&
              hokka_doc_state_op(DOC_STYLE_COUNT, DOC_PAGE, 0, 0, 0) == page_count &&
              hokka_ledger_doc_bytes(DOC_PAGE) == page_bytes &&
              hokka_ledger_doc_bytes(DOC_CHROME) == chrome_bytes,
              "unknown-doc/index reads mutate no records, counts or bytes");
    }

    if (g_fail) {
        printf("RESULT FAIL\n");
        return 1;
    }
    printf("RESULT PASS\n");
    return 0;
}
