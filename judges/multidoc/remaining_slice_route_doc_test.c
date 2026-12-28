// ============================================================================
// judges/multidoc/remaining_slice_route_doc_test.c — the remaining
//                              slice bytes (css-layer name,
//                              css-var name/value, atom bytes,
//                              node text) resolve in the named
//                              document (batch 74)
// ============================================================================
//
// WHY
//   #206 stage 1: batches 58/60/68 routed the css-layer,
//   css-var-row, atom-span and node RECORDS by value (numeric ops
//   145-158 / 165-166, `hokka_node_op`, op 64 atom count), and
//   batches 70-73 routed the rule, doctype, Style and plain
//   attrs-pool BYTES those ranges point at — but no named-document
//   read answers five remaining slices: a css-layer record's
//   interned NAME (`text_buf[name_off .. +name_len]`, the slice
//   `intern_css_layer` stamps and matches), a css-var name row's
//   NAME (`text_buf[val_off .. +val_len]`, `collect_node_css_vars`
//   stores the name in val_*), a css-var value row's VALUE (same
//   val_* slice in `css_var_vals`), an atom span's BYTES
//   (`atom_bytes[start .. +len]`, the slice `atom_slice` answers
//   under selection), and a node record's TEXT
//   (`text_buf[text_off .. +text_len]`, the slice the style-info
//   body and tag-name fallback answer under selection). So a host
//   composing page+chrome under one selection can audit every
//   one of those records' ranges yet never learn the layer name,
//   custom-property name/value, interned atom, or node text a
//   record carries without switching selection. The five slices
//   ride the batch-16 text document-state multiplex as five new
//   ops (no new export, no widening of any pinned op, no
//   signature change), keyed by the record index in arg1 (the
//   batch-58/60/68 record-keyed precedent):
//       text op 40 -> `css_layers[arg1]` name slice
//       text op 41 -> `css_var_names[arg1]` name slice (val_*)
//       text op 42 -> `css_var_vals[arg1]` value slice (val_*)
//       text op 43 -> `atom_spans[arg1]` bytes
//                     `atom_bytes[start .. +len]`
//       text op 44 -> `nodes[arg1]` text slice
//                     `text_buf[text_off .. +text_len]` (dense-keyed)
//   Text ops 40-44 are the next free slots after text op 39
//   (attrs-pool value, batch 73); text ops 0-39 keep their exact
//   semantics (pinned by the batch-16..73 judges and re-pinned
//   here for text op 0 (title binding leg) and the numeric ops
//   0/48/53/54/55/56/63). An out-of-range index answers "" (the
//   count ops distinguish a live zero-length slice from a closed
//   document); an unknown doc_id answers ""; an unknown op
//   answers ""; none of the five mutates either engine (reading
//   a slice writes nothing — in particular the reads never
//   re-parse, re-cascade, intern, or restyle). The trusted host
//   API only: no `__hk_*` prim exposes
//   `hokka_doc_state_op_text` (#19, grep-verified in
//   host/js_prims.c).
//
// WHAT
//   Loads disjoint documents side by side (page: `@layer pagebase`
//   + `#pagebox{--page-tone: pageheart; color:var(--page-tone)}`
//   + `<div id=pagebox data-page-attr=pageheart>pageword</div>`;
//   chrome: `@layer chromebase` + `#chromebox{--chrome-tone:
//   chromeheart}` + `<span id=chromebox ...>chromeword</span>`),
//   then requires, from EITHER selection:
//   - text ops 40-44 name each document's bytes exactly, found by
//     scanning each family's records (intern/cascade order is
//     never assumed) — and no page slice equals a chrome slice
//     or vice versa (no page record carries `chromebase`,
//     `--chrome-tone`, `chromeheart`, `chromeword` or a chrome
//     atom name; mirror for chrome). Node text is found by
//     scanning dense records via `hokka_node_op` (batch 68) for
//     the record whose text_off/text_len the slice answers;
//   - the slices agree with the range words the batch-58/60/68
//     record reads carry (layer name_off/len ops 145/146, var
//     name val_off/len ops 151/152, var value val_off/len ops
//     155/156, atom start/len ops 157/158, node text_off/len via
//     `hokka_node_op` — lengths equal the fixture strings; a
//     var name row's name_off/name_len stamp 0/0 and the slice
//     sits in val_*) and with the selection-bound answers where
//     they exist (`hokka_dom_get_text` on the page div handle
//     contains `pageword`; the atom slice equals the attrs-pool
//     custom attribute name text op 38 answers for the same
//     bytes in that document);
//   - selection-independent: the same slices read identically
//     from either selection, and each document's own title
//     (text op 0) names only itself;
//   - pure-read control: repeated slice reads move no slice, no
//     family count, node count, text-arena length, atom-arena
//     length, or accounted bytes in either engine;
//   - `dom_reset` (routed LIFE_RESET) clears css_layers, the
//     atom table (`atom_spans`/`atom_bytes`), nodes and
//     `text_buf` in the NAMED document only: ops 40/43/44 answer
//     "" at every index there (counts 56/53... pinned 0), while
//     the other document pins exactly. The css-var rows are NOT
//     cleared by `dom_reset` (the batch-48 residue idiom: cleared
//     only by the next `css_compute_styles`), but `text_buf` IS
//     cleared outright, so on a closed document text ops 41-42
//     answer "" at every row (the guard refuses the stale
//     ranges) while numeric ops 54/55 keep reporting the last
//     cascade counts — pinned exactly that way, mirror image.
//     Reloads re-parse/re-cascade in that document only;
//   - legacy pin: numeric ops 0/48/53/54/55/56/63 and text op 0
//     stand untouched; unknown doc_id / unknown text op (999) /
//     out-of-range index answer "" and mutate nothing (all
//     slices, counts and both accounted bytes pinned across the
//     refusals); no `__hk_*` prim exposes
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

// Batch-16/48 pinned reads re-pinned here (legacy pin leg).
#define DOC_NODE_COUNT     0u
#define DOC_STATE_TEXT     48u
#define DOC_STATE_LAYERS   53u
#define DOC_STATE_VARNAMES 54u
#define DOC_STATE_VARVALS  55u
#define DOC_STATE_ATOMS    56u
#define DOC_STATE_ATOMBYTES 63u

// Batch-58 range words re-pinned here (range pin leg).
#define DOC_LAYER_NAME_OFF 145u
#define DOC_LAYER_NAME_LEN 146u
#define DOC_VARNAME_VAL_OFF 151u
#define DOC_VARNAME_VAL_LEN 152u
#define DOC_VARVAL_VAL_OFF 155u
#define DOC_VARVAL_VAL_LEN 156u
#define DOC_ATOM_START 157u
#define DOC_ATOM_LEN   158u

// Batch-16 text op pinned here (title binding leg).
#define DOC_TEXT_TITLE 0u

// Batch-73 pooled attrs slice re-pinned here (atom cross-check).
#define DOC_TEXT_ATTR_POOL_NAME 38u
#define DOC_STATE_ATTRS 46u

// Batch-74 remaining slices: 40 layer name, 41 var name, 42 var
// value, 43 atom bytes, 44 node text.
#define DOC_TEXT_LAYER_NAME 40u
#define DOC_TEXT_VAR_NAME   41u
#define DOC_TEXT_VAR_VALUE  42u
#define DOC_TEXT_ATOM_BYTES 43u
#define DOC_TEXT_NODE_TEXT  44u

// Node kind word (core/types.goose NODE_TEXT).
#define NODE_TEXT_KIND 2u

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
// byte-equals `want` (the batch-70..73 slice_is shape).
static int slice_is(uint32_t op, uint32_t doc_id, uint32_t idx,
                    const char *want) {
    int64_t len = -1;
    const uint8_t *slice =
        hokka_doc_state_op_text(op, doc_id, idx, slice_of(""), &len);
    size_t want_len = strlen(want);
    if (len < 0 || (size_t)len != want_len) { return 0; }
    if (want_len == 0) { return 1; }
    return slice && memcmp(slice, want, want_len) == 0;
}

// True when some record in `doc_id` answers `want` on text op
// `op`, scanning the family count (op `count_op`) records; on
// success stores the record index in `*found_idx`. The scan
// bounds at the count, so it never reads out of range.
static int slice_exists(uint32_t doc_id, uint32_t op, uint32_t count_op,
                        const char *want, uint32_t *found_idx) {
    uint64_t count = hokka_doc_state_op(count_op, doc_id, 0, 0, 0);
    for (uint64_t i = 0; i < count; i++) {
        if (slice_is(op, doc_id, (uint32_t)i, want)) {
            if (found_idx) { *found_idx = (uint32_t)i; }
            return 1;
        }
    }
    return 0;
}

// True when record `idx`'s layer-name slice (text op 40) in
// `doc_id` byte-equals `want`.
static int layer_name_is(uint32_t doc_id, uint32_t idx, const char *want) {
    return slice_is(DOC_TEXT_LAYER_NAME, doc_id, idx, want);
}

// True when record `idx`'s var-name slice (text op 41) in
// `doc_id` byte-equals `want`.
static int var_name_is(uint32_t doc_id, uint32_t idx, const char *want) {
    return slice_is(DOC_TEXT_VAR_NAME, doc_id, idx, want);
}

// True when record `idx`'s var-value slice (text op 42) in
// `doc_id` byte-equals `want`.
static int var_value_is(uint32_t doc_id, uint32_t idx, const char *want) {
    return slice_is(DOC_TEXT_VAR_VALUE, doc_id, idx, want);
}

// True when record `idx`'s atom-bytes slice (text op 43) in
// `doc_id` byte-equals `want`.
static int atom_bytes_is(uint32_t doc_id, uint32_t idx, const char *want) {
    return slice_is(DOC_TEXT_ATOM_BYTES, doc_id, idx, want);
}

// True when dense record `idx`'s node-text slice (text op 44) in
// `doc_id` byte-equals `want`.
static int node_text_is(uint32_t doc_id, uint32_t idx, const char *want) {
    return slice_is(DOC_TEXT_NODE_TEXT, doc_id, idx, want);
}

// True when some dense node record in `doc_id` answers `want` on
// text op 44; on success stores the dense index in `*found_idx`
// and (when non-NULL) the found record's text_len in `*found_len`.
// The scan bounds at op 0's count, so it never reads out of range.
static int node_text_exists(uint32_t doc_id, const char *want,
                            uint32_t *found_idx, uint32_t *found_len) {
    uint64_t count = hokka_doc_state_op(DOC_NODE_COUNT, doc_id, 0, 0, 0);
    for (uint64_t i = 0; i < count; i++) {
        if (node_text_is(doc_id, (uint32_t)i, want)) {
            if (found_idx) { *found_idx = (uint32_t)i; }
            if (found_len) {
                *found_len = (uint32_t)strlen(want);
            }
            return 1;
        }
    }
    return 0;
}

// Copies a core text slice into a NUL-terminated buffer ("" when
// empty); the slice may contain no terminator, so copy exactly
// `len` bytes.
static void slice_copy(const uint8_t *ptr, int64_t len, char *out,
                       size_t cap) {
    if (ptr == NULL || len <= 0 || cap == 0) {
        if (cap > 0) { out[0] = '\0'; }
        return;
    }
    size_t n = (size_t)len;
    if (n >= cap) { n = cap - 1; }
    memcpy(out, ptr, n);
    out[n] = '\0';
}

// Reads the selection-bound `hokka_dom_get_text` of handle `h`
// into a NUL-terminated buffer.
static void dom_get_text(uint64_t h, char *out, size_t cap) {
    int64_t len = 0;
    const uint8_t *ptr = hokka_dom_get_text(h, &len);
    slice_copy(ptr, len, out, cap);
}

// Disjoint fixtures: each document carries its own @layer name,
// its own custom property (name + value, consumed via var()),
// its own custom attribute name (interned as an atom), and its
// own leaf text. Page var value `pageheart` matches the batch-73
// attrs fixture discipline; layer/var/text bytes are unique per
// document so cross-document absence is checkable by scanning.
static const char kPageHtml[] =
    "<!doctype html><html><head><title>page-resttext</title>"
    "<style>@layer pagebase; #pagebox{--page-tone: pageheart; "
    "color:var(--page-tone)}</style></head>"
    "<body><div id=pagebox data-page-attr=pageheart>pageword</div>"
    "</body></html>";
static const char kChromeHtml[] =
    "<!doctype html><html><head><title>chrome-resttext</title>"
    "<style>@layer chromebase; #chromebox{--chrome-tone: chromeheart; "
    "color:var(--chrome-tone)}</style></head>"
    "<body><span id=chromebox data-chrome-attr=chromeheart>chromeword</span>"
    "</body></html>";

static const char kPageTitle[] = "page-resttext";
static const char kChromeTitle[] = "chrome-resttext";

// Found record indices (filled in leg 1; reused by later legs).
static uint32_t g_page_layer_record, g_page_var_record;
static uint32_t g_chrome_layer_record, g_chrome_var_record;
static uint32_t g_page_text_record, g_chrome_text_record;

int main(int argc, char **argv) {
    goose_init(argc, argv);
    const char *page_path = (argc > 1) ? argv[1] : "fixtures/welcome.html";
    (void)page_path;

    uint64_t page_div = 0, chrome_span = 0;

    // 1. Page and chrome side by side (legacy loads under each
    //    selection — fixture setup). Text ops 40-44 name each
    //    document's bytes exactly; presence is proven by scanning
    //    (intern/cascade order never assumed), and the batch-58/68
    //    range words on each found record agree with the slices.
    //    Cross-document absence is pinned both ways.
    {
        (void)hokka_doc_select(DOC_PAGE);
        check(legacy_load(kPageHtml) > 0, "page loads (setup)");
        page_div = hokka_dom_get_by_id(slice_of("pagebox"));
        (void)hokka_doc_select(DOC_CHROME);
        check(legacy_load(kChromeHtml) > 0, "chrome loads (setup)");
        chrome_span = hokka_dom_get_by_id(slice_of("chromebox"));
        (void)hokka_doc_select(DOC_PAGE);
        check(hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) > 0 &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) > 0 &&
              hokka_doc_state_op(DOC_STATE_TEXT, DOC_PAGE, 0, 0, 0) > 0 &&
              hokka_doc_state_op(DOC_STATE_LAYERS, DOC_PAGE, 0, 0, 0) > 0 &&
              hokka_doc_state_op(DOC_STATE_LAYERS, DOC_CHROME, 0, 0, 0) > 0 &&
              hokka_doc_state_op(DOC_STATE_VARNAMES, DOC_PAGE, 0, 0, 0) > 0 &&
              hokka_doc_state_op(DOC_STATE_VARNAMES, DOC_CHROME, 0, 0, 0) > 0 &&
              hokka_doc_state_op(DOC_STATE_ATOMS, DOC_PAGE, 0, 0, 0) > 0 &&
              hokka_doc_state_op(DOC_STATE_ATOMS, DOC_CHROME, 0, 0, 0) > 0 &&
              page_div != 0 && chrome_span != 0,
              "both documents carry layers, vars, atoms and arenas (setup pins)");
        check(slice_exists(DOC_PAGE, DOC_TEXT_LAYER_NAME, DOC_STATE_LAYERS,
                           "pagebase", &g_page_layer_record) &&
              slice_exists(DOC_PAGE, DOC_TEXT_VAR_NAME, DOC_STATE_VARNAMES,
                           "--page-tone", &g_page_var_record) &&
              slice_exists(DOC_CHROME, DOC_TEXT_LAYER_NAME, DOC_STATE_LAYERS,
                           "chromebase", &g_chrome_layer_record) &&
              slice_exists(DOC_CHROME, DOC_TEXT_VAR_NAME, DOC_STATE_VARNAMES,
                           "--chrome-tone", &g_chrome_var_record),
              "layer-name and var-name slices name each document's fixtures exactly");
        check(var_value_is(DOC_PAGE, g_page_var_record, "pageheart") &&
              var_value_is(DOC_CHROME, g_chrome_var_record, "chromeheart") &&
              layer_name_is(DOC_PAGE, g_page_layer_record, "pagebase") &&
              layer_name_is(DOC_CHROME, g_chrome_layer_record, "chromebase"),
              "found var rows carry both name and value slices exactly");
        check(node_text_exists(DOC_PAGE, "pageword", &g_page_text_record, NULL) &&
              node_text_exists(DOC_CHROME, "chromeword", &g_chrome_text_record, NULL),
              "node-text slices name each document's leaf text exactly");
        check(slice_is(DOC_TEXT_ATOM_BYTES, DOC_PAGE, 0, "id") &&
              slice_is(DOC_TEXT_ATOM_BYTES, DOC_CHROME, 0, "id"),
              "atom record 0 is the seeded well-known name in both documents");
        {
            uint64_t page_name_len = hokka_doc_state_op(
                DOC_LAYER_NAME_LEN, DOC_PAGE, g_page_layer_record, 0, 0);
            uint64_t page_var_len = hokka_doc_state_op(
                DOC_VARNAME_VAL_LEN, DOC_PAGE, g_page_var_record, 0, 0);
            uint64_t page_varval_len = hokka_doc_state_op(
                DOC_VARVAL_VAL_LEN, DOC_PAGE, g_page_var_record, 0, 0);
            uint64_t chrome_name_len = hokka_doc_state_op(
                DOC_LAYER_NAME_LEN, DOC_CHROME, g_chrome_layer_record, 0, 0);
            uint64_t chrome_var_len = hokka_doc_state_op(
                DOC_VARNAME_VAL_LEN, DOC_CHROME, g_chrome_var_record, 0, 0);
            uint64_t chrome_varval_len = hokka_doc_state_op(
                DOC_VARVAL_VAL_LEN, DOC_CHROME, g_chrome_var_record, 0, 0);
            Node_g page_text_node = hokka_node_op(DOC_PAGE, g_page_text_record);
            Node_g chrome_text_node = hokka_node_op(DOC_CHROME, g_chrome_text_record);
            check(page_name_len == strlen("pagebase") &&
                  page_var_len == strlen("--page-tone") &&
                  page_varval_len == strlen("pageheart") &&
                  chrome_name_len == strlen("chromebase") &&
                  chrome_var_len == strlen("--chrome-tone") &&
                  chrome_varval_len == strlen("chromeheart") &&
                  page_text_node.kind_g == NODE_TEXT_KIND &&
                  page_text_node.text_len_g == strlen("pageword") &&
                  chrome_text_node.kind_g == NODE_TEXT_KIND &&
                  chrome_text_node.text_len_g == strlen("chromeword"),
                  "batch-58/68 range words agree with the slices (legacy pin)");
        }
        {
            char text_buf[128];
            dom_get_text(page_div, text_buf, sizeof(text_buf));
            int page_text_ok = strstr(text_buf, "pageword") != NULL;
            dom_get_text(chrome_span, text_buf, sizeof(text_buf));
            int chrome_text_ok = strstr(text_buf, "chromeword") != NULL;
            check(page_text_ok && chrome_text_ok &&
                  node_text_is(DOC_PAGE, g_page_text_record, "pageword") &&
                  atom_bytes_is(DOC_PAGE, 0, "id"),
                  "handle text reads own the same bytes the node-text slice answers");
        }
        {
            // Atom cross-check: the custom attribute name interned
            // as an atom in each document answers the same bytes
            // the batch-73 attrs-pool name slice (text op 38)
            // answers for that document's pool record.
            uint32_t page_pool_record = 0, chrome_pool_record = 0;
            int page_pool_ok = slice_exists(DOC_PAGE, DOC_TEXT_ATTR_POOL_NAME,
                                            DOC_STATE_ATTRS, "data-page-attr",
                                            &page_pool_record);
            int chrome_pool_ok = slice_exists(DOC_CHROME, DOC_TEXT_ATTR_POOL_NAME,
                                              DOC_STATE_ATTRS, "data-chrome-attr",
                                              &chrome_pool_record);
            uint32_t page_atom_record = 0, chrome_atom_record = 0;
            int page_atom_ok = slice_exists(DOC_PAGE, DOC_TEXT_ATOM_BYTES,
                                            DOC_STATE_ATOMS, "data-page-attr",
                                            &page_atom_record);
            int chrome_atom_ok = slice_exists(DOC_CHROME, DOC_TEXT_ATOM_BYTES,
                                              DOC_STATE_ATOMS, "data-chrome-attr",
                                              &chrome_atom_record);
            check(page_pool_ok && chrome_pool_ok && page_atom_ok &&
                  chrome_atom_ok &&
                  atom_bytes_is(DOC_PAGE, page_atom_record, "data-page-attr") &&
                  atom_bytes_is(DOC_CHROME, chrome_atom_record,
                                "data-chrome-attr"),
                  "atom slices own the same bytes the attrs-pool slices answer");
        }
        check(!slice_exists(DOC_PAGE, DOC_TEXT_LAYER_NAME, DOC_STATE_LAYERS,
                            "chromebase", NULL) &&
              !slice_exists(DOC_PAGE, DOC_TEXT_VAR_NAME, DOC_STATE_VARNAMES,
                            "--chrome-tone", NULL) &&
              !slice_exists(DOC_PAGE, DOC_TEXT_VAR_VALUE, DOC_STATE_VARVALS,
                            "chromeheart", NULL) &&
              !node_text_exists(DOC_PAGE, "chromeword", NULL, NULL) &&
              !slice_exists(DOC_CHROME, DOC_TEXT_LAYER_NAME, DOC_STATE_LAYERS,
                            "pagebase", NULL) &&
              !slice_exists(DOC_CHROME, DOC_TEXT_VAR_NAME, DOC_STATE_VARNAMES,
                            "--page-tone", NULL) &&
              !slice_exists(DOC_CHROME, DOC_TEXT_VAR_VALUE, DOC_STATE_VARVALS,
                            "pageheart", NULL) &&
              !node_text_exists(DOC_CHROME, "pageword", NULL, NULL),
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
        check(layer_name_is(DOC_PAGE, g_page_layer_record, "pagebase") &&
              var_name_is(DOC_PAGE, g_page_var_record, "--page-tone") &&
              var_value_is(DOC_PAGE, g_page_var_record, "pageheart") &&
              node_text_is(DOC_PAGE, g_page_text_record, "pageword") &&
              layer_name_is(DOC_CHROME, g_chrome_layer_record, "chromebase"),
              "slices identical from chrome selection (selection-independent)");
        (void)hokka_doc_select(DOC_PAGE);
        check(var_name_is(DOC_CHROME, g_chrome_var_record, "--chrome-tone") &&
              var_value_is(DOC_CHROME, g_chrome_var_record, "chromeheart") &&
              node_text_is(DOC_CHROME, g_chrome_text_record, "chromeword") &&
              atom_bytes_is(DOC_PAGE, 0, "id"),
              "slices identical from page selection (selection-independent)");
    }

    // 3. Pure-read control: repeated slice reads move no slice,
    //    family count, node count, text-arena length,
    //    atom-arena length, or accounted bytes in either engine.
    {
        uint64_t page_nodes0 = hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0);
        uint64_t chrome_nodes0 = hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0);
        uint64_t page_layers0 = hokka_doc_state_op(DOC_STATE_LAYERS, DOC_PAGE, 0, 0, 0);
        uint64_t chrome_layers0 = hokka_doc_state_op(DOC_STATE_LAYERS, DOC_CHROME, 0, 0, 0);
        uint64_t page_varnames0 = hokka_doc_state_op(DOC_STATE_VARNAMES, DOC_PAGE, 0, 0, 0);
        uint64_t chrome_varnames0 = hokka_doc_state_op(DOC_STATE_VARNAMES, DOC_CHROME, 0, 0, 0);
        uint64_t page_atoms0 = hokka_doc_state_op(DOC_STATE_ATOMS, DOC_PAGE, 0, 0, 0);
        uint64_t chrome_atoms0 = hokka_doc_state_op(DOC_STATE_ATOMS, DOC_CHROME, 0, 0, 0);
        uint64_t page_atombytes0 = hokka_doc_state_op(DOC_STATE_ATOMBYTES, DOC_PAGE, 0, 0, 0);
        uint64_t chrome_atombytes0 = hokka_doc_state_op(DOC_STATE_ATOMBYTES, DOC_CHROME, 0, 0, 0);
        uint64_t page_text0 = hokka_doc_state_op(DOC_STATE_TEXT, DOC_PAGE, 0, 0, 0);
        uint64_t chrome_text0 = hokka_doc_state_op(DOC_STATE_TEXT, DOC_CHROME, 0, 0, 0);
        uint64_t page_bytes0 = hokka_ledger_doc_bytes(DOC_PAGE);
        uint64_t chrome_bytes0 = hokka_ledger_doc_bytes(DOC_CHROME);
        (void)layer_name_is(DOC_PAGE, g_page_layer_record, "pagebase");
        (void)var_name_is(DOC_PAGE, g_page_var_record, "--page-tone");
        (void)var_value_is(DOC_PAGE, g_page_var_record, "pageheart");
        (void)atom_bytes_is(DOC_PAGE, 0, "id");
        (void)node_text_is(DOC_PAGE, g_page_text_record, "pageword");
        check(layer_name_is(DOC_PAGE, g_page_layer_record, "pagebase") &&
              var_name_is(DOC_PAGE, g_page_var_record, "--page-tone") &&
              var_value_is(DOC_PAGE, g_page_var_record, "pageheart") &&
              atom_bytes_is(DOC_PAGE, 0, "id") &&
              node_text_is(DOC_PAGE, g_page_text_record, "pageword") &&
              layer_name_is(DOC_CHROME, g_chrome_layer_record, "chromebase") &&
              hokka_doc_state_op(DOC_STATE_LAYERS, DOC_PAGE, 0, 0, 0) == page_layers0 &&
              hokka_doc_state_op(DOC_STATE_LAYERS, DOC_CHROME, 0, 0, 0) == chrome_layers0 &&
              hokka_doc_state_op(DOC_STATE_VARNAMES, DOC_PAGE, 0, 0, 0) == page_varnames0 &&
              hokka_doc_state_op(DOC_STATE_VARNAMES, DOC_CHROME, 0, 0, 0) == chrome_varnames0 &&
              hokka_doc_state_op(DOC_STATE_ATOMS, DOC_PAGE, 0, 0, 0) == page_atoms0 &&
              hokka_doc_state_op(DOC_STATE_ATOMS, DOC_CHROME, 0, 0, 0) == chrome_atoms0 &&
              hokka_doc_state_op(DOC_STATE_ATOMBYTES, DOC_PAGE, 0, 0, 0) == page_atombytes0 &&
              hokka_doc_state_op(DOC_STATE_ATOMBYTES, DOC_CHROME, 0, 0, 0) == chrome_atombytes0 &&
              hokka_doc_state_op(DOC_STATE_TEXT, DOC_PAGE, 0, 0, 0) == page_text0 &&
              hokka_doc_state_op(DOC_STATE_TEXT, DOC_CHROME, 0, 0, 0) == chrome_text0 &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) == page_nodes0 &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) == chrome_nodes0 &&
              hokka_ledger_doc_bytes(DOC_PAGE) == page_bytes0 &&
              hokka_ledger_doc_bytes(DOC_CHROME) == chrome_bytes0,
              "repeated slice reads never mutate slices, counts, bytes or nodes");
    }

    // 4. `dom_reset` (routed LIFE_RESET) clears css_layers, the
    //    atom table, nodes and `text_buf` in the NAMED document
    //    only: text ops 40/43/44 answer "" at every index there,
    //    while the other document pins exactly. The css-var rows
    //    are NOT cleared by `dom_reset` (batch-48 residue idiom),
    //    but `text_buf` is cleared outright, so text ops 41-42
    //    answer "" at every row on a closed document while the
    //    counts (ops 54/55) keep reporting the residue. Reloads
    //    re-parse/re-cascade in that document only. Mirror image.
    {
        uint64_t page_varnames_before = hokka_doc_state_op(
            DOC_STATE_VARNAMES, DOC_PAGE, 0, 0, 0);
        (void)hokka_doc_select(DOC_PAGE);
        uint64_t w = hokka_doc_lifecycle_op(LIFE_RESET, DOC_PAGE, 0, 0, 0);
        check(w == 1, "routed page RESET return stays 1 (pinned)");
        check(hokka_doc_state_op(DOC_STATE_LAYERS, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_STATE_ATOMS, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              layer_name_is(DOC_PAGE, 0, "") &&
              layer_name_is(DOC_PAGE, 7, "") &&
              atom_bytes_is(DOC_PAGE, 0, "") &&
              atom_bytes_is(DOC_PAGE, 7, "") &&
              node_text_is(DOC_PAGE, 0, "") &&
              node_text_is(DOC_PAGE, 7, ""),
              "page closed: no layer/atom/node records, slices answer empty");
        check(hokka_doc_state_op(DOC_STATE_VARNAMES, DOC_PAGE, 0, 0, 0) ==
                  page_varnames_before &&
              hokka_doc_state_op(DOC_STATE_VARNAMES, DOC_PAGE, 0, 0, 0) > 0 &&
              var_name_is(DOC_PAGE, g_page_var_record, "") &&
              var_value_is(DOC_PAGE, g_page_var_record, "") &&
              var_name_is(DOC_PAGE, 0, "") &&
              var_value_is(DOC_PAGE, 0, ""),
              "page closed: var rows keep residue counts, slices answer empty (arena cleared)");
        check(layer_name_is(DOC_CHROME, g_chrome_layer_record, "chromebase") &&
              var_name_is(DOC_CHROME, g_chrome_var_record, "--chrome-tone") &&
              var_value_is(DOC_CHROME, g_chrome_var_record, "chromeheart") &&
              node_text_is(DOC_CHROME, g_chrome_text_record, "chromeword") &&
              atom_bytes_is(DOC_CHROME, 0, "id"),
              "page reset leaves chrome slices pinned");
        check(legacy_load(kPageHtml) > 0, "page reloads (setup)");
        uint32_t reloaded_layer = 0, reloaded_var = 0, reloaded_text = 0;
        check(slice_exists(DOC_PAGE, DOC_TEXT_LAYER_NAME, DOC_STATE_LAYERS,
                           "pagebase", &reloaded_layer) &&
              slice_exists(DOC_PAGE, DOC_TEXT_VAR_NAME, DOC_STATE_VARNAMES,
                           "--page-tone", &reloaded_var) &&
              var_value_is(DOC_PAGE, reloaded_var, "pageheart") &&
              node_text_exists(DOC_PAGE, "pageword", &reloaded_text, NULL) &&
              hokka_doc_state_op(DOC_STATE_LAYERS, DOC_PAGE, 0, 0, 0) > 0,
              "reloaded page re-parses fresh slices in that document only");
        check(layer_name_is(DOC_CHROME, g_chrome_layer_record, "chromebase") &&
              node_text_is(DOC_CHROME, g_chrome_text_record, "chromeword"),
              "page reload leaves chrome slices pinned");

        uint64_t chrome_varnames_before = hokka_doc_state_op(
            DOC_STATE_VARNAMES, DOC_CHROME, 0, 0, 0);
        (void)hokka_doc_select(DOC_CHROME);
        w = hokka_doc_lifecycle_op(LIFE_RESET, DOC_CHROME, 0, 0, 0);
        check(w == 1, "routed chrome RESET return stays 1 (pinned)");
        check(hokka_doc_state_op(DOC_STATE_LAYERS, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_STATE_ATOMS, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              layer_name_is(DOC_CHROME, 0, "") &&
              atom_bytes_is(DOC_CHROME, 0, "") &&
              node_text_is(DOC_CHROME, 0, "") &&
              hokka_doc_state_op(DOC_STATE_VARNAMES, DOC_CHROME, 0, 0, 0) ==
                  chrome_varnames_before &&
              hokka_doc_state_op(DOC_STATE_VARNAMES, DOC_CHROME, 0, 0, 0) > 0 &&
              var_name_is(DOC_CHROME, g_chrome_var_record, "") &&
              var_value_is(DOC_CHROME, g_chrome_var_record, ""),
              "chrome closed: counts 0, var residue slices answer empty (arena cleared)");
        {
            uint32_t still_layer = 0;
            check(slice_exists(DOC_PAGE, DOC_TEXT_LAYER_NAME, DOC_STATE_LAYERS,
                               "pagebase", &still_layer) &&
                  still_layer == reloaded_layer &&
                  layer_name_is(DOC_PAGE, reloaded_layer, "pagebase") &&
                  node_text_is(DOC_PAGE, reloaded_text, "pageword"),
              "chrome reset leaves page slices pinned");
        }
        check(legacy_load(kChromeHtml) > 0, "chrome reloads (setup)");
        uint32_t reloaded_chrome_layer = 0, reloaded_chrome_var = 0;
        uint32_t reloaded_chrome_text = 0;
        check(slice_exists(DOC_CHROME, DOC_TEXT_LAYER_NAME, DOC_STATE_LAYERS,
                           "chromebase", &reloaded_chrome_layer) &&
              slice_exists(DOC_CHROME, DOC_TEXT_VAR_NAME, DOC_STATE_VARNAMES,
                           "--chrome-tone", &reloaded_chrome_var) &&
              var_value_is(DOC_CHROME, reloaded_chrome_var, "chromeheart") &&
              node_text_exists(DOC_CHROME, "chromeword",
                               &reloaded_chrome_text, NULL),
              "reloaded chrome re-parses fresh slices in that document only");
        (void)hokka_doc_select(DOC_PAGE);
    }

    // 5. Legacy pin + refusals: numeric ops 0/48/53/54/55/56/63
    //    and text op 0 stand untouched (re-pinned in legs 1/2/4);
    //    unknown doc_id answers "" for all five slice ops, an
    //    unknown text op (999) answers "" from either document,
    //    a far-out-of-range index answers ""; none of the
    //    refusals mutates anything (all slices, counts and both
    //    accounted bytes pinned across them).
    {
        uint64_t page_nodes = hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0);
        uint64_t chrome_nodes = hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0);
        uint64_t page_bytes = hokka_ledger_doc_bytes(DOC_PAGE);
        uint64_t chrome_bytes = hokka_ledger_doc_bytes(DOC_CHROME);
        uint32_t found_page_layer = 0, found_chrome_layer = 0;
        uint32_t found_page_var = 0, found_chrome_var = 0;
        int page_ok = slice_exists(DOC_PAGE, DOC_TEXT_LAYER_NAME,
                                   DOC_STATE_LAYERS, "pagebase",
                                   &found_page_layer) &&
                      slice_exists(DOC_PAGE, DOC_TEXT_VAR_NAME,
                                   DOC_STATE_VARNAMES, "--page-tone",
                                   &found_page_var);
        int chrome_ok = slice_exists(DOC_CHROME, DOC_TEXT_LAYER_NAME,
                                     DOC_STATE_LAYERS, "chromebase",
                                     &found_chrome_layer) &&
                        slice_exists(DOC_CHROME, DOC_TEXT_VAR_NAME,
                                     DOC_STATE_VARNAMES, "--chrome-tone",
                                     &found_chrome_var);
        check(page_nodes > 0 && chrome_nodes > 0 && page_ok && chrome_ok &&
              hokka_doc_state_op(DOC_STATE_LAYERS, DOC_PAGE, 0, 0, 0) > 0 &&
              hokka_doc_state_op(DOC_STATE_LAYERS, DOC_CHROME, 0, 0, 0) > 0 &&
              hokka_doc_state_op(DOC_STATE_TEXT, DOC_PAGE, 0, 0, 0) > 0 &&
              hokka_doc_state_op(DOC_STATE_ATOMBYTES, DOC_PAGE, 0, 0, 0) > 0,
              "batch-16/48/58 pinned reads stand (counts, arena lengths)");
        check(layer_name_is(DOC_UNKNOWN, 0, "") &&
              var_name_is(DOC_UNKNOWN, 0, "") &&
              var_value_is(DOC_UNKNOWN, 0, "") &&
              atom_bytes_is(DOC_UNKNOWN, 0, "") &&
              node_text_is(DOC_UNKNOWN, 0, ""),
              "text ops 40-44 with unknown doc_id answer empty");
        check(slice_is(999, DOC_PAGE, 0, "") &&
              slice_is(999, DOC_CHROME, 0, ""),
              "unknown text op 999 answers empty from either document");
        check(layer_name_is(DOC_PAGE, 4242, "") &&
              var_name_is(DOC_PAGE, 4242, "") &&
              var_value_is(DOC_PAGE, 4242, "") &&
              atom_bytes_is(DOC_PAGE, 4242, "") &&
              node_text_is(DOC_PAGE, 4242, "") &&
              node_text_is(DOC_CHROME, 4242, ""),
              "far-out-of-range index answers empty slices");
        check(layer_name_is(DOC_PAGE, found_page_layer, "pagebase") &&
              var_value_is(DOC_CHROME, found_chrome_var, "chromeheart") &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) == page_nodes &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) == chrome_nodes &&
              hokka_ledger_doc_bytes(DOC_PAGE) == page_bytes &&
              hokka_ledger_doc_bytes(DOC_CHROME) == chrome_bytes,
              "unknown-doc/op/index slice reads mutate no slices, counts, bytes or nodes");
    }

    printf("RESULT %s\n", g_fail ? "FAIL" : "PASS");
    return g_fail ? 1 : 0;
}
