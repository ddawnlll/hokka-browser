// ============================================================================
// judges/multidoc/attr_record_route_doc_test.c — the Attr-family
//                              records resolve in the named
//                              document (batch 58)
// ============================================================================
//
// WHY
//   #206 stage 1: every earlier batch routed a named-document READ
//   of some per-document state, but the `Attr`-family records
//   still have NO direct numeric read:
//       eng.ext_css      Attr[>..]   (external stylesheet hrefs)
//       eng.font_faces   Attr[>..]   (@font-face family/src)
//       eng.css_layers   Attr[>..]   (interned @layer names)
//       eng.css_var_names/eng.css_var_vals Attr[>..] (lockstep rows)
//       eng.atom_spans   StrSpan[>..] (interned attr names)
//   Batches 16/47/48 routed only the COUNTS (numeric ops 3/4/6/53/
//   54/55/56) and the batch-16 text multiplex the ext-css href /
//   font-face family+src / script src+code SLICES (text ops
//   1/2/3/4/5), but those two families' numeric stamps (name_off/
//   name_len/val_off/val_len) and the remaining three record
//   families had NO field read at all, so a trusted host composing
//   page+chrome under one selection cannot audit either
//   document's parsed stylesheet links, font faces, layer names,
//   custom-property rows, or atom interning without switching
//   selection and re-deriving offsets from the raw arena bytes.
//   The fields ride the batch-16 numeric document-state multiplex
//   as new ops (no new export, no widening of any pinned op, no
//   signature change), keyed by the record index in arg1 (the
//   batch-16 op-28 / batch-53..57 precedent):
//       ops 133-136 -> `ext_css[arg1]` name_off/name_len/
//                      val_off/val_len (name a zero stamp: the
//                      record stores only the href in val_*)
//       ops 137-140 -> `font_faces[arg1]` name_off/name_len/
//                      val_off/val_len (family in name_*,
//                      url(...) in val_*)
//       ops 141-144 -> `scripts[arg1]` name_off/name_len/
//                      val_off/val_len (src URL in name_*,
//                      inline code in val_*)
//       ops 145-148 -> `css_layers[arg1]` name_off/name_len/
//                      val_off/val_len (name a 0/0 stamp)
//       ops 149-152 -> `css_var_names[arg1]` name_off/name_len/
//                      val_off/val_len (name slice in val_*)
//       ops 153-156 -> `css_var_vals[arg1]` name_off/name_len/
//                      val_off/val_len (value slice in val_*)
//       ops 157-158 -> `atom_spans[arg1]` start/len (slice in
//                      `atom_bytes`)
//   Ops 133-158 are the next free slots after op 132 sys_len
//   (batch 57); ops 0-132 keep their exact semantics (pinned by
//   the batch-14/16-57 judges and re-pinned here for ops
//   0/3/4/6/53/54/55/56). Record 0 of each document is read back
//   from the opposite selection. An out-of-range index answers 0
//   for every field op, so a closed document answers 0 twenty-six
//   times over; an unknown doc_id answers 0; an unknown op
//   answers 0; none of the three mutates either engine (reading a
//   record writes nothing — in particular the reads never
//   re-parse, so arena lengths and accounted bytes stand). The
//   trusted host API only: no `__hk_*` prim exposes
//   `hokka_doc_state_op` (#19, grep-verified in host/js_prims.c).
//
// WHAT
//   Loads disjoint documents side by side (page: one stylesheet
//   link, one @font-face with one url(), one external + one
//   inline script, one @layer name, one :root custom property,
//   one custom (non-well-known) attribute name; chrome: the same
//   shapes with disjoint values), then requires, from EITHER
//   selection:
//   - ops 133-158 name each document's records with slice
//     arithmetic that lands exactly on the fixture bytes: the
//     ext-css/font-face/script text slices (text ops 1-5) equal,
//     the zero stamps sit exactly where the writers put them,
//     the script flag pair (op 28) pins in lockstep, the layer
//     record's name_len is the interned name's length with the
//     batch-56 rule's layer_order pointing at it, the css-var
//     name/value records form one lockstep pair whose value is
//     the fixture's, and the custom atom answers its index
//     (count-1) with start/len matching its bytes in `atom_bytes`
//     (op 63 length deltas against each other document);
//   - selection-independent: the twenty-six fields read
//     identically from the other document's selection;
//   - `dom_reset` (routed LIFE_RESET) clears the records in the
//     NAMED document only: ops 3/4/6/53 answer 0 there and every
//     ext-css/font-face/script/layer field op answers 0, while
//     the other document's records pin exactly; reloads re-parse
//     fresh records in that document only. The css-var rows are
//     NOT cleared by `dom_reset` (batch-48 pin, cleared only
//     inside the style recompute): a closed document keeps
//     reporting its last cascade rows exactly (stamps into the
//     cleared arena). The atom table IS cleared by `dom_reset`
//     (core/dom.goose: atom_spans/atom_bytes cleared; re-seeded
//     by the next parse): a closed document answers 0 for every
//     atom op and op 56 answers 0, until a reload re-seeds.
//   - pure-read control: repeated reads move no field, collection
//     count, stylesheet bytes, or accounted bytes in either
//     engine;
//   - unknown doc_id / unknown op / out-of-range index answer 0
//     (ops 133-158 + op 999) and mutate nothing;
//   - legacy pin: ops 0/3/4/6/53/54/55/56 stand untouched; no
//     `__hk_*` prim exposes `hokka_doc_state_op` (#19,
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

// Batch-16/47/48 pinned reads re-pinned here (legacy pin leg).
#define DOC_NODE_COUNT       0u
#define DOC_STATE_SCRIPTS    3u
#define DOC_STATE_EXT_CSS    4u
#define DOC_STATE_FONT_FACES 6u
#define DOC_STATE_LAYERS     53u
#define DOC_STATE_VAR_NAMES  54u
#define DOC_STATE_VAR_VALS   55u
#define DOC_STATE_ATOMS      56u
#define DOC_STATE_ATOM_BYTES 63u
#define DOC_SCRIPT_FLAG      28u

// Batch-58 Attr-family record fields (arg1 = index): 133-136
// ext_css name_off/name_len/val_off/val_len, 137-140 font_faces
// ditto, 141-144 scripts ditto, 145-148 css_layers ditto,
// 149-152 css_var_names ditto, 153-156 css_var_vals ditto,
// 157-158 atom_spans start/len.
#define DOC_EXT_NAME_OFF  133u
#define DOC_EXT_NAME_LEN  134u
#define DOC_EXT_VAL_OFF   135u
#define DOC_EXT_VAL_LEN   136u
#define DOC_FF_NAME_OFF   137u
#define DOC_FF_NAME_LEN   138u
#define DOC_FF_VAL_OFF    139u
#define DOC_FF_VAL_LEN    140u
#define DOC_SCR_NAME_OFF  141u
#define DOC_SCR_NAME_LEN  142u
#define DOC_SCR_VAL_OFF   143u
#define DOC_SCR_VAL_LEN   144u
#define DOC_LAYER_NAME_OFF 145u
#define DOC_LAYER_NAME_LEN 146u
#define DOC_LAYER_VAL_OFF  147u
#define DOC_LAYER_VAL_LEN  148u
#define DOC_VARNAME_NAME_OFF 149u
#define DOC_VARNAME_NAME_LEN 150u
#define DOC_VARNAME_VAL_OFF  151u
#define DOC_VARNAME_VAL_LEN  152u
#define DOC_VARVAL_NAME_OFF  153u
#define DOC_VARVAL_NAME_LEN  154u
#define DOC_VARVAL_VAL_OFF   155u
#define DOC_VARVAL_VAL_LEN   156u
#define DOC_ATOM_START 157u
#define DOC_ATOM_LEN   158u

// Batch-16 text ops pinned here (slice binding legs): 1 ext-css
// href, 2 script src, 3 script code, 4 font-face family,
// 5 font-face src (arg1 = index).
#define DOC_TEXT_EXT_CSS      1u
#define DOC_TEXT_SCRIPT_SRC   2u
#define DOC_TEXT_SCRIPT_CODE  3u
#define DOC_TEXT_FONT_FAMILY  4u
#define DOC_TEXT_FONT_SRC     5u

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

// One Attr record read through four consecutive ops (base..base+3).
typedef struct {
    uint64_t name_off;
    uint64_t name_len;
    uint64_t val_off;
    uint64_t val_len;
} AttrRecord;

// Reads record `idx` of `doc_id` through ops `base..base+3`.
static AttrRecord attr_record(uint32_t doc_id, uint32_t idx, uint32_t base) {
    AttrRecord record;
    record.name_off = hokka_doc_state_op(base, doc_id, idx, 0, 0);
    record.name_len = hokka_doc_state_op(base + 1, doc_id, idx, 0, 0);
    record.val_off = hokka_doc_state_op(base + 2, doc_id, idx, 0, 0);
    record.val_len = hokka_doc_state_op(base + 3, doc_id, idx, 0, 0);
    return record;
}

// True when two Attr records are field-equal.
static int attr_eq(AttrRecord a, AttrRecord b) {
    return a.name_off == b.name_off && a.name_len == b.name_len &&
           a.val_off == b.val_off && a.val_len == b.val_len;
}

// True when record `idx` of `doc_id` equals the four expected fields.
static int attr_is(uint32_t doc_id, uint32_t idx, uint32_t base,
                   uint64_t name_off, uint64_t name_len,
                   uint64_t val_off, uint64_t val_len) {
    AttrRecord record = attr_record(doc_id, idx, base);
    return record.name_off == name_off && record.name_len == name_len &&
           record.val_off == val_off && record.val_len == val_len;
}

// One atom span read through ops 157-158.
typedef struct {
    uint64_t start;
    uint64_t len;
} AtomRecord;

// Reads atom `idx` of `doc_id` through ops 157-158.
static AtomRecord atom_record(uint32_t doc_id, uint32_t idx) {
    AtomRecord record;
    record.start = hokka_doc_state_op(DOC_ATOM_START, doc_id, idx, 0, 0);
    record.len = hokka_doc_state_op(DOC_ATOM_LEN, doc_id, idx, 0, 0);
    return record;
}

// True when two atom spans are field-equal.
static int atom_eq(AtomRecord a, AtomRecord b) {
    return a.start == b.start && a.len == b.len;
}

// True when atom `idx` of `doc_id` equals the expected fields.
static int atom_is(uint32_t doc_id, uint32_t idx, uint64_t start, uint64_t len) {
    AtomRecord record = atom_record(doc_id, idx);
    return record.start == start && record.len == len;
}

// Reads a batch-16 text slice of `doc_id` (arg1 index) into `out`
// (NUL-terminated copy); true when the slice equals `want`.
static int text_is(uint32_t op, uint32_t doc_id, uint32_t idx,
                   const char *want) {
    int64_t slen = 0;
    const uint8_t *ptr = hokka_doc_state_op_text(
        op, doc_id, idx, slice_of(""), &slen);
    return ptr != NULL && slen == (int64_t)strlen(want) &&
           memcmp(ptr, want, (size_t)slen) == 0;
}

// Disjoint fixtures. Page carries: a stylesheet link, a
// @font-face (family PageFont, src page.woff2), one external
// script (page.js) + one inline script (pageInline()), one
// @layer pagebase rule, one :root custom property (--pagehue:
// red), and one custom attribute (data-page-attr) so exactly one
// custom atom is interned past the 52 seeds. Chrome mirrors the
// shapes with disjoint values (chrome.css / ChromeFont /
// chrome.woff2 / chrome.js / chromeInline() / @layer chromebase /
// --chromehue: blue / data-chrome-attr). Titles name only
// themselves (slice binding).
static const char kPageHtml[] =
    "<!doctype html><html><head><title>page-attrs</title>"
    "<link rel=stylesheet href=page.css>"
    "<style>@font-face{font-family:PageFont;src:url(page.woff2)}"
    "@layer pagebase{div{color:red}}"
    ":root{--pagehue:red}</style>"
    "<script src=page.js></script>"
    "<script>pageInline()</script>"
    "</head><body><div data-page-attr=x>hi</div></body></html>";
static const char kChromeHtml[] =
    "<!doctype html><html><head><title>chrome-attrs</title>"
    "<link rel=stylesheet href=chrome.css>"
    "<style>@font-face{font-family:ChromeFont;src:url(chrome.woff2)}"
    "@layer chromebase{span{color:blue}}"
    ":root{--chromehue:blue}</style>"
    "<script src=chrome.js></script>"
    "<script>chromeInline()</script>"
    "</head><body><span data-chrome-attr=y>x</span></body></html>";

static const char kPageExt[] = "page.css";
static const char kChromeExt[] = "chrome.css";
static const char kPageFam[] = "PageFont";
static const char kChromeFam[] = "ChromeFont";
static const char kPageFontSrc[] = "page.woff2";
static const char kChromeFontSrc[] = "chrome.woff2";
static const char kPageScriptSrc[] = "page.js";
static const char kChromeScriptSrc[] = "chrome.js";
static const char kPageScriptCode[] = "pageInline()";
static const char kChromeScriptCode[] = "chromeInline()";
static const char kPageLayer[] = "pagebase";
static const char kChromeLayer[] = "chromebase";
static const char kPageVarName[] = "--pagehue";
static const char kChromeVarName[] = "--chromehue";
static const char kPageVarVal[] = "red";
static const char kChromeVarVal[] = "blue";
static const char kPageAtom[] = "data-page-attr";
static const char kChromeAtom[] = "data-chrome-attr";

int main(int argc, char **argv) {
    goose_init(argc, argv);
    const char *page_path = (argc > 1) ? argv[1] : "fixtures/welcome.html";
    (void)page_path;

    // 1. Page and chrome side by side (legacy loads under each
    //    selection — fixture setup). Every record field pins its
    //    fixture length and zero stamp, and the batch-16 text
    //    slices bind the stamps to each document's own arena.
    {
        (void)hokka_doc_select(DOC_PAGE);
        (void)legacy_load(kPageHtml);
        (void)hokka_doc_select(DOC_CHROME);
        (void)legacy_load(kChromeHtml);
        (void)hokka_doc_select(DOC_PAGE);
        check(hokka_doc_state_op(DOC_STATE_EXT_CSS, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_STATE_EXT_CSS, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_STATE_FONT_FACES, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_STATE_FONT_FACES, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_STATE_SCRIPTS, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_STATE_SCRIPTS, DOC_CHROME, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_STATE_LAYERS, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_STATE_LAYERS, DOC_CHROME, 0, 0, 0) == 1,
              "ops 3/4/6/53 count one ext-css/font-face/layer and two scripts per document (setup pin)");
        // ext_css record 0: name a 0/0 stamp, href in val_*.
        AttrRecord page_ext = attr_record(DOC_PAGE, 0, DOC_EXT_NAME_OFF);
        AttrRecord chrome_ext = attr_record(DOC_CHROME, 0, DOC_EXT_NAME_OFF);
        check(page_ext.name_off == 0 && page_ext.name_len == 0 &&
              page_ext.val_len == strlen(kPageExt) &&
              chrome_ext.name_off == 0 && chrome_ext.name_len == 0 &&
              chrome_ext.val_len == strlen(kChromeExt) &&
              text_is(DOC_TEXT_EXT_CSS, DOC_PAGE, 0, kPageExt) &&
              text_is(DOC_TEXT_EXT_CSS, DOC_CHROME, 0, kChromeExt),
              "ext_css record 0: 0/0 name stamp, href length, text slice owns it");
        // font_faces record 0: family in name_*, url() in val_*;
        // the resolve step appends the family then the url, so
        // val_off sits right after the family stamp.
        AttrRecord page_ff = attr_record(DOC_PAGE, 0, DOC_FF_NAME_OFF);
        AttrRecord chrome_ff = attr_record(DOC_CHROME, 0, DOC_FF_NAME_OFF);
        check(page_ff.name_len == strlen(kPageFam) &&
              page_ff.val_len == strlen(kPageFontSrc) &&
              page_ff.val_off == page_ff.name_off + page_ff.name_len &&
              chrome_ff.name_len == strlen(kChromeFam) &&
              chrome_ff.val_len == strlen(kChromeFontSrc) &&
              chrome_ff.val_off == chrome_ff.name_off + chrome_ff.name_len &&
              text_is(DOC_TEXT_FONT_FAMILY, DOC_PAGE, 0, kPageFam) &&
              text_is(DOC_TEXT_FONT_SRC, DOC_PAGE, 0, kPageFontSrc) &&
              text_is(DOC_TEXT_FONT_FAMILY, DOC_CHROME, 0, kChromeFam) &&
              text_is(DOC_TEXT_FONT_SRC, DOC_CHROME, 0, kChromeFontSrc),
              "font_faces record 0: family/url lengths, contiguous stamps, text slices own them");
        // scripts records 0/1: external (src in name_*, no code)
        // and inline (no src, code in val_*), flags in lockstep.
        AttrRecord page_s0 = attr_record(DOC_PAGE, 0, DOC_SCR_NAME_OFF);
        AttrRecord page_s1 = attr_record(DOC_PAGE, 1, DOC_SCR_NAME_OFF);
        AttrRecord chrome_s0 = attr_record(DOC_CHROME, 0, DOC_SCR_NAME_OFF);
        AttrRecord chrome_s1 = attr_record(DOC_CHROME, 1, DOC_SCR_NAME_OFF);
        check(page_s0.name_len == strlen(kPageScriptSrc) && page_s0.val_len == 0 &&
              page_s1.name_len == 0 && page_s1.val_len == strlen(kPageScriptCode) &&
              chrome_s0.name_len == strlen(kChromeScriptSrc) && chrome_s0.val_len == 0 &&
              chrome_s1.name_len == 0 && chrome_s1.val_len == strlen(kChromeScriptCode) &&
              text_is(DOC_TEXT_SCRIPT_SRC, DOC_PAGE, 0, kPageScriptSrc) &&
              text_is(DOC_TEXT_SCRIPT_CODE, DOC_PAGE, 1, kPageScriptCode) &&
              text_is(DOC_TEXT_SCRIPT_SRC, DOC_CHROME, 0, kChromeScriptSrc) &&
              text_is(DOC_TEXT_SCRIPT_CODE, DOC_CHROME, 1, kChromeScriptCode) &&
              hokka_doc_state_op(DOC_SCRIPT_FLAG, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_SCRIPT_FLAG, DOC_PAGE, 1, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_SCRIPT_FLAG, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_SCRIPT_FLAG, DOC_CHROME, 1, 0, 0) == 0,
              "scripts records 0/1: src/code lengths, text slices own them, module flags 0/0");
        // css_layers record 0: name in name_*, 0/0 val stamp.
        AttrRecord page_layer = attr_record(DOC_PAGE, 0, DOC_LAYER_NAME_OFF);
        AttrRecord chrome_layer = attr_record(DOC_CHROME, 0, DOC_LAYER_NAME_OFF);
        check(page_layer.name_len == strlen(kPageLayer) &&
              page_layer.val_off == 0 && page_layer.val_len == 0 &&
              chrome_layer.name_len == strlen(kChromeLayer) &&
              chrome_layer.val_off == 0 && chrome_layer.val_len == 0,
              "css_layers record 0: name length, 0/0 value stamp");
        // css_var rows: one lockstep name/value pair per document,
        // the value slice in val_* of BOTH rows (name slice in
        // the names row's val_*); value lengths pin the fixture.
        check(hokka_doc_state_op(DOC_STATE_VAR_NAMES, DOC_PAGE, 0, 0, 0) >= 1 &&
              hokka_doc_state_op(DOC_STATE_VAR_NAMES, DOC_CHROME, 0, 0, 0) >= 1 &&
              hokka_doc_state_op(DOC_STATE_VAR_NAMES, DOC_PAGE, 0, 0, 0) ==
              hokka_doc_state_op(DOC_STATE_VAR_VALS, DOC_PAGE, 0, 0, 0) &&
              hokka_doc_state_op(DOC_STATE_VAR_NAMES, DOC_CHROME, 0, 0, 0) ==
              hokka_doc_state_op(DOC_STATE_VAR_VALS, DOC_CHROME, 0, 0, 0),
              "css_var rows stand in lockstep (names count == vals count)");
        AttrRecord page_vn0 = attr_record(DOC_PAGE, 0, DOC_VARNAME_NAME_OFF);
        AttrRecord page_vv0 = attr_record(DOC_PAGE, 0, DOC_VARVAL_NAME_OFF);
        AttrRecord chrome_vn0 = attr_record(DOC_CHROME, 0, DOC_VARNAME_NAME_OFF);
        AttrRecord chrome_vv0 = attr_record(DOC_CHROME, 0, DOC_VARVAL_NAME_OFF);
        check(page_vn0.name_off == 0 && page_vn0.name_len == 0 &&
              page_vn0.val_len == strlen(kPageVarName) &&
              page_vv0.name_off == 0 && page_vv0.name_len == 0 &&
              page_vv0.val_len == strlen(kPageVarVal) &&
              chrome_vn0.name_off == 0 && chrome_vn0.name_len == 0 &&
              chrome_vn0.val_len == strlen(kChromeVarName) &&
              chrome_vv0.name_off == 0 && chrome_vv0.name_len == 0 &&
              chrome_vv0.val_len == strlen(kChromeVarVal),
              "css_var record 0 pairs: 0/0 name stamps, name/value lengths pin both documents");
        // atoms: exactly one custom atom past the 52 seeds, at
        // index count-1, its span the fixture's custom name.
        uint64_t page_atoms = hokka_doc_state_op(DOC_STATE_ATOMS, DOC_PAGE, 0, 0, 0);
        uint64_t chrome_atoms = hokka_doc_state_op(DOC_STATE_ATOMS, DOC_CHROME, 0, 0, 0);
        check(page_atoms == 53 && chrome_atoms == 53,
              "op 56 counts 52 seeds + one custom atom in each document (setup pin)");
        AtomRecord page_atom = atom_record(DOC_PAGE, 52);
        AtomRecord chrome_atom = atom_record(DOC_CHROME, 52);
        uint64_t page_bytes = hokka_doc_state_op(DOC_STATE_ATOM_BYTES, DOC_PAGE, 0, 0, 0);
        uint64_t chrome_bytes = hokka_doc_state_op(DOC_STATE_ATOM_BYTES, DOC_CHROME, 0, 0, 0);
        check(page_atom.len == strlen(kPageAtom) &&
              page_atom.start + page_atom.len == page_bytes &&
              chrome_atom.len == strlen(kChromeAtom) &&
              chrome_atom.start + chrome_atom.len == chrome_bytes &&
              page_atom.start == page_bytes - strlen(kPageAtom) &&
              chrome_atom.start == chrome_bytes - strlen(kChromeAtom),
              "custom atom 52: span tail-stamps the fixture name in atom_bytes");
        // Well-known seed 0 ("id") stands in both documents at
        // start 0 len 2.
        check(atom_is(DOC_PAGE, 0, 0, 2) && atom_is(DOC_CHROME, 0, 0, 2),
              "atom 0 pins the first well-known seed (start 0, len 2)");
    }

    // 2. Selection-independent: the same records read identically
    //    from either selection.
    {
        AttrRecord page_ext = attr_record(DOC_PAGE, 0, DOC_EXT_NAME_OFF);
        AttrRecord chrome_ext = attr_record(DOC_CHROME, 0, DOC_EXT_NAME_OFF);
        AttrRecord page_ff = attr_record(DOC_PAGE, 0, DOC_FF_NAME_OFF);
        AttrRecord chrome_s1 = attr_record(DOC_CHROME, 1, DOC_SCR_NAME_OFF);
        AttrRecord page_layer = attr_record(DOC_PAGE, 0, DOC_LAYER_NAME_OFF);
        AttrRecord page_vv0 = attr_record(DOC_PAGE, 0, DOC_VARVAL_NAME_OFF);
        AtomRecord page_atom = atom_record(DOC_PAGE, 52);
        (void)hokka_doc_select(DOC_CHROME);
        check(attr_eq(attr_record(DOC_PAGE, 0, DOC_EXT_NAME_OFF), page_ext) &&
              attr_eq(attr_record(DOC_CHROME, 0, DOC_EXT_NAME_OFF), chrome_ext) &&
              attr_eq(attr_record(DOC_PAGE, 0, DOC_FF_NAME_OFF), page_ff) &&
              attr_eq(attr_record(DOC_CHROME, 1, DOC_SCR_NAME_OFF), chrome_s1) &&
              attr_eq(attr_record(DOC_PAGE, 0, DOC_LAYER_NAME_OFF), page_layer) &&
              attr_eq(attr_record(DOC_PAGE, 0, DOC_VARVAL_NAME_OFF), page_vv0) &&
              atom_eq(atom_record(DOC_PAGE, 52), page_atom),
              "records identical from chrome selection (selection-independent)");
        (void)hokka_doc_select(DOC_PAGE);
        check(attr_eq(attr_record(DOC_PAGE, 0, DOC_EXT_NAME_OFF), page_ext) &&
              attr_eq(attr_record(DOC_CHROME, 0, DOC_EXT_NAME_OFF), chrome_ext) &&
              attr_eq(attr_record(DOC_PAGE, 0, DOC_FF_NAME_OFF), page_ff) &&
              attr_eq(attr_record(DOC_CHROME, 1, DOC_SCR_NAME_OFF), chrome_s1) &&
              attr_eq(attr_record(DOC_PAGE, 0, DOC_LAYER_NAME_OFF), page_layer) &&
              attr_eq(attr_record(DOC_PAGE, 0, DOC_VARVAL_NAME_OFF), page_vv0) &&
              atom_eq(atom_record(DOC_PAGE, 52), page_atom),
              "records identical from page selection (selection-independent)");
    }

    // 3. Pure-read control: repeated reads move no field, collection
    //    count, or accounted bytes in either engine.
    {
        AttrRecord page_ext = attr_record(DOC_PAGE, 0, DOC_EXT_NAME_OFF);
        AttrRecord page_ff = attr_record(DOC_PAGE, 0, DOC_FF_NAME_OFF);
        AttrRecord chrome_s1 = attr_record(DOC_CHROME, 1, DOC_SCR_NAME_OFF);
        AttrRecord chrome_layer = attr_record(DOC_CHROME, 0, DOC_LAYER_NAME_OFF);
        AttrRecord page_vn0 = attr_record(DOC_PAGE, 0, DOC_VARNAME_NAME_OFF);
        AtomRecord chrome_atom = atom_record(DOC_CHROME, 52);
        uint64_t page_bytes0 = hokka_ledger_doc_bytes(DOC_PAGE);
        uint64_t chrome_bytes0 = hokka_ledger_doc_bytes(DOC_CHROME);
        (void)attr_record(DOC_PAGE, 0, DOC_EXT_NAME_OFF);
        (void)attr_record(DOC_CHROME, 0, DOC_SCR_NAME_OFF);
        (void)atom_record(DOC_PAGE, 52);
        check(attr_eq(attr_record(DOC_PAGE, 0, DOC_EXT_NAME_OFF), page_ext) &&
              attr_eq(attr_record(DOC_PAGE, 0, DOC_FF_NAME_OFF), page_ff) &&
              attr_eq(attr_record(DOC_CHROME, 1, DOC_SCR_NAME_OFF), chrome_s1) &&
              attr_eq(attr_record(DOC_CHROME, 0, DOC_LAYER_NAME_OFF), chrome_layer) &&
              attr_eq(attr_record(DOC_PAGE, 0, DOC_VARNAME_NAME_OFF), page_vn0) &&
              atom_eq(atom_record(DOC_CHROME, 52), chrome_atom) &&
              hokka_doc_state_op(DOC_STATE_EXT_CSS, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_STATE_SCRIPTS, DOC_CHROME, 0, 0, 0) == 2 &&
              hokka_ledger_doc_bytes(DOC_PAGE) == page_bytes0 &&
              hokka_ledger_doc_bytes(DOC_CHROME) == chrome_bytes0,
              "repeated record reads never mutate fields, counts or bytes");
    }

    // 4. `dom_reset` (routed LIFE_RESET) clears the records in the
    //    NAMED document only: ops 3/4/6/53 answer 0 there and
    //    every ext-css/font-face/script/layer field op answers 0,
    //    while the other document's records pin exactly; reloads
    //    re-parse fresh records in that document only. The css-var
    //    rows and the atom table survive `dom_reset` (batch-48/49
    //    pins): the closed document keeps reporting its last
    //    cascade rows and interned atoms exactly.
    {
        (void)hokka_doc_select(DOC_PAGE);
        AttrRecord chrome_ext = attr_record(DOC_CHROME, 0, DOC_EXT_NAME_OFF);
        AttrRecord chrome_ff = attr_record(DOC_CHROME, 0, DOC_FF_NAME_OFF);
        AttrRecord chrome_s0 = attr_record(DOC_CHROME, 0, DOC_SCR_NAME_OFF);
        AttrRecord chrome_layer = attr_record(DOC_CHROME, 0, DOC_LAYER_NAME_OFF);
        AttrRecord page_vn0 = attr_record(DOC_PAGE, 0, DOC_VARNAME_NAME_OFF);
        AttrRecord page_vv0 = attr_record(DOC_PAGE, 0, DOC_VARVAL_NAME_OFF);
        AtomRecord page_atom = atom_record(DOC_PAGE, 52);
        uint64_t page_var_count = hokka_doc_state_op(DOC_STATE_VAR_NAMES, DOC_PAGE, 0, 0, 0);
        (void)page_atom;
        uint64_t w = hokka_doc_lifecycle_op(LIFE_RESET, DOC_PAGE, 0, 0, 0);
        check(w == 1, "routed page RESET return stays 1 (pinned)");
        check(hokka_doc_state_op(DOC_STATE_EXT_CSS, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_STATE_FONT_FACES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_STATE_SCRIPTS, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_STATE_LAYERS, DOC_PAGE, 0, 0, 0) == 0 &&
              attr_is(DOC_PAGE, 0, DOC_EXT_NAME_OFF, 0, 0, 0, 0) &&
              attr_is(DOC_PAGE, 0, DOC_FF_NAME_OFF, 0, 0, 0, 0) &&
              attr_is(DOC_PAGE, 0, DOC_SCR_NAME_OFF, 0, 0, 0, 0) &&
              attr_is(DOC_PAGE, 1, DOC_SCR_NAME_OFF, 0, 0, 0, 0) &&
              attr_is(DOC_PAGE, 0, DOC_LAYER_NAME_OFF, 0, 0, 0, 0),
              "page reset: no ext-css/font-face/script/layer records (all field ops 0)");
        check(attr_eq(attr_record(DOC_CHROME, 0, DOC_EXT_NAME_OFF), chrome_ext) &&
              attr_eq(attr_record(DOC_CHROME, 0, DOC_FF_NAME_OFF), chrome_ff) &&
              attr_eq(attr_record(DOC_CHROME, 0, DOC_SCR_NAME_OFF), chrome_s0) &&
              attr_eq(attr_record(DOC_CHROME, 0, DOC_LAYER_NAME_OFF), chrome_layer) &&
              hokka_doc_state_op(DOC_STATE_EXT_CSS, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_STATE_SCRIPTS, DOC_CHROME, 0, 0, 0) == 2,
              "page reset leaves chrome records fully pinned");
        check(attr_eq(attr_record(DOC_PAGE, 0, DOC_VARNAME_NAME_OFF), page_vn0) &&
              attr_eq(attr_record(DOC_PAGE, 0, DOC_VARVAL_NAME_OFF), page_vv0) &&
              hokka_doc_state_op(DOC_STATE_VAR_NAMES, DOC_PAGE, 0, 0, 0) == page_var_count &&
              atom_is(DOC_PAGE, 52, 0, 0) && atom_is(DOC_PAGE, 0, 0, 0) &&
              hokka_doc_state_op(DOC_STATE_ATOMS, DOC_PAGE, 0, 0, 0) == 0,
              "page reset keeps css-var rows (batch-48 residue) but clears atoms");
        (void)legacy_load(kPageHtml);
        check(attr_record(DOC_PAGE, 0, DOC_EXT_NAME_OFF).val_len == strlen(kPageExt) &&
              attr_record(DOC_PAGE, 0, DOC_FF_NAME_OFF).name_len == strlen(kPageFam) &&
              attr_record(DOC_PAGE, 1, DOC_SCR_NAME_OFF).val_len == strlen(kPageScriptCode) &&
              attr_record(DOC_PAGE, 0, DOC_LAYER_NAME_OFF).name_len == strlen(kPageLayer) &&
              hokka_doc_state_op(DOC_STATE_EXT_CSS, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_STATE_SCRIPTS, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_STATE_ATOMS, DOC_PAGE, 0, 0, 0) == 53,
              "reloaded page re-parses fresh records with pinned lengths");
        check(attr_eq(attr_record(DOC_CHROME, 0, DOC_EXT_NAME_OFF), chrome_ext) &&
              attr_eq(attr_record(DOC_CHROME, 0, DOC_FF_NAME_OFF), chrome_ff),
              "page reload leaves chrome records pinned");

        (void)hokka_doc_select(DOC_CHROME);
        AttrRecord page_ext = attr_record(DOC_PAGE, 0, DOC_EXT_NAME_OFF);
        AttrRecord page_ff = attr_record(DOC_PAGE, 0, DOC_FF_NAME_OFF);
        AttrRecord page_layer = attr_record(DOC_PAGE, 0, DOC_LAYER_NAME_OFF);
        AttrRecord chrome_vn0 = attr_record(DOC_CHROME, 0, DOC_VARNAME_NAME_OFF);
        AttrRecord chrome_vv0 = attr_record(DOC_CHROME, 0, DOC_VARVAL_NAME_OFF);
        AtomRecord chrome_atom = atom_record(DOC_CHROME, 52);
        uint64_t chrome_var_count = hokka_doc_state_op(DOC_STATE_VAR_NAMES, DOC_CHROME, 0, 0, 0);
        (void)chrome_atom;
        w = hokka_doc_lifecycle_op(LIFE_RESET, DOC_CHROME, 0, 0, 0);
        check(w == 1, "routed chrome RESET return stays 1 (pinned)");
        check(hokka_doc_state_op(DOC_STATE_EXT_CSS, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_STATE_FONT_FACES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_STATE_SCRIPTS, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_STATE_LAYERS, DOC_CHROME, 0, 0, 0) == 0 &&
              attr_is(DOC_CHROME, 0, DOC_EXT_NAME_OFF, 0, 0, 0, 0) &&
              attr_is(DOC_CHROME, 0, DOC_FF_NAME_OFF, 0, 0, 0, 0) &&
              attr_is(DOC_CHROME, 0, DOC_SCR_NAME_OFF, 0, 0, 0, 0) &&
              attr_is(DOC_CHROME, 1, DOC_SCR_NAME_OFF, 0, 0, 0, 0) &&
              attr_is(DOC_CHROME, 0, DOC_LAYER_NAME_OFF, 0, 0, 0, 0),
              "chrome reset: no ext-css/font-face/script/layer records (all field ops 0)");
        check(attr_eq(attr_record(DOC_PAGE, 0, DOC_EXT_NAME_OFF), page_ext) &&
              attr_eq(attr_record(DOC_PAGE, 0, DOC_FF_NAME_OFF), page_ff) &&
              attr_eq(attr_record(DOC_PAGE, 0, DOC_LAYER_NAME_OFF), page_layer) &&
              hokka_doc_state_op(DOC_STATE_EXT_CSS, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_STATE_SCRIPTS, DOC_PAGE, 0, 0, 0) == 2,
              "chrome reset leaves page records fully pinned");
        check(attr_eq(attr_record(DOC_CHROME, 0, DOC_VARNAME_NAME_OFF), chrome_vn0) &&
              attr_eq(attr_record(DOC_CHROME, 0, DOC_VARVAL_NAME_OFF), chrome_vv0) &&
              hokka_doc_state_op(DOC_STATE_VAR_NAMES, DOC_CHROME, 0, 0, 0) == chrome_var_count &&
              atom_is(DOC_CHROME, 52, 0, 0) && atom_is(DOC_CHROME, 0, 0, 0) &&
              hokka_doc_state_op(DOC_STATE_ATOMS, DOC_CHROME, 0, 0, 0) == 0,
              "chrome reset keeps css-var rows (batch-48 residue) but clears atoms");
        (void)legacy_load(kChromeHtml);
        check(attr_record(DOC_CHROME, 0, DOC_EXT_NAME_OFF).val_len == strlen(kChromeExt) &&
              attr_record(DOC_CHROME, 0, DOC_FF_NAME_OFF).name_len == strlen(kChromeFam) &&
              attr_record(DOC_CHROME, 1, DOC_SCR_NAME_OFF).val_len == strlen(kChromeScriptCode) &&
              attr_record(DOC_CHROME, 0, DOC_LAYER_NAME_OFF).name_len == strlen(kChromeLayer) &&
              hokka_doc_state_op(DOC_STATE_EXT_CSS, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_STATE_SCRIPTS, DOC_CHROME, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_STATE_ATOMS, DOC_CHROME, 0, 0, 0) == 53,
              "reloaded chrome re-parses fresh records with pinned lengths");
        check(attr_eq(attr_record(DOC_PAGE, 0, DOC_EXT_NAME_OFF), page_ext) &&
              attr_eq(attr_record(DOC_PAGE, 0, DOC_FF_NAME_OFF), page_ff),
              "chrome reload leaves page records pinned");
        (void)hokka_doc_select(DOC_PAGE);
    }

    // 5. Legacy pin: ops 0/3/4/6/53/54/55/56 stand untouched.
    //    Unknown doc_id answers 0 for all twenty-six field ops, an
    //    unknown op answers 0 from either document, and an
    //    out-of-range record index answers 0 for every field; none
    //    of the three mutates anything (all records, counts and
    //    bytes pinned).
    {
        check(hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) > 0 &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) > 0 &&
              hokka_doc_state_op(DOC_STATE_SCRIPTS, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_STATE_SCRIPTS, DOC_CHROME, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_STATE_EXT_CSS, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_STATE_EXT_CSS, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_STATE_FONT_FACES, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_STATE_FONT_FACES, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_STATE_LAYERS, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_STATE_LAYERS, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_STATE_ATOMS, DOC_PAGE, 0, 0, 0) == 53 &&
              hokka_doc_state_op(DOC_STATE_ATOMS, DOC_CHROME, 0, 0, 0) == 53,
              "batch-16/47/48 pinned reads stand (node/script/ext-css/font-face/layer/atom counts)");
        AttrRecord page_ext = attr_record(DOC_PAGE, 0, DOC_EXT_NAME_OFF);
        AttrRecord chrome_ff = attr_record(DOC_CHROME, 0, DOC_FF_NAME_OFF);
        AttrRecord page_s1 = attr_record(DOC_PAGE, 1, DOC_SCR_NAME_OFF);
        AttrRecord chrome_layer = attr_record(DOC_CHROME, 0, DOC_LAYER_NAME_OFF);
        AttrRecord page_vn0 = attr_record(DOC_PAGE, 0, DOC_VARNAME_NAME_OFF);
        AtomRecord page_atom = atom_record(DOC_PAGE, 52);
        uint64_t page_ext_count = hokka_doc_state_op(DOC_STATE_EXT_CSS, DOC_PAGE, 0, 0, 0);
        uint64_t chrome_ff_count = hokka_doc_state_op(DOC_STATE_FONT_FACES, DOC_CHROME, 0, 0, 0);
        uint64_t page_atom_count = hokka_doc_state_op(DOC_STATE_ATOMS, DOC_PAGE, 0, 0, 0);
        uint64_t chrome_atom_count = hokka_doc_state_op(DOC_STATE_ATOMS, DOC_CHROME, 0, 0, 0);
        uint64_t page_bytes = hokka_ledger_doc_bytes(DOC_PAGE);
        uint64_t chrome_bytes = hokka_ledger_doc_bytes(DOC_CHROME);
        int unknown_ok = 1;
        for (uint32_t op = DOC_EXT_NAME_OFF; op <= DOC_ATOM_LEN; ++op) {
            if (hokka_doc_state_op(op, DOC_UNKNOWN, 0, 0, 0) != 0) { unknown_ok = 0; }
        }
        check(unknown_ok, "ops 133-158 with unknown doc_id answer 0");
        check(hokka_doc_state_op(999, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(999, DOC_CHROME, 0, 0, 0) == 0,
              "doc_state_op with unknown op answers 0");
        check(attr_is(DOC_PAGE, 999, DOC_EXT_NAME_OFF, 0, 0, 0, 0) &&
              attr_is(DOC_PAGE, 999, DOC_FF_NAME_OFF, 0, 0, 0, 0) &&
              attr_is(DOC_PAGE, 999, DOC_SCR_NAME_OFF, 0, 0, 0, 0) &&
              attr_is(DOC_PAGE, 999, DOC_LAYER_NAME_OFF, 0, 0, 0, 0) &&
              attr_is(DOC_PAGE, 999, DOC_VARNAME_NAME_OFF, 0, 0, 0, 0) &&
              attr_is(DOC_PAGE, 999, DOC_VARVAL_NAME_OFF, 0, 0, 0, 0) &&
              atom_is(DOC_PAGE, 999, 0, 0) &&
              attr_is(DOC_PAGE, (uint32_t)page_ext_count, DOC_EXT_NAME_OFF, 0, 0, 0, 0) &&
              attr_is(DOC_PAGE, (uint32_t)page_atom_count, DOC_ATOM_START, 0, 0, 0, 0),
              "out-of-range record indices answer 0 for every field op");
        check(attr_eq(attr_record(DOC_PAGE, 0, DOC_EXT_NAME_OFF), page_ext) &&
              attr_eq(attr_record(DOC_CHROME, 0, DOC_FF_NAME_OFF), chrome_ff) &&
              attr_eq(attr_record(DOC_PAGE, 1, DOC_SCR_NAME_OFF), page_s1) &&
              attr_eq(attr_record(DOC_CHROME, 0, DOC_LAYER_NAME_OFF), chrome_layer) &&
              attr_eq(attr_record(DOC_PAGE, 0, DOC_VARNAME_NAME_OFF), page_vn0) &&
              atom_eq(atom_record(DOC_PAGE, 52), page_atom) &&
              hokka_doc_state_op(DOC_STATE_EXT_CSS, DOC_PAGE, 0, 0, 0) == page_ext_count &&
              hokka_doc_state_op(DOC_STATE_FONT_FACES, DOC_CHROME, 0, 0, 0) == chrome_ff_count &&
              hokka_doc_state_op(DOC_STATE_ATOMS, DOC_PAGE, 0, 0, 0) == page_atom_count &&
              hokka_doc_state_op(DOC_STATE_ATOMS, DOC_CHROME, 0, 0, 0) == chrome_atom_count &&
              hokka_ledger_doc_bytes(DOC_PAGE) == page_bytes &&
              hokka_ledger_doc_bytes(DOC_CHROME) == chrome_bytes,
              "unknown-doc/op/index reads mutate no records, counts or bytes");
    }

    if (g_fail) {
        printf("RESULT FAIL\n");
        return 1;
    }
    printf("RESULT PASS\n");
    return 0;
}
