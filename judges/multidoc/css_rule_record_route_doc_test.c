// ============================================================================
// judges/multidoc/css_rule_record_route_doc_test.c — the CSS rule
//                              records resolve in the named
//                              document (batch 56)
// ============================================================================
//
// WHY
//   #206 stage 1: every earlier batch routed a named-document READ
//   of some per-document state, but the `CssRule` records
//   themselves (core/types.goose: sel_off, sel_len, decl_off,
//   decl_len, spec, order, layer_order, pseudo) still have NO
//   direct read. Batch 47 routed only the rule COUNT (op 2), and
//   no text-multiplex op answers a rule's selector or declaration
//   slice (the stylesheet bytes ride `css_buf`, op 49 answers only
//   its length), so a trusted host composing page+chrome under one
//   selection cannot audit either document's parsed rules — which
//   selector a record carries, its specificity (the cascade's own
//   `spec` word), its source order, or its @layer priority —
//   without switching selection and re-deriving offsets from the
//   raw stylesheet bytes. The eight fields ride the batch-16
//   numeric document-state multiplex as eight new ops (no new
//   export, no widening of any pinned op, no signature change),
//   keyed by the record index in arg1 (the batch-16 op-28 /
//   batch-53/54/55 precedent):
//       op 119 -> `css_rules[arg1].sel_off` (selector start in
//                 `css_buf`, stamped by `parse_css_range`,
//                 core/css.goose)
//       op 120 -> `css_rules[arg1].sel_len` (selector length;
//                 the pseudo-element suffix is already stripped —
//                 core/css.goose trims `::before`/`::after` and the
//                 single-colon spellings before stamping)
//       op 121 -> `css_rules[arg1].decl_off` (declaration-block
//                 start in `css_buf`, the raw index just past `{`)
//       op 122 -> `css_rules[arg1].decl_len` (declaration-block
//                 length, closing `}` excluded)
//       op 123 -> `css_rules[arg1].spec` (the simplified cascade
//                 specificity: #id=100, .class=10, tag=1, pseudo
//                 element +1 — core/css.goose)
//       op 124 -> `css_rules[arg1].order` (source-order stamp,
//                 counting from 0 across the document's sheets;
//                 @media/@supports bodies that do not match stamp
//                 nothing and consume no order)
//       op 125 -> `css_rules[arg1].layer_order` (the 0-based
//                 @layer priority from `intern_css_layer`, or
//                 NONE_U32 (4294967295) for an unlayered rule —
//                 the raw-residue idiom of batch 52/55)
//       op 126 -> `css_rules[arg1].pseudo` (0 none, 1 ::before,
//                 2 ::after)
//   Ops 119-126 are the next free slots after op 118 DOM_DENSE
//   (batch 55); ops 0-118 keep their exact semantics (pinned by
//   the batch-14/16-55 judges and re-pinned here for ops 0/2/49).
//   Record 0 of each document is read back from the opposite
//   selection. An out-of-range index answers 0 for every field
//   op — including op 125, so a closed document answers 0 eight
//   times over rather than NONE_U32 eight times over; an unknown
//   doc_id answers 0; an unknown op answers 0; none of the three
//   mutates either engine (reading a record writes nothing — in
//   particular the reads never re-parse the stylesheet, so
//   `css_buf` length and accounted bytes stand). The trusted host
//   API only: no `__hk_*` prim exposes `hokka_doc_state_op` (#19,
//   grep-verified in host/js_prims.c).
//
// WHAT
//   Loads disjoint documents side by side (page: `#pagea{...}` +
//   `.pageb{...}` + `p::before{...}`; chrome: `@layer base{...}` +
//   `*{...}`), then requires, from EITHER selection:
//   - ops 119-126 name each document's records with slice
//     arithmetic that lands exactly on the fixture's selector and
//     declaration bytes (the `css_buf` is the style element's text
//     plus one appended newline, so offsets are deterministic):
//     lengths and the pseudo-stripped selector are the parse
//     stamps;
//   - the cascade words pin per document: page record 0 spec=100
//     order=0 layer NONE_U32 pseudo=0; page record 1 spec=10
//     order=1; page record 2 (::before) spec=2 order=2 pseudo=1
//     with sel_len excluding the suffix; chrome record 0 (inside
//     @layer base) spec=1 order=0 layer_order=0; chrome record 1
//     (`*`) spec=0 order=1 layer NONE_U32 — each document's stamps
//     leave the other's untouched;
//   - selection-independent: the eight fields read identically
//     from the other document's selection;
//   - `dom_reset` (routed LIFE_RESET) clears the records in the
//     NAMED document only: op 2 answers 0 there and every field
//     op answers 0 (no record 0 — op 125 answers 0, not
//     NONE_U32), while the other document's records pin exactly;
//     reloads re-parse fresh records in that document only (a
//     re-parse also clears `css_layers`/`font_faces`, so chrome
//     record 1 returns to NONE_U32 layer after reload);
//   - pure-read control: repeated reads move no field, rule
//     count, stylesheet bytes, or accounted bytes in either
//     engine;
//   - unknown doc_id / unknown op / out-of-range index answer 0
//     (ops 119-126 + op 999) and mutate nothing;
//   - legacy pin: ops 0/2/49 stand untouched; no `__hk_*` prim
//     exposes `hokka_doc_state_op` (#19, grep-verified in
//     host/js_prims.c).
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

#define NONE_U32 4294967295u

// Batch-18 routed lifecycle op used here: reset (numeric).
#define LIFE_RESET 0u

// Batch-16/47 pinned reads re-pinned here (legacy pin leg).
#define DOC_NODE_COUNT  0u
#define DOC_STATE_RULES 2u
#define DOC_STATE_CSS_BYTES 49u

// Batch-56 CSS rule record fields: 119 sel_off, 120 sel_len,
// 121 decl_off, 122 decl_len, 123 spec, 124 order,
// 125 layer_order, 126 pseudo (arg1 = index).
#define DOC_RULE_SEL_OFF    119u
#define DOC_RULE_SEL_LEN    120u
#define DOC_RULE_DECL_OFF   121u
#define DOC_RULE_DECL_LEN   122u
#define DOC_RULE_SPEC       123u
#define DOC_RULE_ORDER      124u
#define DOC_RULE_LAYER      125u
#define DOC_RULE_PSEUDO     126u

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

// One CSS rule record read through ops 119-126.
typedef struct {
    uint64_t sel_off;
    uint64_t sel_len;
    uint64_t decl_off;
    uint64_t decl_len;
    uint64_t spec;
    uint64_t order;
    uint64_t layer_order;
    uint64_t pseudo;
} RuleRecord;

// Reads record `idx` of `doc_id` through ops 119-126.
static RuleRecord rule_record(uint32_t doc_id, uint32_t idx) {
    RuleRecord record;
    record.sel_off = hokka_doc_state_op(DOC_RULE_SEL_OFF, doc_id, idx, 0, 0);
    record.sel_len = hokka_doc_state_op(DOC_RULE_SEL_LEN, doc_id, idx, 0, 0);
    record.decl_off = hokka_doc_state_op(DOC_RULE_DECL_OFF, doc_id, idx, 0, 0);
    record.decl_len = hokka_doc_state_op(DOC_RULE_DECL_LEN, doc_id, idx, 0, 0);
    record.spec = hokka_doc_state_op(DOC_RULE_SPEC, doc_id, idx, 0, 0);
    record.order = hokka_doc_state_op(DOC_RULE_ORDER, doc_id, idx, 0, 0);
    record.layer_order = hokka_doc_state_op(DOC_RULE_LAYER, doc_id, idx, 0, 0);
    record.pseudo = hokka_doc_state_op(DOC_RULE_PSEUDO, doc_id, idx, 0, 0);
    return record;
}

// True when two rule records are field-equal.
static int rule_eq(RuleRecord a, RuleRecord b) {
    return a.sel_off == b.sel_off && a.sel_len == b.sel_len &&
           a.decl_off == b.decl_off && a.decl_len == b.decl_len &&
           a.spec == b.spec && a.order == b.order &&
           a.layer_order == b.layer_order && a.pseudo == b.pseudo;
}

// True when record `idx` of `doc_id` equals the eight expected fields.
static int rule_is(uint32_t doc_id, uint32_t idx, uint64_t sel_off,
                   uint64_t sel_len, uint64_t decl_off, uint64_t decl_len,
                   uint64_t spec, uint64_t order, uint64_t layer_order,
                   uint64_t pseudo) {
    RuleRecord record = rule_record(doc_id, idx);
    return record.sel_off == sel_off && record.sel_len == sel_len &&
           record.decl_off == decl_off && record.decl_len == decl_len &&
           record.spec == spec && record.order == order &&
           record.layer_order == layer_order && record.pseudo == pseudo;
}

// Disjoint fixtures. Page stylesheet (the css_buf verbatim):
//   "#pagea{color:red}.pageb{width:10px}p::before{content:'x'}"
//   offsets: #pagea@0 len6 decl@7 "color:red" len9; } @16;
//   .pageb@17 len6 decl@24 "width:10px" len10; } @34;
//   p::before@35 sel "p" len1 (suffix stripped) decl@44
//   "content:'x'" len11. Specs 100/10/2 (tag 1 + pseudo 1),
//   orders 0/1/2, all unlayered (NONE_U32), pseudos 0/0/1.
// Chrome stylesheet:
//   "@layer base{span{color:green}}*{margin:0}"
//   offsets: @layer...{ @11; span@12 len4 decl@17 "color:green"
//   len11; }} @28/@29; *@30 len1 decl@32 "margin:0" len8.
//   Record 0 spec=1 order=0 layer_order=0; record 1 spec=0
//   order=1 layer NONE_U32.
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

    // 1. Page and chrome side by side (legacy loads under each
    //    selection — fixture setup). Every record field pins
    //    exactly, from page selection.
    {
        (void)hokka_doc_select(DOC_PAGE);
        (void)legacy_load(kPageHtml);
        (void)hokka_doc_select(DOC_CHROME);
        (void)legacy_load(kChromeHtml);
        (void)hokka_doc_select(DOC_PAGE);
        check(hokka_doc_state_op(DOC_STATE_RULES, DOC_PAGE, 0, 0, 0) == 3 &&
              hokka_doc_state_op(DOC_STATE_RULES, DOC_CHROME, 0, 0, 0) == 2,
              "op 2 counts three page records and two chrome records (setup pin)");
        check(rule_is(DOC_PAGE, 0, 0, 6, 7, 9, 100, 0, NONE_U32, 0) &&
              rule_is(DOC_PAGE, 1, 17, 6, 24, 10, 10, 1, NONE_U32, 0) &&
              rule_is(DOC_PAGE, 2, 35, 1, 44, 11, 2, 2, NONE_U32, 1),
              "page records pin: offsets/lengths, spec 100/10/2, orders 0/1/2, before pseudo");
        check(rule_is(DOC_CHROME, 0, 12, 4, 17, 11, 1, 0, 0, 0) &&
              rule_is(DOC_CHROME, 1, 30, 1, 32, 8, 0, 1, NONE_U32, 0),
              "chrome records pin: layered span (layer 0) then unlayered universal");
    }

    // 2. Selection-independent: the same records read identically
    //    from either selection.
    {
        RuleRecord page0 = rule_record(DOC_PAGE, 0);
        RuleRecord page2 = rule_record(DOC_PAGE, 2);
        RuleRecord chrome0 = rule_record(DOC_CHROME, 0);
        (void)hokka_doc_select(DOC_CHROME);
        check(rule_eq(rule_record(DOC_PAGE, 0), page0) &&
              rule_eq(rule_record(DOC_PAGE, 2), page2) &&
              rule_eq(rule_record(DOC_CHROME, 0), chrome0),
              "records identical from chrome selection (selection-independent)");
        (void)hokka_doc_select(DOC_PAGE);
        check(rule_eq(rule_record(DOC_PAGE, 0), page0) &&
              rule_eq(rule_record(DOC_PAGE, 2), page2) &&
              rule_eq(rule_record(DOC_CHROME, 0), chrome0),
              "records identical from page selection (selection-independent)");
    }

    // 3. Pure-read control: repeated reads move no field, rule
    //    count, stylesheet bytes, or accounted bytes in either
    //    engine.
    {
        RuleRecord page0 = rule_record(DOC_PAGE, 0);
        RuleRecord page2 = rule_record(DOC_PAGE, 2);
        RuleRecord chrome0 = rule_record(DOC_CHROME, 0);
        RuleRecord chrome1 = rule_record(DOC_CHROME, 1);
        uint64_t page_nodes0 = hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0);
        uint64_t chrome_nodes0 = hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0);
        uint64_t page_bytes0 = hokka_ledger_doc_bytes(DOC_PAGE);
        uint64_t chrome_bytes0 = hokka_ledger_doc_bytes(DOC_CHROME);
        (void)rule_record(DOC_PAGE, 0);
        (void)rule_record(DOC_CHROME, 1);
        (void)rule_record(DOC_PAGE, 2);
        check(rule_eq(rule_record(DOC_PAGE, 0), page0) &&
              rule_eq(rule_record(DOC_PAGE, 2), page2) &&
              rule_eq(rule_record(DOC_CHROME, 0), chrome0) &&
              rule_eq(rule_record(DOC_CHROME, 1), chrome1) &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) == page_nodes0 &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) == chrome_nodes0 &&
              hokka_ledger_doc_bytes(DOC_PAGE) == page_bytes0 &&
              hokka_ledger_doc_bytes(DOC_CHROME) == chrome_bytes0 &&
              hokka_doc_state_op(DOC_STATE_RULES, DOC_PAGE, 0, 0, 0) == 3 &&
              hokka_doc_state_op(DOC_STATE_RULES, DOC_CHROME, 0, 0, 0) == 2,
              "repeated record reads never mutate fields, nodes, counts or bytes");
    }

    // 4. `dom_reset` (routed LIFE_RESET) clears the records in the
    //    NAMED document only: op 2 answers 0 there and every field
    //    op answers 0 (no record 0 — op 125 answers 0, not
    //    NONE_U32), while the other document's records pin
    //    exactly; a reload re-parses fresh records in that
    //    document only.
    {
        (void)hokka_doc_select(DOC_PAGE);
        RuleRecord chrome0 = rule_record(DOC_CHROME, 0);
        RuleRecord chrome1 = rule_record(DOC_CHROME, 1);
        uint64_t w = hokka_doc_lifecycle_op(LIFE_RESET, DOC_PAGE, 0, 0, 0);
        check(w == 1, "routed page RESET return stays 1 (pinned)");
        check(hokka_doc_state_op(DOC_STATE_RULES, DOC_PAGE, 0, 0, 0) == 0 &&
              rule_is(DOC_PAGE, 0, 0, 0, 0, 0, 0, 0, 0, 0) &&
              rule_is(DOC_PAGE, 1, 0, 0, 0, 0, 0, 0, 0, 0),
              "page reset: no records (all field ops 0, layer 0 not NONE_U32)");
        check(rule_eq(rule_record(DOC_CHROME, 0), chrome0) &&
              rule_eq(rule_record(DOC_CHROME, 1), chrome1) &&
              hokka_doc_state_op(DOC_STATE_RULES, DOC_CHROME, 0, 0, 0) == 2,
              "page reset leaves chrome records fully pinned");
        (void)legacy_load(kPageHtml);
        check(rule_is(DOC_PAGE, 0, 0, 6, 7, 9, 100, 0, NONE_U32, 0) &&
              rule_is(DOC_PAGE, 2, 35, 1, 44, 11, 2, 2, NONE_U32, 1) &&
              hokka_doc_state_op(DOC_STATE_RULES, DOC_PAGE, 0, 0, 0) == 3,
              "reloaded page re-parses fresh records with pinned stamps");
        check(rule_eq(rule_record(DOC_CHROME, 0), chrome0) &&
              rule_eq(rule_record(DOC_CHROME, 1), chrome1),
              "page reload leaves chrome records pinned");

        (void)hokka_doc_select(DOC_CHROME);
        RuleRecord page0 = rule_record(DOC_PAGE, 0);
        RuleRecord page2 = rule_record(DOC_PAGE, 2);
        w = hokka_doc_lifecycle_op(LIFE_RESET, DOC_CHROME, 0, 0, 0);
        check(w == 1, "routed chrome RESET return stays 1 (pinned)");
        check(hokka_doc_state_op(DOC_STATE_RULES, DOC_CHROME, 0, 0, 0) == 0 &&
              rule_is(DOC_CHROME, 0, 0, 0, 0, 0, 0, 0, 0, 0) &&
              rule_is(DOC_CHROME, 1, 0, 0, 0, 0, 0, 0, 0, 0),
              "chrome reset: no records (all field ops 0, layer 0 not NONE_U32)");
        check(rule_eq(rule_record(DOC_PAGE, 0), page0) &&
              rule_eq(rule_record(DOC_PAGE, 2), page2) &&
              hokka_doc_state_op(DOC_STATE_RULES, DOC_PAGE, 0, 0, 0) == 3,
              "chrome reset leaves page records fully pinned");
        (void)legacy_load(kChromeHtml);
        check(rule_is(DOC_CHROME, 0, 12, 4, 17, 11, 1, 0, 0, 0) &&
              rule_is(DOC_CHROME, 1, 30, 1, 32, 8, 0, 1, NONE_U32, 0) &&
              hokka_doc_state_op(DOC_STATE_RULES, DOC_CHROME, 0, 0, 0) == 2,
              "reloaded chrome re-parses fresh records (layer re-interned at 0)");
        check(rule_eq(rule_record(DOC_PAGE, 0), page0) &&
              rule_eq(rule_record(DOC_PAGE, 2), page2),
              "chrome reload leaves page records pinned");
        (void)hokka_doc_select(DOC_PAGE);
    }

    // 5. Legacy pin: ops 0/2/49 stand untouched. Unknown doc_id
    //    answers 0 for all eight field ops, an unknown op answers
    //    0 from either document, and an out-of-range record index
    //    answers 0 for every field; none of the three mutates
    //    anything (all records, both counts and both accounted
    //    bytes pinned).
    {
        check(hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) > 0 &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) > 0 &&
              hokka_doc_state_op(DOC_STATE_RULES, DOC_PAGE, 0, 0, 0) == 3 &&
              hokka_doc_state_op(DOC_STATE_RULES, DOC_CHROME, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_STATE_CSS_BYTES, DOC_PAGE, 0, 0, 0) == 58 &&
              hokka_doc_state_op(DOC_STATE_CSS_BYTES, DOC_CHROME, 0, 0, 0) == 42,
              "batch-16/47/48 pinned reads stand (node counts, rule counts, css bytes)");
        RuleRecord page0 = rule_record(DOC_PAGE, 0);
        RuleRecord chrome0 = rule_record(DOC_CHROME, 0);
        uint64_t page_count = hokka_doc_state_op(DOC_STATE_RULES, DOC_PAGE, 0, 0, 0);
        uint64_t chrome_count = hokka_doc_state_op(DOC_STATE_RULES, DOC_CHROME, 0, 0, 0);
        uint64_t page_bytes = hokka_ledger_doc_bytes(DOC_PAGE);
        uint64_t chrome_bytes = hokka_ledger_doc_bytes(DOC_CHROME);
        check(hokka_doc_state_op(DOC_RULE_SEL_OFF, DOC_UNKNOWN, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_RULE_SEL_LEN, DOC_UNKNOWN, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_RULE_DECL_OFF, DOC_UNKNOWN, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_RULE_DECL_LEN, DOC_UNKNOWN, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_RULE_SPEC, DOC_UNKNOWN, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_RULE_ORDER, DOC_UNKNOWN, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_RULE_LAYER, DOC_UNKNOWN, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_RULE_PSEUDO, DOC_UNKNOWN, 0, 0, 0) == 0,
              "ops 119-126 with unknown doc_id answer 0");
        check(hokka_doc_state_op(999, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(999, DOC_CHROME, 0, 0, 0) == 0,
              "doc_state_op with unknown op answers 0");
        check(rule_is(DOC_PAGE, 999, 0, 0, 0, 0, 0, 0, 0, 0) &&
              rule_is(DOC_CHROME, 999, 0, 0, 0, 0, 0, 0, 0, 0) &&
              rule_is(DOC_PAGE, (uint32_t)page_count, 0, 0, 0, 0, 0, 0, 0, 0),
              "out-of-range record indices answer 0 for every field op");
        check(rule_eq(rule_record(DOC_PAGE, 0), page0) &&
              rule_eq(rule_record(DOC_CHROME, 0), chrome0) &&
              hokka_doc_state_op(DOC_STATE_RULES, DOC_PAGE, 0, 0, 0) == page_count &&
              hokka_doc_state_op(DOC_STATE_RULES, DOC_CHROME, 0, 0, 0) == chrome_count &&
              hokka_ledger_doc_bytes(DOC_PAGE) == page_bytes &&
              hokka_ledger_doc_bytes(DOC_CHROME) == chrome_bytes,
              "unknown-doc/op/index reads mutate no records, counts or bytes");
    }

    (void)NONE_U32;
    if (g_fail) {
        printf("RESULT FAIL\n");
        return 1;
    }
    printf("RESULT PASS\n");
    return 0;
}
