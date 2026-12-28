// ============================================================================
// judges/multidoc/attr_text_route_doc_test.c — the plain attribute-
//                              pool name/value BYTES resolve in
//                              the named document (batch 73)
// ============================================================================
//
// WHY
//   #206 stage 1: batch 59 routed the plain `eng.attrs` pool
//   RECORDS by value (`hokka_doc_state_op` ops 159-164:
//   name_off/name_len/val_off/val_len/ns/name_atom), and batches
//   70-72 routed the rule, doctype and Style BYTES those ranges
//   point at — but no named-document read answers the pool
//   name/value bytes themselves: the text multiplex carries
//   title/meta slices, ext-css hrefs, script src/code, font-face
//   family/src, image srcs, rule selector/declarations, doctype
//   name/public/system and the Style slices, yet neither a pool
//   record's attribute NAME (`text_buf[name_off .. +name_len]`)
//   nor its VALUE (`text_buf[val_off .. +val_len]`) — the exact
//   slices the handle-keyed enumerations (`hokka_dom_attr_at` /
//   `hokka_dom_get_attr`) answer under their own selection. So a
//   host composing page+chrome under one selection can read
//   either document's pool records and audit their slice ranges
//   yet never learn the attribute names/values a record carries
//   without switching selection and re-deriving them from the
//   raw arena bytes. The two slices ride the batch-16 text
//   document-state multiplex as two new ops (no new export, no
//   widening of any pinned op, no signature change), keyed by
//   the pool record index in arg1 (the batch-59 record-keyed
//   precedent):
//       text op 38 -> `attrs[arg1]` name slice
//                     `text_buf[name_off .. +name_off_len]`
//       text op 39 -> `attrs[arg1]` value slice
//                     `text_buf[val_off .. +val_off_len]`
//   Text ops 38-39 are the next free slots after text op 37
//   (Style grid-area name, batch 72); text ops 0-37 keep their
//   exact semantics (pinned by the batch-16..72 judges and
//   re-pinned here for text op 0 (title binding leg) and the
//   numeric ops 0/46/48). An out-of-range index answers "" (op 46
//   distinguishes a live zero-length slice from a closed pool);
//   an unknown doc_id answers "" (op 38 with unknown doc must
//   answer "", never another document's attribute name); an
//   unknown op answers ""; none of the two mutates either engine
//   (reading a slice writes nothing — in particular the reads
//   never re-parse). The trusted host API only: no `__hk_*` prim
//   exposes `hokka_doc_state_op_text` (#19, grep-verified in
//   host/js_prims.c).
//
// WHAT
//   Loads disjoint documents side by side (page: `pagebox` div
//   with custom `data-page-attr=pageheart` plus well-known
//   `id`/`class`; chrome: `chromebox` span with
//   `data-chrome-attr=chromeheart` plus `id`/`class`), then
//   requires, from EITHER selection:
//   - text ops 38-39 name each document's bytes exactly, found
//     by scanning each document's pool for the records that
//     carry them (intern order is never assumed; the batch-59
//     discipline) — and no page slice equals a chrome slice or
//     vice versa (record carrying `data-page-attr` exists in
//     page only, `chromeheart` in chrome only, etc.);
//   - the slices agree with the range words the batch-59 record
//     read carries (name_off/len, val_off/len re-pinned via
//     numeric ops 159-162 on the found records: lengths equal
//     the fixture strings and name_off == val_off + val_len)
//     and with the handle-keyed enumerations in each document
//     (`hokka_dom_attr_at` / `hokka_dom_get_attr` under that
//     document's own selection) and the arena length (numeric
//     op 48);
//   - selection-independent: the same slices read identically
//     from either selection, and each document's own title
//     (text op 0) names only itself;
//   - pure-read control: repeated slice reads move no slice,
//     pool count, node count, text-arena length, or accounted
//     bytes in either engine;
//   - `dom_reset` (routed LIFE_RESET) clears the pool AND
//     `text_buf` in the NAMED document only: op 46 answers 0
//     there and text ops 38-39 answer "" at every index, while
//     the other document's slices pin exactly; reloads re-parse
//     in that document only — mirror image;
//   - legacy pin: numeric ops 0/46/48 and text op 0 stand
//     untouched; unknown doc_id / unknown text op (999) /
//     out-of-range index answer "" and mutate nothing (all
//     slices, both counts and both accounted bytes pinned
//     across the refusals); no `__hk_*` prim exposes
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
#define DOC_STATE_ATTRS    46u
#define DOC_STATE_TEXT     48u

// Batch-59 pool record range words re-pinned here (range pin leg).
#define DOC_ATTR_NAME_OFF 159u
#define DOC_ATTR_NAME_LEN 160u
#define DOC_ATTR_VAL_OFF  161u
#define DOC_ATTR_VAL_LEN  162u

// Batch-16 text op pinned here (title binding leg).
#define DOC_TEXT_TITLE 0u

// Batch-73 pool slices: 38 name, 39 value.
#define DOC_TEXT_ATTR_POOL_NAME  38u
#define DOC_TEXT_ATTR_POOL_VALUE 39u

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

// True when text op `op`'s slice of pool record `idx` in `doc_id`
// byte-equals `want` (the batch-70/71/72 slice_is shape).
static int attr_pool_slice_is(uint32_t op, uint32_t doc_id, uint32_t idx,
                              const char *want) {
    int64_t len = -1;
    const uint8_t *slice =
        hokka_doc_state_op_text(op, doc_id, idx, slice_of(""), &len);
    size_t want_len = strlen(want);
    if (len < 0 || (size_t)len != want_len) { return 0; }
    if (want_len == 0) { return 1; }
    return slice && memcmp(slice, want, want_len) == 0;
}

// True when some pool record in `doc_id` answers `want` on text
// op `op`; on success stores the record index in `*found_idx`.
// The scan bounds at op 46's count, so it never reads out of range.
static int attr_pool_slice_exists(uint32_t doc_id, uint32_t op,
                                  const char *want, uint32_t *found_idx) {
    uint64_t count = hokka_doc_state_op(DOC_STATE_ATTRS, doc_id, 0, 0, 0);
    for (uint64_t i = 0; i < count; i++) {
        if (attr_pool_slice_is(op, doc_id, (uint32_t)i, want)) {
            if (found_idx) { *found_idx = (uint32_t)i; }
            return 1;
        }
    }
    return 0;
}

// True when record `idx`'s name slice (text op 38) in `doc_id`
// byte-equals `want`.
static int attr_pool_name_is(uint32_t doc_id, uint32_t idx, const char *want) {
    return attr_pool_slice_is(DOC_TEXT_ATTR_POOL_NAME, doc_id, idx, want);
}

// True when record `idx`'s value slice (text op 39) in `doc_id`
// byte-equals `want`.
static int attr_pool_value_is(uint32_t doc_id, uint32_t idx, const char *want) {
    return attr_pool_slice_is(DOC_TEXT_ATTR_POOL_VALUE, doc_id, idx, want);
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

// Reads the dom_attr_at enumeration slice (op 0 = name, 1 = val)
// for handle `h` at `idx` into a NUL-terminated buffer.
static void attr_at(uint32_t op, uint64_t h, uint32_t idx, char *out,
                    size_t cap) {
    int64_t len = 0;
    const uint8_t *ptr = hokka_dom_attr_at(op, h, idx, &len);
    slice_copy(ptr, len, out, cap);
}

// Reads `h`'s attribute `name` value into a NUL-terminated buffer.
static void attr_get(uint64_t h, const char *name, char *out,
                     size_t cap) {
    int64_t len = 0;
    const uint8_t *ptr = hokka_dom_get_attr(h, slice_of(name), &len);
    slice_copy(ptr, len, out, cap);
}

// Disjoint fixtures (the batch-59 pool shapes): page carries the
// `pagebox` div with custom `data-page-attr=pageheart` plus
// well-known `id`/`class`; chrome carries the `chromebox` span
// with `data-chrome-attr=chromeheart` plus `id`/`class`.
static const char kPageHtml[] =
    "<!doctype html><html><head><title>page-pooltext</title></head>"
    "<body><div id=pagebox data-page-attr=pageheart class=box>hi</div>"
    "</body></html>";
static const char kChromeHtml[] =
    "<!doctype html><html><head><title>chrome-pooltext</title></head>"
    "<body><span id=chromebox data-chrome-attr=chromeheart class=box>x</span>"
    "</body></html>";

static const char kPageTitle[] = "page-pooltext";
static const char kChromeTitle[] = "chrome-pooltext";

// Found record indices (filled in leg 1; reused by later legs).
static uint32_t g_page_custom_record, g_page_id_record;
static uint32_t g_chrome_custom_record, g_chrome_id_record;

int main(int argc, char **argv) {
    goose_init(argc, argv);
    const char *page_path = (argc > 1) ? argv[1] : "fixtures/welcome.html";
    (void)page_path;

    // 1. Page and chrome side by side (legacy loads under each
    //    selection — fixture setup). Text ops 38-39 name each
    //    document's bytes exactly; presence is proven by scanning
    //    the pool (intern order never assumed), and the batch-59
    //    range words on each found record agree with the slices.
    //    Cross-document absence is pinned both ways.
    {
        (void)hokka_doc_select(DOC_PAGE);
        check(legacy_load(kPageHtml) > 0, "page loads (setup)");
        uint64_t page_div = hokka_dom_get_by_id(slice_of("pagebox"));
        (void)hokka_doc_select(DOC_CHROME);
        check(legacy_load(kChromeHtml) > 0, "chrome loads (setup)");
        uint64_t chrome_span = hokka_dom_get_by_id(slice_of("chromebox"));
        (void)hokka_doc_select(DOC_PAGE);
        check(hokka_doc_state_op(DOC_STATE_ATTRS, DOC_PAGE, 0, 0, 0) > 0 &&
              hokka_doc_state_op(DOC_STATE_ATTRS, DOC_CHROME, 0, 0, 0) > 0 &&
              hokka_doc_state_op(DOC_STATE_TEXT, DOC_PAGE, 0, 0, 0) > 0 &&
              page_div != 0 && chrome_span != 0,
              "both documents carry pools and arenas (setup pins)");
        check(attr_pool_slice_exists(DOC_PAGE, DOC_TEXT_ATTR_POOL_NAME,
                                     "data-page-attr", &g_page_custom_record) &&
              attr_pool_slice_exists(DOC_PAGE, DOC_TEXT_ATTR_POOL_NAME,
                                     "id", &g_page_id_record) &&
              attr_pool_slice_exists(DOC_PAGE, DOC_TEXT_ATTR_POOL_NAME,
                                     "class", NULL) &&
              attr_pool_slice_exists(DOC_CHROME, DOC_TEXT_ATTR_POOL_NAME,
                                     "data-chrome-attr", &g_chrome_custom_record) &&
              attr_pool_slice_exists(DOC_CHROME, DOC_TEXT_ATTR_POOL_VALUE,
                                     "chromeheart", &g_chrome_id_record),
              "name/value slices name each document's fixtures exactly");
        check(attr_pool_value_is(DOC_PAGE, g_page_custom_record, "pageheart") &&
              attr_pool_value_is(DOC_PAGE, g_page_id_record, "pagebox") &&
              attr_pool_name_is(DOC_CHROME, g_chrome_custom_record,
                                "data-chrome-attr") &&
              attr_pool_value_is(DOC_CHROME, g_chrome_custom_record,
                                 "chromeheart"),
              "found records carry both name and value slices exactly");
        {
            uint64_t page_name_off = hokka_doc_state_op(
                DOC_ATTR_NAME_OFF, DOC_PAGE, g_page_custom_record, 0, 0);
            uint64_t page_name_len = hokka_doc_state_op(
                DOC_ATTR_NAME_LEN, DOC_PAGE, g_page_custom_record, 0, 0);
            uint64_t page_val_off = hokka_doc_state_op(
                DOC_ATTR_VAL_OFF, DOC_PAGE, g_page_custom_record, 0, 0);
            uint64_t page_val_len = hokka_doc_state_op(
                DOC_ATTR_VAL_LEN, DOC_PAGE, g_page_custom_record, 0, 0);
            uint64_t chrome_name_len = hokka_doc_state_op(
                DOC_ATTR_NAME_LEN, DOC_CHROME, g_chrome_custom_record, 0, 0);
            uint64_t chrome_val_len = hokka_doc_state_op(
                DOC_ATTR_VAL_LEN, DOC_CHROME, g_chrome_custom_record, 0, 0);
            check(page_name_len == strlen("data-page-attr") &&
                  page_val_len == strlen("pageheart") &&
                  page_name_off == page_val_off + page_val_len &&
                  chrome_name_len == strlen("data-chrome-attr") &&
                  chrome_val_len == strlen("chromeheart"),
                  "batch-59 range words agree with the slices (legacy pin)");
        }
        {
            char name_buf[64];
            char val_buf[64];
            attr_at(0, page_div, 1, name_buf, sizeof(name_buf));
            attr_get(page_div, "data-page-attr", val_buf, sizeof(val_buf));
            int page_enum_ok = strcmp(name_buf, "data-page-attr") == 0 &&
                               strcmp(val_buf, "pageheart") == 0;
            attr_at(0, chrome_span, 1, name_buf, sizeof(name_buf));
            attr_get(chrome_span, "data-chrome-attr", val_buf,
                     sizeof(val_buf));
            int chrome_enum_ok = strcmp(name_buf, "data-chrome-attr") == 0 &&
                                 strcmp(val_buf, "chromeheart") == 0;
            check(page_enum_ok && chrome_enum_ok &&
                  attr_pool_name_is(DOC_PAGE, g_page_custom_record,
                                    "data-page-attr") &&
                  attr_pool_value_is(DOC_PAGE, g_page_custom_record,
                                     "pageheart") &&
                  attr_pool_name_is(DOC_CHROME, g_chrome_custom_record,
                                    "data-chrome-attr"),
                  "handle enumerations own the same bytes the slices answer");
        }
        check(!attr_pool_slice_exists(DOC_PAGE, DOC_TEXT_ATTR_POOL_NAME,
                                      "data-chrome-attr", NULL) &&
              !attr_pool_slice_exists(DOC_PAGE, DOC_TEXT_ATTR_POOL_VALUE,
                                      "chromeheart", NULL) &&
              !attr_pool_slice_exists(DOC_CHROME, DOC_TEXT_ATTR_POOL_NAME,
                                      "data-page-attr", NULL) &&
              !attr_pool_slice_exists(DOC_CHROME, DOC_TEXT_ATTR_POOL_VALUE,
                                      "pageheart", NULL),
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
        check(attr_pool_name_is(DOC_PAGE, g_page_custom_record,
                                "data-page-attr") &&
              attr_pool_value_is(DOC_PAGE, g_page_custom_record, "pageheart") &&
              attr_pool_name_is(DOC_CHROME, g_chrome_custom_record,
                                "data-chrome-attr") &&
              attr_pool_value_is(DOC_CHROME, g_chrome_custom_record,
                                 "chromeheart"),
              "slices identical from chrome selection (selection-independent)");
        (void)hokka_doc_select(DOC_PAGE);
        check(attr_pool_value_is(DOC_PAGE, g_page_id_record, "pagebox") &&
              attr_pool_name_is(DOC_PAGE, g_page_custom_record,
                                "data-page-attr") &&
              attr_pool_value_is(DOC_CHROME, g_chrome_custom_record,
                                 "chromeheart"),
              "slices identical from page selection (selection-independent)");
    }

    // 3. Pure-read control: repeated slice reads move no slice,
    //    pool count, node count, text-arena length, or accounted
    //    bytes in either engine.
    {
        uint64_t page_nodes0 = hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0);
        uint64_t chrome_nodes0 = hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0);
        uint64_t page_bytes0 = hokka_ledger_doc_bytes(DOC_PAGE);
        uint64_t chrome_bytes0 = hokka_ledger_doc_bytes(DOC_CHROME);
        uint64_t page_attrs0 = hokka_doc_state_op(DOC_STATE_ATTRS, DOC_PAGE, 0, 0, 0);
        uint64_t chrome_attrs0 = hokka_doc_state_op(DOC_STATE_ATTRS, DOC_CHROME, 0, 0, 0);
        uint64_t page_text0 = hokka_doc_state_op(DOC_STATE_TEXT, DOC_PAGE, 0, 0, 0);
        uint64_t chrome_text0 = hokka_doc_state_op(DOC_STATE_TEXT, DOC_CHROME, 0, 0, 0);
        (void)attr_pool_name_is(DOC_PAGE, g_page_custom_record, "data-page-attr");
        (void)attr_pool_value_is(DOC_PAGE, g_page_custom_record, "pageheart");
        (void)attr_pool_name_is(DOC_CHROME, g_chrome_custom_record,
                                "data-chrome-attr");
        check(attr_pool_name_is(DOC_PAGE, g_page_custom_record,
                                "data-page-attr") &&
              attr_pool_value_is(DOC_PAGE, g_page_custom_record, "pageheart") &&
              attr_pool_name_is(DOC_CHROME, g_chrome_custom_record,
                                "data-chrome-attr") &&
              attr_pool_value_is(DOC_CHROME, g_chrome_custom_record,
                                 "chromeheart") &&
              hokka_doc_state_op(DOC_STATE_ATTRS, DOC_PAGE, 0, 0, 0) == page_attrs0 &&
              hokka_doc_state_op(DOC_STATE_ATTRS, DOC_CHROME, 0, 0, 0) == chrome_attrs0 &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) == page_nodes0 &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) == chrome_nodes0 &&
              hokka_doc_state_op(DOC_STATE_TEXT, DOC_PAGE, 0, 0, 0) == page_text0 &&
              hokka_doc_state_op(DOC_STATE_TEXT, DOC_CHROME, 0, 0, 0) == chrome_text0 &&
              hokka_ledger_doc_bytes(DOC_PAGE) == page_bytes0 &&
              hokka_ledger_doc_bytes(DOC_CHROME) == chrome_bytes0,
              "repeated slice reads never mutate slices, counts, bytes or nodes");
    }

    // 4. `dom_reset` (routed LIFE_RESET) clears the pool AND
    //    `text_buf` in the NAMED document only: op 46 answers 0
    //    there and text ops 38-39 answer "" at every index, while
    //    the other document pins exactly. Reloads re-parse in
    //    that document only. Mirror image.
    {
        (void)hokka_doc_select(DOC_PAGE);
        uint64_t w = hokka_doc_lifecycle_op(LIFE_RESET, DOC_PAGE, 0, 0, 0);
        check(w == 1, "routed page RESET return stays 1 (pinned)");
        check(hokka_doc_state_op(DOC_STATE_ATTRS, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              attr_pool_name_is(DOC_PAGE, 0, "") &&
              attr_pool_value_is(DOC_PAGE, 0, "") &&
              attr_pool_name_is(DOC_PAGE, 7, "") &&
              attr_pool_value_is(DOC_PAGE, 7, ""),
              "page closed: no pool records, slices answer empty");
        check(attr_pool_name_is(DOC_CHROME, g_chrome_custom_record,
                                "data-chrome-attr") &&
              attr_pool_value_is(DOC_CHROME, g_chrome_custom_record,
                                 "chromeheart"),
              "page reset leaves chrome slices pinned");
        check(legacy_load(kPageHtml) > 0, "page reloads (setup)");
        uint32_t reloaded_page_record = 0;
        check(attr_pool_slice_exists(DOC_PAGE, DOC_TEXT_ATTR_POOL_NAME,
                                     "data-page-attr",
                                     &reloaded_page_record) &&
              attr_pool_value_is(DOC_PAGE, reloaded_page_record, "pageheart") &&
              hokka_doc_state_op(DOC_STATE_ATTRS, DOC_PAGE, 0, 0, 0) > 0,
              "reloaded page re-parses fresh slices in that document only");
        check(attr_pool_name_is(DOC_CHROME, g_chrome_custom_record,
                                "data-chrome-attr"),
              "page reload leaves chrome slices pinned");

        (void)hokka_doc_select(DOC_CHROME);
        w = hokka_doc_lifecycle_op(LIFE_RESET, DOC_CHROME, 0, 0, 0);
        check(w == 1, "routed chrome RESET return stays 1 (pinned)");
        check(hokka_doc_state_op(DOC_STATE_ATTRS, DOC_CHROME, 0, 0, 0) == 0 &&
              attr_pool_name_is(DOC_CHROME, 0, "") &&
              attr_pool_value_is(DOC_CHROME, 0, "") &&
              attr_pool_name_is(DOC_CHROME, 7, ""),
              "chrome closed: no pool records, slices answer empty");
        {
            uint32_t still_page_record = 0;
            check(attr_pool_slice_exists(DOC_PAGE, DOC_TEXT_ATTR_POOL_NAME,
                                         "data-page-attr",
                                         &still_page_record) &&
                  still_page_record == reloaded_page_record &&
                  attr_pool_value_is(DOC_PAGE, still_page_record, "pageheart"),
              "chrome reset leaves page slices pinned");
        }
        check(legacy_load(kChromeHtml) > 0, "chrome reloads (setup)");
        uint32_t reloaded_chrome_record = 0;
        check(attr_pool_slice_exists(DOC_CHROME, DOC_TEXT_ATTR_POOL_NAME,
                                     "data-chrome-attr",
                                     &reloaded_chrome_record) &&
              attr_pool_value_is(DOC_CHROME, reloaded_chrome_record,
                                 "chromeheart") &&
              attr_pool_name_is(DOC_CHROME, reloaded_chrome_record,
                                "data-chrome-attr"),
              "reloaded chrome re-parses fresh slices in that document only");
        (void)hokka_doc_select(DOC_PAGE);
    }

    // 5. Legacy pin + refusals: numeric ops 0/46/48 and text op 0
    //    stand untouched (re-pinned in legs 1/2/4); unknown doc_id
    //    answers "" for both slice ops, an unknown text op (999)
    //    answers "" from either document, a far-out-of-range
    //    index answers ""; none of the refusals mutates anything
    //    (all slices, both counts and both accounted bytes pinned
    //    across them).
    {
        uint64_t page_nodes = hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0);
        uint64_t chrome_nodes = hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0);
        uint64_t page_bytes = hokka_ledger_doc_bytes(DOC_PAGE);
        uint64_t chrome_bytes = hokka_ledger_doc_bytes(DOC_CHROME);
        uint32_t found_page = 0, found_chrome = 0;
        int page_ok = attr_pool_slice_exists(DOC_PAGE, DOC_TEXT_ATTR_POOL_NAME,
                                             "data-page-attr", &found_page);
        int chrome_ok = attr_pool_slice_exists(DOC_CHROME, DOC_TEXT_ATTR_POOL_NAME,
                                               "data-chrome-attr", &found_chrome);
        check(page_nodes > 0 && chrome_nodes > 0 && page_ok && chrome_ok &&
              hokka_doc_state_op(DOC_STATE_ATTRS, DOC_PAGE, 0, 0, 0) > 0 &&
              hokka_doc_state_op(DOC_STATE_ATTRS, DOC_CHROME, 0, 0, 0) > 0 &&
              hokka_doc_state_op(DOC_STATE_TEXT, DOC_PAGE, 0, 0, 0) > 0,
              "batch-16/48/59 pinned reads stand (counts, arena length)");
        check(attr_pool_name_is(DOC_UNKNOWN, 0, "") &&
              attr_pool_value_is(DOC_UNKNOWN, 0, "") &&
              attr_pool_name_is(DOC_UNKNOWN, 4242, ""),
              "text ops 38-39 with unknown doc_id answer empty");
        check(attr_pool_slice_is(999, DOC_PAGE, 0, "") &&
              attr_pool_slice_is(999, DOC_CHROME, 0, ""),
              "unknown text op 999 answers empty from either document");
        check(attr_pool_name_is(DOC_PAGE, 4242, "") &&
              attr_pool_value_is(DOC_PAGE, 4242, "") &&
              attr_pool_name_is(DOC_CHROME, 4242, ""),
              "far-out-of-range index answers empty slices");
        check(attr_pool_name_is(DOC_PAGE, found_page, "data-page-attr") &&
              attr_pool_value_is(DOC_CHROME, found_chrome, "chromeheart") &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) == page_nodes &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) == chrome_nodes &&
              hokka_ledger_doc_bytes(DOC_PAGE) == page_bytes &&
              hokka_ledger_doc_bytes(DOC_CHROME) == chrome_bytes,
              "unknown-doc/op/index slice reads mutate no slices, counts, bytes or nodes");
    }

    printf("RESULT %s\n", g_fail ? "FAIL" : "PASS");
    return g_fail ? 1 : 0;
}
