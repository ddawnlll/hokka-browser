// ============================================================================
// judges/multidoc/cssbuf_route_doc_test.c — the STYLESHEET ARENA
//                            bytes resolve in the named
//                            document (batch 82)
// ============================================================================
//
// WHY
//   #206 stage 1: batch 48 routed the LENGTH of the stylesheet
//   arena (`eng.css_buf.len`, numeric op 49), batch 56 the
//   CssRule range words into it (ops 119-122), and batch 70 the
//   per-rule selector/declaration SLICES (text ops 26/27) — but
//   no named-document read answers the whole `css_buf` arena
//   itself. The parser appends every `<style>` body and the
//   routed append-css bodies append then re-parse
//   (`append_stylesheet`, `hokka_append_css__doc` /
//   `hokka_css_add__doc`, core/html.goose + core/hokka.goose:
//   stylesheet bytes plus a trailing newline per append), so
//   the arena stands holding the exact concatenation of every
//   appended stylesheet in append order — the single arena
//   every routed rule slice indexes. A host composing
//   page+chrome under one selection can measure either
//   document's arena (op 49), audit every rule's off/len and
//   read each slice one at a time, yet never learn the arena's
//   bytes — the raw `p::before` spelling a selector slice
//   strips, the `@layer` wrapper braces a slice excludes,
//   gaps and append order included — without switching
//   selection and re-deriving them slice by slice. The bytes
//   ride the batch-16 text document-state multiplex as one new
//   op (no new export, no widening of any pinned op, no
//   signature change), keyed by nothing (arg1 unused — the
//   arena is a whole-buffer slice, the text-op-0
//   whole-document precedent):
//       text op 53 -> `css_buf[..]` of the document
//                     `doc_id` names
//   Text op 53 is the next free slot after text op 52
//   (text_buf arena, batch 81); text ops 0-52 keep their exact
//   semantics (pinned by the batch-16..81 judges and re-pinned
//   here for text op 0 (title binding leg), text ops 26/27
//   (rule slice legs) and the numeric ops 0/2/49/119-122).
//   Unlike `sem_text` (batch 80), no build gate stands in
//   front of `css_buf`: every parse appends to it, so a
//   freshly loaded document answers its standing arena (the
//   length is op 49, checked equal here) and the read never
//   re-parses; an unknown doc_id answers ""; an unknown op
//   answers ""; none of the answers mutates either engine
//   (reading the arena writes nothing — nothing is re-parsed).
//
// WHAT
//   Loads disjoint stylesheets side by side (page:
//   `#pagea{color:red}.pageb{width:10px}p::before{content:'x'}`
//   — the batch-56/70 fixture verbatim; chrome:
//   `@layer base{span{color:green}}*{margin:0}`), then
//   requires, from EITHER selection:
//   - on a FRESH load (no rebuild yet) text op 53 answers each
//     document's standing arena bytes exactly (page 58 bytes =
//     stylesheet + trailing newline, chrome 42 bytes; byte
//     length == numeric op 49), and cross-document absence
//     holds by full-buffer equality + substring checks (an
//     arena is a whole-buffer family — no count op indexes
//     it, so there is no scan helper; absence is pinned by
//     full-buffer equality + length): the page arena carries
//     page selectors/declarations only (including the raw
//     `p::before` a selector slice strips), never chrome's
//     `@layer` wrapper or declarations, and vice versa
//     (probe-verified by batch 70's range pins);
//   - selection-independent: the same arenas read identically
//     from either selection, and each document's own title
//     (text op 0) names only itself;
//   - slice binding: every routed css_buf slice re-pinned
//     here (selectors via text op 26, declarations via text
//     op 27) occurs at exactly its batch-56 range offset
//     (numeric ops 119-122) in its own document's op-53
//     arena — the slices and the arena they index agree;
//   - append leg: a routed append-css (text op 13, the
//     batch-25 mutation) appends to the NAMED document's
//     arena only: page grows 58 -> 74 by exactly
//     `#late{left:2px}\n` (record 3 at 58/5/64/8, batch 70)
//     while chrome pins exactly; mirror image appending
//     `span{top:1px}` to chrome from page selection (arena
//     keeps its page prefix leg, record 2 = `span` /
//     `top:1px`) while page pins exactly;
//   - pure-read control: repeated slice reads move no arena,
//     op-49 length, rule/node counts, or accounted bytes in
//     either engine;
//   - reset pin: `dom_reset` (routed LIFE_RESET) CLEARS
//     `css_buf` outright (core/dom.goose), so a closed
//     document answers "" (op 49 at 0) while the other
//     document pins exactly; a reload restamps only that
//     document. Mirror image;
//   - legacy pin: numeric ops 0/2/49/119-122 and text ops
//     0/26/27 stand untouched; unknown doc_id / unknown text
//     op (999) answer "" and mutate nothing (arenas, counts
//     and both accounted bytes pinned across the refusals);
//     arg1 is IGNORED (whole-arena slice — a far-out-of-range
//     arg1 still answers the whole arena, never a record);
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
// 0 nodes, 2 css rules, 49 css_buf bytes.
#define DOC_NODE_COUNT     0u
#define DOC_STATE_RULES    2u
#define DOC_STATE_CSS_BYTES 49u

// Batch-56 CSS rule range words re-pinned here: 119 sel_off,
// 120 sel_len, 121 decl_off, 122 decl_len (arg1 = index).
#define DOC_RULE_SEL_OFF  119u
#define DOC_RULE_SEL_LEN  120u
#define DOC_RULE_DECL_OFF 121u
#define DOC_RULE_DECL_LEN 122u

// Batch-16 text op pinned here (title binding leg).
#define DOC_TEXT_TITLE 0u

// Batch-25 routed text op used here as the judged mutation:
// append-css (restyles + relayouts the named document).
#define DOC_TEXT_APPEND_CSS 13u

// Batch-70 CSS rule slices re-pinned here: 26 selector,
// 27 declaration.
#define DOC_TEXT_RULE_SELECTOR    26u
#define DOC_TEXT_RULE_DECLARATION 27u

// Batch-82 css_buf whole arena: 53 css_buf.
#define DOC_TEXT_CSSBUF 53u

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

// True when the batch-82 css_buf slice (text op 53) of
// `doc_id` with the given `arg1` byte-equals
// `want`[0..`want_len`?).
// (arg1 must be ignored — the arena is a whole-buffer slice).
// NOTE: the arena is NOT a record family — no count op indexes
// it — so there is no scan helper; absence is pinned by
// full-buffer equality + length.
static int cssbuf_is(uint32_t doc_id, uint32_t arg1,
                     const uint8_t *want, size_t want_len) {
    return slice_equals(DOC_TEXT_CSSBUF, doc_id, arg1, want, want_len);
}

// True when text op `op` record `idx`'s slice in `doc_id`
// byte-equals `want` (the batch-70 rule_slice_is shape).
static int rule_slice_is(uint32_t op, uint32_t doc_id, uint32_t idx,
                         const char *want) {
    int64_t len = -1;
    const uint8_t *slice =
        hokka_doc_state_op_text(op, doc_id, idx, slice_of(""), &len);
    size_t want_len = strlen(want);
    if (len < 0 || (size_t)len != want_len) { return 0; }
    if (want_len == 0) { return 1; }
    return slice && memcmp(slice, want, want_len) == 0;
}

// True when record `idx`'s selector (text op 26) in `doc_id`
// byte-equals `want`.
static int selector_is(uint32_t doc_id, uint32_t idx, const char *want) {
    return rule_slice_is(DOC_TEXT_RULE_SELECTOR, doc_id, idx, want);
}

// True when record `idx`'s declaration (text op 27) in `doc_id`
// byte-equals `want`.
static int declaration_is(uint32_t doc_id, uint32_t idx, const char *want) {
    return rule_slice_is(DOC_TEXT_RULE_DECLARATION, doc_id, idx, want);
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

// True when the batch-82 slice of `doc_id` contains `needle`.
static int cssbuf_contains(uint32_t doc_id, const char *needle) {
    int64_t len = -1;
    const uint8_t *slice =
        hokka_doc_state_op_text(DOC_TEXT_CSSBUF, doc_id, 0,
                                slice_of(""), &len);
    if (!slice || len <= 0) { return 0; }
    return contains_bytes(slice, (size_t)len, needle);
}

// True when text op `op` record `arg1`'s slice of `doc_id`
// equals `range_off_op`'s (sel_off / decl_off) bytes of
// `arena`[0..`arena_len`) — the slice stands at exactly the
// offset its batch-56 range word names.
static int slice_at_offset(uint32_t op, uint32_t doc_id, uint32_t arg1,
                           uint32_t range_off_op,
                           const uint8_t *arena, size_t arena_len) {
    int64_t len = -1;
    const uint8_t *slice =
        hokka_doc_state_op_text(op, doc_id, arg1, slice_of(""), &len);
    uint64_t off = hokka_doc_state_op(range_off_op, doc_id, arg1, 0, 0);
    if (!slice || len < 0 || off + (uint64_t)len > arena_len) { return 0; }
    if (len == 0) { return 1; }
    return memcmp(arena + off, slice, (size_t)len) == 0;
}

// Copies text op 53's slice of `doc_id` into `out` (cap-bounded);
// returns byte length, or (size_t)-1 on refusal/overflow.
static size_t cssbuf_copy(uint32_t doc_id, uint8_t *out, size_t cap) {
    int64_t len = -1;
    const uint8_t *slice =
        hokka_doc_state_op_text(DOC_TEXT_CSSBUF, doc_id, 0,
                                slice_of(""), &len);
    if (!slice || len < 0 || (size_t)len > cap) { return (size_t)-1; }
    if (len > 0) { memcpy(out, slice, (size_t)len); }
    return (size_t)len;
}

// Disjoint fixtures: the batch-56/70 stylesheets verbatim (page:
// #pagea/.pageb/p::before; chrome: @layer base span + universal).
static const char kPageHtml[] =
    "<!doctype html><html><head><title>page-cssbuf</title>"
    "<style>#pagea{color:red}.pageb{width:10px}p::before{content:'x'}</style>"
    "</head><body><div id=pagea class=pageb><p>hi</p></div></body></html>";
static const char kChromeHtml[] =
    "<!doctype html><html><head><title>chrome-cssbuf</title>"
    "<style>@layer base{span{color:green}}*{margin:0}</style>"
    "</head><body><span>x</span></body></html>";

// Standing arenas on a fresh load: stylesheet + the trailing
// newline `append_stylesheet` pushes per append (page 58 bytes,
// chrome 42 bytes — batch 70 pinned page op 49 == 58 and the
// chrome range words 12/4/17/11 + 30/1/32/8).
static const char kPageCssArena[] =
    "#pagea{color:red}.pageb{width:10px}p::before{content:'x'}\n";
static const char kChromeCssArena[] =
    "@layer base{span{color:green}}*{margin:0}\n";

static const char kPageTitle[] = "page-cssbuf";
static const char kChromeTitle[] = "chrome-cssbuf";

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
    //    setup), nobody has rebuilt anything. Text op 53
    //    answers each document's standing arena bytes exactly
    //    (byte length == numeric op 49) — the parse itself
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
        check(hokka_doc_state_op(DOC_STATE_RULES, DOC_PAGE, 0, 0, 0) == 3 &&
              hokka_doc_state_op(DOC_STATE_RULES, DOC_CHROME, 0, 0, 0) == 2,
              "three page rules, two chrome rules (setup pins, op 2)");
        page_len = hokka_doc_state_op(DOC_STATE_CSS_BYTES, DOC_PAGE, 0, 0, 0);
        chrome_len = hokka_doc_state_op(DOC_STATE_CSS_BYTES, DOC_CHROME, 0, 0, 0);
        check(page_len == 58 && chrome_len == 42,
              "freshly loaded arenas stand at 58/42 bytes (setup pins, op 49)");
        page_arena_len = cssbuf_copy(DOC_PAGE, page_arena, sizeof(page_arena));
        chrome_arena_len = cssbuf_copy(DOC_CHROME, chrome_arena, sizeof(chrome_arena));
        check(page_arena_len != (size_t)-1 && chrome_arena_len != (size_t)-1 &&
              page_arena_len == (size_t)page_len &&
              chrome_arena_len == (size_t)chrome_len,
              "text op 53 byte lengths equal numeric op 49 (setup pins)");
        check(cssbuf_is(DOC_PAGE, 0, (const uint8_t *)kPageCssArena,
                        strlen(kPageCssArena)) &&
              cssbuf_is(DOC_CHROME, 0, (const uint8_t *)kChromeCssArena,
                        strlen(kChromeCssArena)),
              "text op 53 answers each document's css_buf bytes exactly");
        check(!cssbuf_is(DOC_PAGE, 0, (const uint8_t *)kChromeCssArena,
                         strlen(kChromeCssArena)) &&
              !cssbuf_is(DOC_CHROME, 0, (const uint8_t *)kPageCssArena,
                         strlen(kPageCssArena)) &&
              !cssbuf_is(DOC_PAGE, 0, NULL, 0) &&
              !cssbuf_is(DOC_CHROME, 0, NULL, 0),
              "cross-document absence: no arena equals the other document's arena, nor empty");
        check(cssbuf_contains(DOC_PAGE, "#pagea") &&
              cssbuf_contains(DOC_PAGE, "color:red") &&
              cssbuf_contains(DOC_PAGE, ".pageb") &&
              cssbuf_contains(DOC_PAGE, "p::before") &&
              cssbuf_contains(DOC_PAGE, "content:'x'") &&
              cssbuf_contains(DOC_CHROME, "@layer base") &&
              cssbuf_contains(DOC_CHROME, "color:green") &&
              cssbuf_contains(DOC_CHROME, "margin:0") &&
              !cssbuf_contains(DOC_PAGE, "@layer") &&
              !cssbuf_contains(DOC_PAGE, "color:green") &&
              !cssbuf_contains(DOC_PAGE, "margin:0") &&
              !cssbuf_contains(DOC_CHROME, "#pagea") &&
              !cssbuf_contains(DOC_CHROME, "color:red") &&
              !cssbuf_contains(DOC_CHROME, "p::before"),
              "arenas carry own bytes only (raw p::before stays in page arena; no @layer there)");
    }

    // 2. Slice binding + selection independence: each
    //    document's own title (text op 0, read in the named
    //    document) names only itself; every routed rule slice
    //    (selector op 26, declaration op 27) stands at exactly
    //    its batch-56 range offset in its own document's
    //    op-53 arena; the arenas read identically from either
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
        int slices_at_offsets = 1;
        for (uint32_t i = 0; i < 3; i++) {
            if (!slice_at_offset(DOC_TEXT_RULE_SELECTOR, DOC_PAGE, i,
                                 DOC_RULE_SEL_OFF, page_arena, page_arena_len) ||
                !slice_at_offset(DOC_TEXT_RULE_DECLARATION, DOC_PAGE, i,
                                 DOC_RULE_DECL_OFF, page_arena, page_arena_len)) {
                slices_at_offsets = 0;
            }
        }
        for (uint32_t i = 0; i < 2; i++) {
            if (!slice_at_offset(DOC_TEXT_RULE_SELECTOR, DOC_CHROME, i,
                                 DOC_RULE_SEL_OFF, chrome_arena, chrome_arena_len) ||
                !slice_at_offset(DOC_TEXT_RULE_DECLARATION, DOC_CHROME, i,
                                 DOC_RULE_DECL_OFF, chrome_arena, chrome_arena_len)) {
                slices_at_offsets = 0;
            }
        }
        check(slices_at_offsets == 1 &&
              selector_is(DOC_PAGE, 0, "#pagea") &&
              selector_is(DOC_PAGE, 2, "p") &&
              declaration_is(DOC_PAGE, 2, "content:'x'") &&
              selector_is(DOC_CHROME, 0, "span") &&
              declaration_is(DOC_CHROME, 0, "color:green"),
              "every rule slice stands at its range offset inside its own arena (ops 26/27 pinned)");
        check(hokka_doc_state_op(DOC_RULE_SEL_OFF, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_RULE_SEL_LEN, DOC_PAGE, 0, 0, 0) == 6 &&
              hokka_doc_state_op(DOC_RULE_DECL_OFF, DOC_PAGE, 0, 0, 0) == 7 &&
              hokka_doc_state_op(DOC_RULE_DECL_LEN, DOC_PAGE, 0, 0, 0) == 9 &&
              hokka_doc_state_op(DOC_RULE_SEL_OFF, DOC_CHROME, 0, 0, 0) == 12 &&
              hokka_doc_state_op(DOC_RULE_SEL_LEN, DOC_CHROME, 0, 0, 0) == 4 &&
              hokka_doc_state_op(DOC_RULE_DECL_OFF, DOC_CHROME, 0, 0, 0) == 17 &&
              hokka_doc_state_op(DOC_RULE_DECL_LEN, DOC_CHROME, 0, 0, 0) == 11,
              "batch-56 range words pin (op 119-122, legacy pin)");
        (void)hokka_doc_select(DOC_CHROME);
        check(cssbuf_is(DOC_PAGE, 0, page_arena, page_arena_len) &&
              cssbuf_is(DOC_CHROME, 0, chrome_arena, chrome_arena_len),
              "arenas identical from chrome selection (selection-independent)");
        (void)hokka_doc_select(DOC_PAGE);
        check(cssbuf_is(DOC_PAGE, 0, page_arena, page_arena_len) &&
              cssbuf_is(DOC_CHROME, 0, chrome_arena, chrome_arena_len),
              "arenas identical from page selection (selection-independent)");
    }

    // 3. Append leg: a routed append-css (text op 13) appends
    //    to the NAMED document's arena only. Appending
    //    `#late{left:2px}` to page grows its arena 58 -> 74 by
    //    exactly `#late{left:2px}\n` (record 3 at 58/5/64/8,
    //    batch 70) while chrome pins exactly. Mirror image:
    //    `span{top:1px}` to chrome from page selection keeps
    //    chrome's freshLoad prefix and mints record 2
    //    (`span` / `top:1px`) while page pins exactly.
    {
        static const char kPageAppend[] = "#late{left:2px}\n";
        static uint8_t expect[262144];
        size_t expect_len = strlen(kPageCssArena);
        memcpy(expect, kPageCssArena, expect_len);
        memcpy(expect + expect_len, kPageAppend, strlen(kPageAppend));
        expect_len += strlen(kPageAppend);

        (void)hokka_doc_select(DOC_PAGE);
        int64_t len = -1;
        const uint8_t *ret = hokka_doc_state_op_text(
            DOC_TEXT_APPEND_CSS, DOC_PAGE, 0, slice_of("#late{left:2px}"), &len);
        check(ret != NULL && len == 0, "routed page append-css returns empty (pinned)");
        check(hokka_doc_state_op(DOC_STATE_CSS_BYTES, DOC_PAGE, 0, 0, 0) == 74 &&
              cssbuf_is(DOC_PAGE, 0, expect, expect_len) &&
              hokka_doc_state_op(DOC_STATE_RULES, DOC_PAGE, 0, 0, 0) == 4 &&
              selector_is(DOC_PAGE, 3, "#late") &&
              declaration_is(DOC_PAGE, 3, "left:2px") &&
              hokka_doc_state_op(DOC_RULE_SEL_OFF, DOC_PAGE, 3, 0, 0) == 58 &&
              hokka_doc_state_op(DOC_RULE_SEL_LEN, DOC_PAGE, 3, 0, 0) == 5 &&
              hokka_doc_state_op(DOC_RULE_DECL_OFF, DOC_PAGE, 3, 0, 0) == 64 &&
              hokka_doc_state_op(DOC_RULE_DECL_LEN, DOC_PAGE, 3, 0, 0) == 8,
              "page append grows arena by exactly the appended stylesheet + newline (58->74)");
        check(cssbuf_is(DOC_CHROME, 0, chrome_arena, chrome_arena_len) &&
              hokka_doc_state_op(DOC_STATE_CSS_BYTES, DOC_CHROME, 0, 0, 0) == chrome_len &&
              hokka_doc_state_op(DOC_STATE_RULES, DOC_CHROME, 0, 0, 0) == 2,
              "page append leaves chrome arena pinned");

        ret = hokka_doc_state_op_text(
            DOC_TEXT_APPEND_CSS, DOC_CHROME, 0, slice_of("span{top:1px}"), &len);
        check(ret != NULL && len == 0, "routed chrome append-css returns empty (pinned)");
        {
            static uint8_t grown[262144];
            size_t grown_len = cssbuf_copy(DOC_CHROME, grown, sizeof(grown));
            uint64_t glen = hokka_doc_state_op(DOC_STATE_CSS_BYTES, DOC_CHROME, 0, 0, 0);
            check(grown_len != (size_t)-1 && grown_len == (size_t)glen &&
                  grown_len > chrome_arena_len &&
                  memcmp(grown, chrome_arena, chrome_arena_len) == 0 &&
                  contains_bytes(grown, grown_len, "span{top:1px}") &&
                  selector_is(DOC_CHROME, 2, "span") &&
                  declaration_is(DOC_CHROME, 2, "top:1px") &&
                  selector_is(DOC_CHROME, 0, "span") &&
                  declaration_is(DOC_CHROME, 0, "color:green"),
                  "chrome append keeps its prefix and mints record 2 (span/top:1px)");
        }
        check(cssbuf_is(DOC_PAGE, 0, expect, expect_len) &&
              hokka_doc_state_op(DOC_STATE_CSS_BYTES, DOC_PAGE, 0, 0, 0) == 74,
              "chrome append leaves page arena pinned");
    }

    // 4. Pure-read control: repeated slice reads move no
    // arena, op-49 length, rule/node counts, or accounted
    // bytes in either engine.
    {
        uint64_t page_bytes0 = hokka_ledger_doc_bytes(DOC_PAGE);
        uint64_t chrome_bytes0 = hokka_ledger_doc_bytes(DOC_CHROME);
        uint64_t page_rules0 = hokka_doc_state_op(DOC_STATE_RULES, DOC_PAGE, 0, 0, 0);
        uint64_t chrome_rules0 = hokka_doc_state_op(DOC_STATE_RULES, DOC_CHROME, 0, 0, 0);
        (void)cssbuf_is(DOC_PAGE, 0, page_arena, page_arena_len);
        (void)cssbuf_contains(DOC_CHROME, "color:green");
        check(selector_is(DOC_PAGE, 0, "#pagea") &&
              selector_is(DOC_PAGE, 3, "#late") &&
              declaration_is(DOC_PAGE, 3, "left:2px") &&
              selector_is(DOC_CHROME, 0, "span") &&
              declaration_is(DOC_CHROME, 2, "top:1px") &&
              hokka_doc_state_op(DOC_STATE_CSS_BYTES, DOC_PAGE, 0, 0, 0) == 74 &&
              hokka_doc_state_op(DOC_STATE_RULES, DOC_PAGE, 0, 0, 0) == page_rules0 &&
              hokka_doc_state_op(DOC_STATE_RULES, DOC_CHROME, 0, 0, 0) == chrome_rules0 &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) == page_nodes &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) == chrome_nodes &&
              hokka_ledger_doc_bytes(DOC_PAGE) == page_bytes0 &&
              hokka_ledger_doc_bytes(DOC_CHROME) == chrome_bytes0,
              "repeated slice reads never mutate arenas, counts, bytes or nodes");
    }

    // 5. Reset pin: `dom_reset` (routed LIFE_RESET) CLEARS
    //    `css_buf` in the NAMED document only (core/dom.goose
    //    clears it outright): text op 53 answers "" there (op
    //    49 at 0), the other document pins exactly; a reload
    //    restamps only that document. Mirror image.
    {
        static uint8_t chrome_grown[262144];
        size_t chrome_grown_len = cssbuf_copy(DOC_CHROME, chrome_grown, sizeof(chrome_grown));
        check(chrome_grown_len != (size_t)-1, "chrome arena copy stands (setup pin)");

        (void)hokka_doc_select(DOC_PAGE);
        uint64_t w = hokka_doc_lifecycle_op(LIFE_RESET, DOC_PAGE, 0, 0, 0);
        check(w == 1, "routed page RESET return remains 1 (pinned)");
        check(hokka_doc_state_op(DOC_STATE_CSS_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_STATE_RULES, DOC_PAGE, 0, 0, 0) == 0 &&
              cssbuf_is(DOC_PAGE, 0, NULL, 0) &&
              selector_is(DOC_PAGE, 0, "") && declaration_is(DOC_PAGE, 0, ""),
              "page closed: css_buf CLEARED (op 49 at 0 — dom_reset clears the arena)");
        check(cssbuf_is(DOC_CHROME, 0, chrome_grown, chrome_grown_len),
              "page reset leaves chrome arena pinned");
        check(legacy_load(kPageHtml) > 0, "page reloads (setup)");
        check(hokka_doc_state_op(DOC_STATE_CSS_BYTES, DOC_PAGE, 0, 0, 0) == 58 &&
              cssbuf_is(DOC_PAGE, 0, (const uint8_t *)kPageCssArena,
                        strlen(kPageCssArena)) &&
              hokka_doc_state_op(DOC_STATE_RULES, DOC_PAGE, 0, 0, 0) == 3 &&
              selector_is(DOC_PAGE, 3, ""),
              "reloaded page arena restands exactly (appended record gone)");
        check(cssbuf_is(DOC_CHROME, 0, chrome_grown, chrome_grown_len),
              "page reload leaves chrome arena pinned");

        (void)hokka_doc_select(DOC_CHROME);
        w = hokka_doc_lifecycle_op(LIFE_RESET, DOC_CHROME, 0, 0, 0);
        check(w == 1, "routed chrome RESET return remains 1 (pinned)");
        check(hokka_doc_state_op(DOC_STATE_CSS_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_STATE_RULES, DOC_CHROME, 0, 0, 0) == 0 &&
              cssbuf_is(DOC_CHROME, 0, NULL, 0) &&
              selector_is(DOC_CHROME, 0, "") && declaration_is(DOC_CHROME, 0, ""),
              "chrome closed: css_buf CLEARED (op 49 at 0 — dom_reset clears the arena)");
        check(cssbuf_is(DOC_PAGE, 0, (const uint8_t *)kPageCssArena,
                        strlen(kPageCssArena)),
              "chrome reset leaves page arena pinned");
        check(legacy_load(kChromeHtml) > 0, "chrome reloads (setup)");
        check(hokka_doc_state_op(DOC_STATE_CSS_BYTES, DOC_CHROME, 0, 0, 0) == 42 &&
              cssbuf_is(DOC_CHROME, 0, (const uint8_t *)kChromeCssArena,
                        strlen(kChromeCssArena)) &&
              hokka_doc_state_op(DOC_STATE_RULES, DOC_CHROME, 0, 0, 0) == 2 &&
              selector_is(DOC_CHROME, 2, ""),
              "reloaded chrome arena restands exactly (appended record gone)");
        check(cssbuf_is(DOC_PAGE, 0, (const uint8_t *)kPageCssArena,
                        strlen(kPageCssArena)),
              "chrome reload leaves page arena pinned");
        (void)hokka_doc_select(DOC_PAGE);
    }

    // 6. Legacy pin + refusals: numeric ops 0/2/49/119-122 and
    //    text ops 0/26/27 stand untouched (re-pinned in legs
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
              hokka_doc_state_op(DOC_STATE_RULES, DOC_PAGE, 0, 0, 0) == 3 &&
              hokka_doc_state_op(DOC_STATE_RULES, DOC_CHROME, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_STATE_CSS_BYTES, DOC_PAGE, 0, 0, 0) == 58 &&
              hokka_doc_state_op(DOC_STATE_CSS_BYTES, DOC_CHROME, 0, 0, 0) == 42,
              "batch-16/48 pinned reads stand (counts, css_buf lengths)");
        check(hokka_doc_state_op(DOC_RULE_SEL_OFF, DOC_PAGE, 1, 0, 0) == 17 &&
              hokka_doc_state_op(DOC_RULE_DECL_LEN, DOC_PAGE, 1, 0, 0) == 10 &&
              hokka_doc_state_op(DOC_RULE_SEL_OFF, DOC_CHROME, 1, 0, 0) == 30 &&
              hokka_doc_state_op(DOC_RULE_DECL_LEN, DOC_CHROME, 1, 0, 0) == 8,
              "batch-56 range words stand untouched (legacy pin)");
        check(cssbuf_is(DOC_UNKNOWN, 0, NULL, 0),
              "text op 53 with unknown doc_id answers empty");
        check(slice_equals(999, DOC_PAGE, 0, NULL, 0) &&
              slice_equals(999, DOC_CHROME, 0, NULL, 0) &&
              slice_len(999, DOC_PAGE, 0) == 0,
              "unknown text op 999 answers empty from either document");
        check(cssbuf_is(DOC_PAGE, 4242, (const uint8_t *)kPageCssArena,
                        strlen(kPageCssArena)) &&
              cssbuf_is(DOC_CHROME, 4242, (const uint8_t *)kChromeCssArena,
                        strlen(kChromeCssArena)),
              "arg1 ignored: far-out-of-range arg1 still answers the whole arena (never a record)");
        check(cssbuf_is(DOC_PAGE, 0, (const uint8_t *)kPageCssArena,
                        strlen(kPageCssArena)) &&
              cssbuf_is(DOC_CHROME, 0, (const uint8_t *)kChromeCssArena,
                        strlen(kChromeCssArena)) &&
              selector_is(DOC_PAGE, 0, "#pagea") &&
              selector_is(DOC_CHROME, 0, "span") &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) == page_nodes2 &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) == chrome_nodes2 &&
              hokka_doc_state_op(DOC_STATE_CSS_BYTES, DOC_PAGE, 0, 0, 0) == 58 &&
              hokka_doc_state_op(DOC_STATE_CSS_BYTES, DOC_CHROME, 0, 0, 0) == 42 &&
              hokka_ledger_doc_bytes(DOC_PAGE) == page_bytes &&
              hokka_ledger_doc_bytes(DOC_CHROME) == chrome_bytes,
              "unknown-doc/op and ignored-arg1 slice reads mutate no arenas, counts, bytes or nodes");
    }

    printf("RESULT %s\n", g_fail ? "FAIL" : "PASS");
    return g_fail ? 1 : 0;
}
