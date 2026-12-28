// ============================================================================
// judges/multidoc/outbuf_route_doc_test.c — the RESULT-BUFFER
//                              bytes resolve in the named
//                              document (batch 79)
// ============================================================================
//
// WHY
//   #206 stage 1: batch 50 routed the LENGTH of the shared
//   result buffer (`eng.out_buf.len`, numeric op 73), and
//   batches 76-78 routed the var() scratch, decoded-html copy
//   and stress-buffer BYTES — but no named-document read
//   answers the result-buffer bytes themselves.
//   `hokka_dom_dump__doc` / `hokka_html5lib_tree_dump__doc`
//   (core/hokka.goose, core/semantic.goose `dom_to_text`) clear
//   then fill the SELECTED document's `out_buf` and return its
//   slice; the buffer is left standing holding the last
//   formatted result, so a host composing page+chrome under
//   one selection can measure either document's last result
//   (op 73) yet never read its bytes without switching
//   selection and re-formatting (which itself restamps the
//   buffer). The bytes ride the batch-16 text document-state
//   multiplex as one new op (no new export, no widening of any
//   pinned op, no signature change), keyed by nothing (arg1
//   unused — the buffer is a whole-buffer slice, the
//   text-op-0 whole-document precedent):
//       text op 50 -> `out_buf[..]` of the document
//                     `doc_id` names
//   Text op 50 is the next free slot after text op 49 (stress
//   buffer, batch 78); text ops 0-49 keep their exact semantics
//   (pinned by the batch-16..78 judges and re-pinned here for
//   text op 0 (title binding leg) and the numeric ops 0/73).
//   A document whose `out_buf` was cleared and never refilled
//   answers "" (op 73 answers 0 for it); an unknown doc_id
//   answers ""; an unknown op answers ""; none of the answers
//   mutates either engine (reading the buffer writes nothing —
//   nothing is re-formatted).
//
// WHAT
//   Loads disjoint documents side by side (page/chrome mirrors
//   with disjoint body text), then leaves a disjoint last
//   result standing in each buffer under its own selection
//   (page: `hokka_dom_dump()` of the page; chrome:
//   `hokka_html5lib_tree_dump()` of the chrome), then requires,
//   from EITHER selection:
//   - text op 50 answers each document's result bytes exactly
//     (full-buffer equality against the selection-bound dump
//     slice captured just before, and byte length == numeric
//     op 73), and no page buffer equals the chrome buffer or
//     vice versa at any arg1 (the op ignores arg1 — leg 5 pins
//     the arg1-independence with a nonzero arg1);
//   - selection-independent: the same buffers read identically
//     from either selection, and each document's own title
//     (text op 0) names only itself;
//   - pure-read control: repeated slice reads move no buffer,
//     op-73 length, node count, or accounted bytes in either
//     engine, and a fresh dump in one document restamps only
//     that document's buffer while the other document's buffer
//     stands exactly;
//   - reset pin: `dom_reset` (routed LIFE_RESET) CLEARS
//     `out_buf` (batch-50 idiom: `dom_reset` in core/dom.goose
//     clears the field outright — the mirror image of the
//     batches 76-78 residue buffers), so a closed document
//     answers "" with op 73 at 0, while the other document
//     pins exactly; a fresh dump after a reload restamps only
//     that document. Mirror image.
//   - legacy pin: numeric ops 0/73 and text op 0 stand
//     untouched; unknown doc_id / unknown text op (999)
//     answer "" and mutate nothing (buffers, counts and both
//     accounted bytes pinned across the refusals); no `__hk_*`
//     prim exposes `hokka_doc_state_op_text` (#19,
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

// Batch-16/50 pinned reads re-pinned here (legacy pin leg):
// 0 nodes, 73 out_buf bytes.
#define DOC_NODE_COUNT 0u
#define DOC_OUTBUF_LEN 73u

// Batch-16 text op pinned here (title binding leg).
#define DOC_TEXT_TITLE 0u

// Batch-79 result-buffer slice: 50 out_buf.
#define DOC_TEXT_OUTBUF 50u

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

// True when text op `op`'s whole-buffer slice in `doc_id` (arg1 = 0)
// byte-equals `want_set`[0..`want_len`). With `want_len` == 0 the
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

// True when the batch-79 result-buffer slice (text op 50) of
// `doc_id` byte-equals `want`[0..`want_len`).
// (arg1 must be ignored — the buffer is a whole-buffer slice).
// NOTE: the buffer is NOT a record family — no count op indexes
// it — so there is no scan helper; absence is pinned by
// full-buffer equality + length.
static int outbuf_is(uint32_t doc_id, const uint8_t *want, size_t want_len) {
    return slice_equals(DOC_TEXT_OUTBUF, doc_id, 0, want, want_len);
}

// Disjoint fixtures (probe-verified, batch-70..78 shape).
static const char kPageHtml[] =
    "<!doctype html><html><head><title>page-outbuf</title></head>"
    "<body><p>page outbuf body</p></body></html>";
static const char kChromeHtml[] =
    "<!doctype html><html><head><title>chrome-outbuf</title></head>"
    "<body><p>chrome outbuf body</p></body></html>";

static const char kPageTitle[] = "page-outbuf";
static const char kChromeTitle[] = "chrome-outbuf";

int main(int argc, char **argv) {
    goose_init(argc, argv);
    const char *page_path = (argc > 1) ? argv[1] : "fixtures/welcome.html";
    (void)page_path;

    uint64_t page_len = 0, chrome_len = 0;
    static uint8_t page_dump[65536];
    static uint8_t chrome_dump[65536];
    size_t page_dump_len = 0, chrome_dump_len = 0;

    // 1. Page and chrome side by side (legacy loads under each
    //    selection — fixture setup), then a disjoint last result
    //    left standing in each buffer under its own selection
    //    (page: hokka_dom_dump; chrome: the html5lib tree dump).
    //    Text op 50 answers each document's result bytes exactly,
    //    and its byte length equals that document's op-73 length.
    //    Cross-document absence is pinned by full-buffer
    //    inequality (a whole-buffer family has no scan — see
    //    outbuf_is): the page buffer carries the page body text
    //    only and never the chrome body text, and vice versa.
    {
        (void)hokka_doc_select(DOC_PAGE);
        check(legacy_load(kPageHtml) > 0, "page loads (setup)");
        (void)hokka_doc_select(DOC_CHROME);
        check(legacy_load(kChromeHtml) > 0, "chrome loads (setup)");
        (void)hokka_doc_select(DOC_PAGE);
        check(hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) > 0 &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) > 0,
              "both documents carry nodes (setup pins)");
        check(hokka_doc_state_op(DOC_OUTBUF_LEN, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_OUTBUF_LEN, DOC_CHROME, 0, 0, 0) == 0 &&
              outbuf_is(DOC_PAGE, NULL, 0) && outbuf_is(DOC_CHROME, NULL, 0),
              "freshly loaded documents answer empty out_buf (setup pins)");
        int64_t len = -1;
        const uint8_t *dump = hokka_dom_dump(&len);
        check(dump && len > 0 && (size_t)len < sizeof(page_dump),
              "page dom_dump formats (setup)");
        if (dump && len > 0 && (size_t)len < sizeof(page_dump)) {
            memcpy(page_dump, dump, (size_t)len);
            page_dump_len = (size_t)len;
        }
        (void)hokka_doc_select(DOC_CHROME);
        len = -1;
        dump = hokka_html5lib_tree_dump(&len);
        check(dump && len > 0 && (size_t)len < sizeof(chrome_dump),
              "chrome html5lib tree dump formats (setup)");
        if (dump && len > 0 && (size_t)len < sizeof(chrome_dump)) {
            memcpy(chrome_dump, dump, (size_t)len);
            chrome_dump_len = (size_t)len;
        }
        (void)hokka_doc_select(DOC_PAGE);
        page_len = hokka_doc_state_op(DOC_OUTBUF_LEN, DOC_PAGE, 0, 0, 0);
        chrome_len = hokka_doc_state_op(DOC_OUTBUF_LEN, DOC_CHROME, 0, 0, 0);
        check(page_len == page_dump_len && chrome_len == chrome_dump_len &&
              page_len > 0 && chrome_len > 0,
              "op-73 lengths pin the probed dumps (setup pins)");
        check(outbuf_is(DOC_PAGE, page_dump, page_dump_len) &&
              outbuf_is(DOC_CHROME, chrome_dump, chrome_dump_len),
              "text op 50 answers each document's result bytes exactly");
        check(!outbuf_is(DOC_PAGE, chrome_dump, chrome_dump_len) &&
              !outbuf_is(DOC_CHROME, page_dump, page_dump_len) &&
              !outbuf_is(DOC_PAGE, NULL, 0) && !outbuf_is(DOC_CHROME, NULL, 0),
              "cross-document absence: no buffer equals the other document's result, nor empty");
    }

    // 2. Slice binding + selection independence: each document's
    //    own title (text op 0, read in the named document) names
    //    only itself; the buffers read identically from either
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
        check(outbuf_is(DOC_PAGE, page_dump, page_dump_len) &&
              outbuf_is(DOC_CHROME, chrome_dump, chrome_dump_len),
              "buffers identical from chrome selection (selection-independent)");
        (void)hokka_doc_select(DOC_PAGE);
        check(outbuf_is(DOC_PAGE, page_dump, page_dump_len) &&
              outbuf_is(DOC_CHROME, chrome_dump, chrome_dump_len),
              "buffers identical from page selection (selection-independent)");
    }

    // 3. Pure-read control: repeated slice reads move no buffer,
    //    op-73 length, node count, or accounted bytes in either
    //    engine. A fresh chrome dump (the other format) restamps
    //    only chrome while the page buffer stands.
    {
        uint64_t page_nodes0 = hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0);
        uint64_t chrome_nodes0 = hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0);
        uint64_t page_bytes0 = hokka_ledger_doc_bytes(DOC_PAGE);
        uint64_t chrome_bytes0 = hokka_ledger_doc_bytes(DOC_CHROME);
        (void)outbuf_is(DOC_PAGE, page_dump, page_dump_len);
        (void)outbuf_is(DOC_CHROME, chrome_dump, chrome_dump_len);
        check(outbuf_is(DOC_PAGE, page_dump, page_dump_len) &&
              outbuf_is(DOC_CHROME, chrome_dump, chrome_dump_len) &&
              hokka_doc_state_op(DOC_OUTBUF_LEN, DOC_PAGE, 0, 0, 0) == page_len &&
              hokka_doc_state_op(DOC_OUTBUF_LEN, DOC_CHROME, 0, 0, 0) == chrome_len &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) == page_nodes0 &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) == chrome_nodes0 &&
              hokka_ledger_doc_bytes(DOC_PAGE) == page_bytes0 &&
              hokka_ledger_doc_bytes(DOC_CHROME) == chrome_bytes0,
              "repeated slice reads never mutate buffers, counts, bytes or nodes");
        (void)hokka_doc_select(DOC_CHROME);
        int64_t len = -1;
        const uint8_t *dump = hokka_dom_dump(&len);
        check(dump && len > 0 && (size_t)len < sizeof(chrome_dump),
              "chrome shorter re-dump (setup)");
        if (dump && len > 0 && (size_t)len < sizeof(chrome_dump)) {
            memcpy(chrome_dump, dump, (size_t)len);
            chrome_dump_len = (size_t)len;
        }
        chrome_len = hokka_doc_state_op(DOC_OUTBUF_LEN, DOC_CHROME, 0, 0, 0);
        check(outbuf_is(DOC_CHROME, chrome_dump, chrome_dump_len) &&
              chrome_len == chrome_dump_len &&
              outbuf_is(DOC_PAGE, page_dump, page_dump_len),
              "chrome re-dump restamps chrome only; page buffer untouched");
        (void)hokka_doc_select(DOC_CHROME);
        len = -1;
        dump = hokka_html5lib_tree_dump(&len);
        check(dump && len > 0 && (size_t)len < sizeof(chrome_dump),
              "chrome dump restored (setup)");
        if (dump && len > 0 && (size_t)len < sizeof(chrome_dump)) {
            memcpy(chrome_dump, dump, (size_t)len);
            chrome_dump_len = (size_t)len;
        }
        chrome_len = hokka_doc_state_op(DOC_OUTBUF_LEN, DOC_CHROME, 0, 0, 0);
        (void)hokka_doc_select(DOC_PAGE);
        check(outbuf_is(DOC_PAGE, page_dump, page_dump_len) &&
              outbuf_is(DOC_CHROME, chrome_dump, chrome_dump_len),
              "both result buffers restand after the re-dump probe (setup pins)");
    }

    // 4. Reset pin: `dom_reset` (routed LIFE_RESET) CLEARS
    //    `out_buf` (batch-50 idiom: `dom_reset` in core/dom.goose
    //    clears the field outright — the mirror image of the
    //    batches 76-78 residue buffers), so a closed document
    //    answers "" with op 73 at 0, while the other document
    //    pins exactly. A fresh dump after a reload restamps
    //    only that document. Mirror image.
    {
        (void)hokka_doc_select(DOC_PAGE);
        uint64_t w = hokka_doc_lifecycle_op(LIFE_RESET, DOC_PAGE, 0, 0, 0);
        check(w == 1, "routed page RESET return stays 1 (pinned)");
        check(hokka_doc_state_op(DOC_OUTBUF_LEN, DOC_PAGE, 0, 0, 0) == 0 &&
              outbuf_is(DOC_PAGE, NULL, 0),
              "page closed: out_buf CLEARS (op 73 0, text op 50 empty — dom_reset clears the buffer)");
        check(outbuf_is(DOC_CHROME, chrome_dump, chrome_dump_len) &&
              hokka_doc_state_op(DOC_OUTBUF_LEN, DOC_CHROME, 0, 0, 0) == chrome_len,
              "page reset leaves chrome result pinned");
        check(legacy_load(kPageHtml) > 0, "page reloads (setup)");
        check(hokka_doc_state_op(DOC_OUTBUF_LEN, DOC_PAGE, 0, 0, 0) == 0 &&
              outbuf_is(DOC_PAGE, NULL, 0),
              "reloaded page answers empty until its next dump (cleared buffer, fresh load never formats)");
        int64_t len = -1;
        const uint8_t *dump = hokka_dom_dump(&len);
        check(dump && len > 0 && (size_t)len < sizeof(page_dump),
              "page re-dump formats (setup)");
        if (dump && len > 0 && (size_t)len < sizeof(page_dump)) {
            memcpy(page_dump, dump, (size_t)len);
            page_dump_len = (size_t)len;
        }
        page_len = hokka_doc_state_op(DOC_OUTBUF_LEN, DOC_PAGE, 0, 0, 0);
        check(page_len == page_dump_len &&
              outbuf_is(DOC_PAGE, page_dump, page_dump_len) &&
              outbuf_is(DOC_CHROME, chrome_dump, chrome_dump_len),
              "re-dumped page result stands in that document only");

        (void)hokka_doc_select(DOC_CHROME);
        w = hokka_doc_lifecycle_op(LIFE_RESET, DOC_CHROME, 0, 0, 0);
        check(w == 1, "routed chrome RESET return stays 1 (pinned)");
        check(hokka_doc_state_op(DOC_OUTBUF_LEN, DOC_CHROME, 0, 0, 0) == 0 &&
              outbuf_is(DOC_CHROME, NULL, 0),
              "chrome closed: out_buf CLEARS (op 73 0, text op 50 empty — dom_reset clears the buffer)");
        check(outbuf_is(DOC_PAGE, page_dump, page_dump_len),
              "chrome reset leaves page result pinned");
        check(legacy_load(kChromeHtml) > 0, "chrome reloads (setup)");
        check(hokka_doc_state_op(DOC_OUTBUF_LEN, DOC_CHROME, 0, 0, 0) == 0 &&
              outbuf_is(DOC_CHROME, NULL, 0),
              "reloaded chrome answers empty until its next dump (cleared buffer, fresh load never formats)");
        len = -1;
        dump = hokka_html5lib_tree_dump(&len);
        check(dump && len > 0 && (size_t)len < sizeof(chrome_dump),
              "chrome re-dump formats (setup)");
        if (dump && len > 0 && (size_t)len < sizeof(chrome_dump)) {
            memcpy(chrome_dump, dump, (size_t)len);
            chrome_dump_len = (size_t)len;
        }
        chrome_len = hokka_doc_state_op(DOC_OUTBUF_LEN, DOC_CHROME, 0, 0, 0);
        check(chrome_len == chrome_dump_len &&
              outbuf_is(DOC_CHROME, chrome_dump, chrome_dump_len),
              "re-dumped chrome result stands in that document only");
        check(outbuf_is(DOC_PAGE, page_dump, page_dump_len),
              "chrome re-dump leaves page result pinned");
        (void)hokka_doc_select(DOC_PAGE);
    }

    // 5. Legacy pin + refusals: numeric ops 0/73 and text op 0
    //    stand untouched (re-pinned in legs 1/2/4); unknown
    //    doc_id answers "" for the slice op, an unknown text op
    //    (999) answers "" from either document, arg1 is IGNORED
    //    (whole-buffer slice — a nonzero arg1 answers the same
    //    buffer, never a record); none of the refusals mutates
    //    anything (buffers, counts and both accounted bytes
    //    pinned across them).
    {
        uint64_t page_nodes = hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0);
        uint64_t chrome_nodes = hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0);
        uint64_t page_bytes = hokka_ledger_doc_bytes(DOC_PAGE);
        uint64_t chrome_bytes = hokka_ledger_doc_bytes(DOC_CHROME);
        check(page_nodes > 0 && chrome_nodes > 0 &&
              hokka_doc_state_op(DOC_OUTBUF_LEN, DOC_PAGE, 0, 0, 0) == page_len &&
              hokka_doc_state_op(DOC_OUTBUF_LEN, DOC_CHROME, 0, 0, 0) == chrome_len,
              "batch-16/50 pinned reads stand (counts, result lengths)");
        check(slice_equals(DOC_TEXT_OUTBUF, DOC_UNKNOWN, 0, NULL, 0),
              "text op 50 with unknown doc_id answers empty");
        check(slice_equals(999, DOC_PAGE, 0, NULL, 0) &&
              slice_equals(999, DOC_CHROME, 0, NULL, 0),
              "unknown text op 999 answers empty from either document");
        check(slice_equals(DOC_TEXT_OUTBUF, DOC_PAGE, 4242, page_dump, page_dump_len) &&
              slice_equals(DOC_TEXT_OUTBUF, DOC_CHROME, 4242, chrome_dump, chrome_dump_len),
              "arg1 ignored: far-out-of-range arg1 still answers the whole buffer (never a record)");
        check(outbuf_is(DOC_PAGE, page_dump, page_dump_len) &&
              outbuf_is(DOC_CHROME, chrome_dump, chrome_dump_len) &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) == page_nodes &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) == chrome_nodes &&
              hokka_doc_state_op(DOC_OUTBUF_LEN, DOC_PAGE, 0, 0, 0) == page_len &&
              hokka_doc_state_op(DOC_OUTBUF_LEN, DOC_CHROME, 0, 0, 0) == chrome_len &&
              hokka_ledger_doc_bytes(DOC_PAGE) == page_bytes &&
              hokka_ledger_doc_bytes(DOC_CHROME) == chrome_bytes,
              "unknown-doc/op and ignored-arg1 slice reads mutate no buffers, counts, bytes or nodes");
    }

    printf("RESULT %s\n", g_fail ? "FAIL" : "PASS");
    return g_fail ? 1 : 0;
}
