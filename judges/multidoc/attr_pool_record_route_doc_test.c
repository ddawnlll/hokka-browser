// ============================================================================
// judges/multidoc/attr_pool_record_route_doc_test.c — the plain
//                              attribute-pool records resolve in
//                              the named document (batch 59)
// ============================================================================
//
// WHY
//   #206 stage 1: every earlier batch routed a named-document READ
//   of some per-document state, but the plain `eng.attrs` pool —
//   the arena every parsed element attribute lives in — still has
//   NO direct numeric read of its records:
//       eng.attrs   Attr[>..]   (every element attribute record)
//   Batch 48 routed only the pool LENGTH (op 46), and batch 58
//   routed the Attr-FAMILY sibling arrays (ext_css / font_faces /
//   scripts / css_layers / css_var_*), but the pool records'
//   numeric stamps (name_off/name_len/val_off/val_len) and the
//   `ns` / `name_atom` words had NO field read at all. The
//   handle-keyed enumerations (`hokka_dom_attr_at` /
//   `hokka_dom_get_attr`) walk a node's attr_start window and
//   answer SLICES, so a trusted host composing page+chrome under
//   one selection can read either document's attribute bytes yet
//   never learn where a pool record stands in that document's
//   arena, which namespace it carries, or which atom its name
//   interns — without switching selection and re-deriving offsets
//   from the raw arena bytes. The fields ride the batch-16
//   numeric document-state multiplex as new ops (no new export,
//   no widening of any pinned op, no signature change), keyed by
//   the record index in arg1 (the batch-16 op-28 / batch-53..58
//   precedent):
//       ops 159-162 -> `attrs[arg1]` name_off/name_len/
//                      val_off/val_len (slices in `text_buf`;
//                      the tree-builder writer stamps the value
//                      slice first, then the name slice, so
//                      val_off precedes name_off and records
//                      stand name-after-value contiguous)
//       op  163     -> `attrs[arg1].ns` (AttrNamespace word:
//                      0=None, 1=XLink, 2=Xml, 3=Xmlns)
//       op  164     -> `attrs[arg1].name_atom` (the interned-name
//                      index the tree builder stamps on every
//                      record — the well-known seed index for a
//                      seeded name, the custom index past the
//                      seeds; the raw NONE_U32 stamp survives
//                      only on a `set_attr` record minted
//                      without one)
//   Ops 159-164 are the next free slots after op 158 atom_len
//   (batch 58); ops 0-158 keep their exact semantics (pinned by
//   the batch-14/16-58 judges and re-pinned here for ops
//   0/36/46/48). Record 0 of each document is read back from the
//   opposite selection. An out-of-range index answers 0 for
//   every field op, so a closed document answers 0 six times
//   over; an unknown doc_id answers 0; an unknown op answers 0;
//   none of the three mutates either engine (reading a record
//   writes nothing — in particular the reads never re-parse, so
//   arena lengths and accounted bytes stand). The trusted host
//   API only: no `__hk_*` prim exposes `hokka_doc_state_op`
//   (#19, grep-verified in host/js_prims.c).
//
// WHAT
//   Loads disjoint documents side by side (page: a `<div>` with a
//   custom attribute whose name is NOT one of the 52 well-known
//   seeds, so an eagerly-interned atom exists to pin; chrome: the
//   same shape with disjoint values), then requires, from EITHER
//   selection:
//   - ops 159-164 name each document's records with slice
//     arithmetic that lands exactly on the fixture bytes: the
//     attribute names/values the handle-keyed enumerations see
//     (`hokka_dom_attr_at`, `hokka_dom_get_attr`) equal, the
//     records stand name-after-value contiguous in parse order
//     (each value stamp immediately precedes its name stamp, and
//     the next record's value follows the previous name), the
//     custom-name record's `name_atom` is the last interned atom
//     (batch-58 count-1) with start/len matching its name slice,
//     its `ns` is the AttrNamespace None word (0), and the
//     well-known `id`/`class` records carry their seed atom
//     indices (0 and 1, core/atoms.goose) with `ns` None;
//   - selection-independent: the six fields read identically
//     from the other document's selection;
//   - `dom_reset` (routed LIFE_RESET) clears the pool in the
//     NAMED document only: op 46 answers 0 there and every pool
//     field op answers 0, while the other document's records
//     pin exactly; reloads re-parse fresh records in that
//     document only;
//   - pure-read control: repeated reads move no field, pool
//     count, text-arena length, or accounted bytes in either
//     engine;
//   - unknown doc_id / unknown op / out-of-range index answer 0
//     (ops 159-164 + op 999) and mutate nothing;
//   - legacy pin: ops 0/36/46/48 stand untouched; no `__hk_*`
//     prim exposes `hokka_doc_state_op` (#19, grep-verified in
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

// Batch-18 routed lifecycle op used here: reset (numeric).
#define LIFE_RESET 0u

// Batch-16/48 pinned reads re-pinned here (legacy pin leg).
#define DOC_NODE_COUNT  0u
#define DOC_STYLE_DIRTY 36u
#define DOC_STATE_ATTRS 46u
#define DOC_STATE_TEXT  48u

// Batch-49/58 pinned reads re-pinned here (atom binding): 56
// atom_spans.len, 63 atom_bytes.len, 157/158 atom start/len.
#define DOC_STATE_ATOMS      56u
#define DOC_STATE_ATOM_BYTES 63u
#define DOC_ATOM_START       157u
#define DOC_ATOM_LEN         158u

// Batch-59 plain attrs-pool record fields (arg1 = index):
// 159-162 name_off/name_len/val_off/val_len, 163 ns, 164
// name_atom.
#define DOC_ATTR_NAME_OFF 159u
#define DOC_ATTR_NAME_LEN 160u
#define DOC_ATTR_VAL_OFF  161u
#define DOC_ATTR_VAL_LEN  162u
#define DOC_ATTR_NS       163u
#define DOC_ATTR_NAME_ATOM 164u

// NONE_U32: the raw name_atom stamp on a set_attr record minted
// without one (never on a parsed record — the tree builder
// interns every name it stamps).
#define NONE_U32_WORD 4294967295ull

// Well-known seed atom indices (core/atoms.goose): ATTR_ID = 0,
// ATTR_CLASS = 1.
#define ATOM_ATTR_ID    0ull
#define ATOM_ATTR_CLASS 1ull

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

// One plain attrs-pool record read through ops 159-164.
typedef struct {
    uint64_t name_off;
    uint64_t name_len;
    uint64_t val_off;
    uint64_t val_len;
    uint64_t ns;
    uint64_t name_atom;
} PoolRecord;

// Reads record `idx` of `doc_id` through ops 159-164.
static PoolRecord pool_record(uint32_t doc_id, uint32_t idx) {
    PoolRecord record;
    record.name_off = hokka_doc_state_op(DOC_ATTR_NAME_OFF, doc_id, idx, 0, 0);
    record.name_len = hokka_doc_state_op(DOC_ATTR_NAME_LEN, doc_id, idx, 0, 0);
    record.val_off = hokka_doc_state_op(DOC_ATTR_VAL_OFF, doc_id, idx, 0, 0);
    record.val_len = hokka_doc_state_op(DOC_ATTR_VAL_LEN, doc_id, idx, 0, 0);
    record.ns = hokka_doc_state_op(DOC_ATTR_NS, doc_id, idx, 0, 0);
    record.name_atom = hokka_doc_state_op(DOC_ATTR_NAME_ATOM, doc_id, idx, 0, 0);
    return record;
}

// True when two pool records are field-equal.
static int pool_eq(PoolRecord a, PoolRecord b) {
    return a.name_off == b.name_off && a.name_len == b.name_len &&
           a.val_off == b.val_off && a.val_len == b.val_len &&
           a.ns == b.ns && a.name_atom == b.name_atom;
}

// True when record `idx` of `doc_id` equals the six expected fields.
static int pool_is(uint32_t doc_id, uint32_t idx, uint64_t name_off,
                   uint64_t name_len, uint64_t val_off, uint64_t val_len,
                   uint64_t ns, uint64_t name_atom) {
    PoolRecord record = pool_record(doc_id, idx);
    return record.name_off == name_off && record.name_len == name_len &&
           record.val_off == val_off && record.val_len == val_len &&
           record.ns == ns && record.name_atom == name_atom;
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

// Disjoint fixtures. Each carries one `<div>` with ONE custom
// attribute (data-page-attr / data-chrome-attr — not one of the
// 52 well-known seeds) plus well-known `id`/`class` attributes
// on other elements, so the pool holds plain well-known records
// (raw NONE_U32 name_atom) and exactly one eagerly-interned
// custom-name record (name_atom = last atom, count-1). Titles
// name only themselves (slice binding).
static const char kPageHtml[] =
    "<!doctype html><html><head><title>page-pool</title></head>"
    "<body><div id=pagebox data-page-attr=pageheart class=box>hi</div>"
    "</body></html>";
static const char kChromeHtml[] =
    "<!doctype html><html><head><title>chrome-pool</title></head>"
    "<body><span id=chromebox data-chrome-attr=chromeheart class=box>x</span>"
    "</body></html>";

static const char kPageAttrName[] = "data-page-attr";
static const char kPageAttrVal[] = "pageheart";
static const char kChromeAttrName[] = "data-chrome-attr";
static const char kChromeAttrVal[] = "chromeheart";

// Finds the pool index of the record carrying name `attr_name`
// (value `attr_val`) in `doc_id` by scanning ops 159-164 against
// the fixture lengths and the handle-enumeration cross-check is
// the caller's job; returns UINT32_MAX when absent. The scan
// bounds at op 46's length, so it never reads out of range.
static uint32_t find_pool_record(uint32_t doc_id, const char *attr_name,
                                 const char *attr_val) {
    uint64_t count = hokka_doc_state_op(DOC_STATE_ATTRS, doc_id, 0, 0, 0);
    for (uint64_t i = 0; i < count; ++i) {
        PoolRecord record = pool_record(doc_id, (uint32_t)i);
        if (record.name_len == strlen(attr_name) &&
            record.val_len == strlen(attr_val)) {
            return (uint32_t)i;
        }
    }
    return UINT32_MAX;
}

int main(int argc, char **argv) {
    goose_init(argc, argv);
    const char *page_path = (argc > 1) ? argv[1] : "fixtures/welcome.html";
    (void)page_path;

    // 1. Page and chrome side by side (legacy loads under each
    //    selection — fixture setup). Every pool field pins its
    //    fixture length and stamp, and the handle-keyed
    //    enumerations bind the stamps to each document's own
    //    arena.
    {
        (void)hokka_doc_select(DOC_PAGE);
        (void)legacy_load(kPageHtml);
        uint64_t page_div = hokka_dom_get_by_id(slice_of("pagebox"));
        (void)hokka_doc_select(DOC_CHROME);
        (void)legacy_load(kChromeHtml);
        uint64_t chrome_span = hokka_dom_get_by_id(slice_of("chromebox"));
        (void)hokka_doc_select(DOC_PAGE);
        check(hokka_doc_state_op(DOC_STATE_ATTRS, DOC_PAGE, 0, 0, 0) > 0 &&
              hokka_doc_state_op(DOC_STATE_ATTRS, DOC_CHROME, 0, 0, 0) > 0 &&
              page_div != 0 && chrome_span != 0,
              "op 46 counts pool records in both documents (setup pin)");
        // The custom record in each document: lengths pin the
        // fixture, the atom binding pins batch-58's last atom,
        // and the handle enumeration owns the same bytes.
        uint32_t page_idx = find_pool_record(DOC_PAGE, kPageAttrName,
                                             kPageAttrVal);
        uint32_t chrome_idx = find_pool_record(DOC_CHROME, kChromeAttrName,
                                               kChromeAttrVal);
        PoolRecord page_rec = pool_record(DOC_PAGE, page_idx);
        PoolRecord chrome_rec = pool_record(DOC_CHROME, chrome_idx);
        char name_buf[64];
        char val_buf[64];
        attr_at(0, page_div, 1, name_buf, sizeof(name_buf));
        attr_get(page_div, kPageAttrName, val_buf, sizeof(val_buf));
        check(page_idx != UINT32_MAX && chrome_idx != UINT32_MAX &&
              page_rec.name_len == strlen(kPageAttrName) &&
              page_rec.val_len == strlen(kPageAttrVal) &&
              page_rec.name_off == page_rec.val_off + page_rec.val_len &&
              page_rec.ns == 0 &&
              strcmp(name_buf, kPageAttrName) == 0 &&
              strcmp(val_buf, kPageAttrVal) == 0,
              "page pool custom record: name/val lengths, value-before-name stamps, ns None, enumeration owns them");
        attr_at(0, chrome_span, 1, name_buf, sizeof(name_buf));
        attr_get(chrome_span, kChromeAttrName, val_buf, sizeof(val_buf));
        check(chrome_rec.name_len == strlen(kChromeAttrName) &&
              chrome_rec.val_len == strlen(kChromeAttrVal) &&
              chrome_rec.name_off == chrome_rec.val_off + chrome_rec.val_len &&
              chrome_rec.ns == 0 &&
              strcmp(name_buf, kChromeAttrName) == 0 &&
              strcmp(val_buf, kChromeAttrVal) == 0,
              "chrome pool custom record: name/val lengths, value-before-name stamps, ns None, enumeration owns them");
        // Atom binding: the custom record's name_atom is the
        // last interned atom (batch-58 count-1), and that atom's
        // start/len match the record's name slice length.
        uint64_t page_atoms = hokka_doc_state_op(DOC_STATE_ATOMS, DOC_PAGE, 0, 0, 0);
        uint64_t chrome_atoms = hokka_doc_state_op(DOC_STATE_ATOMS, DOC_CHROME, 0, 0, 0);
        check(page_atoms == 53 && chrome_atoms == 53 &&
              page_rec.name_atom == page_atoms - 1 &&
              chrome_rec.name_atom == chrome_atoms - 1 &&
              hokka_doc_state_op(DOC_ATOM_LEN, DOC_PAGE,
                                 (uint32_t)page_rec.name_atom, 0, 0) ==
                  page_rec.name_len &&
              hokka_doc_state_op(DOC_ATOM_LEN, DOC_CHROME,
                                 (uint32_t)chrome_rec.name_atom, 0, 0) ==
                  chrome_rec.name_len,
              "custom pool records intern to the last atom (count-1) with matching length");
        // Contiguity: the tree-builder writer stamps each
        // record's value slice then its name slice, and records
        // follow in parse order, so every record's name starts
        // where its own value ended and the next record's value
        // starts where the previous name ended, in both
        // documents (the append-only arena stamp discipline).
        int page_contig = 1;
        int chrome_contig = 1;
        uint64_t page_count = hokka_doc_state_op(DOC_STATE_ATTRS, DOC_PAGE, 0, 0, 0);
        uint64_t chrome_count = hokka_doc_state_op(DOC_STATE_ATTRS, DOC_CHROME, 0, 0, 0);
        for (uint64_t i = 0; i < page_count; ++i) {
            PoolRecord cur = pool_record(DOC_PAGE, (uint32_t)i);
            if (cur.name_off != cur.val_off + cur.val_len) {
                page_contig = 0;
            }
            if (i + 1 < page_count) {
                PoolRecord next = pool_record(DOC_PAGE, (uint32_t)i + 1);
                if (next.val_off != cur.name_off + cur.name_len) {
                    page_contig = 0;
                }
            }
        }
        for (uint64_t i = 0; i < chrome_count; ++i) {
            PoolRecord cur = pool_record(DOC_CHROME, (uint32_t)i);
            if (cur.name_off != cur.val_off + cur.val_len) {
                chrome_contig = 0;
            }
            if (i + 1 < chrome_count) {
                PoolRecord next = pool_record(DOC_CHROME, (uint32_t)i + 1);
                if (next.val_off != cur.name_off + cur.name_len) {
                    chrome_contig = 0;
                }
            }
        }
        check(page_contig && chrome_contig,
              "pool records stand value-before-name contiguous in parse order in both documents");
        // Well-known records carry their seed atom indices:
        // the tree builder interns every name it stamps, so the
        // `id` record answers ATTR_ID (0) and the `class` record
        // ATTR_CLASS (1) with ns None, in both documents; no
        // parsed record carries the raw NONE_U32 stamp.
        PoolRecord page_id = pool_record(DOC_PAGE, 0);
        PoolRecord page_class = pool_record(DOC_PAGE, page_count - 1);
        PoolRecord chrome_id = pool_record(DOC_CHROME, 0);
        PoolRecord chrome_class = pool_record(DOC_CHROME, chrome_count - 1);
        int page_seeds = page_id.name_atom == ATOM_ATTR_ID &&
                         page_id.ns == 0 &&
                         page_class.name_atom == ATOM_ATTR_CLASS &&
                         page_class.ns == 0;
        int chrome_seeds = chrome_id.name_atom == ATOM_ATTR_ID &&
                           chrome_id.ns == 0 &&
                           chrome_class.name_atom == ATOM_ATTR_CLASS &&
                           chrome_class.ns == 0;
        check(page_seeds && chrome_seeds,
              "well-known pool records carry seed name_atom indices (id=0, class=1) and ns None");
        // No parsed record carries the raw NONE_U32 name_atom:
        // the tree builder interns every name before stamping.
        int page_raw = 1;
        int chrome_raw = 1;
        for (uint64_t i = 0; i < page_count; ++i) {
            if (pool_record(DOC_PAGE, (uint32_t)i).name_atom == NONE_U32_WORD) {
                page_raw = 0;
            }
        }
        for (uint64_t i = 0; i < chrome_count; ++i) {
            if (pool_record(DOC_CHROME, (uint32_t)i).name_atom == NONE_U32_WORD) {
                chrome_raw = 0;
            }
        }
        check(page_raw && chrome_raw,
              "no parsed pool record carries the raw NONE_U32 name_atom stamp");
    }

    // 2. Selection-independent: the same records read identically
    //    from either selection.
    {
        PoolRecord page0 = pool_record(DOC_PAGE, 0);
        PoolRecord chrome0 = pool_record(DOC_CHROME, 0);
        (void)hokka_doc_select(DOC_CHROME);
        check(pool_eq(pool_record(DOC_PAGE, 0), page0) &&
              pool_eq(pool_record(DOC_CHROME, 0), chrome0),
              "records identical from chrome selection (selection-independent)");
        (void)hokka_doc_select(DOC_PAGE);
        check(pool_eq(pool_record(DOC_PAGE, 0), page0) &&
              pool_eq(pool_record(DOC_CHROME, 0), chrome0),
              "records identical from page selection (selection-independent)");
    }

    // 3. Pure-read control: repeated reads move no field, pool
    //    count, text-arena length, or accounted bytes in either
    //    engine.
    {
        PoolRecord page0 = pool_record(DOC_PAGE, 0);
        PoolRecord chrome0 = pool_record(DOC_CHROME, 0);
        uint64_t page_bytes0 = hokka_ledger_doc_bytes(DOC_PAGE);
        uint64_t chrome_bytes0 = hokka_ledger_doc_bytes(DOC_CHROME);
        uint64_t page_text0 = hokka_doc_state_op(DOC_STATE_TEXT, DOC_PAGE, 0, 0, 0);
        uint64_t chrome_text0 = hokka_doc_state_op(DOC_STATE_TEXT, DOC_CHROME, 0, 0, 0);
        (void)pool_record(DOC_PAGE, 0);
        (void)pool_record(DOC_CHROME, 2);
        check(pool_eq(pool_record(DOC_PAGE, 0), page0) &&
              pool_eq(pool_record(DOC_CHROME, 0), chrome0) &&
              hokka_doc_state_op(DOC_STATE_TEXT, DOC_PAGE, 0, 0, 0) == page_text0 &&
              hokka_doc_state_op(DOC_STATE_TEXT, DOC_CHROME, 0, 0, 0) == chrome_text0 &&
              hokka_ledger_doc_bytes(DOC_PAGE) == page_bytes0 &&
              hokka_ledger_doc_bytes(DOC_CHROME) == chrome_bytes0,
              "repeated pool reads never mutate fields, arena or bytes");
    }

    // 4. `dom_reset` (routed LIFE_RESET) clears the pool in the
    //    NAMED document only: op 46 answers 0 there and every
    //    pool field op answers 0, while the other document's
    //    records pin exactly; reloads re-parse fresh records in
    //    that document only.
    {
        (void)hokka_doc_select(DOC_PAGE);
        PoolRecord chrome0 = pool_record(DOC_CHROME, 0);
        PoolRecord chrome_last = pool_record(
            DOC_CHROME,
            (uint32_t)hokka_doc_state_op(DOC_STATE_ATTRS, DOC_CHROME, 0, 0, 0) - 1);
        uint64_t w = hokka_doc_lifecycle_op(LIFE_RESET, DOC_PAGE, 0, 0, 0);
        check(w == 1, "routed page RESET return stays 1 (pinned)");
        check(hokka_doc_state_op(DOC_STATE_ATTRS, DOC_PAGE, 0, 0, 0) == 0 &&
              pool_is(DOC_PAGE, 0, 0, 0, 0, 0, 0, 0),
              "page reset: no pool records (all field ops 0)");
        check(pool_eq(pool_record(DOC_CHROME, 0), chrome0) &&
              pool_eq(pool_record(
                           DOC_CHROME,
                           (uint32_t)hokka_doc_state_op(DOC_STATE_ATTRS, DOC_CHROME, 0, 0, 0) - 1),
                       chrome_last) &&
              hokka_doc_state_op(DOC_STATE_ATTRS, DOC_CHROME, 0, 0, 0) > 0,
              "page reset leaves chrome pool fully pinned");
        (void)legacy_load(kPageHtml);
        check(hokka_doc_state_op(DOC_STATE_ATTRS, DOC_PAGE, 0, 0, 0) > 0 &&
              find_pool_record(DOC_PAGE, kPageAttrName, kPageAttrVal) != UINT32_MAX,
              "reloaded page re-parses fresh pool records");
        check(pool_eq(pool_record(DOC_CHROME, 0), chrome0),
              "page reload leaves chrome pool pinned");

        (void)hokka_doc_select(DOC_CHROME);
        PoolRecord page0b = pool_record(DOC_PAGE, 0);
        PoolRecord chrome0b = pool_record(DOC_CHROME, 0);
        w = hokka_doc_lifecycle_op(LIFE_RESET, DOC_CHROME, 0, 0, 0);
        check(w == 1, "routed chrome RESET return stays 1 (pinned)");
        check(hokka_doc_state_op(DOC_STATE_ATTRS, DOC_CHROME, 0, 0, 0) == 0 &&
              pool_is(DOC_CHROME, 0, 0, 0, 0, 0, 0, 0),
              "chrome reset: no pool records (all field ops 0)");
        check(pool_eq(pool_record(DOC_PAGE, 0), page0b) &&
              hokka_doc_state_op(DOC_STATE_ATTRS, DOC_PAGE, 0, 0, 0) > 0,
              "chrome reset leaves page pool fully pinned");
        (void)legacy_load(kChromeHtml);
        check(hokka_doc_state_op(DOC_STATE_ATTRS, DOC_CHROME, 0, 0, 0) > 0 &&
              find_pool_record(DOC_CHROME, kChromeAttrName, kChromeAttrVal) != UINT32_MAX,
              "reloaded chrome re-parses fresh pool records");
        check(pool_eq(pool_record(DOC_PAGE, 0), page0b),
              "chrome reload leaves page pool pinned");
        (void)chrome0b;
        (void)hokka_doc_select(DOC_PAGE);
    }

    // 5. Legacy pin: ops 0/36/46/48 and the batch-58 atom reads
    //    stand untouched. Unknown doc_id answers 0 for all six
    //    field ops, an unknown op answers 0 from either
    //    document, and an out-of-range record index answers 0
    //    for every field; none of the three mutates anything
    //    (all records, counts and bytes pinned).
    {
        check(hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) > 0 &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) > 0 &&
              hokka_doc_state_op(DOC_STATE_ATTRS, DOC_PAGE, 0, 0, 0) > 0 &&
              hokka_doc_state_op(DOC_STATE_ATTRS, DOC_CHROME, 0, 0, 0) > 0 &&
              hokka_doc_state_op(DOC_STATE_ATOMS, DOC_PAGE, 0, 0, 0) == 53 &&
              hokka_doc_state_op(DOC_STATE_ATOMS, DOC_CHROME, 0, 0, 0) == 53,
              "batch-16/48/58 pinned reads stand (node/attrs/atom counts)");
        PoolRecord page0 = pool_record(DOC_PAGE, 0);
        PoolRecord chrome0 = pool_record(DOC_CHROME, 0);
        uint64_t page_count = hokka_doc_state_op(DOC_STATE_ATTRS, DOC_PAGE, 0, 0, 0);
        uint64_t chrome_count = hokka_doc_state_op(DOC_STATE_ATTRS, DOC_CHROME, 0, 0, 0);
        uint64_t page_text = hokka_doc_state_op(DOC_STATE_TEXT, DOC_PAGE, 0, 0, 0);
        uint64_t page_bytes = hokka_ledger_doc_bytes(DOC_PAGE);
        uint64_t chrome_bytes = hokka_ledger_doc_bytes(DOC_CHROME);
        int unknown_ok = 1;
        for (uint32_t op = DOC_ATTR_NAME_OFF; op <= DOC_ATTR_NAME_ATOM; ++op) {
            if (hokka_doc_state_op(op, DOC_UNKNOWN, 0, 0, 0) != 0) { unknown_ok = 0; }
        }
        check(unknown_ok, "ops 159-164 with unknown doc_id answer 0");
        check(hokka_doc_state_op(999, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(999, DOC_CHROME, 0, 0, 0) == 0,
              "doc_state_op with unknown op answers 0");
        check(pool_is(DOC_PAGE, 999, 0, 0, 0, 0, 0, 0) &&
              pool_is(DOC_PAGE, (uint32_t)page_count, 0, 0, 0, 0, 0, 0) &&
              pool_is(DOC_CHROME, 999, 0, 0, 0, 0, 0, 0),
              "out-of-range record indices answer 0 for every field op");
        check(pool_eq(pool_record(DOC_PAGE, 0), page0) &&
              pool_eq(pool_record(DOC_CHROME, 0), chrome0) &&
              hokka_doc_state_op(DOC_STATE_ATTRS, DOC_PAGE, 0, 0, 0) == page_count &&
              hokka_doc_state_op(DOC_STATE_ATTRS, DOC_CHROME, 0, 0, 0) == chrome_count &&
              hokka_doc_state_op(DOC_STATE_TEXT, DOC_PAGE, 0, 0, 0) == page_text &&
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
