// ============================================================================
// judges/multidoc/atombuf_route_doc_test.c — the ATOM-BYTES ARENA
//                            bytes resolve in the named
//                            document (batch 84)
// ============================================================================
//
// WHY
//   #206 stage 1: batch 49 routed the LENGTH of the interned-name
//   byte arena (`eng.atom_bytes.len`, numeric op 63), batch 58 the
//   `atom_spans` RECORD words (`start`/`len`, ops 157/158) into
//   it, batch 65 the `atom_buckets` slot words, and batch 74 the
//   per-span atom SLICES (text op 43) — but no named-document
//   read answers the whole `atom_bytes` arena itself.
//   `intern_atom` appends each newly interned name's bytes to the
//   arena with NO separator (core/html_dom.goose), in intern
//   order — the 52 well-known seeds first (`seed_well_known_atoms`
//   at every parse's `init_document`), then custom names in
//   encounter order — so the arena stands holding the exact
//   concatenation of every interned name in that document, the
//   single arena `atom_slice`/`lookup_atom` re-read under
//   selection and every routed atom slice (op 43) indexes. A
//   host composing page+chrome under one selection can measure
//   either document's arena (op 63), audit every span's
//   start/len and read each atom one at a time, yet never learn
//   the arena's bytes — intern order and tiling included —
//   without switching selection and re-deriving them span by
//   span. The bytes ride the batch-16 text document-state
//   multiplex as one new op (no new export, no widening of any
//   pinned op, no signature change), keyed by nothing (arg1
//   unused — the arena is a whole-buffer slice, the text-op-0
//   whole-document precedent):
//       text op 55 -> `atom_bytes[..]` of the document
//                     `doc_id` names
//   Text op 55 is the next free slot after text op 54
//   (grid_text arena, batch 83); text ops 0-54 keep their exact
//   semantics (pinned by the batch-16..83 judges and re-pinned
//   here for text op 0 (title binding leg), text op 43 (atom
//   slice leg) and the numeric ops 0/56/63/67). Unlike
//   `sem_text` (batch 80), no build gate stands in front of
//   `atom_bytes` — a freshly loaded document has already seeded
//   and interned during its parse, so it answers its standing
//   arena (the length is op 63, checked equal here) and the
//   read never interns; an unknown doc_id answers ""; an
//   unknown op answers ""; none of the answers mutates either
//   engine (reading the arena writes nothing — nothing is
//   interned or probed).
//
// WHAT
//   Loads disjoint fixtures side by side (page: `data-page-marker`
//   custom attribute — the 53rd atom; chrome:
//   `data-chrome-marker` — likewise the 53rd atom, over the same
//   52-name seed), then requires, from EITHER selection:
//   - on a FRESH load (the load's own parse already seeded and
//     interned) text op 55 answers each document's standing
//     arena bytes exactly (page 440 bytes, chrome 442 bytes;
//     byte length == numeric op 63; seed bytes == op 67, both
//     424), and cross-document absence holds by full-buffer
//     equality + substring checks (an arena is a whole-buffer
//     family — no count op indexes it, so there is no scan
//     helper; absence is pinned by full-buffer equality +
//     length): each arena carries its own custom name only,
//     never the other document's (probe-verified: page seed +
//     `data-page-marker`, chrome seed + `data-chrome-marker`);
//   - selection-independent: the same arenas read identically
//     from either selection, and each document's own title
//     (text op 0) names only itself;
//   - slice binding: every routed atom slice (text op 43) stands
//     at exactly its batch-58 record offset (`start`/`len` via
//     numeric ops 157/158) in its own document's op-55 arena —
//     the slices and the arena they index agree, seed anchors
//     included (span 0 `id` at 0/2, span 51 `open` at 420/4, the
//     custom spans at 424/16 page and 424/18 chrome), and the
//     53 spans tile each arena exactly in intern order
//     (probe-verified: spans are contiguous start-to-end);
//   - recompute leg: a routed recompute (numeric op 29) in
//     the NAMED document leaves its arena standing exactly
//     (same bytes — a recompute re-cascades but never
//     re-interns, probe-verified counts unchanged), op 63
//     equal, while the other document pins exactly — mirror
//     image;
//   - pure-read control: repeated slice reads move no arena,
//     op-63 length, span counts, seed baseline, node counts, or
//     accounted bytes in either engine (the read never interns);
//   - reset pin: `dom_reset` (routed LIFE_RESET) CLEARS
//     `atom_bytes`/`atom_spans`/`atom_buckets` outright
//     (core/dom.goose), so a closed document answers "" (op 63
//     and op 56 at 0, node count at 0) while the other document
//     pins exactly; a reload restamps only that document.
//     Mirror image;
//   - legacy pin: numeric ops 0/56/63/67 and text ops 0/43
//     stand untouched; unknown doc_id / unknown text op (999)
//     answer "" and mutate nothing (arenas, counts and both
//     accounted bytes pinned across the refusals); arg1 is
//     IGNORED (whole-arena slice — a far-out-of-range arg1
//     still answers the whole arena, never a span); no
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

// Batch-16/49/58 pinned reads re-pinned here (legacy pin leg):
// 0 nodes, 56 atom spans, 63 atom_bytes bytes, 67 seed baseline,
// 157 span start, 158 span len.
#define DOC_NODE_COUNT     0u
#define DOC_ATOM_SPANS     56u
#define DOC_ATOM_BYTES_LEN 63u
#define DOC_ATOM_BASE      67u
#define DOC_ATOM_SPAN_START 157u
#define DOC_ATOM_SPAN_LEN   158u

// Batch-19 routed recompute (judged mutation): 29 recompute
// (arg1 = viewport width milli-px; 800000 matches the load).
#define DOC_RECOMPUTE      29u
#define RECOMPUTE_WIDTH_MILLI 800000u

// Batch-16 text op pinned here (title binding leg).
#define DOC_TEXT_TITLE 0u

// Batch-74 atom slice re-pinned here: 43 atom span bytes.
#define DOC_TEXT_ATOM_SLICE 43u

// Batch-84 atom_bytes whole arena: 55 atom_bytes.
#define DOC_TEXT_ATOMBUF 55u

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

// True when the batch-84 atom_bytes slice (text op 55) of
// `doc_id` with the given `arg1` byte-equals
// `want`[0..`want_len`?).
// (arg1 must be ignored — the arena is a whole-buffer slice).
// NOTE: the arena is NOT a record family — no count op indexes
// it — so there is no scan helper; absence is pinned by
// full-buffer equality + length.
static int atombuf_is(uint32_t doc_id, uint32_t arg1,
                      const uint8_t *want, size_t want_len) {
    return slice_equals(DOC_TEXT_ATOMBUF, doc_id, arg1, want, want_len);
}

// True when text op 43 atom slice `idx` in `doc_id`
// byte-equals `want` (the batch-74 slice_is shape).
static int atom_slice_is(uint32_t doc_id, uint32_t idx, const char *want) {
    int64_t len = -1;
    const uint8_t *slice =
        hokka_doc_state_op_text(DOC_TEXT_ATOM_SLICE, doc_id, idx,
                                slice_of(""), &len);
    size_t want_len = strlen(want);
    if (len < 0 || (size_t)len != want_len) { return 0; }
    if (want_len == 0) { return 1; }
    return slice && memcmp(slice, want, want_len) == 0;
}

// True when some atom span in `doc_id` answers `want` on text
// op 43; on success stores the span index. Scans the op-56
// count, so it never reads out of range.
static int atom_slice_exists(uint32_t doc_id, const char *want,
                             uint32_t *found_idx) {
    uint64_t count = hokka_doc_state_op(DOC_ATOM_SPANS, doc_id, 0, 0, 0);
    for (uint64_t i = 0; i < count; i++) {
        if (atom_slice_is(doc_id, (uint32_t)i, want)) {
            if (found_idx) { *found_idx = (uint32_t)i; }
            return 1;
        }
    }
    return 0;
}

// True when the batch-84 slice of `doc_id` contains `needle`.
static int atombuf_contains(uint32_t doc_id, const char *needle) {
    int64_t len = -1;
    const uint8_t *slice =
        hokka_doc_state_op_text(DOC_TEXT_ATOMBUF, doc_id, 0,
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

// Copies text op 55's slice of `doc_id` into `out` (cap-bounded);
// returns byte length, or (size_t)-1 on refusal/overflow.
static size_t atombuf_copy(uint32_t doc_id, uint8_t *out, size_t cap) {
    int64_t len = -1;
    const uint8_t *slice =
        hokka_doc_state_op_text(DOC_TEXT_ATOMBUF, doc_id, 0,
                                slice_of(""), &len);
    if (!slice || len < 0 || (size_t)len > cap) { return (size_t)-1; }
    if (len > 0) { memcpy(out, slice, (size_t)len); }
    return (size_t)len;
}

// True when every atom span of `doc_id` (numeric ops 157/158)
// stands contiguously from 0 and its text-op-43 slice equals
// the matching segment of `arena` — the slices tile the whole
// op-55 arena exactly in intern order.
static int atom_spans_tile_arena(uint32_t doc_id,
                                 const uint8_t *arena,
                                 size_t arena_len) {
    uint64_t spans = hokka_doc_state_op(DOC_ATOM_SPANS, doc_id, 0, 0, 0);
    uint64_t want_pos = 0;
    for (uint64_t i = 0; i < spans; i++) {
        uint64_t start = hokka_doc_state_op(
            DOC_ATOM_SPAN_START, doc_id, (uint32_t)i, 0, 0);
        uint64_t len = hokka_doc_state_op(
            DOC_ATOM_SPAN_LEN, doc_id, (uint32_t)i, 0, 0);
        if (start != want_pos) { return 0; }
        if (start + len > arena_len) { return 0; }
        int64_t slen = -1;
        const uint8_t *slice = hokka_doc_state_op_text(
            DOC_TEXT_ATOM_SLICE, doc_id, (uint32_t)i, slice_of(""), &slen);
        if (!slice || slen < 0 || (uint64_t)slen != len) { return 0; }
        if (len > 0 && memcmp(slice, arena + start, (size_t)len) != 0) {
            return 0;
        }
        want_pos = start + len;
    }
    return want_pos == arena_len;
}

// Disjoint fixtures (probe-verified): page carries the custom
// atom `data-page-marker`, chrome `data-chrome-marker` — each
// the 53rd atom over the same 52-name seed.
static const char kPageHtml[] =
    "<!doctype html><html><head><title>page-atombuf</title></head><body>"
    "<div id=pageone class=alpha data-page-marker=1>hi</div>"
    "</body></html>";
static const char kChromeHtml[] =
    "<!doctype html><html><head><title>chrome-atombuf</title></head><body>"
    "<p id=chromex data-chrome-marker=2>z</p>"
    "</body></html>";

// Standing arenas after the load parse (probe-verified: the 52
// seed names concatenated with NO separator — 424 bytes, op 67 —
// then each document's one custom name; page 440, chrome 442).
static const char kSeedArena[] =
    "idclasshrefsrcalttitletypenamevalueplaceholderrolehidden"
    "disabledcheckedselectedreadonlyrequiredfortabindexstylelang"
    "dirreltargetactionmethodcolspanrowspancontentcharset"
    "http-equivencodingaria-labelaria-labelledbyaria-describedby"
    "aria-hiddenaria-expandedaria-checkedaria-selected"
    "aria-disabledaria-pressedaria-currentaria-levelaria-modal"
    "aria-livearia-controlsaria-haspopuparia-valuenow"
    "aria-valueminaria-valuemaxaria-valuetextopen";
static const char kPageAtomArena[] =
    "idclasshrefsrcalttitletypenamevalueplaceholderrolehidden"
    "disabledcheckedselectedreadonlyrequiredfortabindexstylelang"
    "dirreltargetactionmethodcolspanrowspancontentcharset"
    "http-equivencodingaria-labelaria-labelledbyaria-describedby"
    "aria-hiddenaria-expandedaria-checkedaria-selected"
    "aria-disabledaria-pressedaria-currentaria-levelaria-modal"
    "aria-livearia-controlsaria-haspopuparia-valuenow"
    "aria-valueminaria-valuemaxaria-valuetextopen"
    "data-page-marker";
static const char kChromeAtomArena[] =
    "idclasshrefsrcalttitletypenamevalueplaceholderrolehidden"
    "disabledcheckedselectedreadonlyrequiredfortabindexstylelang"
    "dirreltargetactionmethodcolspanrowspancontentcharset"
    "http-equivencodingaria-labelaria-labelledbyaria-describedby"
    "aria-hiddenaria-expandedaria-checkedaria-selected"
    "aria-disabledaria-pressedaria-currentaria-levelaria-modal"
    "aria-livearia-controlsaria-haspopuparia-valuenow"
    "aria-valueminaria-valuemaxaria-valuetextopen"
    "data-chrome-marker";

static const char kPageTitle[] = "page-atombuf";
static const char kChromeTitle[] = "chrome-atombuf";

// Found custom-atom span indices (filled in leg 1; reused later).
static uint32_t g_page_custom, g_chrome_custom;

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
    //    setup). Text op 55 answers each document's standing
    //    arena bytes exactly (byte length == numeric op 63;
    //    seed prefix == op 67 at 424) — the load's own parse
    //    seeded and interned. Cross-document absence by
    //    full-buffer inequality + substrings. Custom atoms
    //    found by scanning (intern order never assumed beyond
    //    the probe-verified seed).
    {
        (void)hokka_doc_select(DOC_PAGE);
        check(legacy_load(kPageHtml) > 0, "page loads (setup)");
        (void)hokka_doc_select(DOC_CHROME);
        check(legacy_load(kChromeHtml) > 0, "chrome loads (setup)");
        (void)hokka_doc_select(DOC_PAGE);
        page_nodes = hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0);
        chrome_nodes = hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0);
        check(page_nodes > 0 && chrome_nodes > 0 &&
              hokka_doc_state_op(DOC_ATOM_SPANS, DOC_PAGE, 0, 0, 0) == 53 &&
              hokka_doc_state_op(DOC_ATOM_SPANS, DOC_CHROME, 0, 0, 0) == 53 &&
              hokka_doc_state_op(DOC_ATOM_BASE, DOC_PAGE, 0, 0, 0) == 424 &&
              hokka_doc_state_op(DOC_ATOM_BASE, DOC_CHROME, 0, 0, 0) == 424,
              "both documents carry 53 spans over a 424-byte seed (setup pins)");
        page_len = hokka_doc_state_op(DOC_ATOM_BYTES_LEN, DOC_PAGE, 0, 0, 0);
        chrome_len = hokka_doc_state_op(DOC_ATOM_BYTES_LEN, DOC_CHROME, 0, 0, 0);
        check(page_len == 440 && chrome_len == 442 &&
              strlen(kPageAtomArena) == 440 && strlen(kChromeAtomArena) == 442 &&
              strlen(kSeedArena) == 424,
              "freshly loaded arenas stand at 440/442 bytes (setup pins, op 63)");
        check(atom_slice_exists(DOC_PAGE, "data-page-marker", &g_page_custom) &&
              atom_slice_exists(DOC_CHROME, "data-chrome-marker", &g_chrome_custom),
              "custom atoms found in each document (setup pins, text op 43)");
        page_arena_len = atombuf_copy(DOC_PAGE, page_arena, sizeof(page_arena));
        chrome_arena_len = atombuf_copy(DOC_CHROME, chrome_arena, sizeof(chrome_arena));
        check(page_arena_len != (size_t)-1 && chrome_arena_len != (size_t)-1 &&
              page_arena_len == (size_t)page_len &&
              chrome_arena_len == (size_t)chrome_len,
              "text op 55 byte lengths equal numeric op 63 (setup pins)");
        check(atombuf_is(DOC_PAGE, 0, (const uint8_t *)kPageAtomArena,
                         strlen(kPageAtomArena)) &&
              atombuf_is(DOC_CHROME, 0, (const uint8_t *)kChromeAtomArena,
                         strlen(kChromeAtomArena)),
              "text op 55 answers each document's atom_bytes bytes exactly");
        check(!atombuf_is(DOC_PAGE, 0, (const uint8_t *)kChromeAtomArena,
                         strlen(kChromeAtomArena)) &&
              !atombuf_is(DOC_CHROME, 0, (const uint8_t *)kPageAtomArena,
                         strlen(kPageAtomArena)) &&
              !atombuf_is(DOC_PAGE, 0, NULL, 0) &&
              !atombuf_is(DOC_CHROME, 0, NULL, 0),
              "cross-document absence: no arena equals the other document's arena, nor empty");
        check(atombuf_contains(DOC_PAGE, "data-page-marker") &&
              atombuf_contains(DOC_CHROME, "data-chrome-marker") &&
              atombuf_contains(DOC_PAGE, "aria-valuetextopen") &&
              atombuf_contains(DOC_CHROME, "aria-valuetextopen") &&
              atombuf_contains(DOC_PAGE, "http-equiv") &&
              !atombuf_contains(DOC_PAGE, "data-chrome-marker") &&
              !atombuf_contains(DOC_CHROME, "data-page-marker"),
              "arenas carry own custom names only, seed tail joined (probe-verified substrings)");
    }

    // 2. Slice binding + selection independence: each
    //    document's own title (text op 0) names only itself;
    //    every routed atom slice (text op 43) stands at exactly
    //    its batch-58 record offset (ops 157/158) in its own
    //    document's op-55 arena, seed anchors included, and the
    //    53 spans tile each arena exactly in intern order; the
    //    arenas read identically from either selection.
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
            check(atom_slice_is(DOC_PAGE, 0, "id") &&
                  atom_slice_is(DOC_CHROME, 0, "id") &&
                  atom_slice_is(DOC_PAGE, 51, "open") &&
                  atom_slice_is(DOC_CHROME, 51, "open") &&
                  hokka_doc_state_op(DOC_ATOM_SPAN_START, DOC_PAGE, 0, 0, 0) == 0 &&
                  hokka_doc_state_op(DOC_ATOM_SPAN_LEN, DOC_PAGE, 0, 0, 0) == 2 &&
                  hokka_doc_state_op(DOC_ATOM_SPAN_START, DOC_CHROME, 51, 0, 0) == 420 &&
                  hokka_doc_state_op(DOC_ATOM_SPAN_LEN, DOC_CHROME, 51, 0, 0) == 4,
                  "seed anchor spans pin probe-verified offsets (legacy pin)");
            check(hokka_doc_state_op(DOC_ATOM_SPAN_START, DOC_PAGE, g_page_custom, 0, 0) == 424 &&
                  hokka_doc_state_op(DOC_ATOM_SPAN_LEN, DOC_PAGE, g_page_custom, 0, 0) == 16 &&
                  hokka_doc_state_op(DOC_ATOM_SPAN_START, DOC_CHROME, g_chrome_custom, 0, 0) == 424 &&
                  hokka_doc_state_op(DOC_ATOM_SPAN_LEN, DOC_CHROME, g_chrome_custom, 0, 0) == 18 &&
                  atom_slice_is(DOC_PAGE, g_page_custom, "data-page-marker") &&
                  atom_slice_is(DOC_CHROME, g_chrome_custom, "data-chrome-marker"),
                  "custom spans stand at the seed end in each document (ops 157/158 pinned)");
            check(atom_spans_tile_arena(DOC_PAGE, page_arena, page_arena_len) &&
                  atom_spans_tile_arena(DOC_CHROME, chrome_arena, chrome_arena_len),
                  "atom slices tile each arena exactly at their record offsets (intern order)");
            check(memcmp(page_arena, kSeedArena, strlen(kSeedArena)) == 0 &&
                  memcmp(chrome_arena, kSeedArena, strlen(kSeedArena)) == 0 &&
                  memcmp(page_arena + 424, "data-page-marker", 16) == 0 &&
                  memcmp(chrome_arena + 424, "data-chrome-marker", 18) == 0,
                  "arenas open with the shared seed, tails are the custom names (op 67 pinned)");
        }
        (void)hokka_doc_select(DOC_CHROME);
        check(atombuf_is(DOC_PAGE, 0, page_arena, page_arena_len) &&
              atombuf_is(DOC_CHROME, 0, chrome_arena, chrome_arena_len),
              "arenas identical from chrome selection (selection-independent)");
        (void)hokka_doc_select(DOC_PAGE);
        check(atombuf_is(DOC_PAGE, 0, page_arena, page_arena_len) &&
              atombuf_is(DOC_CHROME, 0, chrome_arena, chrome_arena_len),
              "arenas identical from page selection (selection-independent)");
    }

    // 3. Recompute leg: a routed recompute (numeric op 29) in
    //    the NAMED document re-cascades but never re-interns
    //    (probe-verified: span/byte counts unchanged), so its
    //    arena restands exactly (same bytes, op 63 equal) while
    //    the other document pins exactly. Mirror image.
    {
        (void)hokka_doc_select(DOC_PAGE);
        uint64_t w = hokka_doc_state_op(DOC_RECOMPUTE, DOC_PAGE,
                                        RECOMPUTE_WIDTH_MILLI, 0, 0);
        check(w > 0, "routed page recompute returns a scene count (pinned)");
        check(hokka_doc_state_op(DOC_ATOM_BYTES_LEN, DOC_PAGE, 0, 0, 0) == 440 &&
              atombuf_is(DOC_PAGE, 0, (const uint8_t *)kPageAtomArena,
                         strlen(kPageAtomArena)),
              "page recompute restands its arena exactly (440 bytes)");
        check(atombuf_is(DOC_CHROME, 0, chrome_arena, chrome_arena_len) &&
              hokka_doc_state_op(DOC_ATOM_BYTES_LEN, DOC_CHROME, 0, 0, 0) == chrome_len,
              "page recompute leaves chrome arena pinned");
        w = hokka_doc_state_op(DOC_RECOMPUTE, DOC_CHROME,
                               RECOMPUTE_WIDTH_MILLI, 0, 0);
        check(w > 0, "routed chrome recompute returns a scene count (pinned)");
        check(hokka_doc_state_op(DOC_ATOM_BYTES_LEN, DOC_CHROME, 0, 0, 0) == 442 &&
              atombuf_is(DOC_CHROME, 0, (const uint8_t *)kChromeAtomArena,
                         strlen(kChromeAtomArena)),
              "chrome recompute restands its arena exactly (442 bytes)");
        check(atombuf_is(DOC_PAGE, 0, (const uint8_t *)kPageAtomArena,
                         strlen(kPageAtomArena)) &&
              hokka_doc_state_op(DOC_ATOM_BYTES_LEN, DOC_PAGE, 0, 0, 0) == 440,
              "chrome recompute leaves page arena pinned");
    }

    // 4. Pure-read control: repeated slice reads move no
    //    arena, op-63 length, span count, seed baseline, node
    //    counts, or accounted bytes in either engine (the read
    //    never interns).
    {
        uint64_t page_bytes0 = hokka_ledger_doc_bytes(DOC_PAGE);
        uint64_t chrome_bytes0 = hokka_ledger_doc_bytes(DOC_CHROME);
        uint64_t page_spans0 = hokka_doc_state_op(DOC_ATOM_SPANS, DOC_PAGE, 0, 0, 0);
        uint64_t chrome_spans0 = hokka_doc_state_op(DOC_ATOM_SPANS, DOC_CHROME, 0, 0, 0);
        (void)atombuf_is(DOC_PAGE, 0, page_arena, page_arena_len);
        (void)atombuf_contains(DOC_CHROME, "data-chrome-marker");
        check(atom_slice_is(DOC_PAGE, 0, "id") &&
              atom_slice_is(DOC_PAGE, g_page_custom, "data-page-marker") &&
              atom_slice_is(DOC_CHROME, 51, "open") &&
              atom_slice_is(DOC_CHROME, g_chrome_custom, "data-chrome-marker") &&
              hokka_doc_state_op(DOC_ATOM_BYTES_LEN, DOC_PAGE, 0, 0, 0) == 440 &&
              hokka_doc_state_op(DOC_ATOM_SPANS, DOC_PAGE, 0, 0, 0) == page_spans0 &&
              hokka_doc_state_op(DOC_ATOM_BASE, DOC_PAGE, 0, 0, 0) == 424 &&
              hokka_doc_state_op(DOC_ATOM_SPANS, DOC_CHROME, 0, 0, 0) == chrome_spans0 &&
              hokka_doc_state_op(DOC_ATOM_BASE, DOC_CHROME, 0, 0, 0) == 424 &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) == page_nodes &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) == chrome_nodes &&
              hokka_ledger_doc_bytes(DOC_PAGE) == page_bytes0 &&
              hokka_ledger_doc_bytes(DOC_CHROME) == chrome_bytes0,
              "repeated slice reads never mutate arenas, counts, bytes or nodes");
    }

    // 5. Reset pin: `dom_reset` (routed LIFE_RESET) CLEARS
    //    `atom_bytes`/`atom_spans`/`atom_buckets` in the NAMED
    //    document only (core/dom.goose): text op 55 answers ""
    //    there (op 63 and op 56 at 0, node count at 0), the
    //    other document pins exactly; a reload restamps only
    //    that document. Mirror image.
    {
        (void)hokka_doc_select(DOC_PAGE);
        uint64_t w = hokka_doc_lifecycle_op(LIFE_RESET, DOC_PAGE, 0, 0, 0);
        check(w == 1, "routed page RESET return remains 1 (pinned)");
        check(hokka_doc_state_op(DOC_ATOM_BYTES_LEN, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_ATOM_SPANS, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              atombuf_is(DOC_PAGE, 0, NULL, 0) &&
              atom_slice_is(DOC_PAGE, 0, "id") == 0 &&
              atom_slice_is(DOC_PAGE, 0, ""),
              "page closed: atom arena CLEARED (ops 63/56 at 0 — dom_reset clears it)");
        check(atombuf_is(DOC_CHROME, 0, chrome_arena, chrome_arena_len),
              "page reset leaves chrome arena pinned");
        check(legacy_load(kPageHtml) > 0, "page reloads (setup)");
        check(hokka_doc_state_op(DOC_ATOM_BYTES_LEN, DOC_PAGE, 0, 0, 0) == 440 &&
              atombuf_is(DOC_PAGE, 0, (const uint8_t *)kPageAtomArena,
                         strlen(kPageAtomArena)) &&
              atom_slice_exists(DOC_PAGE, "data-page-marker", &g_page_custom),
              "reloaded page arena restands exactly (fresh parse)");
        check(atombuf_is(DOC_CHROME, 0, chrome_arena, chrome_arena_len),
              "page reload leaves chrome arena pinned");

        (void)hokka_doc_select(DOC_CHROME);
        w = hokka_doc_lifecycle_op(LIFE_RESET, DOC_CHROME, 0, 0, 0);
        check(w == 1, "routed chrome RESET return remains 1 (pinned)");
        check(hokka_doc_state_op(DOC_ATOM_BYTES_LEN, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_ATOM_SPANS, DOC_CHROME, 0, 0, 0) == 0 &&
              atombuf_is(DOC_CHROME, 0, NULL, 0) &&
              atom_slice_is(DOC_CHROME, 0, ""),
              "chrome closed: atom arena CLEARED (ops 63/56 at 0 — dom_reset clears it)");
        check(atombuf_is(DOC_PAGE, 0, (const uint8_t *)kPageAtomArena,
                         strlen(kPageAtomArena)),
              "chrome reset leaves page arena pinned");
        check(legacy_load(kChromeHtml) > 0, "chrome reloads (setup)");
        check(hokka_doc_state_op(DOC_ATOM_BYTES_LEN, DOC_CHROME, 0, 0, 0) == 442 &&
              atombuf_is(DOC_CHROME, 0, (const uint8_t *)kChromeAtomArena,
                         strlen(kChromeAtomArena)) &&
              atom_slice_exists(DOC_CHROME, "data-chrome-marker", &g_chrome_custom),
              "reloaded chrome arena restands exactly (fresh parse)");
        check(atombuf_is(DOC_PAGE, 0, (const uint8_t *)kPageAtomArena,
                         strlen(kPageAtomArena)),
              "chrome reload leaves page arena pinned");
        (void)hokka_doc_select(DOC_PAGE);
    }

    // 6. Legacy pin + refusals: numeric ops 0/56/63/67 and text
    //    ops 0/43 stand untouched (re-pinned in legs 1/2/5);
    //    unknown doc_id answers "" for the slice op, an unknown
    //    text op (999) answers "" from either document, arg1 is
    //    IGNORED (whole-arena slice — a far-out-of-range arg1
    //    still answers the whole arena, never a span); none of
    //    the refusals mutates anything (arenas, counts and both
    //    accounted bytes pinned across them).
    {
        uint64_t page_nodes2 = hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0);
        uint64_t chrome_nodes2 = hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0);
        uint64_t page_bytes = hokka_ledger_doc_bytes(DOC_PAGE);
        uint64_t chrome_bytes = hokka_ledger_doc_bytes(DOC_CHROME);
        check(page_nodes2 == page_nodes && chrome_nodes2 == chrome_nodes &&
              hokka_doc_state_op(DOC_ATOM_BYTES_LEN, DOC_PAGE, 0, 0, 0) == 440 &&
              hokka_doc_state_op(DOC_ATOM_SPANS, DOC_PAGE, 0, 0, 0) == 53 &&
              hokka_doc_state_op(DOC_ATOM_BASE, DOC_PAGE, 0, 0, 0) == 424 &&
              hokka_doc_state_op(DOC_ATOM_BYTES_LEN, DOC_CHROME, 0, 0, 0) == 442,
              "batch-16/49 pinned reads stand (counts, atom lengths, seed baseline)");
        check(atom_slice_is(DOC_PAGE, g_page_custom, "data-page-marker") &&
              atom_slice_is(DOC_PAGE, 0, "id") &&
              atom_slice_is(DOC_CHROME, g_chrome_custom, "data-chrome-marker"),
              "batch-74 atom slices stand untouched (legacy pin)");
        check(atombuf_is(DOC_UNKNOWN, 0, NULL, 0),
              "text op 55 with unknown doc_id answers empty");
        check(slice_equals(999, DOC_PAGE, 0, NULL, 0) &&
              slice_equals(999, DOC_CHROME, 0, NULL, 0) &&
              slice_len(999, DOC_PAGE, 0) == 0,
              "unknown text op 999 answers empty from either document");
        check(atombuf_is(DOC_PAGE, 4242, (const uint8_t *)kPageAtomArena,
                         strlen(kPageAtomArena)) &&
              atombuf_is(DOC_CHROME, 4242, (const uint8_t *)kChromeAtomArena,
                         strlen(kChromeAtomArena)),
              "arg1 ignored: far-out-of-range arg1 still answers the whole arena (never a span)");
        check(atombuf_is(DOC_PAGE, 0, (const uint8_t *)kPageAtomArena,
                         strlen(kPageAtomArena)) &&
              atombuf_is(DOC_CHROME, 0, (const uint8_t *)kChromeAtomArena,
                         strlen(kChromeAtomArena)) &&
              atom_slice_is(DOC_PAGE, g_page_custom, "data-page-marker") &&
              atom_slice_is(DOC_CHROME, g_chrome_custom, "data-chrome-marker") &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) == page_nodes2 &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) == chrome_nodes2 &&
              hokka_doc_state_op(DOC_ATOM_BYTES_LEN, DOC_PAGE, 0, 0, 0) == 440 &&
              hokka_doc_state_op(DOC_ATOM_SPANS, DOC_PAGE, 0, 0, 0) == 53 &&
              hokka_doc_state_op(DOC_ATOM_BYTES_LEN, DOC_CHROME, 0, 0, 0) == 442 &&
              hokka_ledger_doc_bytes(DOC_PAGE) == page_bytes &&
              hokka_ledger_doc_bytes(DOC_CHROME) == chrome_bytes,
              "unknown-doc/op and ignored-arg1 slice reads mutate no arenas, counts, bytes or nodes");
    }

    printf("RESULT %s\n", g_fail ? "FAIL" : "PASS");
    return g_fail ? 1 : 0;
}
