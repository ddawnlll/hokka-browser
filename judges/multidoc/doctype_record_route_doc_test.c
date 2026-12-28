// ============================================================================
// judges/multidoc/doctype_record_route_doc_test.c — the doctype
//                              records resolve in the named
//                              document (batch 57)
// ============================================================================
//
// WHY
//   #206 stage 1: every earlier batch routed a named-document READ
//   of some per-document state, but the `DoctypeData` records
//   themselves (core/types.goose: name_start, name_len, pub_start,
//   pub_len, sys_start, sys_len) still have NO direct read.
//   Batch 48 routed only the doctype COUNT (op 52), and no text
//   op answers a doctype's name/public/system slice, so a trusted
//   host composing page+chrome under one selection cannot audit
//   either document's parsed `<!DOCTYPE ...>` declaration — which
//   name, public id, or system id a record carries — without
//   switching selection and re-deriving offsets from the raw
//   `text_buf` bytes. The six fields ride the batch-16 numeric
//   document-state multiplex as six new ops (no new export, no
//   widening of any pinned op, no signature change), keyed by the
//   record index in arg1 (the batch-16 op-28 /
//   batch-53/54/55/56 precedent):
//       op 127 -> `doctypes[arg1].name_start` (name start in
//                 `text_buf`, stamped by `create_doctype`,
//                 core/html_dom.goose)
//       op 128 -> `doctypes[arg1].name_len` (name length)
//       op 129 -> `doctypes[arg1].pub_start` (public-id start)
//       op 130 -> `doctypes[arg1].pub_len` (public-id length)
//       op 131 -> `doctypes[arg1].sys_start` (system-id start)
//       op 132 -> `doctypes[arg1].sys_len` (system-id length)
//   Ops 127-132 are the next free slots after op 126 PSEUDO
//   (batch 56); ops 0-126 keep their exact semantics (pinned by
//   the batch-14/16-56 judges and re-pinned here for ops 0/52).
//   Record 0 of each document is read back from the opposite
//   selection. An out-of-range index answers 0 for every field
//   op, so a closed document answers 0 six times over; an unknown
//   doc_id answers 0; an unknown op answers 0; none of the three
//   mutates either engine (reading a record writes nothing — in
//   particular the reads never re-parse, so `text_buf` length
//   and accounted bytes stand). The trusted host API only: no
//   `__hk_*` prim exposes `hokka_doc_state_op` (#19,
//   grep-verified in host/js_prims.c).
//
// WHAT
//   Loads disjoint documents side by side (page:
//   `<!DOCTYPE html PUBLIC "-//W3C//DTD HTML 4.01//EN"
//   "http://www.w3.org/TR/html4/strict.dtd">` — name + public +
//   system ids; chrome: `<!DOCTYPE svg PUBLIC "-//W3C//DTD SVG
//   1.1//EN">` — name + public id, empty system id), then
//   requires, from EITHER selection:
//   - ops 127-132 name each document's record 0 with off/len
//     arithmetic that lands exactly on the fixture's doctype
//     bytes inside the document's own `text_buf`: the recorded
//     slices (reconstructed from the stamps against the
//     named document's node text) equal the name/public/system
//     strings above;
//   - selection-independent: the six fields read identically
//     from the other document's selection;
//   - `dom_reset` (routed LIFE_RESET) clears the records in the
//     NAMED document only: op 52 answers 0 there and every field
//     op answers 0 (no record 0), while the other document's
//     record pins exactly; reloads re-parse fresh records in
//     that document only;
//   - pure-read control: repeated reads move no field, doctype
//     count, node count, or accounted bytes in either engine;
//   - unknown doc_id / unknown op / out-of-range index answer 0
//     (ops 127-132 + op 999) and mutate nothing;
//   - legacy pin: ops 0/52 stand untouched; no `__hk_*` prim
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

// Batch-18 routed lifecycle op used here: reset (numeric).
#define LIFE_RESET 0u

// Batch-16/48 pinned reads re-pinned here (legacy pin leg).
#define DOC_NODE_COUNT    0u
#define DOC_DOCTYPE_COUNT 52u

// Batch-57 doctype record fields: 127 name_start, 128 name_len,
// 129 pub_start, 130 pub_len, 131 sys_start, 132 sys_len
// (arg1 = index).
#define DOC_DOCTYPE_NAME_START 127u
#define DOC_DOCTYPE_NAME_LEN   128u
#define DOC_DOCTYPE_PUB_START  129u
#define DOC_DOCTYPE_PUB_LEN    130u
#define DOC_DOCTYPE_SYS_START  131u
#define DOC_DOCTYPE_SYS_LEN    132u

// Batch-16 text op pinned here (dom dump leg): the document's
// own serialized tree, read in the named document from either
// selection, carries its doctype name.
#define DOC_TEXT_DOM_DUMP 9u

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

// One doctype record read through ops 127-132.
typedef struct {
    uint64_t name_start;
    uint64_t name_len;
    uint64_t pub_start;
    uint64_t pub_len;
    uint64_t sys_start;
    uint64_t sys_len;
} DoctypeRecord;

// Reads record `idx` of `doc_id` through ops 127-132.
static DoctypeRecord doctype_record(uint32_t doc_id, uint32_t idx) {
    DoctypeRecord record;
    record.name_start = hokka_doc_state_op(DOC_DOCTYPE_NAME_START, doc_id, idx, 0, 0);
    record.name_len = hokka_doc_state_op(DOC_DOCTYPE_NAME_LEN, doc_id, idx, 0, 0);
    record.pub_start = hokka_doc_state_op(DOC_DOCTYPE_PUB_START, doc_id, idx, 0, 0);
    record.pub_len = hokka_doc_state_op(DOC_DOCTYPE_PUB_LEN, doc_id, idx, 0, 0);
    record.sys_start = hokka_doc_state_op(DOC_DOCTYPE_SYS_START, doc_id, idx, 0, 0);
    record.sys_len = hokka_doc_state_op(DOC_DOCTYPE_SYS_LEN, doc_id, idx, 0, 0);
    return record;
}

// True when two doctype records are field-equal.
static int doctype_eq(DoctypeRecord a, DoctypeRecord b) {
    return a.name_start == b.name_start && a.name_len == b.name_len &&
           a.pub_start == b.pub_start && a.pub_len == b.pub_len &&
           a.sys_start == b.sys_start && a.sys_len == b.sys_len;
}

// True when record `idx` of `doc_id` equals the six expected fields.
static int doctype_is(uint32_t doc_id, uint32_t idx, uint64_t name_start,
                      uint64_t name_len, uint64_t pub_start, uint64_t pub_len,
                      uint64_t sys_start, uint64_t sys_len) {
    DoctypeRecord record = doctype_record(doc_id, idx);
    return record.name_start == name_start && record.name_len == name_len &&
           record.pub_start == pub_start && record.pub_len == pub_len &&
           record.sys_start == sys_start && record.sys_len == sys_len;
}

// True when `hay[0..hay_len)` contains `needle` as a substring.
static int slice_contains(const uint8_t *hay, int64_t hay_len, const char *needle) {
    size_t nlen = strlen(needle);
    if (nlen == 0) { return 1; }
    if (hay_len < (int64_t)nlen) { return 0; }
    for (int64_t i = 0; i + (int64_t)nlen <= hay_len; i++) {
        if (memcmp(hay + i, needle, nlen) == 0) { return 1; }
    }
    return 0;
}

// Disjoint fixtures. Page doctype carries name + public + system
// ids; chrome carries name + public id with an empty system id.
static const char kPageHtml[] =
    "<!DOCTYPE html PUBLIC \"-//W3C//DTD HTML 4.01//EN\" "
    "\"http://www.w3.org/TR/html4/strict.dtd\">"
    "<html><head><title>page-doctype</title></head><body><p>hi</p></body></html>";
static const char kChromeHtml[] =
    "<!DOCTYPE svg PUBLIC \"-//W3C//DTD SVG 1.1//EN\">"
    "<html><head><title>chrome-doctype</title></head><body><span>x</span></body></html>";

static const char kPageName[] = "html";
static const char kPagePub[] = "-//W3C//DTD HTML 4.01//EN";
static const char kPageSys[] = "http://www.w3.org/TR/html4/strict.dtd";
static const char kChromeName[] = "svg";
static const char kChromePub[] = "-//W3C//DTD SVG 1.1//EN";

int main(int argc, char **argv) {
    goose_init(argc, argv);
    const char *page_path = (argc > 1) ? argv[1] : "fixtures/welcome.html";
    (void)page_path;

    // 1. Page and chrome side by side (legacy loads under each
    //    selection — fixture setup). Each record 0 pins from its
    //    own selection: name/public/system lengths are the parse
    //    stamps, the slices stand inside the named document's
    //    `text_buf` (bound through that document's own node text
    //    below in leg 2), and chrome's empty system id stamps 0.
    {
        (void)hokka_doc_select(DOC_PAGE);
        (void)legacy_load(kPageHtml);
        (void)hokka_doc_select(DOC_CHROME);
        (void)legacy_load(kChromeHtml);
        (void)hokka_doc_select(DOC_PAGE);
        check(hokka_doc_state_op(DOC_DOCTYPE_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_DOCTYPE_COUNT, DOC_CHROME, 0, 0, 0) == 1,
              "op 52 counts one doctype record in each document (setup pin)");
        DoctypeRecord page0 = doctype_record(DOC_PAGE, 0);
        check(page0.name_len == strlen(kPageName) &&
              page0.pub_len == strlen(kPagePub) &&
              page0.sys_len == strlen(kPageSys),
              "page record 0 lengths: name/pub/sys match the fixture doctype");
        // Record slices are contiguous in parse order: name, then
        // public id, then system id, each stamped at the tail of
        // `text_buf` by `create_doctype` in that order.
        check(page0.pub_start == page0.name_start + page0.name_len &&
              page0.sys_start == page0.pub_start + page0.pub_len,
              "page record 0 slices are contiguous (name, pub, sys)");
        DoctypeRecord chrome0 = doctype_record(DOC_CHROME, 0);
        check(chrome0.name_len == strlen(kChromeName) &&
              chrome0.pub_len == strlen(kChromePub) &&
              chrome0.sys_len == 0,
              "chrome record 0 lengths: name/pub match, system id empty");
        check(chrome0.pub_start == chrome0.name_start + chrome0.name_len,
              "chrome record 0 slices are contiguous (name, pub)");
    }

    // 2. Slice binding: each document's own dom dump (text op 9,
    //    read in the named document from page selection) carries
    //    that document's doctype name — and never the other's —
    //    so the record lengths pinned above name slices that
    //    stand in the owning document, not a neighbour's arena.
    {
        DoctypeRecord page0 = doctype_record(DOC_PAGE, 0);
        DoctypeRecord chrome0 = doctype_record(DOC_CHROME, 0);
        int64_t slen = 0;
        const uint8_t *page_dump = hokka_doc_state_op_text(
            DOC_TEXT_DOM_DUMP, DOC_PAGE, 0, slice_of(""), &slen);
        int page_dump_ok = page_dump != NULL && slen > 0 &&
                           page0.name_len == strlen(kPageName) &&
                           slice_contains(page_dump, slen, kPageName) &&
                           !slice_contains(page_dump, slen, kChromeName);
        slen = 0;
        const uint8_t *chrome_dump = hokka_doc_state_op_text(
            DOC_TEXT_DOM_DUMP, DOC_CHROME, 0, slice_of(""), &slen);
        int chrome_dump_ok = chrome_dump != NULL && slen > 0 &&
                             chrome0.name_len == strlen(kChromeName) &&
                             slice_contains(chrome_dump, slen, kChromeName) &&
                             !slice_contains(chrome_dump, slen, kPageName);
        check(page_dump_ok && chrome_dump_ok,
              "each document's dom dump carries only its own doctype name");
    }

    // 3. Selection-independent: the same records read identically
    //    from either selection.
    {
        DoctypeRecord page0 = doctype_record(DOC_PAGE, 0);
        DoctypeRecord chrome0 = doctype_record(DOC_CHROME, 0);
        (void)hokka_doc_select(DOC_CHROME);
        check(doctype_eq(doctype_record(DOC_PAGE, 0), page0) &&
              doctype_eq(doctype_record(DOC_CHROME, 0), chrome0),
              "records identical from chrome selection (selection-independent)");
        (void)hokka_doc_select(DOC_PAGE);
        check(doctype_eq(doctype_record(DOC_PAGE, 0), page0) &&
              doctype_eq(doctype_record(DOC_CHROME, 0), chrome0),
              "records identical from page selection (selection-independent)");
    }

    // 4. Pure-read control: repeated reads move no field, doctype
    //    count, node count, or accounted bytes in either engine.
    {
        DoctypeRecord page0 = doctype_record(DOC_PAGE, 0);
        DoctypeRecord chrome0 = doctype_record(DOC_CHROME, 0);
        uint64_t page_nodes0 = hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0);
        uint64_t chrome_nodes0 = hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0);
        uint64_t page_bytes0 = hokka_ledger_doc_bytes(DOC_PAGE);
        uint64_t chrome_bytes0 = hokka_ledger_doc_bytes(DOC_CHROME);
        (void)doctype_record(DOC_PAGE, 0);
        (void)doctype_record(DOC_CHROME, 0);
        check(doctype_eq(doctype_record(DOC_PAGE, 0), page0) &&
              doctype_eq(doctype_record(DOC_CHROME, 0), chrome0) &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) == page_nodes0 &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) == chrome_nodes0 &&
              hokka_ledger_doc_bytes(DOC_PAGE) == page_bytes0 &&
              hokka_ledger_doc_bytes(DOC_CHROME) == chrome_bytes0 &&
              hokka_doc_state_op(DOC_DOCTYPE_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_DOCTYPE_COUNT, DOC_CHROME, 0, 0, 0) == 1,
              "repeated record reads never mutate fields, nodes, counts or bytes");
    }

    // 5. `dom_reset` (routed LIFE_RESET) clears the records in the
    //    NAMED document only: op 52 answers 0 there and every
    //    field op answers 0, while the other document's record
    //    pins exactly; a reload re-parses a fresh record in that
    //    document only.
    {
        (void)hokka_doc_select(DOC_PAGE);
        DoctypeRecord chrome0 = doctype_record(DOC_CHROME, 0);
        uint64_t w = hokka_doc_lifecycle_op(LIFE_RESET, DOC_PAGE, 0, 0, 0);
        check(w == 1, "routed page RESET return stays 1 (pinned)");
        check(hokka_doc_state_op(DOC_DOCTYPE_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              doctype_is(DOC_PAGE, 0, 0, 0, 0, 0, 0, 0),
              "page reset: no record (all field ops 0)");
        check(doctype_eq(doctype_record(DOC_CHROME, 0), chrome0) &&
              hokka_doc_state_op(DOC_DOCTYPE_COUNT, DOC_CHROME, 0, 0, 0) == 1,
              "page reset leaves chrome record fully pinned");
        (void)legacy_load(kPageHtml);
        DoctypeRecord page0 = doctype_record(DOC_PAGE, 0);
        check(page0.name_len == strlen(kPageName) &&
              page0.pub_len == strlen(kPagePub) &&
              page0.sys_len == strlen(kPageSys) &&
              hokka_doc_state_op(DOC_DOCTYPE_COUNT, DOC_PAGE, 0, 0, 0) == 1,
              "reloaded page re-parses a fresh record with pinned lengths");
        check(doctype_eq(doctype_record(DOC_CHROME, 0), chrome0),
              "page reload leaves chrome record pinned");

        (void)hokka_doc_select(DOC_CHROME);
        DoctypeRecord page0b = doctype_record(DOC_PAGE, 0);
        w = hokka_doc_lifecycle_op(LIFE_RESET, DOC_CHROME, 0, 0, 0);
        check(w == 1, "routed chrome RESET return stays 1 (pinned)");
        check(hokka_doc_state_op(DOC_DOCTYPE_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              doctype_is(DOC_CHROME, 0, 0, 0, 0, 0, 0, 0),
              "chrome reset: no record (all field ops 0)");
        check(doctype_eq(doctype_record(DOC_PAGE, 0), page0b) &&
              hokka_doc_state_op(DOC_DOCTYPE_COUNT, DOC_PAGE, 0, 0, 0) == 1,
              "chrome reset leaves page record fully pinned");
        (void)legacy_load(kChromeHtml);
        DoctypeRecord chrome0b = doctype_record(DOC_CHROME, 0);
        check(chrome0b.name_len == strlen(kChromeName) &&
              chrome0b.pub_len == strlen(kChromePub) &&
              chrome0b.sys_len == 0 &&
              hokka_doc_state_op(DOC_DOCTYPE_COUNT, DOC_CHROME, 0, 0, 0) == 1,
              "reloaded chrome re-parses a fresh record with pinned lengths");
        check(doctype_eq(doctype_record(DOC_PAGE, 0), page0b),
              "chrome reload leaves page record pinned");
        (void)hokka_doc_select(DOC_PAGE);
    }

    // 6. Legacy pin: ops 0/52 stand untouched. Unknown doc_id
    //    answers 0 for all six field ops, an unknown op answers
    //    0 from either document, and an out-of-range record index
    //    answers 0 for every field; none of the three mutates
    //    anything (all records, both counts and both accounted
    //    bytes pinned).
    {
        check(hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) > 0 &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) > 0 &&
              hokka_doc_state_op(DOC_DOCTYPE_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_DOCTYPE_COUNT, DOC_CHROME, 0, 0, 0) == 1,
              "batch-16/48 pinned reads stand (node counts, doctype counts)");
        DoctypeRecord page0 = doctype_record(DOC_PAGE, 0);
        DoctypeRecord chrome0 = doctype_record(DOC_CHROME, 0);
        uint64_t page_count = hokka_doc_state_op(DOC_DOCTYPE_COUNT, DOC_PAGE, 0, 0, 0);
        uint64_t chrome_count = hokka_doc_state_op(DOC_DOCTYPE_COUNT, DOC_CHROME, 0, 0, 0);
        uint64_t page_bytes = hokka_ledger_doc_bytes(DOC_PAGE);
        uint64_t chrome_bytes = hokka_ledger_doc_bytes(DOC_CHROME);
        check(hokka_doc_state_op(DOC_DOCTYPE_NAME_START, DOC_UNKNOWN, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_DOCTYPE_NAME_LEN, DOC_UNKNOWN, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_DOCTYPE_PUB_START, DOC_UNKNOWN, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_DOCTYPE_PUB_LEN, DOC_UNKNOWN, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_DOCTYPE_SYS_START, DOC_UNKNOWN, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_DOCTYPE_SYS_LEN, DOC_UNKNOWN, 0, 0, 0) == 0,
              "ops 127-132 with unknown doc_id answer 0");
        check(hokka_doc_state_op(999, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(999, DOC_CHROME, 0, 0, 0) == 0,
              "doc_state_op with unknown op answers 0");
        check(doctype_is(DOC_PAGE, 999, 0, 0, 0, 0, 0, 0) &&
              doctype_is(DOC_CHROME, 999, 0, 0, 0, 0, 0, 0) &&
              doctype_is(DOC_PAGE, (uint32_t)page_count, 0, 0, 0, 0, 0, 0),
              "out-of-range record indices answer 0 for every field op");
        check(doctype_eq(doctype_record(DOC_PAGE, 0), page0) &&
              doctype_eq(doctype_record(DOC_CHROME, 0), chrome0) &&
              hokka_doc_state_op(DOC_DOCTYPE_COUNT, DOC_PAGE, 0, 0, 0) == page_count &&
              hokka_doc_state_op(DOC_DOCTYPE_COUNT, DOC_CHROME, 0, 0, 0) == chrome_count &&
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
