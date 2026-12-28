// ============================================================================
// judges/multidoc/stress_route_doc_test.c — the STRESS-BUFFER
//                              bytes resolve in the named
//                              document (batch 78)
// ============================================================================
//
// WHY
//   #206 stage 1: batch 50 routed the LENGTH of the judged-memory
//   stress allocation (`eng.stress_buf.len`, numeric op 74), and
//   batches 76-77 routed the var() scratch and decoded-html copy
//   BYTES — but no named-document read answers the stress-buffer
//   bytes themselves. `hokka_stress_alloc__doc`
//   (core/hokka.goose) clears then pushes `n_bytes` deterministic
//   bytes (`((i >> 12) & 255)` per index `i`) into the SELECTED
//   document's `stress_buf`; the buffer is left standing holding
//   exactly those bytes, so a host composing page+chrome under
//   one selection can measure either document's allocation
//   (op 74) yet never read the bytes it holds without switching
//   selection and re-deriving them. The bytes ride the batch-16
//   text document-state multiplex as one new op (no new export,
//   no widening of any pinned op, no signature change), keyed by
//   nothing (arg1 unused — the buffer is a whole-buffer slice,
//   the text-op-0 whole-document precedent):
//       text op 49 -> `stress_buf[..]` of the document
//                     `doc_id` names
//   Text op 49 is the next free slot after text op 48 (decoded-
//   html copy, batch 77); text ops 0-48 keep their exact semantics
//   (pinned by the batch-16..77 judges and re-pinned here for
//   text op 0 (title binding leg) and the numeric ops 0/74).
//   A never-allocated document answers "" (op 74 distinguishes
//   never-allocated from cleared only by count for the residue
//   idiom — see below); an unknown doc_id answers ""; an unknown
//   op answers ""; none of the answers mutates either engine
//   (reading the buffer writes nothing — the allocation is never
//   re-run).
//
// WHAT
//   Loads disjoint documents side by side (page/chrome mirrors),
//   then allocates disjoint stress buffers under each selection
//   (page: 4096 bytes; chrome: 8192 bytes — probe-verified
//   against the base build: numeric op-74 lengths 4096/8192,
//   titles page-stress/chrome-stress), then requires, from
//   EITHER selection:
//   - text op 49 answers each document's stress bytes exactly
//     (full-buffer equality against the deterministic pattern
//     `((i >> 12) & 255)`, and byte length == numeric op 74),
//     and no page buffer equals the chrome buffer or vice versa
//     at any arg1 (the op ignores arg1 — leg 5 pins the
//     arg1-independence with a nonzero arg1);
//   - selection-independent: the same buffers read identically
//     from either selection, and each document's own title
//     (text op 0) names only itself;
//   - pure-read control: repeated slice reads move no buffer,
//     op-74 length, node count, or accounted bytes in either
//     engine, and a shorter re-allocation in one document
//     restamps only that document's buffer (clear-then-push)
//     while the other document's buffer stands exactly;
//   - residue pin: `dom_reset` (routed LIFE_RESET) NEVER touches
//     `stress_buf` (batch-50 idiom: `dom_reset` in core/dom.goose
//     does not name the field — cleared only by
//     `hokka_stress_alloc(0)` or the clear inside the next
//     allocation), so a closed document KEEPS answering its
//     stress bytes with op 74 unchanged, while the other
//     document pins exactly; `hokka_stress_alloc(0)` under a
//     selection clears only that document's buffer. Mirror
//     image.
//   - legacy pin: numeric ops 0/74 and text op 0 stand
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
// 0 nodes, 74 stress_buf bytes.
#define DOC_NODE_COUNT 0u
#define DOC_STRESS_LEN 74u

// Batch-16 text op pinned here (title binding leg).
#define DOC_TEXT_TITLE 0u

// Batch-78 stress-buffer slice: 49 stress_buf.
#define DOC_TEXT_STRESS 49u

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

// True when the batch-78 stress-buffer slice (text op 49) of
// `doc_id` with the given `arg1` holds exactly the deterministic
// stress pattern of length `want_len`: byte i == ((i >> 12) & 255).
// (arg1 must be ignored — the buffer is a whole-buffer slice).
// NOTE: the buffer is NOT a record family — no count op indexes
// it — so there is no scan helper; absence is pinned by
// full-buffer equality + length.
static int stress_is(uint32_t doc_id, uint32_t arg1, size_t want_len) {
    int64_t len = -1;
    const uint8_t *slice =
        hokka_doc_state_op_text(DOC_TEXT_STRESS, doc_id, arg1,
                                slice_of(""), &len);
    if (len < 0 || (size_t)len != want_len) { return 0; }
    if (want_len == 0) { return 1; }
    if (!slice) { return 0; }
    for (size_t i = 0; i < want_len; i++) {
        if (slice[i] != (uint8_t)(((i >> 12) & 255))) { return 0; }
    }
    return 1;
}

// Disjoint fixtures (probe-verified, batch-70..77 shape).
static const char kPageHtml[] =
    "<!doctype html><html><head><title>page-stress</title></head>"
    "<body><p>page stress body</p></body></html>";
static const char kChromeHtml[] =
    "<!doctype html><html><head><title>chrome-stress</title></head>"
    "<body><p>chrome stress body</p></body></html>";

static const char kPageTitle[] = "page-stress";
static const char kChromeTitle[] = "chrome-stress";

int main(int argc, char **argv) {
    goose_init(argc, argv);
    const char *page_path = (argc > 1) ? argv[1] : "fixtures/welcome.html";
    (void)page_path;

    uint64_t page_len = 0, chrome_len = 0;

    // 1. Page and chrome side by side (legacy loads under each
    //    selection — fixture setup), then disjoint stress
    //    allocations under each selection (page 4096, chrome
    //    8192 — probe-verified op-74 lengths). Text op 49
    //    answers each document's stress bytes exactly, and its
    //    byte length equals that document's op-74 length.
    //    Cross-document absence is pinned by full-buffer
    //    inequality (a whole-buffer family has no scan — see
    //    stress_is): the page buffer is NOT the chrome pattern.
    {
        (void)hokka_doc_select(DOC_PAGE);
        check(legacy_load(kPageHtml) > 0, "page loads (setup)");
        (void)hokka_doc_select(DOC_CHROME);
        check(legacy_load(kChromeHtml) > 0, "chrome loads (setup)");
        (void)hokka_doc_select(DOC_PAGE);
        check(hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) > 0 &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) > 0,
              "both documents carry nodes (setup pins)");
        check(hokka_doc_state_op(DOC_STRESS_LEN, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_STRESS_LEN, DOC_CHROME, 0, 0, 0) == 0 &&
              stress_is(DOC_PAGE, 0, 0) && stress_is(DOC_CHROME, 0, 0),
              "never-allocated documents answer empty stress (setup pins)");
        check(hokka_stress_alloc(4096) == 4096,
              "page stress_alloc(4096) (setup)");
        (void)hokka_doc_select(DOC_CHROME);
        check(hokka_stress_alloc(8192) == 8192,
              "chrome stress_alloc(8192) (setup)");
        (void)hokka_doc_select(DOC_PAGE);
        page_len = hokka_doc_state_op(DOC_STRESS_LEN, DOC_PAGE, 0, 0, 0);
        chrome_len = hokka_doc_state_op(DOC_STRESS_LEN, DOC_CHROME, 0, 0, 0);
        check(page_len == 4096 && chrome_len == 8192,
              "op-74 lengths pin the probed allocations (setup pins)");
        check(stress_is(DOC_PAGE, 0, 4096) && stress_is(DOC_CHROME, 0, 8192),
              "text op 49 answers each document's stress bytes exactly");
        check(!stress_is(DOC_PAGE, 0, 8192) && !stress_is(DOC_CHROME, 0, 4096) &&
              !stress_is(DOC_PAGE, 0, 0) && !stress_is(DOC_CHROME, 0, 0),
              "cross-document absence: no buffer equals the other document's length, nor empty");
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
        check(stress_is(DOC_PAGE, 0, 4096) && stress_is(DOC_CHROME, 0, 8192),
              "buffers identical from chrome selection (selection-independent)");
        (void)hokka_doc_select(DOC_PAGE);
        check(stress_is(DOC_PAGE, 0, 4096) && stress_is(DOC_CHROME, 0, 8192),
              "buffers identical from page selection (selection-independent)");
    }

    // 3. Pure-read control: repeated slice reads move no buffer,
    //    op-74 length, node count, or accounted bytes in either
    //    engine. A shorter re-allocation of chrome restamps only
    //    chrome (clear-then-push) while the page buffer stands.
    {
        uint64_t page_nodes0 = hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0);
        uint64_t chrome_nodes0 = hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0);
        uint64_t page_bytes0 = hokka_ledger_doc_bytes(DOC_PAGE);
        uint64_t chrome_bytes0 = hokka_ledger_doc_bytes(DOC_CHROME);
        (void)stress_is(DOC_PAGE, 0, 4096);
        (void)stress_is(DOC_CHROME, 0, 8192);
        check(stress_is(DOC_PAGE, 0, 4096) && stress_is(DOC_CHROME, 0, 8192) &&
              hokka_doc_state_op(DOC_STRESS_LEN, DOC_PAGE, 0, 0, 0) == page_len &&
              hokka_doc_state_op(DOC_STRESS_LEN, DOC_CHROME, 0, 0, 0) == chrome_len &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) == page_nodes0 &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) == chrome_nodes0 &&
              hokka_ledger_doc_bytes(DOC_PAGE) == page_bytes0 &&
              hokka_ledger_doc_bytes(DOC_CHROME) == chrome_bytes0,
              "repeated slice reads never mutate buffers, counts, bytes or nodes");
        (void)hokka_doc_select(DOC_CHROME);
        check(hokka_stress_alloc(2048) == 2048,
              "chrome shorter re-allocation (setup)");
        check(stress_is(DOC_CHROME, 0, 2048) &&
              hokka_doc_state_op(DOC_STRESS_LEN, DOC_CHROME, 0, 0, 0) == 2048 &&
              stress_is(DOC_PAGE, 0, 4096),
              "chrome re-allocation restamps chrome only; page buffer untouched");
        (void)hokka_doc_select(DOC_CHROME);
        check(hokka_stress_alloc(8192) == 8192,
              "chrome allocation restored (setup)");
        (void)hokka_doc_select(DOC_PAGE);
        check(stress_is(DOC_PAGE, 0, 4096) && stress_is(DOC_CHROME, 0, 8192),
              "both stress buffers restand after the re-allocation probe (setup pins)");
    }

    // 4. Residue pin: `dom_reset` (routed LIFE_RESET) NEVER
    //    touches `stress_buf` (batch-50 idiom: `dom_reset` in
    //    core/dom.goose does not name the field), so a closed
    //    document KEEPS answering its stress bytes with op 74
    //    unchanged, while the other document pins exactly.
    //    `hokka_stress_alloc(0)` under a selection clears only
    //    that document's buffer. Mirror image.
    {
        (void)hokka_doc_select(DOC_PAGE);
        uint64_t w = hokka_doc_lifecycle_op(LIFE_RESET, DOC_PAGE, 0, 0, 0);
        check(w == 1, "routed page RESET return stays 1 (pinned)");
        check(hokka_doc_state_op(DOC_STRESS_LEN, DOC_PAGE, 0, 0, 0) == page_len &&
              stress_is(DOC_PAGE, 0, 4096),
              "page closed: stress STANDS (op 74 unchanged — dom_reset never clears the buffer)");
        check(stress_is(DOC_CHROME, 0, 8192) &&
              hokka_doc_state_op(DOC_STRESS_LEN, DOC_CHROME, 0, 0, 0) == chrome_len,
              "page reset leaves chrome stress pinned");
        check(legacy_load(kPageHtml) > 0, "page reloads (setup)");
        check(hokka_doc_state_op(DOC_STRESS_LEN, DOC_PAGE, 0, 0, 0) == page_len &&
              stress_is(DOC_PAGE, 0, 4096),
              "reloaded page keeps its stress buffer (dom_reset never clears it)");
        check(hokka_stress_alloc(0) == 0, "page stress_alloc(0) clears (setup)");
        check(hokka_doc_state_op(DOC_STRESS_LEN, DOC_PAGE, 0, 0, 0) == 0 &&
              stress_is(DOC_PAGE, 0, 0) &&
              stress_is(DOC_CHROME, 0, 8192),
              "page clear empties page stress only (op 74 0, text op 49 empty)");
        check(hokka_stress_alloc(4096) == 4096, "page re-allocation (setup)");
        check(stress_is(DOC_PAGE, 0, 4096) && stress_is(DOC_CHROME, 0, 8192),
              "re-allocated page stress stands; chrome pinned");

        (void)hokka_doc_select(DOC_CHROME);
        w = hokka_doc_lifecycle_op(LIFE_RESET, DOC_CHROME, 0, 0, 0);
        check(w == 1, "routed chrome RESET return stays 1 (pinned)");
        check(hokka_doc_state_op(DOC_STRESS_LEN, DOC_CHROME, 0, 0, 0) == chrome_len &&
              stress_is(DOC_CHROME, 0, 8192),
              "chrome closed: stress STANDS (op 74 unchanged — dom_reset never clears the buffer)");
        check(stress_is(DOC_PAGE, 0, 4096),
              "chrome reset leaves page stress pinned");
        check(legacy_load(kChromeHtml) > 0, "chrome reloads (setup)");
        check(hokka_doc_state_op(DOC_STRESS_LEN, DOC_CHROME, 0, 0, 0) == chrome_len &&
              stress_is(DOC_CHROME, 0, 8192),
              "reloaded chrome keeps its stress buffer (dom_reset never clears it)");
        check(hokka_stress_alloc(0) == 0, "chrome stress_alloc(0) clears (setup)");
        check(hokka_doc_state_op(DOC_STRESS_LEN, DOC_CHROME, 0, 0, 0) == 0 &&
              stress_is(DOC_CHROME, 0, 0) &&
              stress_is(DOC_PAGE, 0, 4096),
              "chrome clear empties chrome stress only (op 74 0, text op 49 empty)");
        check(hokka_stress_alloc(8192) == 8192, "chrome re-allocation (setup)");
        chrome_len = hokka_doc_state_op(DOC_STRESS_LEN, DOC_CHROME, 0, 0, 0);
        check(chrome_len == 8192 && stress_is(DOC_CHROME, 0, 8192),
              "re-allocated chrome stress stands in that document only");
        check(stress_is(DOC_PAGE, 0, 4096),
              "chrome re-allocation leaves page stress pinned");
        (void)hokka_doc_select(DOC_PAGE);
    }

    // 5. Legacy pin + refusals: numeric ops 0/74 and text op 0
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
              hokka_doc_state_op(DOC_STRESS_LEN, DOC_PAGE, 0, 0, 0) == page_len &&
              hokka_doc_state_op(DOC_STRESS_LEN, DOC_CHROME, 0, 0, 0) == chrome_len,
              "batch-16/50 pinned reads stand (counts, stress lengths)");
        check(stress_is(DOC_UNKNOWN, 0, 0),
              "text op 49 with unknown doc_id answers empty");
        check(slice_is(999, DOC_PAGE, "") &&
              slice_is(999, DOC_CHROME, ""),
              "unknown text op 999 answers empty from either document");
        check(stress_is(DOC_PAGE, 4242, 4096) &&
              stress_is(DOC_CHROME, 4242, 8192),
              "arg1 ignored: far-out-of-range arg1 still answers the whole buffer (never a record)");
        check(stress_is(DOC_PAGE, 0, 4096) &&
              stress_is(DOC_CHROME, 0, 8192) &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) == page_nodes &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) == chrome_nodes &&
              hokka_doc_state_op(DOC_STRESS_LEN, DOC_PAGE, 0, 0, 0) == page_len &&
              hokka_doc_state_op(DOC_STRESS_LEN, DOC_CHROME, 0, 0, 0) == chrome_len &&
              hokka_ledger_doc_bytes(DOC_PAGE) == page_bytes &&
              hokka_ledger_doc_bytes(DOC_CHROME) == chrome_bytes,
              "unknown-doc/op and ignored-arg1 slice reads mutate no buffers, counts, bytes or nodes");
    }

    printf("RESULT %s\n", g_fail ? "FAIL" : "PASS");
    return g_fail ? 1 : 0;
}
