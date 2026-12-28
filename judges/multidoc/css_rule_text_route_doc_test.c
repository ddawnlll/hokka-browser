// ============================================================================
// judges/multidoc/css_rule_text_route_doc_test.c — the CSS rule
//                              selector/declaration BYTES resolve
//                              in the named document (batch 70)
// ============================================================================
//
// WHY
//   #206 stage 1: batch 56 routed the CssRule records' RANGE words
//   (ops 119-122: sel_off/sel_len/decl_off/decl_len into `css_buf`,
//   plus spec/order/layer/pseudo), and batch 48 the `css_buf`
//   length (op 49) — but no named-document read answers the rule
//   BYTES the ranges point at: the text multiplex carries ext-css
//   hrefs (op 1), script src/code (ops 2/3), font-face family/src
//   (ops 4/5) and image srcs (op 6), yet neither a rule's selector
//   slice nor its declaration-block slice. So a host composing
//   page+chrome under one selection can audit either document's
//   rule ranges yet never learn the selector or declarations a
//   record carries — the exact bytes the cascade matched and
//   applied (`css_compute_styles` re-reads them from `css_buf`
//   under its own selection) — nor distinguish a `p::before`
//   record's stripped selector stamp (`p`, suffix already trimmed
//   from sel_len) from its declaration bytes, without switching
//   selection. The two slices ride the batch-16 text document-
//   state multiplex as two new ops (no new export, no widening of
//   any pinned op, no signature change), keyed by the record
//   index in arg1 (the batch-53..58 record-keyed precedent):
//       text op 26 -> `css_rules[arg1]` selector slice
//                     `css_buf[sel_off .. sel_off+sel_len]`
//                     (the pseudo-element suffix is already
//                     stripped from the stamp, so a ::before
//                     record answers `p`, never `p::before`)
//       text op 27 -> `css_rules[arg1]` declaration slice
//                     `css_buf[decl_off .. decl_off+decl_len]`
//                     (the raw block interior; braces excluded)
//   Text ops 26/27 are the next free slots after text op 25
//   (charset hint, batch 37); text ops 0-25 keep their exact
//   semantics (pinned by the batch-16..56 judges and re-pinned
//   here for text ops 13 (append-css, the judged mutation) and
//   the numeric ops 2/49/119-122). An out-of-range index answers
//   "" (op 2 distinguishes that from a live zero-length slice);
//   an unknown doc_id answers "" (op 26 with unknown doc must
//   answer "", never another document's selector); an unknown op
//   answers ""; none of the three mutates either engine (reading
//   a slice writes nothing — in particular the reads never
//   re-parse the stylesheet). The trusted host API only: no
//   `__hk_*` prim exposes `hokka_doc_state_op_text` (#19,
//   grep-verified in host/js_prims.c).
//
// WHAT
//   Loads the batch-56 disjoint stylesheets side by side (page:
//   `#pagea{color:red}.pageb{width:10px}p::before{content:'x'}`;
//   chrome: `@layer base{span{color:green}}*{margin:0}`), then
//   requires, from EITHER selection:
//   - text ops 26/27 name each document's bytes exactly: page
//     selectors `#pagea` / `.pageb` / `p` (pseudo-stripped) with
//     declarations `color:red` / `width:10px` / `content:'x'`;
//     chrome selectors `span` / `*` with declarations
//     `color:green` / `margin:0` — the slices the batch-56 range
//     words (re-pinned: page rec0 0/6/7/9, chrome rec0 12/4/17/11)
//     point at in each document's own `css_buf`;
//   - cross-document absence: page has no record 3 and chrome no
//     record 2 (both answer ""), and no page slice equals a chrome
//     slice or vice versa (record 0 answers `#pagea` in page and
//     `span` in chrome, never the other's bytes);
//   - a routed append-css (text op 13, the batch-25 mutation)
//     re-parses the NAMED document only: appending `#late{left:2px}`
//     to page mints record 3 (selector `#late`, declaration
//     `left:2px`; range words 58/5/64/8, spec 100, order 3) while
//     chrome's records, slices and count pin exactly — mirror
//     image appending `span{top:1px}` to chrome from page
//     selection (record 2 = `span` / `top:1px`; page pins);
//   - pure-read control: repeated slice reads move no slice, rule
//     count, stylesheet bytes, node count, or accounted bytes in
//     either engine;
//   - `dom_reset` (routed LIFE_RESET) clears the records AND the
//     stylesheet in the NAMED document only: op 2 and op 49 answer
//     0 there and text ops 26/27 answer "" at every index, while
//     the other document's slices pin exactly; reloads re-parse
//     fresh bytes in that document only — mirror image;
//   - legacy pin: numeric ops 2/49/119-122 and text op 13 stand
//     untouched; unknown doc_id / unknown text op (999) /
//     out-of-range index answer "" and mutate nothing (all slices,
//     both counts, both stylesheet lengths and both accounted
//     bytes pinned across the refusals); no `__hk_*` prim exposes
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

// Batch-16/47 pinned reads re-pinned here (legacy pin leg).
#define DOC_NODE_COUNT     0u
#define DOC_STATE_RULES    2u
#define DOC_STATE_CSS_BYTES 49u

// Batch-56 CSS rule range words re-pinned here: 119 sel_off,
// 120 sel_len, 121 decl_off, 122 decl_len (arg1 = index).
#define DOC_RULE_SEL_OFF  119u
#define DOC_RULE_SEL_LEN  120u
#define DOC_RULE_DECL_OFF 121u
#define DOC_RULE_DECL_LEN 122u

// Batch-25 routed text op used here as the judged mutation:
// append-css (restyles + relayouts the named document).
#define DOC_TEXT_APPEND_CSS 13u

// Batch-70 CSS rule slices: 26 selector, 27 declaration.
#define DOC_TEXT_RULE_SELECTOR    26u
#define DOC_TEXT_RULE_DECLARATION 27u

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
// byte-equals `want` (the batch-55 src_is shape).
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

// Disjoint fixtures: the batch-56 stylesheets verbatim (page:
// #pagea/.pageb/p::before; chrome: @layer base span + universal).
static const char kPageHtml[] =
    "<!doctype html><html><head><title>page-rules</title>"
    "<style>#pagea{color:red}.pageb{width:10px}p::before{content:'x'}</style>"
    "</head><body><div id=pagea class=pageb><p>hi</p></div></body></html>";
static const char kChromeHtml[] =
    "<!doctype html><html><head><title>chrome-rules</title>"
    "<style>@layer base{span{color:green}}*{margin:0}</style>"
    "</head><body><span>x</span></body></html>";

int main(int argc, char **argv) {
    goose_init(argc, argv);
    const char *page_path = (argc > 1) ? argv[1] : "fixtures/welcome.html";
    (void)page_path;

    uint64_t chrome_css_bytes0 = 0;

    // 1. Page and chrome side by side (legacy loads under each
    //    selection — fixture setup). Text ops 26/27 name each
    //    document's selector/declaration bytes exactly, from page
    //    selection: page record 2's selector is the pseudo-stripped
    //    `p` (never `p::before`). The batch-56 range words and the
    //    op49 stylesheet length (58 = 57 stylesheet bytes + the
    //    appended newline) pin alongside, so slice and range agree.
    //    At-length indices (page 3, chrome 2) answer "".
    {
        (void)hokka_doc_select(DOC_PAGE);
        check(legacy_load(kPageHtml) > 0, "page loads (setup)");
        (void)hokka_doc_select(DOC_CHROME);
        check(legacy_load(kChromeHtml) > 0, "chrome loads (setup)");
        (void)hokka_doc_select(DOC_PAGE);
        chrome_css_bytes0 = hokka_doc_state_op(DOC_STATE_CSS_BYTES, DOC_CHROME, 0, 0, 0);
        check(hokka_doc_state_op(DOC_STATE_RULES, DOC_PAGE, 0, 0, 0) == 3 &&
              hokka_doc_state_op(DOC_STATE_RULES, DOC_CHROME, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_STATE_CSS_BYTES, DOC_PAGE, 0, 0, 0) == 58 &&
              chrome_css_bytes0 > 0,
              "op 2/op 49 count three page rules, two chrome rules (setup pins)");
        check(selector_is(DOC_PAGE, 0, "#pagea") &&
              selector_is(DOC_PAGE, 1, ".pageb") &&
              selector_is(DOC_PAGE, 2, "p") &&
              declaration_is(DOC_PAGE, 0, "color:red") &&
              declaration_is(DOC_PAGE, 1, "width:10px") &&
              declaration_is(DOC_PAGE, 2, "content:'x'"),
              "page slices name selectors/declarations exactly (record 2 pseudo-stripped)");
        check(selector_is(DOC_CHROME, 0, "span") &&
              selector_is(DOC_CHROME, 1, "*") &&
              declaration_is(DOC_CHROME, 0, "color:green") &&
              declaration_is(DOC_CHROME, 1, "margin:0"),
              "chrome slices name selectors/declarations exactly");
        check(hokka_doc_state_op(DOC_RULE_SEL_OFF, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_RULE_SEL_LEN, DOC_PAGE, 0, 0, 0) == 6 &&
              hokka_doc_state_op(DOC_RULE_DECL_OFF, DOC_PAGE, 0, 0, 0) == 7 &&
              hokka_doc_state_op(DOC_RULE_DECL_LEN, DOC_PAGE, 0, 0, 0) == 9 &&
              hokka_doc_state_op(DOC_RULE_SEL_OFF, DOC_CHROME, 0, 0, 0) == 12 &&
              hokka_doc_state_op(DOC_RULE_SEL_LEN, DOC_CHROME, 0, 0, 0) == 4 &&
              hokka_doc_state_op(DOC_RULE_DECL_OFF, DOC_CHROME, 0, 0, 0) == 17 &&
              hokka_doc_state_op(DOC_RULE_DECL_LEN, DOC_CHROME, 0, 0, 0) == 11,
              "batch-56 range words pin (op 119-122, legacy pin)");
        check(selector_is(DOC_PAGE, 3, "") && declaration_is(DOC_PAGE, 3, "") &&
              selector_is(DOC_CHROME, 2, "") && declaration_is(DOC_CHROME, 2, "") &&
              hokka_doc_state_op(DOC_STATE_RULES, DOC_PAGE, 0, 0, 0) == 3 &&
              hokka_doc_state_op(DOC_STATE_RULES, DOC_CHROME, 0, 0, 0) == 2,
              "at-length index answers empty slices in both docs (op 2 distinguishes)");
        check(!selector_is(DOC_PAGE, 0, "span") && !selector_is(DOC_CHROME, 0, "#pagea") &&
              !declaration_is(DOC_PAGE, 0, "color:green") &&
              !declaration_is(DOC_CHROME, 0, "color:red"),
              "cross-document absence: no record carries the other document's bytes");
    }

    // 2. Selection-independent: the same slices read identically
    //    from either selection.
    {
        (void)hokka_doc_select(DOC_CHROME);
        check(selector_is(DOC_PAGE, 0, "#pagea") &&
              selector_is(DOC_PAGE, 2, "p") &&
              declaration_is(DOC_PAGE, 2, "content:'x'") &&
              selector_is(DOC_CHROME, 0, "span") &&
              declaration_is(DOC_CHROME, 1, "margin:0"),
              "slices identical from chrome selection (selection-independent)");
        (void)hokka_doc_select(DOC_PAGE);
        check(selector_is(DOC_PAGE, 1, ".pageb") &&
              declaration_is(DOC_CHROME, 0, "color:green"),
              "slices identical from page selection (selection-independent)");
    }

    // 3. Routed append-css (text op 13) re-parses the NAMED
    //    document only. Appending `#late{left:2px}` to page mints
    //    record 3 at the probe-verified range (sel 58/5, decl
    //    64/8 — css_buf stood at 58, stylesheet + newline) while
    //    chrome pins exactly. Mirror image: `span{top:1px}` to
    //    chrome from page selection mints record 2 (`span` /
    //    `top:1px`) while page pins exactly.
    {
        (void)hokka_doc_select(DOC_PAGE);
        int64_t len = -1;
        const uint8_t *ret = hokka_doc_state_op_text(
            DOC_TEXT_APPEND_CSS, DOC_PAGE, 0, slice_of("#late{left:2px}"), &len);
        check(ret != NULL && len == 0, "routed page append-css returns empty (pinned)");
        check(hokka_doc_state_op(DOC_STATE_RULES, DOC_PAGE, 0, 0, 0) == 4 &&
              selector_is(DOC_PAGE, 3, "#late") &&
              declaration_is(DOC_PAGE, 3, "left:2px") &&
              hokka_doc_state_op(DOC_RULE_SEL_OFF, DOC_PAGE, 3, 0, 0) == 58 &&
              hokka_doc_state_op(DOC_RULE_SEL_LEN, DOC_PAGE, 3, 0, 0) == 5 &&
              hokka_doc_state_op(DOC_RULE_DECL_OFF, DOC_PAGE, 3, 0, 0) == 64 &&
              hokka_doc_state_op(DOC_RULE_DECL_LEN, DOC_PAGE, 3, 0, 0) == 8 &&
              hokka_doc_state_op(DOC_STATE_CSS_BYTES, DOC_PAGE, 0, 0, 0) == 74,
              "page append mints record 3 (#late/left:2px at 58/5/64/8, css_buf 74)");
        check(selector_is(DOC_PAGE, 0, "#pagea") &&
              selector_is(DOC_PAGE, 2, "p") &&
              declaration_is(DOC_PAGE, 2, "content:'x'") &&
              hokka_doc_state_op(DOC_STATE_RULES, DOC_CHROME, 0, 0, 0) == 2 &&
              selector_is(DOC_CHROME, 0, "span") &&
              declaration_is(DOC_CHROME, 1, "margin:0") &&
              hokka_doc_state_op(DOC_STATE_CSS_BYTES, DOC_CHROME, 0, 0, 0) == chrome_css_bytes0,
              "page append leaves page records 0-2 and all chrome slices pinned");

        ret = hokka_doc_state_op_text(
            DOC_TEXT_APPEND_CSS, DOC_CHROME, 0, slice_of("span{top:1px}"), &len);
        check(ret != NULL && len == 0, "routed chrome append-css returns empty (pinned)");
        check(hokka_doc_state_op(DOC_STATE_RULES, DOC_CHROME, 0, 0, 0) == 3 &&
              selector_is(DOC_CHROME, 2, "span") &&
              declaration_is(DOC_CHROME, 2, "top:1px") &&
              selector_is(DOC_CHROME, 0, "span") &&
              declaration_is(DOC_CHROME, 0, "color:green") &&
              declaration_is(DOC_CHROME, 1, "margin:0"),
              "chrome append mints record 2 (span/top:1px); records 0-1 stand");
        check(hokka_doc_state_op(DOC_STATE_RULES, DOC_PAGE, 0, 0, 0) == 4 &&
              selector_is(DOC_PAGE, 3, "#late") &&
              declaration_is(DOC_PAGE, 0, "color:red") &&
              hokka_doc_state_op(DOC_STATE_CSS_BYTES, DOC_PAGE, 0, 0, 0) == 74,
              "chrome append leaves page slices pinned");
    }

    // 4. Pure-read control: repeated slice reads move no slice,
    //    rule count, stylesheet bytes, node count, or accounted
    //    bytes in either engine.
    {
        uint64_t page_nodes0 = hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0);
        uint64_t chrome_nodes0 = hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0);
        uint64_t page_bytes0 = hokka_ledger_doc_bytes(DOC_PAGE);
        uint64_t chrome_bytes0 = hokka_ledger_doc_bytes(DOC_CHROME);
        uint64_t chrome_css1 = hokka_doc_state_op(DOC_STATE_CSS_BYTES, DOC_CHROME, 0, 0, 0);
        (void)selector_is(DOC_PAGE, 0, "#pagea");
        (void)declaration_is(DOC_PAGE, 3, "left:2px");
        (void)selector_is(DOC_CHROME, 2, "span");
        (void)declaration_is(DOC_CHROME, 2, "top:1px");
        check(selector_is(DOC_PAGE, 0, "#pagea") &&
              selector_is(DOC_PAGE, 1, ".pageb") &&
              selector_is(DOC_PAGE, 2, "p") &&
              selector_is(DOC_PAGE, 3, "#late") &&
              declaration_is(DOC_PAGE, 0, "color:red") &&
              declaration_is(DOC_PAGE, 3, "left:2px") &&
              selector_is(DOC_CHROME, 0, "span") &&
              selector_is(DOC_CHROME, 2, "span") &&
              declaration_is(DOC_CHROME, 0, "color:green") &&
              declaration_is(DOC_CHROME, 2, "top:1px") &&
              hokka_doc_state_op(DOC_STATE_RULES, DOC_PAGE, 0, 0, 0) == 4 &&
              hokka_doc_state_op(DOC_STATE_RULES, DOC_CHROME, 0, 0, 0) == 3 &&
              hokka_doc_state_op(DOC_STATE_CSS_BYTES, DOC_PAGE, 0, 0, 0) == 74 &&
              hokka_doc_state_op(DOC_STATE_CSS_BYTES, DOC_CHROME, 0, 0, 0) == chrome_css1 &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) == page_nodes0 &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) == chrome_nodes0 &&
              hokka_ledger_doc_bytes(DOC_PAGE) == page_bytes0 &&
              hokka_ledger_doc_bytes(DOC_CHROME) == chrome_bytes0,
              "repeated slice reads never mutate slices, counts, bytes or nodes");
    }

    // 5. `dom_reset` (routed LIFE_RESET) clears the records and
    //    the stylesheet in the NAMED document only: op 2/op 49
    //    answer 0 there and text ops 26/27 answer "" at every
    //    index, while the other document pins exactly. Reloads
    //    re-parse fresh bytes in that document only. Mirror image.
    {
        (void)hokka_doc_select(DOC_PAGE);
        uint64_t w = hokka_doc_lifecycle_op(LIFE_RESET, DOC_PAGE, 0, 0, 0);
        check(w == 1, "routed page RESET return stays 1 (pinned)");
        check(hokka_doc_state_op(DOC_STATE_RULES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_STATE_CSS_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              selector_is(DOC_PAGE, 0, "") && declaration_is(DOC_PAGE, 0, "") &&
              selector_is(DOC_PAGE, 3, "") && declaration_is(DOC_PAGE, 3, ""),
              "page closed: no records, no stylesheet bytes, slices answer empty");
        check(hokka_doc_state_op(DOC_STATE_RULES, DOC_CHROME, 0, 0, 0) == 3 &&
              selector_is(DOC_CHROME, 0, "span") &&
              selector_is(DOC_CHROME, 2, "span") &&
              declaration_is(DOC_CHROME, 2, "top:1px") &&
              declaration_is(DOC_CHROME, 0, "color:green"),
              "page reset leaves chrome slices pinned");
        check(legacy_load(kPageHtml) > 0, "page reloads (setup)");
        check(hokka_doc_state_op(DOC_STATE_RULES, DOC_PAGE, 0, 0, 0) == 3 &&
              hokka_doc_state_op(DOC_STATE_CSS_BYTES, DOC_PAGE, 0, 0, 0) == 58 &&
              selector_is(DOC_PAGE, 0, "#pagea") &&
              selector_is(DOC_PAGE, 2, "p") &&
              declaration_is(DOC_PAGE, 2, "content:'x'") &&
              selector_is(DOC_PAGE, 3, ""),
              "reloaded page re-parses fresh slices (appended record gone)");
        check(selector_is(DOC_CHROME, 2, "span") &&
              declaration_is(DOC_CHROME, 2, "top:1px"),
              "page reload leaves chrome slices pinned");

        (void)hokka_doc_select(DOC_CHROME);
        w = hokka_doc_lifecycle_op(LIFE_RESET, DOC_CHROME, 0, 0, 0);
        check(w == 1, "routed chrome RESET return stays 1 (pinned)");
        check(hokka_doc_state_op(DOC_STATE_RULES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_STATE_CSS_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              selector_is(DOC_CHROME, 0, "") && declaration_is(DOC_CHROME, 0, "") &&
              selector_is(DOC_CHROME, 2, ""),
              "chrome closed: no records, no stylesheet bytes, slices answer empty");
        check(selector_is(DOC_PAGE, 0, "#pagea") &&
              declaration_is(DOC_PAGE, 0, "color:red") &&
              hokka_doc_state_op(DOC_STATE_RULES, DOC_PAGE, 0, 0, 0) == 3,
              "chrome reset leaves page slices pinned");
        check(legacy_load(kChromeHtml) > 0, "chrome reloads (setup)");
        check(hokka_doc_state_op(DOC_STATE_RULES, DOC_CHROME, 0, 0, 0) == 2 &&
              selector_is(DOC_CHROME, 0, "span") &&
              selector_is(DOC_CHROME, 1, "*") &&
              declaration_is(DOC_CHROME, 1, "margin:0") &&
              selector_is(DOC_CHROME, 2, ""),
              "reloaded chrome re-parses fresh slices (appended record gone)");
        (void)hokka_doc_select(DOC_PAGE);
    }

    // 6. Legacy pin + refusals: numeric ops 2/49/119-122 and text
    //    op 13 stand untouched (re-pinned in legs 1/3/5); unknown
    //    doc_id answers "" for both slice ops, an unknown text op
    //    (999) answers "" from either document, a far-out-of-range
    //    index answers ""; none of the refusals mutates anything
    //    (all slices, both counts, both stylesheet lengths and
    //    both accounted bytes pinned across them).
    {
        uint64_t page_nodes = hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0);
        uint64_t chrome_nodes = hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0);
        uint64_t page_css = hokka_doc_state_op(DOC_STATE_CSS_BYTES, DOC_PAGE, 0, 0, 0);
        uint64_t chrome_css = hokka_doc_state_op(DOC_STATE_CSS_BYTES, DOC_CHROME, 0, 0, 0);
        uint64_t page_bytes = hokka_ledger_doc_bytes(DOC_PAGE);
        uint64_t chrome_bytes = hokka_ledger_doc_bytes(DOC_CHROME);
        check(hokka_doc_state_op(DOC_RULE_SEL_OFF, DOC_PAGE, 1, 0, 0) == 17 &&
              hokka_doc_state_op(DOC_RULE_DECL_LEN, DOC_PAGE, 1, 0, 0) == 10 &&
              hokka_doc_state_op(DOC_RULE_SEL_OFF, DOC_CHROME, 1, 0, 0) == 30 &&
              hokka_doc_state_op(DOC_RULE_DECL_LEN, DOC_CHROME, 1, 0, 0) == 8 &&
              hokka_doc_state_op(DOC_STATE_CSS_BYTES, DOC_PAGE, 0, 0, 0) == 58,
              "batch-56 range words and op 49 stand untouched (legacy pin)");
        check(selector_is(DOC_UNKNOWN, 0, "") &&
              declaration_is(DOC_UNKNOWN, 0, "") &&
              selector_is(DOC_UNKNOWN, 4242, ""),
              "text ops 26/27 with unknown doc_id answer empty");
        check(rule_slice_is(999, DOC_PAGE, 0, "") &&
              rule_slice_is(999, DOC_CHROME, 0, ""),
              "unknown text op 999 answers empty from either document");
        check(selector_is(DOC_PAGE, 4242, "") &&
              declaration_is(DOC_PAGE, 4242, "") &&
              selector_is(DOC_CHROME, 4242, ""),
              "far-out-of-range index answers empty slices");
        check(selector_is(DOC_PAGE, 0, "#pagea") &&
              selector_is(DOC_PAGE, 2, "p") &&
              declaration_is(DOC_PAGE, 2, "content:'x'") &&
              selector_is(DOC_CHROME, 0, "span") &&
              declaration_is(DOC_CHROME, 1, "margin:0") &&
              hokka_doc_state_op(DOC_STATE_RULES, DOC_PAGE, 0, 0, 0) == 3 &&
              hokka_doc_state_op(DOC_STATE_RULES, DOC_CHROME, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_STATE_CSS_BYTES, DOC_PAGE, 0, 0, 0) == page_css &&
              hokka_doc_state_op(DOC_STATE_CSS_BYTES, DOC_CHROME, 0, 0, 0) == chrome_css &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) == page_nodes &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) == chrome_nodes &&
              hokka_ledger_doc_bytes(DOC_PAGE) == page_bytes &&
              hokka_ledger_doc_bytes(DOC_CHROME) == chrome_bytes,
              "unknown-doc/op/index slice reads mutate no slices, counts, bytes or nodes");
    }

    printf("RESULT %s\n", g_fail ? "FAIL" : "PASS");
    return g_fail ? 1 : 0;
}
