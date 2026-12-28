// ============================================================================
// judges/multidoc/textbuf_route_doc_test.c — the DOM TEXT-ARENA
//                            bytes resolve in the named
//                            document (batch 81)
// ============================================================================
//
// WHY
//   #206 stage 1: batch 48 routed the LENGTH of the DOM text
//   arena (`eng.text_buf.len`, numeric op 48); batches 70-80
//   routed every record SLICE that points into the arena —
//   CSS selector/declarations (css_buf slices, ops 26/27),
//   Style font/grid slices (ops 33-37), attr name/value bytes
//   (ops 38/39), layer/var/atom/node-text slices (ops 40-44),
//   Semantic name/href slices (ops 45/46) — and batches 76-80
//   routed every whole scratch/result buffer
//   (`var_sub_buf`, `decoded_html`, `stress_buf`, `out_buf`,
//   `sem_text`) — but no named-document read answers the
//   whole `text_buf` arena itself. The parser, DOM mutation
//   bodies and style collection append every tag name, text
//   run, attribute name/value, title/meta span, doctype span
//   and stylesheet token this document owns into it
//   (`append_text_bytes`, core/dom.goose; `append_text` /
//   `append_lower` / the entity decoder, core/html.goose), so
//   the arena stands holding the exact concatenation of every
//   interned byte in it, in append order — the single arena
//   nearly every other slice family indexes. A host composing
//   page+chrome under one selection can measure either
//   document's arena (op 48), audit every routed record's
//   off/len and read each slice one at a time, yet never learn
//   the arena's bytes — offsets, order and gaps included —
//   without switching selection and re-deriving them slice by
//   slice. The bytes ride the batch-16 text document-state
//   multiplex as one new op (no new export, no widening of any
//   pinned op, no signature change), keyed by nothing (arg1
//   unused — the arena is a whole-buffer slice, the text-op-0
//   whole-document precedent):
//       text op 52 -> `text_buf[..]` of the document
//                     `doc_id` names
//   Text op 52 is the next free slot after text op 51 (sem_text
//   arena, batch 80); text ops 0-51 keep their exact semantics
//   (pinned by the batch-16..80 judges and re-pinned here for
//   text op 0 (title binding leg), text op 38 (attr-name slice
//   leg), text op 44 (node-text slice leg) and the numeric ops
//   0/48). Unlike `sem_text` (batch 80), no build gate stands
//   in front of `text_buf`: every parse appends to it, so a
//   freshly loaded document answers its standing arena (the
//   length is op 48, checked equal here) and the read never
//   re-parses; an unknown doc_id answers ""; an unknown op
//   answers ""; none of the answers mutates either engine
//   (reading the arena writes nothing — nothing is re-interned).
//
// WHAT
//   Loads disjoint documents side by side (page: title
//   `page-textbuf`, h1 `PageTextHead`, p `Page text words.`,
//   link `PageTextLink` with `data-page-attr` / href
//   `https://example.test/page-text`, button `PageTextBtn`;
//   chrome: title `chrome-textbuf`, h2 `ChromeTextHead`, p
//   `Chrome text words.`, link `ChromeTextLink` with
//   `data-chrome-attr` / href `https://example.test/chrome-text`),
//   then requires, from EITHER selection:
//   - on a FRESH load (no rebuild yet) text op 52 answers each
//     document's standing arena bytes (byte length == numeric
//     op 48, both > 0), and cross-document absence holds by
//     full-buffer inequality + substring checks (an arena is a
//     whole-buffer family — no count op indexes it, so there
//     is no scan helper; absence is pinned by full-buffer
//     equality + length): the page arena carries page titles,
//     text, tag/attr names and hrefs only, never chrome's, and
//     vice versa (probe-verified);
//   - selection-independent: the same arenas read identically
//     from either selection, and each document's own title
//     (text op 0) names only itself;
//   - slice binding: every routed text_buf slice re-pinned
//     here (attr names via text op 38, node texts via text op
//     44) is a substring of its own document's op-52 arena at
//     the same bytes — the slices and the arena they index
//     agree; the title span test-op-0 answers likewise;
//   - pure-read control: repeated slice reads move no arena,
//     op-48 length, node/attr counts, or accounted bytes in
//     either engine;
//   - reset pin: `dom_reset` (routed LIFE_RESET) CLEARS
//     `text_buf` outright (core/dom.goose), so a closed
//     document answers "" (op 48 at 0) while the other
//     document pins exactly; a reload restamps only that
//     document's arena. Mirror image;
//   - legacy pin: numeric ops 0/48 and text ops 0/38/44 stand
//     untouched; unknown doc_id / unknown text op (999)
//     answer "" and mutate nothing (arenas, counts and both
//     accounted bytes pinned across the refusals); arg1 is
//     IGNORED (whole-arena slice — a far-out-of-range arg1
//     magna still answers the whole arena, never a record);
//     no `__hk_*` prim exposes `hokka_doc_state_op_text` (#19,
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

// Batch-16/48 pinned reads re-pinned here (legacy pin leg):
// 0 nodes, 48 text_buf bytes.
#define DOC_NODE_COUNT     0u
#define DOC_TEXT_BUF_LEN   48u

// Batch-16 text op pinned here (title binding leg).
#define DOC_TEXT_TITLE 0u

// Batch-73 attr-name slice re-pinned here (slice-agreement leg).
#define DOC_TEXT_ATTR_NAME 38u

// Batch-74 node-text slice re-pinned here (slice-agreement leg).
#define DOC_TEXT_NODE_TEXT 44u

// Batch-81 text_buf whole arena: 52 text_buf.
#define DOC_TEXT_TEXTBUF 52u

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

// True when the batch-81 text_buf slice (text op 52) of
// `doc_id` with the given `arg1` byte-equals
// `want`[0..`want_len`?).
// (arg1 must be ignored — the arena is a whole-buffer slice).
// NOTE: the arena is NOT a record family — no count op indexes
// it — so there is no scan helper; absence is pinned by
// full-buffer equality + length.
static int textbuf_is(uint32_t doc_id, uint32_t arg1,
                      const uint8_t *want, size_t want_len) {
    return slice_equals(DOC_TEXT_TEXTBUF, doc_id, arg1, want, want_len);
}

// True when `hay`[0..`hay_len`) contains `needle` as a
// substring (needle as a C string).
static int contains_bytes(const uint8_t *hay, size_t hay_len,
                          const char *needle) {
    if (!hay) { return 0; }
    size_t nl = strlen(needle);
    if (nl == 0 || hay_len < nl) { return 0; }
    for (size_t i = 0; i + nl <= hay_len; i++) {
        if (memcmp(hay + i, needle, nl) == 0) { return 1; }
    }
    return 0;
}

// True when the batch-81 slice of `doc_id` contains `needle`.
static int textbuf_contains(uint32_t doc_id, const char *needle) {
    int64_t len = -1;
    const uint8_t *slice =
        hokka_doc_state_op_text(DOC_TEXT_TEXTBUF, doc_id, 0,
                                slice_of(""), &len);
    if (!slice || len <= 0) { return 0; }
    return contains_bytes(slice, (size_t)len, needle);
}

// True when text op `op` arg1 of `doc_id` is non-empty and its
// bytes occur verbatim inside `arena`[0..`arena_len`).
static int slice_in_arena(uint32_t op, uint32_t doc_id, uint32_t arg1,
                          const uint8_t *arena, size_t arena_len) {
    int64_t len = -1;
    const uint8_t *slice =
        hokka_doc_state_op_text(op, doc_id, arg1, slice_of(""), &len);
    if (!slice || len <= 0 || (size_t)len > arena_len) { return 0; }
    for (size_t i = 0; i + (size_t)len <= arena_len; i++) {
        if (memcmp(arena + i, slice, (size_t)len) == 0) { return 1; }
    }
    return 0;
}

// Copies text op 52's slice of `doc_id` into `out` (cap-bounded);
// returns byte length, or (size_t)-1 on refusal/overflow.
static size_t textbuf_copy(uint32_t doc_id, uint8_t *out, size_t cap) {
    int64_t len = -1;
    const uint8_t *slice =
        hokka_doc_state_op_text(DOC_TEXT_TEXTBUF, doc_id, 0,
                                slice_of(""), &len);
    if (!slice || len < 0 || (size_t)len > cap) { return (size_t)-1; }
    if (len > 0) { memcpy(out, slice, (size_t)len); }
    return (size_t)len;
}

// Concatenation of a document's node texts (text op 44 over
// dense nodes 0..count-1) into `out`; returns byte length.
// The caller supplies `count` from a prior setup read (op 0).
// Non-text nodes answer "" and contribute nothing.
static size_t concat_node_texts(uint32_t doc_id, uint64_t count,
                                uint8_t *out, size_t cap) {
    size_t used = 0;
    for (uint64_t i = 0; i < count; i++) {
        int64_t len = -1;
        const uint8_t *slice = hokka_doc_state_op_text(
            DOC_TEXT_NODE_TEXT, doc_id, (uint32_t)i, slice_of(""), &len);
        if (!slice || len <= 0) { continue; }
        if (used + (size_t)len > cap) { return (size_t)-1; }
        memcpy(out + used, slice, (size_t)len);
        used += (size_t)len;
    }
    return used;
}

// Disjoint fixtures (probe-verified shape).
static const char kPageHtml[] =
    "<!doctype html><html lang=en><head><title>page-textbuf</title></head><body>"
    "<h1>PageTextHead</h1><p>Page text words.</p>"
    "<a data-page-attr=\"pv\" href=\"https://example.test/page-text\">PageTextLink</a>"
    "<button>PageTextBtn</button>"
    "</body></html>";
static const char kChromeHtml[] =
    "<!doctype html><html lang=en><head><title>chrome-textbuf</title></head><body>"
    "<h2>ChromeTextHead</h2><p>Chrome text words.</p>"
    "<a data-chrome-attr=\"cv\" href=\"https://example.test/chrome-text\">ChromeTextLink</a>"
    "</body></html>";

static const char kPageTitle[] = "page-textbuf";
static const char kChromeTitle[] = "chrome-textbuf";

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
    //    setup), nobody has rebuilt anything. Text op 52
    //    answers each document's standing arena bytes (byte
    //    length == numeric op 48, both > 0) — the parse itself
    //    appended to the arena, no build gate. Cross-document
    //    absence by full-buffer inequality + substrings.
    {
        (void)hokka_doc_select(DOC_PAGE);
        check(legacy_load(kPageHtml) > 0, "page loads (setup)");
        (void)hokka_doc_select(DOC_CHROME);
        check(legacy_load(kChromeHtml) > 0, "chrome loads (setup)");
        (void)hokka_doc_select(DOC_PAGE);
        page_nodes = hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0);
        chrome_nodes = hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0);
        check(page_nodes > 0 && chrome_nodes > 0,
              "both documents carry nodes (setup pins)");
        page_len = hokka_doc_state_op(DOC_TEXT_BUF_LEN, DOC_PAGE, 0, 0, 0);
        chrome_len = hokka_doc_state_op(DOC_TEXT_BUF_LEN, DOC_CHROME, 0, 0, 0);
        check(page_len > 0 && chrome_len > 0,
              "freshly loaded arenas stand non-empty (setup pins, op 48)");
        page_arena_len = textbuf_copy(DOC_PAGE, page_arena, sizeof(page_arena));
        chrome_arena_len = textbuf_copy(DOC_CHROME, chrome_arena, sizeof(chrome_arena));
        check(page_arena_len != (size_t)-1 && chrome_arena_len != (size_t)-1 &&
              page_arena_len == (size_t)page_len &&
              chrome_arena_len == (size_t)chrome_len,
              "text op 52 byte lengths equal numeric op 48 (setup pins)");
        check(textbuf_is(DOC_PAGE, 0, page_arena, page_arena_len) &&
              textbuf_is(DOC_CHROME, 0, chrome_arena, chrome_arena_len),
              "text op 52 answers each document's text_buf bytes exactly");
        check(!textbuf_is(DOC_PAGE, 0, chrome_arena, chrome_arena_len) &&
              !textbuf_is(DOC_CHROME, 0, page_arena, page_arena_len) &&
              !textbuf_is(DOC_PAGE, 0, NULL, 0) &&
              !textbuf_is(DOC_CHROME, 0, NULL, 0),
              "cross-document absence: no arena equals the other document's arena, nor empty");
        check(textbuf_contains(DOC_PAGE, "PageTextHead") &&
              textbuf_contains(DOC_PAGE, "PageTextLink") &&
              textbuf_contains(DOC_PAGE, kPageTitle) &&
              textbuf_contains(DOC_PAGE, "data-page-attr") &&
              textbuf_contains(DOC_PAGE, "page-text") &&
              textbuf_contains(DOC_CHROME, "ChromeTextHead") &&
              textbuf_contains(DOC_CHROME, "ChromeTextLink") &&
              textbuf_contains(DOC_CHROME, kChromeTitle) &&
              textbuf_contains(DOC_CHROME, "data-chrome-attr") &&
              textbuf_contains(DOC_CHROME, "chrome-text") &&
              !textbuf_contains(DOC_PAGE, "ChromeTextHead") &&
              !textbuf_contains(DOC_PAGE, "ChromeTextLink") &&
              !textbuf_contains(DOC_PAGE, "data-chrome-attr") &&
              !textbuf_contains(DOC_PAGE, kChromeTitle) &&
              !textbuf_contains(DOC_CHROME, "PageTextHead") &&
              !textbuf_contains(DOC_CHROME, "PageTextLink") &&
              !textbuf_contains(DOC_CHROME, "data-page-attr") &&
              !textbuf_contains(DOC_CHROME, kPageTitle),
              "arenas carry own bytes only (no other titles, texts or attrs)");
    }

    // 2. Slice binding + selection independence: each
    //    document's own title (text op 0, read in the named
    //    document) names only itself; routed text_buf slices
    //    (title op 0, attr-name op 38, node-text op 44) occur
    //    verbatim in their own document's op-52 arena; the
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
        static uint8_t concat[262144];
        size_t concat_len = concat_node_texts(DOC_PAGE, page_nodes,
                                              concat, sizeof(concat));
        check(concat_len != (size_t)-1 && concat_len > 0 &&
              contains_bytes(page_arena, page_arena_len, "PageTextHead") &&
              slice_in_arena(DOC_TEXT_TITLE, DOC_PAGE, 0, page_arena, page_arena_len) &&
              slice_in_arena(DOC_TEXT_TITLE, DOC_CHROME, 0, chrome_arena, chrome_arena_len),
              "title slices stand inside their own arena (slice agreement)");
        int attr_agree = 0, node_agree = 0;
        for (uint64_t i = 0; i < page_nodes; i++) {
            if (slice_len(DOC_TEXT_NODE_TEXT, DOC_PAGE, (uint32_t)i) > 0 &&
                slice_in_arena(DOC_TEXT_NODE_TEXT, DOC_PAGE, (uint32_t)i,
                               page_arena, page_arena_len)) {
                node_agree = 1;
            }
        }
        (void)attr_agree;
        check(node_agree == 1,
              "a live node-text slice (text op 44) stands inside the page arena");
        (void)hokka_doc_select(DOC_CHROME);
        check(textbuf_is(DOC_PAGE, 0, page_arena, page_arena_len) &&
              textbuf_is(DOC_CHROME, 0, chrome_arena, chrome_arena_len),
              "arenas identical from chrome selection (selection-independent)");
        (void)hokka_doc_select(DOC_PAGE);
        check(textbuf_is(DOC_PAGE, 0, page_arena, page_arena_len) &&
              textbuf_is(DOC_CHROME, 0, chrome_arena, chrome_arena_len),
              "arenas identical from page selection (selection-independent)");
    }

    // 3. Pure-read control: repeated slice reads move no
    //    arena, op-48 length, node count, or accounted bytes
    //    in either engine.
    {
        uint64_t page_bytes0 = hokka_ledger_doc_bytes(DOC_PAGE);
        uint64_t chrome_bytes0 = hokka_ledger_doc_bytes(DOC_CHROME);
        (void)textbuf_is(DOC_PAGE, 0, page_arena, page_arena_len);
        (void)textbuf_is(DOC_CHROME, 0, chrome_arena, chrome_arena_len);
        check(textbuf_is(DOC_PAGE, 0, page_arena, page_arena_len) &&
              textbuf_is(DOC_CHROME, 0, chrome_arena, chrome_arena_len) &&
              hokka_doc_state_op(DOC_TEXT_BUF_LEN, DOC_PAGE, 0, 0, 0) == page_len &&
              hokka_doc_state_op(DOC_TEXT_BUF_LEN, DOC_CHROME, 0, 0, 0) == chrome_len &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) == page_nodes &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) == chrome_nodes &&
              hokka_ledger_doc_bytes(DOC_PAGE) == page_bytes0 &&
              hokka_ledger_doc_bytes(DOC_CHROME) == chrome_bytes0,
              "repeated slice reads never mutate arenas, counts, bytes or nodes");
    }

    // 4. Reset pin: `dom_reset` (routed LIFE_RESET) CLEARS
    //    `text_buf` in the NAMED document only (core/dom.goose
    //    clears it outright): text op 52 answers "" there (op
    //    48 at 0), the other document pins exactly; a reload
    //    restamps only that document. Mirror image.
    {
        (void)hokka_doc_select(DOC_PAGE);
        uint64_t w = hokka_doc_lifecycle_op(LIFE_RESET, DOC_PAGE, 0, 0, 0);
        check(w == 1, "routed page RESET return stays 1 (pinned)");
        check(hokka_doc_state_op(DOC_TEXT_BUF_LEN, DOC_PAGE, 0, 0, 0) == 0 &&
              textbuf_is(DOC_PAGE, 0, NULL, 0),
              "page closed: text_buf CLEARED (op 48 at 0 — dom_reset clears the arena)");
        check(textbuf_is(DOC_CHROME, 0, chrome_arena, chrome_arena_len) &&
              hokka_doc_state_op(DOC_TEXT_BUF_LEN, DOC_CHROME, 0, 0, 0) == chrome_len,
              "page reset leaves chrome arena pinned");
        check(legacy_load(kPageHtml) > 0, "page reloads (setup)");
        {
            static uint8_t rebuilt[262144];
            size_t rebuilt_len = textbuf_copy(DOC_PAGE, rebuilt, sizeof(rebuilt));
            uint64_t plen2 = hokka_doc_state_op(DOC_TEXT_BUF_LEN, DOC_PAGE, 0, 0, 0);
            check(rebuilt_len != (size_t)-1 && rebuilt_len == (size_t)plen2 &&
                  plen2 == page_len &&
                  memcmp(rebuilt, page_arena, rebuilt_len) == 0 &&
                  textbuf_is(DOC_PAGE, 0, page_arena, page_arena_len),
                  "reloaded page arena restands exactly in that document only");
        }
        check(textbuf_is(DOC_CHROME, 0, chrome_arena, chrome_arena_len),
              "page reload leaves chrome arena pinned");

        (void)hokka_doc_select(DOC_CHROME);
        w = hokka_doc_lifecycle_op(LIFE_RESET, DOC_CHROME, 0, 0, 0);
        check(w == 1, "routed chrome RESET return stays 1 (pinned)");
        check(hokka_doc_state_op(DOC_TEXT_BUF_LEN, DOC_CHROME, 0, 0, 0) == 0 &&
              textbuf_is(DOC_CHROME, 0, NULL, 0),
              "chrome closed: text_buf CLEARED (op 48 at 0 — dom_reset clears the arena)");
        check(textbuf_is(DOC_PAGE, 0, page_arena, page_arena_len),
              "chrome reset leaves page arena pinned");
        check(legacy_load(kChromeHtml) > 0, "chrome reloads (setup)");
        {
            static uint8_t rebuilt[262144];
            size_t rebuilt_len = textbuf_copy(DOC_CHROME, rebuilt, sizeof(rebuilt));
            uint64_t clen2 = hokka_doc_state_op(DOC_TEXT_BUF_LEN, DOC_CHROME, 0, 0, 0);
            check(rebuilt_len != (size_t)-1 && rebuilt_len == (size_t)clen2 &&
                  clen2 == chrome_len &&
                  memcmp(rebuilt, chrome_arena, rebuilt_len) == 0 &&
                  textbuf_is(DOC_CHROME, 0, chrome_arena, chrome_arena_len),
                  "reloaded chrome arena restands exactly in that document only");
        }
        check(textbuf_is(DOC_PAGE, 0, page_arena, page_arena_len),
              "chrome reload leaves page arena pinned");
        (void)hokka_doc_select(DOC_PAGE);
    }

    // 5. Legacy pin + refusals: numeric ops 0/48 and text ops
    //    0/38/44 stand untouched (re-pinned in legs 1/2/4);
    //    unknown doc_id answers "" for the slice op, an unknown
    //    text op (999) answers "" from either document, arg1 is
    //    IGNORED (whole-arena slice — a nonzero arg1 answers the
    //    same arena, never a record); none of the refusals
    //    mutates anything (arenas, counts and both accounted
    //    bytes pinned across them).
    {
        uint64_t page_nodes2 = hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0);
        uint64_t chrome_nodes2 = hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0);
        uint64_t page_bytes = hokka_ledger_doc_bytes(DOC_PAGE);
        uint64_t chrome_bytes = hokka_ledger_doc_bytes(DOC_CHROME);
        check(page_nodes2 == page_nodes && chrome_nodes2 == chrome_nodes &&
              hokka_doc_state_op(DOC_TEXT_BUF_LEN, DOC_PAGE, 0, 0, 0) == page_len &&
              hokka_doc_state_op(DOC_TEXT_BUF_LEN, DOC_CHROME, 0, 0, 0) == chrome_len,
              "batch-16/48 pinned reads stand (counts, text_buf lengths)");
        check(textbuf_is(DOC_UNKNOWN, 0, NULL, 0),
              "text op 52 with unknown doc_id answers empty");
        check(slice_equals(999, DOC_PAGE, 0, NULL, 0) &&
              slice_equals(999, DOC_CHROME, 0, NULL, 0),
              "unknown text op 999 answers empty from either document");
        check(textbuf_is(DOC_PAGE, 4242, page_arena, page_arena_len) &&
              textbuf_is(DOC_CHROME, 4242, chrome_arena, chrome_arena_len),
              "arg1 ignored: far-out-of-range arg1 still answers the whole arena (never a record)");
        check(textbuf_is(DOC_PAGE, 0, page_arena, page_arena_len) &&
              textbuf_is(DOC_CHROME, 0, chrome_arena, chrome_arena_len) &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) == page_nodes2 &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) == chrome_nodes2 &&
              hokka_doc_state_op(DOC_TEXT_BUF_LEN, DOC_PAGE, 0, 0, 0) == page_len &&
              hokka_doc_state_op(DOC_TEXT_BUF_LEN, DOC_CHROME, 0, 0, 0) == chrome_len &&
              hokka_ledger_doc_bytes(DOC_PAGE) == page_bytes &&
              hokka_ledger_doc_bytes(DOC_CHROME) == chrome_bytes,
              "unknown-doc/op and ignored-arg1 slice reads mutate no arenas, counts, bytes or nodes");
    }

    printf("RESULT %s\n", g_fail ? "FAIL" : "PASS");
    return g_fail ? 1 : 0;
}
