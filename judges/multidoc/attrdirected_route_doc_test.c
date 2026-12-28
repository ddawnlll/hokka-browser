// ============================================================================
// judges/multidoc/attrdirected_route_doc_test.c — the two DIRECTED
//                              Attr fields (ns + name_atom) resolve
//                              in every Attr-family record in the
//                              named document (batch 88)
// ============================================================================
//
// WHY
//   #206 stage 1: batch 58 routed the four OFFSET fields
//   (name_off/name_len/val_off/val_len, ops 133-156) of every
//   Attr-family record — ext_css, font_faces, scripts,
//   css_layers, css_var_names, css_var_vals — and batch 59 the
//   offsets plus the two DIRECTED fields (ns word op 163, raw
//   name_atom op 164) of the plain attrs pool. The directed
//   fields of the six directed families were never routed:
//   an Attr record carries six fields (core/types.goose), the
//   four routed ones name WHERE its slices stand, and the two
//   unrouted ones name WHAT the record means — `ns` (the
//   AttrNamespace word: None/XLink/Xml/Xmlns) and `name_atom`
//   (the interned-name index, or NONE_U32). Every reachable
//   writer of the six directed families stamps defaults for
//   both (probe-verified, core/html.goose + core/css.goose):
//     scripts   `Attr { name_off: sa.val_off, ..., }` in
//               collect_html_resources / parse_html_into_eng
//               (ns/name_atom at declared defaults),
//     ext_css   `Attr { name_off: 0, name_len: 0, val_* }` in
//               record_element_meta (defaults),
//     font_faces `Attr { name_off: fam_off, ..., }` in
//               parse_font_face_src (defaults),
//     css_layers `Attr { name_off: off, name_len: t.len, .. }`
//               in intern_css_layer (defaults),
//     css_var_names/_vals `Attr { name_off: 0, ..., }` in
//               collect_node_css_vars + the in-place val_
//               refresh (defaults).
//   So the directed values stand at (ns None / atom NONE_U32)
//   on every directed record, and batch 88 pins exactly that
//   through named-document reads — the words are the audit a
//   host needs to prove no directed record smuggles a foreign
//   namespace or a live atom — paired with the plain-pool
//   behavior pins that make the contrast meaningful (the red
//   discriminator below): the parser DOES intern plain attrs
//   (`tb_copy_tok_attrs` / `tb_set_attr` stamp the interned
//   atom and the adjusted foreign ns), while the trusted-host
//   `hokka_dom_set_attr` path (set_attr + lookup_atom) stamps
//   the EXISTING atom on an in-place value swap and NONE_U32
//   on every newly appended record — never interning —
//   probe-verified.
//   The twelve directed fields ride the batch-16 numeric
//   document-state multiplex as twelve new ops (no new export,
//   no widening of any pinned op, no signature change), keyed
//   by the record index in arg1 (the batch-16 op-28 /
//   batch-53..87 precedent; record-keyed, never handle-keyed):
//       ops 195/196 -> ext_css[arg1]       ns / name_atom
//       ops 197/198 -> font_faces[arg1]    ns / name_atom
//       ops 199/200 -> scripts[arg1]       ns / name_atom
//       ops 201/202 -> css_layers[arg1]    ns / name_atom
//       ops 203/204 -> css_var_names[arg1] ns / name_atom
//       ops 205/206 -> css_var_vals[arg1]  ns / name_atom
//   ns answers the batch-59 word (None 0 / XLink 1 / Xml 2 /
//   Xmlns 3 — the op-163 precedent, never the enum's local
//   spelling); name_atom answers the RAW stored word
//   (NONE_U32 = 4294967295 on every directed record — the
//   batch-52 raw-residue idiom). Ops 195-206 are the next free
//   slots after op 194 (batch 87 ledger components); ops
//   0-194 keep their exact semantics (pinned by the
//   batch-14/16-87 judges and re-pinned here for ops
//   0/3/4/6/46/53/54/55/56/133-164). All twelve reads are PURE
//   (never an intern, re-parse, or dirty stamp).
//
// WHAT
//   Loads disjoint documents side by side (page + chrome:
//   one ext-css link, one @font-face, one external + one
//   inline script, one @layer name, one :root custom property
//   each — the batch-58 fixture shapes with disjoint values),
//   then requires, from EITHER selection:
//   - ops 195-206 answer (0 / NONE_U32) on every directed
//     record of both documents, with the batch-58 record
//     counts (ops 3/4/6/53/54/55) pinning the records exist
//     (the red discriminator: NONE_U32 is unreachable through
//     the unimplemented-op fallback 0, so an unimplemented
//     tree fails every directed leg);
//   - plain-pool contrast (pinned behavior, ops 46/159-164):
//     parsed plain attrs carry interned atoms (never
//     NONE_U32) at ns None, and a foreign-content attribute
//     (xlink:href on the page <svg>) carries ns XLink (word 1)
//     with its interned href atom — neither document's
//     directed reads move;
//   - set_attr legs (pinned writes via the handle-keyed
//     hokka_dom_set_attr on the page div): appending a new
//     name stamps a fresh plain record with atom NONE_U32
//     (op 164 = 4294967295, probe-verified) and swapping an
//     existing name's value in place keeps its interned atom;
//     the directed families stay pinned throughout;
//   - reset residue: `dom_reset` (routed LIFE_RESET) clears
//     ext_css/font_faces/scripts/css_layers + the plain pool
//     in the named document only (their directed reads answer
//     the out-of-range 0 like every other cleared family),
//     while the css-var rows keep their batch-48 residue
//     (directed reads still answer 0/NONE_U32 into the
//     cleared arena); reloads re-parse fresh in that document
//     only. Mirror image;
//   - pure-read control: repeated routed reads move no
//     directed word, count, or accounted byte in either
//     engine, and leave both documents' `out_buf` residue
//     untouched — a read never interns or re-parses;
//   - legacy pin: numeric ops 0/3/4/6/46/53/54/55/56/133-156/
//     159-164, the stage-3 totals and text op 0 titles stand
//     untouched; unknown doc_id / unknown op (999) answer 0
//     and mutate nothing; arg2/arg_bytes are ignored;
//     out-of-range indices answer 0 for every directed op —
//     the nine new atom ops included (a live directed record
//     reads NONE_U32; ops 3/4/6/53/54/55 distinguish the two).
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

// ATOM_NONE raw word (core/html_dom.goose): a directed record's
// name_atom, and a set_attr-appended plain record's name_atom.
#define ATOM_NONE_WORD 4294967295ULL

// Batch-16/47/48/58/59 pinned reads re-pinned here (legacy pin):
// 0 nodes, 3 scripts, 4 ext-css, 6 font-faces, 46 attrs pool,
// 53 layers, 54/55 css-var rows, 56 atoms.
#define DOC_NODE_COUNT    0u
#define DOC_SCRIPTS       3u
#define DOC_EXT_CSS       4u
#define DOC_FONT_FACES    6u
#define DOC_ATTRS_POOL    46u
#define DOC_LAYERS        53u
#define DOC_VAR_NAMES     54u
#define DOC_VAR_VALS      55u
#define DOC_ATOMS         56u

// Batch-58 offset fields re-pinned (record-0 shapes): 133-136
// ext_css, 137-140 font_faces, 141-144 scripts, 145-148 layers,
// 149-152 var names, 153-156 var vals; batch-59 plain-pool
// fields 159-164 (name_off/name_len/val_off/val_len/ns/atom).
#define DOC_EXT_VAL_LEN     136u
#define DOC_FF_VAL_LEN      140u
#define DOC_SCR_VAL_LEN     144u
#define DOC_LAYER_NAME_LEN  146u
#define DOC_VARNAME_VAL_LEN 152u
#define DOC_VARVAL_VAL_LEN  156u
#define DOC_ATTR_NS         163u
#define DOC_ATTR_ATOM       164u

// Batch-88 directed fields: per family (ns, name_atom) pairs at
// ops 195-206 (arg1 = record index).
#define DOC_EXT_NS          195u
#define DOC_EXT_ATOM        196u
#define DOC_FF_NS           197u
#define DOC_FF_ATOM         198u
#define DOC_SCR_NS          199u
#define DOC_SCR_ATOM        200u
#define DOC_LAYER_NS        201u
#define DOC_LAYER_ATOM      202u
#define DOC_VARNAME_NS      203u
#define DOC_VARNAME_ATOM    204u
#define DOC_VARVAL_NS       205u
#define DOC_VARVAL_ATOM     206u

// Batch-16 text ops pinned here (title binding + out_buf pure pin
// + plain-pool name slices for the contrast legs).
#define DOC_TEXT_TITLE     0u
#define DOC_TEXT_ATTR_NAME 38u
#define DOC_TEXT_ATTR_VAL  39u
#define DOC_TEXT_OUT_BUF   50u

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

// Legacy load of `html` into the selected document at `width`
// (fixture setup only).
static uint32_t legacy_load(const char *html, float width) {
    hokka_doc_reset();
    return hokka_load_html(slice_of(html), width);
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

// True when text op 0's slice in `doc_id` byte-equals `want`.
static int title_is(uint32_t doc_id, const char *want) {
    return slice_equals(DOC_TEXT_TITLE, doc_id, 0,
                        (const uint8_t *)want, strlen(want));
}

// True when plain-pool record `idx`'s name slice (text op 38)
// in `doc_id` byte-equals `want`.
static int attr_name_is(uint32_t doc_id, uint32_t idx, const char *want) {
    return slice_equals(DOC_TEXT_ATTR_NAME, doc_id, idx,
                        (const uint8_t *)want, strlen(want));
}

// True when plain-pool record `idx`'s value slice (text op 39)
// in `doc_id` byte-equals `want`.
static int attr_val_is(uint32_t doc_id, uint32_t idx, const char *want) {
    return slice_equals(DOC_TEXT_ATTR_VAL, doc_id, idx,
                        (const uint8_t *)want, strlen(want));
}

// The twelve directed words of record `idx` in `doc_id`:
// indices 0..11 = ext ns/atom, ff ns/atom, scr ns/atom,
// layer ns/atom, varname ns/atom, varval ns/atom.
static void directed_words(uint32_t doc_id, uint32_t idx, uint64_t out[12]) {
    out[0] = hokka_doc_state_op(DOC_EXT_NS, doc_id, idx, 0, 0);
    out[1] = hokka_doc_state_op(DOC_EXT_ATOM, doc_id, idx, 0, 0);
    out[2] = hokka_doc_state_op(DOC_FF_NS, doc_id, idx, 0, 0);
    out[3] = hokka_doc_state_op(DOC_FF_ATOM, doc_id, idx, 0, 0);
    out[4] = hokka_doc_state_op(DOC_SCR_NS, doc_id, idx, 0, 0);
    out[5] = hokka_doc_state_op(DOC_SCR_ATOM, doc_id, idx, 0, 0);
    out[6] = hokka_doc_state_op(DOC_LAYER_NS, doc_id, idx, 0, 0);
    out[7] = hokka_doc_state_op(DOC_LAYER_ATOM, doc_id, idx, 0, 0);
    out[8] = hokka_doc_state_op(DOC_VARNAME_NS, doc_id, idx, 0, 0);
    out[9] = hokka_doc_state_op(DOC_VARNAME_ATOM, doc_id, idx, 0, 0);
    out[10] = hokka_doc_state_op(DOC_VARVAL_NS, doc_id, idx, 0, 0);
    out[11] = hokka_doc_state_op(DOC_VARVAL_ATOM, doc_id, idx, 0, 0);
}

// True when the directed words of `doc_id` at record `idx`
// stand at the directed defaults (ns None word 0, name_atom
// NONE_U32) for every family that HAS a record at `idx`
// (counts ops 3/4/6/53/54/55 per family): a live directed
// record answers (0 / NONE_U32); a family with no record at
// `idx` answers 0/0 (out-of-range). Reading all twelve words
// unconditionally would demand NONE_U32 from empty families.
static int directed_defaults(uint32_t doc_id, uint32_t idx) {
    uint64_t w[12];
    directed_words(doc_id, idx, w);
    uint64_t counts[6];
    counts[0] = hokka_doc_state_op(DOC_EXT_CSS, doc_id, 0, 0, 0);
    counts[1] = hokka_doc_state_op(DOC_FONT_FACES, doc_id, 0, 0, 0);
    counts[2] = hokka_doc_state_op(DOC_SCRIPTS, doc_id, 0, 0, 0);
    counts[3] = hokka_doc_state_op(DOC_LAYERS, doc_id, 0, 0, 0);
    counts[4] = hokka_doc_state_op(DOC_VAR_NAMES, doc_id, 0, 0, 0);
    counts[5] = hokka_doc_state_op(DOC_VAR_VALS, doc_id, 0, 0, 0);
    for (int f = 0; f < 6; f++) {
        if (idx < counts[f]) {
            if (w[2 * f] != 0 || w[2 * f + 1] != ATOM_NONE_WORD) { return 0; }
        } else {
            if (w[2 * f] != 0 || w[2 * f + 1] != 0) { return 0; }
        }
    }
    return 1;
}

// True when all twelve directed words answer 0 (out-of-range /
// unknown shape: a cleared family, never a live record).
static int directed_all_zero(uint32_t doc_id, uint32_t idx) {
    uint64_t w[12];
    directed_words(doc_id, idx, w);
    for (int i = 0; i < 12; i++) {
        if (w[i] != 0) { return 0; }
    }
    return 1;
}

// Disjoint fixtures (the batch-58 shapes with disjoint values,
// probe-verified record counts 1/1/2/1/1/1 per document plus
// the foreign-content contrast on the page <svg>): page
// carries a stylesheet link, a @font-face, one external + one
// inline script, one @layer rule, one :root custom property,
// a plain div with a custom attribute, and an <svg> with an
// xlink:href — chrome mirrors the directed shapes only.
static const char kPageHtml[] =
    "<!doctype html><html><head><title>page-directed</title>"
    "<link rel=stylesheet href=page.css>"
    "<style>@font-face{font-family:PageFont;src:url(page.woff2)}"
    "@layer pagebase{div{color:red}}"
    ":root{--pagehue:red}</style>"
    "<script src=page.js></script>"
    "<script>pageInline()</script>"
    "</head><body><div id=pagebox data-page-attr=x>hi</div>"
    "<svg width=\"10\" height=\"10\">"
    "<a xlink:href=\"#frag\"><rect width=\"5\" height=\"5\"/></a></svg>"
    "</body></html>";
static const char kChromeHtml[] =
    "<!doctype html><html><head><title>chrome-directed</title>"
    "<link rel=stylesheet href=chrome.css>"
    "<style>@font-face{font-family:ChromeFont;src:url(chrome.woff2)}"
    "@layer chromebase{span{color:blue}}"
    ":root{--chromehue:blue}</style>"
    "<script src=chrome.js></script>"
    "<script>chromeInline()</script>"
    "</head><body><span id=chromebox data-chrome-attr=y>x</span>"
    "</body></html>";

static const char kPageTitle[] = "page-directed";
static const char kChromeTitle[] = "chrome-directed";

int main(int argc, char **argv) {
    goose_init(argc, argv);
    const char *page_path = (argc > 1) ? argv[1] : "fixtures/welcome.html";
    (void)page_path;

    uint64_t page_nodes = 0, chrome_nodes = 0;

    // 1. Fresh-load directed defaults: page and chrome side by
    //    side (legacy loads under each selection — fixture
    //    setup). The batch-58 counts pin one ext-css, one
    //    font-face, two scripts, one layer and one css-var
    //    lockstep pair per document; every directed record
    //    (scripts record 1 included) answers ns None (0) and
    //    name_atom NONE_U32 through ops 195-206, and the
    //    batch-58 offset stamps stand (pinned shapes).
    {
        (void)hokka_doc_select(DOC_PAGE);
        check(legacy_load(kPageHtml, 800.0f) > 0, "page loads (setup)");
        (void)hokka_doc_select(DOC_CHROME);
        check(legacy_load(kChromeHtml, 1024.0f) > 0, "chrome loads (setup)");
        (void)hokka_doc_select(DOC_PAGE);
        page_nodes = hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0);
        chrome_nodes = hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0);
        check(page_nodes > 0 && chrome_nodes > 0 &&
              hokka_doc_state_op(DOC_EXT_CSS, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_EXT_CSS, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_FONT_FACES, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_FONT_FACES, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_SCRIPTS, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_SCRIPTS, DOC_CHROME, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_LAYERS, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_LAYERS, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_VAR_NAMES, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_VAR_VALS, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_VAR_NAMES, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_VAR_VALS, DOC_CHROME, 0, 0, 0) == 1,
              "batch-58 counts pin one ext/font/layer/var pair and two scripts per document (setup)");
        check(directed_defaults(DOC_PAGE, 0) && directed_defaults(DOC_PAGE, 1) &&
              directed_defaults(DOC_CHROME, 0) && directed_defaults(DOC_CHROME, 1),
              "ops 195-206 answer (ns None, atom NONE_U32) on every directed record of both documents");
        check(hokka_doc_state_op(DOC_EXT_VAL_LEN, DOC_PAGE, 0, 0, 0) == 8 &&
              hokka_doc_state_op(DOC_EXT_VAL_LEN, DOC_CHROME, 0, 0, 0) == 10 &&
              hokka_doc_state_op(DOC_FF_VAL_LEN, DOC_PAGE, 0, 0, 0) == 10 &&
              hokka_doc_state_op(DOC_FF_VAL_LEN, DOC_CHROME, 0, 0, 0) == 12 &&
              hokka_doc_state_op(DOC_SCR_VAL_LEN, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_SCR_VAL_LEN, DOC_PAGE, 1, 0, 0) == 12 &&
              hokka_doc_state_op(DOC_SCR_VAL_LEN, DOC_CHROME, 1, 0, 0) == 14 &&
              hokka_doc_state_op(DOC_LAYER_NAME_LEN, DOC_PAGE, 0, 0, 0) == 8 &&
              hokka_doc_state_op(DOC_LAYER_NAME_LEN, DOC_CHROME, 0, 0, 0) == 10 &&
              hokka_doc_state_op(DOC_VARNAME_VAL_LEN, DOC_PAGE, 0, 0, 0) == 9 &&
              hokka_doc_state_op(DOC_VARNAME_VAL_LEN, DOC_CHROME, 0, 0, 0) == 11 &&
              hokka_doc_state_op(DOC_VARVAL_VAL_LEN, DOC_PAGE, 0, 0, 0) == 3 &&
              hokka_doc_state_op(DOC_VARVAL_VAL_LEN, DOC_CHROME, 0, 0, 0) == 4,
              "batch-58 offset stamps stand untouched (pinned record shapes)");
    }

    // 2. Selection independence: each document's own title
    //    (text op 0) names only itself; ops 195-206 read
    //    identically from either selection.
    {
        check(title_is(DOC_PAGE, kPageTitle) && title_is(DOC_CHROME, kChromeTitle),
              "each document's title names only itself (slice binding, text op 0 pinned)");
        uint64_t p0[12], c0[12];
        directed_words(DOC_PAGE, 0, p0);
        directed_words(DOC_CHROME, 0, c0);
        (void)hokka_doc_select(DOC_CHROME);
        uint64_t p1[12], c1[12];
        directed_words(DOC_PAGE, 0, p1);
        directed_words(DOC_CHROME, 0, c1);
        int same = 1;
        for (int i = 0; i < 12; i++) {
            same = same && p1[i] == p0[i] && c1[i] == c0[i];
        }
        check(same, "directed words identical from chrome selection (selection-independent)");
        (void)hokka_doc_select(DOC_PAGE);
    }

    // 3. Plain-pool contrast (pinned behavior, the red
    //    discriminator's other half): the parser interns
    //    plain attrs through tb_set_attr — every parsed pool
    //    record carries an interned atom (never NONE_U32),
    //    the head-element attrs (rel/href/src) lead the pool,
    //    the div's id/data-page-attr records follow, and the
    //    svg xlink:href record carries ns XLink (word 1) with
    //    its interned href atom (probe-verified pool layout:
    //    rel, href, src, id, data-page-attr, svg width/height,
    //    xlink href, rect width/height). The directed reads
    //    stay pinned.
    {
        uint64_t pool = hokka_doc_state_op(DOC_ATTRS_POOL, DOC_PAGE, 0, 0, 0);
        uint64_t cpool = hokka_doc_state_op(DOC_ATTRS_POOL, DOC_CHROME, 0, 0, 0);
        int all_interned = pool > 0 && cpool > 0;
        for (uint64_t i = 0; i < pool; i++) {
            all_interned = all_interned &&
                hokka_doc_state_op(DOC_ATTR_ATOM, DOC_PAGE, (uint32_t)i, 0, 0) != ATOM_NONE_WORD;
        }
        for (uint64_t i = 0; i < cpool; i++) {
            all_interned = all_interned &&
                hokka_doc_state_op(DOC_ATTR_ATOM, DOC_CHROME, (uint32_t)i, 0, 0) != ATOM_NONE_WORD;
        }
        check(all_interned &&
              attr_name_is(DOC_PAGE, 0, "rel") &&
              attr_name_is(DOC_PAGE, 3, "id") &&
              hokka_doc_state_op(DOC_ATTR_NS, DOC_PAGE, 3, 0, 0) == 0 &&
              attr_name_is(DOC_CHROME, 0, "rel") &&
              attr_name_is(DOC_CHROME, 3, "id"),
              "every parsed plain record carries an interned atom (parser interning; pinned op 164)");
        int found_custom = 0, found_xlink = 0;
        for (uint64_t i = 0; i < pool; i++) {
            if (attr_name_is(DOC_PAGE, (uint32_t)i, "data-page-attr") &&
                hokka_doc_state_op(DOC_ATTR_ATOM, DOC_PAGE, (uint32_t)i, 0, 0) != ATOM_NONE_WORD &&
                hokka_doc_state_op(DOC_ATTR_NS, DOC_PAGE, (uint32_t)i, 0, 0) == 0 &&
                attr_val_is(DOC_PAGE, (uint32_t)i, "x")) {
                found_custom = 1;
            }
            if (attr_name_is(DOC_PAGE, (uint32_t)i, "href") &&
                hokka_doc_state_op(DOC_ATTR_NS, DOC_PAGE, (uint32_t)i, 0, 0) == 1 &&
                hokka_doc_state_op(DOC_ATTR_ATOM, DOC_PAGE, (uint32_t)i, 0, 0) != ATOM_NONE_WORD &&
                attr_val_is(DOC_PAGE, (uint32_t)i, "#frag")) {
                found_xlink = 1;
            }
        }
        check(found_custom && found_xlink,
              "parser interns the custom atom and stamps the xlink ns on its plain records (probe-verified)");
        check(directed_defaults(DOC_PAGE, 0) && directed_defaults(DOC_CHROME, 0),
              "directed words pinned across the plain-pool contrast reads");
    }

    // 4. set_attr legs (pinned writes): the handle-keyed
    //    hokka_dom_set_attr on the page div — whose attr
    //    window does NOT own the pool tail (the svg/rect
    //    records follow it) — relocates the window on every
    //    append (set_attr copies the live range to the tail,
    //    then appends; probe-verified pool 10 -> 13 -> 14):
    //    swapping an existing name's value still resolves
    //    in the relocated window and keeps its record, while
    //    appending a new name lands a fresh record stamped
    //    atom NONE_U32 (the write path looks the name up but
    //    never interns). The directed families stay pinned
    //    in both documents throughout.
    {
        (void)hokka_doc_select(DOC_PAGE);
        uint64_t div = hokka_dom_get_by_id(slice_of("pagebox"));
        check(div != 0, "page div resolves by id (setup)");
        uint64_t pool0 = hokka_doc_state_op(DOC_ATTRS_POOL, DOC_PAGE, 0, 0, 0);
        check(hokka_dom_set_attr(div, slice_of("class"), slice_of("wide")) == 1,
              "set_attr appends class to the relocated div window (pinned)");
        uint64_t pool1 = hokka_doc_state_op(DOC_ATTRS_POOL, DOC_PAGE, 0, 0, 0);
        int found_class = 0;
        uint64_t class_atom = ATOM_NONE_WORD;
        for (uint64_t i = 0; i < pool1; i++) {
            if (attr_name_is(DOC_PAGE, (uint32_t)i, "class") &&
                attr_val_is(DOC_PAGE, (uint32_t)i, "wide")) {
                found_class = 1;
                class_atom = hokka_doc_state_op(DOC_ATTR_ATOM, DOC_PAGE,
                                                (uint32_t)i, 0, 0);
            }
        }
        check(found_class && class_atom == 1 &&
              pool1 == pool0 + 3,
              "appended class carries its pre-interned seed atom after relocation (probe-verified)");
        check(hokka_dom_set_attr(div, slice_of("data-new"), slice_of("v1")) == 1 &&
              hokka_doc_state_op(DOC_ATTRS_POOL, DOC_PAGE, 0, 0, 0) == pool1 + 1,
              "set_attr appends one plain record for a new name (pinned)");
        uint64_t last = pool1;
        check(attr_name_is(DOC_PAGE, (uint32_t)last, "data-new") &&
              attr_val_is(DOC_PAGE, (uint32_t)last, "v1") &&
              hokka_doc_state_op(DOC_ATTR_ATOM, DOC_PAGE, (uint32_t)last, 0, 0) == ATOM_NONE_WORD &&
              hokka_doc_state_op(DOC_ATTR_NS, DOC_PAGE, (uint32_t)last, 0, 0) == 0,
              "set_attr-appended record stamps atom NONE_U32 (never interns; probe-verified)");
        check(directed_defaults(DOC_PAGE, 0) && directed_defaults(DOC_CHROME, 0),
              "directed words pinned across the set_attr writes");
    }

    // 5. Pure-read control: repeated routed directed reads —
    //    in-range, out-of-range, negative-index wraps — move
    //    no directed word, count, or accounted byte in either
    //    engine, and leave both documents' `out_buf` lengths
    //    (text op 50, pinned) standing — a read never interns
    //    or re-parses.
    {
        int64_t pout0 = slice_len(DOC_TEXT_OUT_BUF, DOC_PAGE, 0);
        int64_t cout0 = slice_len(DOC_TEXT_OUT_BUF, DOC_CHROME, 0);
        uint64_t ptot = hokka_ledger_doc_bytes(DOC_PAGE);
        uint64_t ctot = hokka_ledger_doc_bytes(DOC_CHROME);
        (void)hokka_doc_state_op(DOC_EXT_ATOM, DOC_PAGE, 0, 0, 0);
        (void)hokka_doc_state_op(DOC_SCR_NS, DOC_CHROME, 1, 0, 0);
        (void)hokka_doc_state_op(DOC_VARVAL_ATOM, DOC_PAGE, 9999, 0, 0);
        (void)hokka_doc_state_op(DOC_EXT_NS, DOC_PAGE, 4294967295u, 7, 99);
        check(hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) == page_nodes &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) == chrome_nodes &&
              slice_len(DOC_TEXT_OUT_BUF, DOC_PAGE, 0) == pout0 &&
              slice_len(DOC_TEXT_OUT_BUF, DOC_CHROME, 0) == cout0 &&
              hokka_ledger_doc_bytes(DOC_PAGE) == ptot &&
              hokka_ledger_doc_bytes(DOC_CHROME) == ctot &&
              directed_defaults(DOC_PAGE, 0) && directed_defaults(DOC_CHROME, 0),
              "repeated routed reads never mutate words, counts, out_buf or bytes");
    }

    // 6. Reset residue pin: `dom_reset` (routed LIFE_RESET)
    //    clears ext_css/font_faces/scripts/css_layers and the
    //    plain pool in the named document only (their directed
    //    reads answer the out-of-range 0; node count 0 and the
    //    stage-3 total 0 distinguish closed from live), while
    //    the css-var rows keep their batch-48 residue — their
    //    directed reads still answer (0 / NONE_U32) into the
    //    cleared arena. Reloads re-parse fresh (directed
    //    defaults again) in that document only. Mirror image.
    {
        uint64_t c_nodes = hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0);
        uint64_t ctot0 = hokka_ledger_doc_bytes(DOC_CHROME);
        (void)hokka_doc_select(DOC_PAGE);
        uint64_t w = hokka_doc_lifecycle_op(LIFE_RESET, DOC_PAGE, 0, 0, 0);
        check(w == 1, "routed page RESET return remains 1 (pinned)");
        check(hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_EXT_CSS, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_SCRIPTS, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_FONT_FACES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_LAYERS, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_ATTRS_POOL, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_VAR_NAMES, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_EXT_NS, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_EXT_ATOM, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_FF_NS, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_FF_ATOM, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_SCR_NS, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_SCR_ATOM, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_LAYER_NS, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_LAYER_ATOM, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_VARNAME_ATOM, DOC_PAGE, 0, 0, 0) == ATOM_NONE_WORD &&
              hokka_doc_state_op(DOC_VARVAL_ATOM, DOC_PAGE, 0, 0, 0) == ATOM_NONE_WORD &&
              hokka_ledger_doc_bytes(DOC_PAGE) == 0,
              "page closed: cleared families answer 0, css-var residue keeps (0/NONE_U32) directed words");
        check(hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) == c_nodes &&
              directed_defaults(DOC_CHROME, 0) &&
              hokka_ledger_doc_bytes(DOC_CHROME) == ctot0,
              "page reset leaves chrome counts, directed words and total pinned");
        check(legacy_load(kPageHtml, 800.0f) > 0, "page reloads (setup)");
        check(hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) > 0 &&
              hokka_doc_state_op(DOC_SCRIPTS, DOC_PAGE, 0, 0, 0) == 2 &&
              directed_defaults(DOC_PAGE, 0) && directed_defaults(DOC_PAGE, 1),
              "reloaded page restamps directed defaults in that document only");
        check(hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) == c_nodes &&
              directed_defaults(DOC_CHROME, 0),
              "page reload leaves chrome pinned");

        (void)hokka_doc_select(DOC_CHROME);
        w = hokka_doc_lifecycle_op(LIFE_RESET, DOC_CHROME, 0, 0, 0);
        check(w == 1, "routed chrome RESET return remains 1 (pinned)");
        uint64_t p_nodes = hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0);
        check(hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_EXT_CSS, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_VAR_NAMES, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_EXT_NS, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_EXT_ATOM, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_FF_NS, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_FF_ATOM, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_SCR_NS, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_SCR_ATOM, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_LAYER_NS, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_LAYER_ATOM, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_VARNAME_ATOM, DOC_CHROME, 0, 0, 0) == ATOM_NONE_WORD &&
              hokka_doc_state_op(DOC_VARVAL_ATOM, DOC_CHROME, 0, 0, 0) == ATOM_NONE_WORD &&
              hokka_ledger_doc_bytes(DOC_CHROME) == 0,
              "chrome closed: cleared families answer 0, css-var residue keeps (0/NONE_U32) directed words");
        check(hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) == p_nodes &&
              directed_defaults(DOC_PAGE, 0),
              "chrome reset leaves page pinned");
        check(legacy_load(kChromeHtml, 1024.0f) > 0, "chrome reloads (setup)");
        check(hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) > 0 &&
              hokka_doc_state_op(DOC_SCRIPTS, DOC_CHROME, 0, 0, 0) == 2 &&
              directed_defaults(DOC_CHROME, 0) && directed_defaults(DOC_CHROME, 1),
              "reloaded chrome restamps directed defaults in that document only");
        check(hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) == p_nodes &&
              directed_defaults(DOC_PAGE, 0),
              "chrome reload leaves page pinned");
        (void)hokka_doc_select(DOC_PAGE);
    }

    // 7. Legacy pin + refusals: numeric ops 0/3/4/6/46/53/54/
    //    55/56/133-156/159-164, the stage-3 totals and text op
    //    0 titles stand untouched; unknown doc_id answers 0
    //    for ops 195-206, an unknown numeric op (999) answers
    //    0 from either document, arg2/arg_bytes are IGNORED
    //    (far-out words still answer the standing directed
    //    words at arg1 = 0) and out-of-range arg1 answers 0
    //    for every directed op — the atom ops included (a
    //    live directed record reads NONE_U32; the counts ops
    //    3/4/6/53/54/55 distinguish the two); none of the
    //    refusals mutates anything.
    {
        uint64_t ptot = hokka_ledger_doc_bytes(DOC_PAGE);
        uint64_t ctot = hokka_ledger_doc_bytes(DOC_CHROME);
        check(hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) > 0 &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) > 0 &&
              title_is(DOC_PAGE, kPageTitle) && title_is(DOC_CHROME, kChromeTitle),
              "batch-16/58/59 pinned reads stand (counts, titles)");
        check(hokka_doc_state_op(DOC_EXT_NS, DOC_UNKNOWN, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_EXT_ATOM, DOC_UNKNOWN, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_FF_NS, DOC_UNKNOWN, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_FF_ATOM, DOC_UNKNOWN, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_SCR_NS, DOC_UNKNOWN, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_SCR_ATOM, DOC_UNKNOWN, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_LAYER_NS, DOC_UNKNOWN, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_LAYER_ATOM, DOC_UNKNOWN, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_VARNAME_NS, DOC_UNKNOWN, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_VARNAME_ATOM, DOC_UNKNOWN, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_VARVAL_NS, DOC_UNKNOWN, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_VARVAL_ATOM, DOC_UNKNOWN, 0, 0, 0) == 0,
              "ops 195-206 with unknown doc_id answer 0");
        check(hokka_doc_state_op(999, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(999, DOC_CHROME, 0, 0, 0) == 0,
              "unknown numeric op 999 answers 0 from either document");
        check(hokka_doc_state_op(DOC_EXT_ATOM, DOC_PAGE, 0, 7, 99) == ATOM_NONE_WORD &&
              hokka_doc_state_op(DOC_FF_NS, DOC_CHROME, 0, 7, 99) == 0 &&
              hokka_doc_state_op(DOC_SCR_ATOM, DOC_PAGE, 1, 7, 99) == ATOM_NONE_WORD &&
              hokka_doc_state_op(DOC_LAYER_ATOM, DOC_CHROME, 0, 7, 99) == ATOM_NONE_WORD &&
              hokka_doc_state_op(DOC_VARNAME_ATOM, DOC_PAGE, 0, 7, 99) == ATOM_NONE_WORD &&
              hokka_doc_state_op(DOC_VARVAL_NS, DOC_CHROME, 0, 7, 99) == 0,
              "arg2/arg_bytes ignored: far-out words still answer standing directed words at arg1 = 0");
        check(directed_all_zero(DOC_PAGE, 4294967295u) &&
              directed_all_zero(DOC_CHROME, 9999),
              "out-of-range arg1 answers 0 for every directed op (atom ops included)");
        check(hokka_ledger_doc_bytes(DOC_PAGE) == ptot &&
              hokka_ledger_doc_bytes(DOC_CHROME) == ctot &&
              slice_len(999, DOC_PAGE, 0) == 0,
              "unknown-doc/op and ignored-arg reads mutate no bytes or nodes");
    }

    if (g_fail) {
        printf("RESULT FAIL\n");
        return 1;
    }
    printf("RESULT PASS\n");
    return 0;
}
