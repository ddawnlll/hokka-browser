// ============================================================================
// judges/multidoc/decoded_route_doc_test.c — the DECODED-HTML COPY
//                              bytes resolve in the named
//                              document (batch 77)
// ============================================================================
//
// WHY
//   #206 stage 1: batch 50 routed the LENGTH of the non-UTF-8
//   decode copy (`eng.decoded_html.len`, numeric op 75), and
//   batches 70-76 routed every record slice plus the var()
//   substitution scratch bytes — but no named-document read
//   answers the decode-copy BYTES themselves. `html_parse`
//   (core/html.goose) and `parse_html_into_eng` (core/hokka.goose)
//   run every load through `decode_html_to_utf8`
//   (core/encoding.goose), which BORROWS the caller's buffer for
//   valid UTF-8 (returning the body offset) and fills
//   `eng.decoded_html` only for the transcoded case (BOM-less
//   non-UTF-8 encodings, e.g. an armed `iso-8859-1` transport
//   charset). The copy then STANDS holding the exact UTF-8 text
//   the parser consumed, so a host composing page+chrome under
//   one selection can measure either document's copy (op 75)
//   yet never read the bytes it holds without switching
//   selection and re-deriving them from a second decode of the
//   raw transport bytes (which the host may no longer hold).
//   The bytes ride the batch-16 text document-state multiplex
//   as one new op (no new export, no widening of any pinned op,
//   no signature change), keyed by nothing (arg1 unused — the
//   copy is a whole-buffer slice, the text-op-0 whole-document
//   precedent):
//       text op 48 -> `decoded_html[..]` of the document
//                     `doc_id` names
//   Text op 48 is the next free slot after text op 47 (var()
//   scratch, batch 76); text ops 0-47 keep their exact semantics
//   (pinned by the batch-16..76 judges and re-pinned here for
//   text op 0 (title binding leg) and the numeric ops 0/75).
//   A valid-UTF-8 load BORROWS (no copy — `out.clear()` inside
//   `decode_html_to_utf8` leaves the buffer empty), so a
//   borrowed document answers "" (op 75 distinguishes live-
//   borrowed-empty from a fresh engine only by count for the
//   residue idiom — see below); an unknown doc_id answers "";
//   an unknown op answers ""; none of the answers mutates
//   either engine (reading the copy writes nothing — the
//   decode is never re-run).
//
// WHAT
//   Loads disjoint non-UTF-8 documents side by side (page:
//   `iso-8859-1` armed, latin-1 0xE9 in body text — the decoded
//   copy stands exactly `<!doctype html>...caf\xC3\xA9 page...`
//   (94 bytes); chrome: the chrome mirror (98 bytes); probes
//   verified against the base build: numeric op-75 lengths
//   94/98, titles page-dec/chrome-dec), then requires, from
//   EITHER selection:
//   - text op 48 answers each document's decoded copy exactly
//     (full-buffer equality, and byte length == numeric op 75),
//     and no page copy equals the chrome copy or vice versa at
//     any arg1 (the op ignores arg1 — leg 5 pins the
//     arg1-independence with a nonzero arg1);
//   - selection-independent: the same copies read identically
//     from either selection, and each document's own title
//     (text op 0) names only itself;
//   - pure-read control: repeated slice reads move no copy,
//     op-75 length, node count, or accounted bytes in either
//     engine, and a valid-UTF-8 reload BORROWS — the decode
//     clears the copy (`out.clear()` before the validity
//     check), so the previous copy is GONE (op 75 0, text op 48
//     "") — a borrowed reload in one document leaves the other
//     document's copy standing exactly;
//   - residue pin: `dom_reset` (routed LIFE_RESET) NEVER clears
//     `decoded_html` (batch-50 idiom: `dom_reset` in
//     core/dom.goose does not touch the field — cleared only
//     inside `decode_html_to_utf8` on the next load), so a
//     closed document KEEPS answering its copy bytes with
//     op 75 unchanged, while the other document pins exactly;
//     reloads re-decode fresh bytes in that document only
//     (mirror image);
//   - legacy pin: numeric ops 0/75 and text op 0 stand
//     untouched; unknown doc_id / unknown text op (999)
//     answer "" and mutate nothing (copies, counts and both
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
// 0 nodes, 75 decoded_html bytes.
#define DOC_NODE_COUNT 0u
#define DOC_DECODED_LEN 75u

// Batch-16 text op pinned here (title binding leg).
#define DOC_TEXT_TITLE 0u

// Batch-77 decoded-html copy slice: 48 decoded_html.
#define DOC_TEXT_DECODED 48u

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

// Wraps a raw byte buffer as a core slice.
static sl_u8 slice_of_buf(uint8_t *buf, size_t len) {
    sl_u8 slice = {buf, (int64_t)len};
    return slice;
}

// Legacy charset-armed load of raw `html` into the selected
// document (fixture setup only): reset, arm `charset`, load.
static uint32_t legacy_load_charset(uint8_t *html, size_t len,
                                    const char *charset) {
    hokka_doc_reset();
    hokka_set_doc_charset(slice_of(charset));
    return hokka_load_html(slice_of_buf(html, len), 800.0f);
}

// Legacy load of `html` into the selected document (fixture
// setup only, valid-UTF-8 borrow path).
static uint32_t legacy_load(const char *html) {
    hokka_doc_reset();
    return hokka_load_html(slice_of(html), 800.0f);
}

// True when text op `op`'s whole-buffer slice in `doc_id` (arg1 = 0)
// byte-equals `want`.
static int slice_is(uint32_t op, uint32_t doc_id, const char *want) {
    int64_t len = -1;
    const uint8_t *slice =
        hokka_doc_state_op_text(op, doc_id, 0, slice_of(""), &len);
    size_t want_len = strlen(want);
    if (len < 0 || (size_t)len != want_len) { return 0; }
    if (want_len == 0) { return 1; }
    return slice && memcmp(slice, want, want_len) == 0;
}

// True when the batch-77 decode-copy slice (text op 48) of
// `doc_id` with the given `arg1` byte-equals `want` (arg1 must
// be ignored — the copy is a whole-buffer slice). NOTE: the
// copy is NOT a record family — no count op indexes it — so
// there is no scan helper; absence is pinned by full-buffer
// equality + length.
static int decoded_is(uint32_t doc_id, uint32_t arg1, const char *want) {
    int64_t len = -1;
    const uint8_t *slice =
        hokka_doc_state_op_text(DOC_TEXT_DECODED, doc_id, arg1,
                                slice_of(""), &len);
    size_t want_len = strlen(want);
    if (len < 0 || (size_t)len != want_len) { return 0; }
    if (want_len == 0) { return 1; }
    return slice && memcmp(slice, want, want_len) == 0;
}

// Disjoint non-UTF-8 fixtures (probe-verified, batch-70..76
// shape): each document carries ONE latin-1 byte (0xE9, e-acute)
// in its body text, so with `iso-8859-1` armed the decode copy
// stands exactly the UTF-8 transcription (0xE9 -> 0xC3 0xA9, one
// byte longer than the raw framing) — a distinct known string
// per document. `sizeof - 1` drops the C NUL terminator; the
// 0xE9 byte is NOT a terminator, so the raw slice is exact.
static uint8_t kPageRaw[] =
    "<!doctype html><html><head><title>page-dec</title></head>"
    "<body><p>caf\xE9 page</p></body></html>";
static uint8_t kChromeRaw[] =
    "<!doctype html><html><head><title>chrome-dec</title></head>"
    "<body><p>caf\xE9 chrome</p></body></html>";

// Probe-verified decoded copies (UTF-8 transcriptions of the raw
// fixtures above; lengths 94/98 pin numeric op 75).
static const char kPageDecoded[] =
    "<!doctype html><html><head><title>page-dec</title></head>"
    "<body><p>caf\xC3\xA9 page</p></body></html>";
static const char kChromeDecoded[] =
    "<!doctype html><html><head><title>chrome-dec</title></head>"
    "<body><p>caf\xC3\xA9 chrome</p></body></html>";

// A valid-UTF-8 document: the load borrows the caller's buffer
// and the decode clears the copy, so the previous copy is gone.
static const char kUtf8Html[] =
    "<!doctype html><html><head><title>utf8-dec</title></head>"
    "<body><p>plain utf8</p></body></html>";

static const char kPageTitle[] = "page-dec";
static const char kChromeTitle[] = "chrome-dec";

int main(int argc, char **argv) {
    goose_init(argc, argv);
    const char *page_path = (argc > 1) ? argv[1] : "fixtures/welcome.html";
    (void)page_path;

    uint64_t page_len = 0, chrome_len = 0;

    // 1. Page and chrome side by side (legacy charset-armed
    //    loads under each selection — fixture setup). Loads run
    //    the decode eagerly, so each document's copy stands by
    //    the time the loads return (probe-verified copies: the
    //    numeric op-75 lengths). Text op 48 answers each
    //    document's copy bytes exactly, and its byte length
    //    equals that document's op-75 length. Cross-document
    //    absence is pinned by full-buffer inequality (a
    //    whole-buffer family has no scan — see decoded_is).
    {
        (void)hokka_doc_select(DOC_PAGE);
        check(legacy_load_charset(kPageRaw, sizeof(kPageRaw) - 1,
                                  "iso-8859-1") > 0,
              "page loads (setup)");
        (void)hokka_doc_select(DOC_CHROME);
        check(legacy_load_charset(kChromeRaw, sizeof(kChromeRaw) - 1,
                                  "iso-8859-1") > 0,
              "chrome loads (setup)");
        (void)hokka_doc_select(DOC_PAGE);
        check(hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) > 0 &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) > 0,
              "both documents carry nodes (setup pins)");
        page_len = hokka_doc_state_op(DOC_DECODED_LEN, DOC_PAGE, 0, 0, 0);
        chrome_len = hokka_doc_state_op(DOC_DECODED_LEN, DOC_CHROME, 0, 0, 0);
        check(page_len == strlen(kPageDecoded) &&
              chrome_len == strlen(kChromeDecoded),
              "op-75 lengths pin the probed copies (setup pins)");
        check(decoded_is(DOC_PAGE, 0, kPageDecoded) &&
              decoded_is(DOC_CHROME, 0, kChromeDecoded),
              "text op 48 answers each document's decoded copy exactly");
        check(!decoded_is(DOC_PAGE, 0, kChromeDecoded) &&
              !decoded_is(DOC_CHROME, 0, kPageDecoded) &&
              !decoded_is(DOC_PAGE, 0, "") &&
              !decoded_is(DOC_CHROME, 0, ""),
              "cross-document absence: no copy equals the other document's, nor empty");
    }

    // 2. Slice binding + selection independence: each document's
    //    own title (text op 0, read in the named document) names
    //    only itself; the copies read identically from either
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
        check(decoded_is(DOC_PAGE, 0, kPageDecoded) &&
              decoded_is(DOC_CHROME, 0, kChromeDecoded),
              "copies identical from chrome selection (selection-independent)");
        (void)hokka_doc_select(DOC_PAGE);
        check(decoded_is(DOC_PAGE, 0, kPageDecoded) &&
              decoded_is(DOC_CHROME, 0, kChromeDecoded),
              "copies identical from page selection (selection-independent)");
    }

    // 3. Pure-read control: repeated slice reads move no copy,
    //    op-75 length, node count, or accounted bytes in either
    //    engine. A valid-UTF-8 reload of chrome BORROWS
    //    (`decode_html_to_utf8` clears `out` before the validity
    //    check): the previous copy is GONE (probe-verified —
    //    op 75 0, text op 48 "") while the page copy stands
    //    exactly, and further reads still decode nothing.
    {
        uint64_t page_nodes0 = hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0);
        uint64_t chrome_nodes0 = hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0);
        uint64_t page_bytes0 = hokka_ledger_doc_bytes(DOC_PAGE);
        uint64_t chrome_bytes0 = hokka_ledger_doc_bytes(DOC_CHROME);
        (void)decoded_is(DOC_PAGE, 0, kPageDecoded);
        (void)decoded_is(DOC_CHROME, 0, kChromeDecoded);
        check(decoded_is(DOC_PAGE, 0, kPageDecoded) &&
              decoded_is(DOC_CHROME, 0, kChromeDecoded) &&
              hokka_doc_state_op(DOC_DECODED_LEN, DOC_PAGE, 0, 0, 0) == page_len &&
              hokka_doc_state_op(DOC_DECODED_LEN, DOC_CHROME, 0, 0, 0) == chrome_len &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) == page_nodes0 &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) == chrome_nodes0 &&
              hokka_ledger_doc_bytes(DOC_PAGE) == page_bytes0 &&
              hokka_ledger_doc_bytes(DOC_CHROME) == chrome_bytes0,
              "repeated slice reads never mutate copies, counts, bytes or nodes");
        (void)hokka_doc_select(DOC_CHROME);
        check(legacy_load(kUtf8Html) > 0, "utf8 chrome reloads (setup)");
        check(decoded_is(DOC_CHROME, 0, "") &&
              hokka_doc_state_op(DOC_DECODED_LEN, DOC_CHROME, 0, 0, 0) == 0,
              "valid-UTF-8 reload borrows: chrome copy gone (op 75 0, text op 48 empty)");
        (void)decoded_is(DOC_CHROME, 0, "");
        check(decoded_is(DOC_CHROME, 0, "") &&
              hokka_doc_state_op(DOC_DECODED_LEN, DOC_CHROME, 0, 0, 0) == 0 &&
              decoded_is(DOC_PAGE, 0, kPageDecoded),
              "reads never decode a standing borrow; page copy untouched");
        check(legacy_load_charset(kChromeRaw, sizeof(kChromeRaw) - 1,
                                  "iso-8859-1") > 0,
              "chrome latin-1 fixture re-decodes (setup)");
        (void)hokka_doc_select(DOC_PAGE);
        check(decoded_is(DOC_PAGE, 0, kPageDecoded) &&
              decoded_is(DOC_CHROME, 0, kChromeDecoded),
              "both decoded copies restand after the borrow probe (setup pins)");
    }

    // 4. Residue pin: `dom_reset` (routed LIFE_RESET) NEVER
    //    clears `decoded_html` (batch-50 idiom: `dom_reset` in
    //    core/dom.goose does not touch the field — cleared only
    //    by `decode_html_to_utf8` at the next load), so a closed
    //    document KEEPS answering its copy bytes with op 75
    //    unchanged, while the other document pins exactly.
    //    Reloads re-decode fresh bytes in that document only.
    //    Mirror image.
    {
        (void)hokka_doc_select(DOC_PAGE);
        uint64_t w = hokka_doc_lifecycle_op(LIFE_RESET, DOC_PAGE, 0, 0, 0);
        check(w == 1, "routed page RESET return stays 1 (pinned)");
        check(hokka_doc_state_op(DOC_DECODED_LEN, DOC_PAGE, 0, 0, 0) == page_len &&
              decoded_is(DOC_PAGE, 0, kPageDecoded),
              "page closed: copy STANDS (op 75 unchanged — dom_reset never clears the copy)");
        check(decoded_is(DOC_CHROME, 0, kChromeDecoded) &&
              hokka_doc_state_op(DOC_DECODED_LEN, DOC_CHROME, 0, 0, 0) == chrome_len,
              "page reset leaves chrome copy pinned");
        check(legacy_load_charset(kPageRaw, sizeof(kPageRaw) - 1,
                                  "iso-8859-1") > 0,
              "page reloads (setup)");
        page_len = hokka_doc_state_op(DOC_DECODED_LEN, DOC_PAGE, 0, 0, 0);
        check(page_len == strlen(kPageDecoded) &&
              decoded_is(DOC_PAGE, 0, kPageDecoded),
              "reloaded page re-decodes its copy in that document only");
        check(decoded_is(DOC_CHROME, 0, kChromeDecoded),
              "page reload leaves chrome copy pinned");

        (void)hokka_doc_select(DOC_CHROME);
        w = hokka_doc_lifecycle_op(LIFE_RESET, DOC_CHROME, 0, 0, 0);
        check(w == 1, "routed chrome RESET return stays 1 (pinned)");
        check(hokka_doc_state_op(DOC_DECODED_LEN, DOC_CHROME, 0, 0, 0) == chrome_len &&
              decoded_is(DOC_CHROME, 0, kChromeDecoded),
              "chrome closed: copy STANDS (op 75 unchanged — dom_reset never clears the copy)");
        check(decoded_is(DOC_PAGE, 0, kPageDecoded),
              "chrome reset leaves page copy pinned");
        check(legacy_load_charset(kChromeRaw, sizeof(kChromeRaw) - 1,
                                  "iso-8859-1") > 0, "chrome reloads (setup)");
        chrome_len = hokka_doc_state_op(DOC_DECODED_LEN, DOC_CHROME, 0, 0, 0);
        check(chrome_len == strlen(kChromeDecoded) &&
              decoded_is(DOC_CHROME, 0, kChromeDecoded),
              "reloaded chrome re-decodes its copy in that document only");
        check(decoded_is(DOC_PAGE, 0, kPageDecoded),
              "chrome reload leaves page copy pinned");
        (void)hokka_doc_select(DOC_PAGE);
    }

    // 5. Legacy pin + refusals: numeric ops 0/75 and text op 0
    //    stand untouched (re-pinned in legs 1/2/4); unknown
    //    doc_id answers "" for the slice op, an unknown text op
    //    (999) answers "" from either document, arg1 is IGNORED
    //    (whole-buffer slice — a nonzero arg1 answers the same
    //    copy, never a record); none of the refusals mutates
    //    anything (copies, counts and both accounted bytes
    //    pinned across them).
    {
        uint64_t page_nodes = hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0);
        uint64_t chrome_nodes = hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0);
        uint64_t page_bytes = hokka_ledger_doc_bytes(DOC_PAGE);
        uint64_t chrome_bytes = hokka_ledger_doc_bytes(DOC_CHROME);
        check(page_nodes > 0 && chrome_nodes > 0 &&
              hokka_doc_state_op(DOC_DECODED_LEN, DOC_PAGE, 0, 0, 0) == page_len &&
              hokka_doc_state_op(DOC_DECODED_LEN, DOC_CHROME, 0, 0, 0) == chrome_len,
              "batch-16/50 pinned reads stand (counts, copy lengths)");
        check(decoded_is(DOC_UNKNOWN, 0, ""),
              "text op 48 with unknown doc_id answers empty");
        check(slice_is(999, DOC_PAGE, "") &&
              slice_is(999, DOC_CHROME, ""),
              "unknown text op 999 answers empty from either document");
        check(decoded_is(DOC_PAGE, 4242, kPageDecoded) &&
              decoded_is(DOC_CHROME, 4242, kChromeDecoded),
              "arg1 ignored: far-out-of-range arg1 still answers the whole copy (never a record)");
        check(decoded_is(DOC_PAGE, 0, kPageDecoded) &&
              decoded_is(DOC_CHROME, 0, kChromeDecoded) &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) == page_nodes &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) == chrome_nodes &&
              hokka_doc_state_op(DOC_DECODED_LEN, DOC_PAGE, 0, 0, 0) == page_len &&
              hokka_doc_state_op(DOC_DECODED_LEN, DOC_CHROME, 0, 0, 0) == chrome_len &&
              hokka_ledger_doc_bytes(DOC_PAGE) == page_bytes &&
              hokka_ledger_doc_bytes(DOC_CHROME) == chrome_bytes,
              "unknown-doc/op and ignored-arg1 slice reads mutate no copies, counts, bytes or nodes");
    }

    printf("RESULT %s\n", g_fail ? "FAIL" : "PASS");
    return g_fail ? 1 : 0;
}
