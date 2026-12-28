// ============================================================================
// judges/multidoc/scriptflags_route_doc_test.c — the SCRIPT-FLAGS bytes
//                            resolve in the named document (batch 85)
// ============================================================================
//
// WHY
//   #206 stage 1: batch 16 routed the module bit ELEMENTWISE
//   (numeric op 28, arg1 = script index; the selection-bound
//   `hokka_script_is_module` twin beside it) and batch 49 the
//   standing LENGTH of the flags column (numeric op 60,
//   `eng.script_flags.len`) — but no named-document read answers
//   the whole `script_flags` byte string itself. The parser
//   (`collect_html_resources` / `parse_html_into_eng`,
//   core/html.goose) pushes one `u8` per recorded script in
//   lockstep with `scripts` — 1 when the element's `type`
//   attribute compares case-insensitively to "module", else 0 —
//   for every script carrying a src or inline code, so the
//   column stands holding exactly the 0x00/0x01 module bits of
//   every recorded script in document order. A host composing
//   page+chrome under one selection can count either document's
//   flags (op 60) and read each flag one at a time (op 28), yet
//   never learn the column's bytes — which scripts are modules,
//   in order — without switching selection and re-deriving them
//   index by index. The bytes ride the batch-16 text
//   document-state multiplex as one new op (no new export, no
//   widening of any pinned op, no signature change), keyed by
//   nothing (arg1 unused — the column is a whole-buffer slice,
//   the text-op-0 whole-document precedent):
//       text op 56 -> `script_flags[..]` of the document
//                     `doc_id` names
//   Text op 56 is the next free slot after text op 55
//   (atom_bytes arena, batch 84); text ops 0-55 keep their exact
//   semantics (pinned by the batch-16..84 judges and re-pinned
//   here for text op 0 (title binding leg), text ops 2/3
//   (script src/code binding legs), text op 12 (the pinned
//   script-set-code write) and the numeric ops 0/3/28/60). A
//   freshly loaded document has already recorded its scripts
//   during its parse, so it answers its standing column (byte
//   length == op 60, checked equal here) and the read never
//   re-parses; an unknown doc_id answers ""; an unknown op
//   answers ""; none of the answers mutates either engine
//   (reading the column writes nothing).
//
// WHAT
//   Loads disjoint script fixtures side by side (page: module,
//   classic, MODULE (uppercase), external src — 4 scripts,
//   flags {1,0,1,0}; chrome: classic, typed text/javascript,
//   external MODULE — 3 scripts, flags {0,0,1}), then requires,
//   from EITHER selection:
//   - on a FRESH load (the load's own parse already recorded
//     the scripts) text op 56 answers each document's standing
//     column bytes exactly (page 4 bytes, chrome 3 bytes; byte
//     length == numeric op 60), and cross-document absence
//     holds by full-buffer equality + length (a whole-buffer
//     family — no count op indexes it beyond op 60's length, so
//     there is no scan helper; absence is pinned by full-buffer
//     equality + length): each column carries its own bits only,
//     never the other document's (probe-verified: page
//     {1,0,1,0} over module/classic/MODULE/src, chrome
//     {0,0,1} over classic/typed/src-module);
//   - selection-independent: the same columns read identically
//     from either selection, and each document's own title
//     (text op 0) names only itself;
//   - elementwise binding: numeric op 28 stands at every index
//     of the column (the bits agree one by one, out-of-range
//     answering 0), and the routed script slices (src text
//     op 2, code text op 3) name the very scripts the column
//     indexes, in the same order;
//   - recompute leg: a routed recompute (numeric op 29) in the
//     NAMED document leaves its column standing exactly (same
//     bytes — a recompute re-cascades but never re-records,
//     probe-verified counts unchanged), op 60 equal, while the
//     other document pins exactly — mirror image;
//   - set-code pin: the pinned write (text op 12) swaps one
//     script's code bytes and moves NO flag byte (flags and
//     op-60 length unchanged in both documents; a bogus index
//     answers "0" and changes nothing);
//   - pure-read control: repeated slice reads move no column,
//     op-60 length, script/node counts, or accounted bytes in
//     either engine;
//   - reset pin: `dom_reset` (routed LIFE_RESET) CLEARS
//     `script_flags` outright with `scripts` (core/dom.goose),
//     so a closed document answers "" (op 60 at 0, script count
//     at 0, node count at 0, op 28 at 0 everywhere) while the
//     other document pins exactly; a reload restamps only that
//     document. Mirror image;
//   - legacy pin: numeric ops 0/3/28/60 and text ops 0/2/3/12
//     stand untouched; unknown doc_id / unknown text op (999)
//     answer "" and mutate nothing (columns, counts and both
//     accounted bytes pinned across the refusals); arg1 is
//     IGNORED (whole-column slice — a far-out-of-range arg1
//     still answers the whole column, never one flag); no
//     `__hk_*` prim exposes `hokka_doc_state_op_text` (#19,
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

// Batch-16/49 pinned reads re-pinned here (legacy pin leg):
// 0 nodes, 3 scripts, 28 module bit, 60 script_flags bytes.
#define DOC_NODE_COUNT        0u
#define DOC_SCRIPT_COUNT      3u
#define DOC_SCRIPT_FLAG       28u
#define DOC_SCRIPT_FLAG_COUNT 60u

// Batch-19 routed recompute (judged mutation): 29 recompute
// (arg1 = viewport width milli-px; 800000 matches the load).
#define DOC_RECOMPUTE      29u
#define RECOMPUTE_WIDTH_MILLI 800000u

// Batch-16 text ops pinned here (title + script binding legs).
#define DOC_TEXT_TITLE      0u
#define DOC_TEXT_SCRIPTSRC  2u
#define DOC_TEXT_SCRIPTCODE 3u
#define DOC_TEXT_SETCODE    12u

// Batch-85 script_flags whole column: 56 script_flags.
#define DOC_TEXT_SCRIPTFLAGS 56u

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

// True when the batch-85 script_flags slice (text op 56) of
// `doc_id` with the given `arg1` byte-equals
// `want`[0..`want_len`?).
// (arg1 must be ignored — the column is a whole-buffer slice).
// NOTE: the column is NOT a record family — no count op indexes
// it beyond op 60's length — so there is no scan helper; absence
// is pinned by full-buffer equality + length.
static int scriptflags_is(uint32_t doc_id, uint32_t arg1,
                          const uint8_t *want, size_t want_len) {
    return slice_equals(DOC_TEXT_SCRIPTFLAGS, doc_id, arg1, want, want_len);
}

// True when text op `op` record `idx`'s slice in `doc_id`
// byte-equals `want`.
static int script_slice_is(uint32_t op, uint32_t doc_id, uint32_t idx,
                           const char *want) {
    int64_t len = -1;
    const uint8_t *slice =
        hokka_doc_state_op_text(op, doc_id, idx, slice_of(""), &len);
    size_t want_len = strlen(want);
    if (len < 0 || (size_t)len != want_len) { return 0; }
    if (want_len == 0) { return 1; }
    return slice && memcmp(slice, want, want_len) == 0;
}

// Copies text op 56's slice of `doc_id` into `out` (cap-bounded);
// returns byte length, or (size_t)-1 on refusal/overflow.
static size_t scriptflags_copy(uint32_t doc_id, uint8_t *out, size_t cap) {
    int64_t len = -1;
    const uint8_t *slice =
        hokka_doc_state_op_text(DOC_TEXT_SCRIPTFLAGS, doc_id, 0,
                                slice_of(""), &len);
    if (!slice || len < 0 || (size_t)len > cap) { return (size_t)-1; }
    if (len > 0) { memcpy(out, slice, (size_t)len); }
    return (size_t)len;
}

// Disjoint fixtures (probe-verified): page — module inline,
// classic inline, MODULE uppercase inline, external src (flags
// 1,0,1,0); chrome — classic inline, text/javascript inline,
// external module (flags 0,0,1).
static const char kPageHtml[] =
    "<!doctype html><html><head><title>page-scriptflags</title></head><body>"
    "<p id=pageone>hi</p>"
    "<script type=\"module\">var pageModule = 1;</script>"
    "<script>var pageClassic = 2;</script>"
    "<script type=\"MODULE\">var pageModuleUpper = 3;</script>"
    "<script src=page-ext.js></script>"
    "</body></html>";
static const char kChromeHtml[] =
    "<!doctype html><html><head><title>chrome-scriptflags</title></head><body>"
    "<p id=chromex>z</p>"
    "<script>var chromeClassic = 4;</script>"
    "<script type=\"text/javascript\">var chromeTyped = 5;</script>"
    "<script type=\"module\" src=chrome-ext.js></script>"
    "</body></html>";

// Standing columns after the load parse (probe-verified: one
// 0x00/0x01 byte per recorded script, in document order;
// page 4 bytes, chrome 3).
static const uint8_t kPageScriptFlags[] = {1, 0, 1, 0};
static const uint8_t kChromeScriptFlags[] = {0, 0, 1};

static const char kPageTitle[] = "page-scriptflags";
static const char kChromeTitle[] = "chrome-scriptflags";

int main(int argc, char **argv) {
    goose_init(argc, argv);
    const char *page_path = (argc > 1) ? argv[1] : "fixtures/welcome.html";
    (void)page_path;

    uint64_t page_len = 0, chrome_len = 0;
    static uint8_t page_flags[64];
    static uint8_t chrome_flags[64];
    size_t page_flags_len = 0, chrome_flags_len = 0;
    uint64_t page_nodes = 0, chrome_nodes = 0;

    // 1. Fresh-load standing column: page and chrome side by
    //    side (legacy loads under each selection — fixture
    //    setup). Text op 56 answers each document's standing
    //    column bytes exactly (byte length == numeric op 60) —
    //    the load's own parse recorded the scripts.
    //    Cross-document absence by full-buffer inequality +
    //    length. Elementwise binding via numeric op 28; the
    //    script slices (ops 2/3) name the indexed scripts.
    {
        (void)hokka_doc_select(DOC_PAGE);
        check(legacy_load(kPageHtml) > 0, "page loads (setup)");
        (void)hokka_doc_select(DOC_CHROME);
        check(legacy_load(kChromeHtml) > 0, "chrome loads (setup)");
        (void)hokka_doc_select(DOC_PAGE);
        page_nodes = hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0);
        chrome_nodes = hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0);
        page_len = hokka_doc_state_op(DOC_SCRIPT_FLAG_COUNT, DOC_PAGE, 0, 0, 0);
        chrome_len = hokka_doc_state_op(DOC_SCRIPT_FLAG_COUNT, DOC_CHROME, 0, 0, 0);
        check(page_nodes > 0 && chrome_nodes > 0 &&
              hokka_doc_state_op(DOC_SCRIPT_COUNT, DOC_PAGE, 0, 0, 0) == 4 &&
              hokka_doc_state_op(DOC_SCRIPT_COUNT, DOC_CHROME, 0, 0, 0) == 3,
              "both documents carry nodes and scripts (setup pins)");
        check(page_len == 4 && chrome_len == 3,
              "freshly loaded columns stand at 4/3 bytes (setup pins, op 60)");
        page_flags_len = scriptflags_copy(DOC_PAGE, page_flags, sizeof(page_flags));
        chrome_flags_len = scriptflags_copy(DOC_CHROME, chrome_flags, sizeof(chrome_flags));
        check(page_flags_len != (size_t)-1 && chrome_flags_len != (size_t)-1 &&
              page_flags_len == (size_t)page_len &&
              chrome_flags_len == (size_t)chrome_len,
              "text op 56 byte lengths equal numeric op 60 (setup pins)");
        check(scriptflags_is(DOC_PAGE, 0, kPageScriptFlags, sizeof(kPageScriptFlags)) &&
              scriptflags_is(DOC_CHROME, 0, kChromeScriptFlags, sizeof(kChromeScriptFlags)),
              "text op 56 answers each document's script_flags bytes exactly");
        check(!scriptflags_is(DOC_PAGE, 0, kChromeScriptFlags, sizeof(kChromeScriptFlags)) &&
              !scriptflags_is(DOC_CHROME, 0, kPageScriptFlags, sizeof(kPageScriptFlags)) &&
              !scriptflags_is(DOC_PAGE, 0, NULL, 0) &&
              !scriptflags_is(DOC_CHROME, 0, NULL, 0),
              "cross-document absence: no column equals the other document's column, nor empty");
        // Elementwise binding: op 28 stands at every index of
        // the column; out-of-range (index == count) answers 0.
        int binding = 1;
        for (uint64_t i = 0; i < page_len; i++) {
            if (hokka_doc_state_op(DOC_SCRIPT_FLAG, DOC_PAGE, (uint32_t)i, 0, 0) !=
                page_flags[i]) { binding = 0; }
        }
        for (uint64_t i = 0; i < chrome_len; i++) {
            if (hokka_doc_state_op(DOC_SCRIPT_FLAG, DOC_CHROME, (uint32_t)i, 0, 0) !=
                chrome_flags[i]) { binding = 0; }
        }
        check(binding == 1 &&
              hokka_doc_state_op(DOC_SCRIPT_FLAG, DOC_PAGE, 4, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_SCRIPT_FLAG, DOC_CHROME, 3, 0, 0) == 0,
              "every op-28 flag equals its column byte (elementwise binding)");
        // The column indexes the very scripts the routed
        // slices name, in the same order: page
        // module/classic/MODULE/src, chrome
        // classic/typed/src-module.
        check(script_slice_is(DOC_TEXT_SCRIPTCODE, DOC_PAGE, 0, "var pageModule = 1;") &&
              script_slice_is(DOC_TEXT_SCRIPTCODE, DOC_PAGE, 1, "var pageClassic = 2;") &&
              script_slice_is(DOC_TEXT_SCRIPTCODE, DOC_PAGE, 2, "var pageModuleUpper = 3;") &&
              script_slice_is(DOC_TEXT_SCRIPTSRC, DOC_PAGE, 3, "page-ext.js") &&
              script_slice_is(DOC_TEXT_SCRIPTCODE, DOC_CHROME, 0, "var chromeClassic = 4;") &&
              script_slice_is(DOC_TEXT_SCRIPTCODE, DOC_CHROME, 1, "var chromeTyped = 5;") &&
              script_slice_is(DOC_TEXT_SCRIPTSRC, DOC_CHROME, 2, "chrome-ext.js"),
              "script slices name the column's scripts in order (ops 2/3 pinned)");
    }

    // 2. Selection independence: each document's own title
    //    (text op 0) names only itself; the columns read
    //    identically from either selection.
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
        check(scriptflags_is(DOC_PAGE, 0, page_flags, page_flags_len) &&
              scriptflags_is(DOC_CHROME, 0, chrome_flags, chrome_flags_len),
              "columns identical from chrome selection (selection-independent)");
        (void)hokka_doc_select(DOC_PAGE);
        check(scriptflags_is(DOC_PAGE, 0, page_flags, page_flags_len) &&
              scriptflags_is(DOC_CHROME, 0, chrome_flags, chrome_flags_len),
              "columns identical from page selection (selection-independent)");
    }

    // 3. Recompute leg: a routed recompute (numeric op 29) in
    //    the NAMED document leaves its column standing exactly
    //    (same bytes — a recompute re-cascades but never
    //    re-records, probe-verified), op 60 equal, while the
    //    other document pins exactly. Mirror image.
    {
        (void)hokka_doc_select(DOC_PAGE);
        uint64_t w = hokka_doc_state_op(DOC_RECOMPUTE, DOC_PAGE,
                                        RECOMPUTE_WIDTH_MILLI, 0, 0);
        check(w > 0, "routed page recompute returns a scene count (pinned)");
        check(hokka_doc_state_op(DOC_SCRIPT_FLAG_COUNT, DOC_PAGE, 0, 0, 0) == 4 &&
              scriptflags_is(DOC_PAGE, 0, kPageScriptFlags, sizeof(kPageScriptFlags)),
              "page recompute restands its column exactly (4 bytes)");
        check(scriptflags_is(DOC_CHROME, 0, chrome_flags, chrome_flags_len) &&
              hokka_doc_state_op(DOC_SCRIPT_FLAG_COUNT, DOC_CHROME, 0, 0, 0) == chrome_len,
              "page recompute leaves chrome column pinned");
        w = hokka_doc_state_op(DOC_RECOMPUTE, DOC_CHROME,
                               RECOMPUTE_WIDTH_MILLI, 0, 0);
        check(w > 0, "routed chrome recompute returns a scene count (pinned)");
        check(hokka_doc_state_op(DOC_SCRIPT_FLAG_COUNT, DOC_CHROME, 0, 0, 0) == 3 &&
              scriptflags_is(DOC_CHROME, 0, kChromeScriptFlags, sizeof(kChromeScriptFlags)),
              "chrome recompute restands its column exactly (3 bytes)");
        check(scriptflags_is(DOC_PAGE, 0, kPageScriptFlags, sizeof(kPageScriptFlags)) &&
              hokka_doc_state_op(DOC_SCRIPT_FLAG_COUNT, DOC_PAGE, 0, 0, 0) == 4,
              "chrome recompute leaves page column pinned");
    }

    // 4. Set-code pin: the pinned write (text op 12) swaps one
    //    page script's code bytes and moves NO flag byte (the
    //    column and op-60 length stand; chrome pinned; a bogus
    //    index answers "0" and changes nothing). Probe-verified:
    //    set-code rewrites val_off/val_len only.
    {
        int64_t rlen = -1;
        const uint8_t *ret = hokka_doc_state_op_text(
            DOC_TEXT_SETCODE, DOC_PAGE, 1, slice_of("var pageClassic = 22;"), &rlen);
        check(ret != NULL && rlen == 1 && memcmp(ret, "1", 1) == 0 &&
              script_slice_is(DOC_TEXT_SCRIPTCODE, DOC_PAGE, 1, "var pageClassic = 22;"),
              "script-set-code swaps the code bytes (pinned write, text op 12)");
        check(scriptflags_is(DOC_PAGE, 0, kPageScriptFlags, sizeof(kPageScriptFlags)) &&
              hokka_doc_state_op(DOC_SCRIPT_FLAG_COUNT, DOC_PAGE, 0, 0, 0) == 4 &&
              hokka_doc_state_op(DOC_SCRIPT_FLAG, DOC_PAGE, 1, 0, 0) == 0,
              "set-code moves no flag byte (column stands)");
        check(scriptflags_is(DOC_CHROME, 0, chrome_flags, chrome_flags_len),
              "page set-code leaves chrome column pinned");
        rlen = -1;
        ret = hokka_doc_state_op_text(
            DOC_TEXT_SETCODE, DOC_PAGE, 99, slice_of("var bogus = 0;"), &rlen);
        check(ret != NULL && rlen == 1 && memcmp(ret, "0", 1) == 0 &&
              scriptflags_is(DOC_PAGE, 0, kPageScriptFlags, sizeof(kPageScriptFlags)) &&
              hokka_doc_state_op(DOC_SCRIPT_COUNT, DOC_PAGE, 0, 0, 0) == 4,
              "bogus set-code answers 0 and changes nothing (pinned refusal)");
    }

    // 5. Pure-read control: repeated slice reads move no
    //    column, op-60 length, script/node counts, or accounted
    //    bytes in either engine.
    {
        uint64_t page_bytes0 = hokka_ledger_doc_bytes(DOC_PAGE);
        uint64_t chrome_bytes0 = hokka_ledger_doc_bytes(DOC_CHROME);
        uint64_t page_scripts0 = hokka_doc_state_op(DOC_SCRIPT_COUNT, DOC_PAGE, 0, 0, 0);
        uint64_t chrome_scripts0 = hokka_doc_state_op(DOC_SCRIPT_COUNT, DOC_CHROME, 0, 0, 0);
        (void)scriptflags_is(DOC_PAGE, 0, page_flags, page_flags_len);
        (void)scriptflags_is(DOC_CHROME, 0, chrome_flags, chrome_flags_len);
        check(script_slice_is(DOC_TEXT_SCRIPTCODE, DOC_PAGE, 0, "var pageModule = 1;") &&
              script_slice_is(DOC_TEXT_SCRIPTSRC, DOC_CHROME, 2, "chrome-ext.js") &&
              hokka_doc_state_op(DOC_SCRIPT_FLAG_COUNT, DOC_PAGE, 0, 0, 0) == 4 &&
              hokka_doc_state_op(DOC_SCRIPT_FLAG_COUNT, DOC_CHROME, 0, 0, 0) == 3 &&
              hokka_doc_state_op(DOC_SCRIPT_COUNT, DOC_PAGE, 0, 0, 0) == page_scripts0 &&
              hokka_doc_state_op(DOC_SCRIPT_COUNT, DOC_CHROME, 0, 0, 0) == chrome_scripts0 &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) == page_nodes &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) == chrome_nodes &&
              hokka_ledger_doc_bytes(DOC_PAGE) == page_bytes0 &&
              hokka_ledger_doc_bytes(DOC_CHROME) == chrome_bytes0 &&
              scriptflags_is(DOC_PAGE, 0, kPageScriptFlags, sizeof(kPageScriptFlags)) &&
              scriptflags_is(DOC_CHROME, 0, kChromeScriptFlags, sizeof(kChromeScriptFlags)),
              "repeated slice reads never mutate columns, counts, bytes or nodes");
    }

    // 6. Reset pin: `dom_reset` (routed LIFE_RESET) CLEARS
    //    `script_flags` with `scripts` in the NAMED document
    //    only (core/dom.goose clears both outright): text op 56
    //    answers "" there (op 60 at 0, script count at 0, node
    //    count at 0, op 28 at 0 everywhere), the other document
    //    pins exactly; a reload restamps only that document.
    //    Mirror image.
    {
        (void)hokka_doc_select(DOC_PAGE);
        uint64_t w = hokka_doc_lifecycle_op(LIFE_RESET, DOC_PAGE, 0, 0, 0);
        check(w == 1, "routed page RESET return remains 1 (pinned)");
        check(hokka_doc_state_op(DOC_SCRIPT_FLAG_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_SCRIPT_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_SCRIPT_FLAG, DOC_PAGE, 0, 0, 0) == 0 &&
              scriptflags_is(DOC_PAGE, 0, NULL, 0) &&
              script_slice_is(DOC_TEXT_SCRIPTCODE, DOC_PAGE, 0, ""),
              "page closed: script_flags CLEARED (op 60 at 0 — dom_reset clears the column)");
        check(scriptflags_is(DOC_CHROME, 0, chrome_flags, chrome_flags_len),
              "page reset leaves chrome column pinned");
        check(legacy_load(kPageHtml) > 0, "page reloads (setup)");
        check(hokka_doc_state_op(DOC_SCRIPT_FLAG_COUNT, DOC_PAGE, 0, 0, 0) == 4 &&
              scriptflags_is(DOC_PAGE, 0, kPageScriptFlags, sizeof(kPageScriptFlags)),
              "reloaded page column restands exactly (fresh parse)");
        check(scriptflags_is(DOC_CHROME, 0, chrome_flags, chrome_flags_len),
              "page reload leaves chrome column pinned");

        (void)hokka_doc_select(DOC_CHROME);
        w = hokka_doc_lifecycle_op(LIFE_RESET, DOC_CHROME, 0, 0, 0);
        check(w == 1, "routed chrome RESET return remains 1 (pinned)");
        check(hokka_doc_state_op(DOC_SCRIPT_FLAG_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_SCRIPT_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_SCRIPT_FLAG, DOC_CHROME, 0, 0, 0) == 0 &&
              scriptflags_is(DOC_CHROME, 0, NULL, 0) &&
              script_slice_is(DOC_TEXT_SCRIPTCODE, DOC_CHROME, 0, ""),
              "chrome closed: script_flags CLEARED (op 60 at 0 — dom_reset clears the column)");
        check(scriptflags_is(DOC_PAGE, 0, kPageScriptFlags, sizeof(kPageScriptFlags)),
              "chrome reset leaves page column pinned");
        check(legacy_load(kChromeHtml) > 0, "chrome reloads (setup)");
        check(hokka_doc_state_op(DOC_SCRIPT_FLAG_COUNT, DOC_CHROME, 0, 0, 0) == 3 &&
              scriptflags_is(DOC_CHROME, 0, kChromeScriptFlags, sizeof(kChromeScriptFlags)),
              "reloaded chrome column restands exactly (fresh parse)");
        check(scriptflags_is(DOC_PAGE, 0, kPageScriptFlags, sizeof(kPageScriptFlags)),
              "chrome reload leaves page column pinned");
        (void)hokka_doc_select(DOC_PAGE);
    }

    // 7. Legacy pin + refusals: numeric ops 0/3/28/60 and text
    //    ops 0/2/3 stand untouched (re-pinned in legs 1/2/6);
    //    unknown doc_id answers "" for the slice op, an unknown
    //    text op (999) answers "" from either document, arg1 is
    //    IGNORED (whole-column slice — a far-out-of-range arg1
    //    still answers the whole column, never one flag); none
    //    of the refusals mutates anything (columns, counts and
    //    both accounted bytes pinned across them).
    {
        uint64_t page_nodes2 = hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0);
        uint64_t chrome_nodes2 = hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0);
        uint64_t page_bytes = hokka_ledger_doc_bytes(DOC_PAGE);
        uint64_t chrome_bytes = hokka_ledger_doc_bytes(DOC_CHROME);
        check(page_nodes2 == page_nodes && chrome_nodes2 == chrome_nodes &&
              hokka_doc_state_op(DOC_SCRIPT_FLAG_COUNT, DOC_PAGE, 0, 0, 0) == 4 &&
              hokka_doc_state_op(DOC_SCRIPT_FLAG_COUNT, DOC_CHROME, 0, 0, 0) == 3 &&
              hokka_doc_state_op(DOC_SCRIPT_COUNT, DOC_PAGE, 0, 0, 0) == 4 &&
              hokka_doc_state_op(DOC_SCRIPT_COUNT, DOC_CHROME, 0, 0, 0) == 3,
              "batch-16/49 pinned reads stand (counts, script_flags lengths)");
        check(script_slice_is(DOC_TEXT_SCRIPTCODE, DOC_PAGE, 2, "var pageModuleUpper = 3;") &&
              script_slice_is(DOC_TEXT_SCRIPTSRC, DOC_CHROME, 2, "chrome-ext.js") &&
              hokka_doc_state_op(DOC_SCRIPT_FLAG, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_SCRIPT_FLAG, DOC_CHROME, 2, 0, 0) == 1,
              "batch-16 script slices and flags stand untouched (legacy pin)");
        check(scriptflags_is(DOC_UNKNOWN, 0, NULL, 0),
              "text op 56 with unknown doc_id answers empty");
        check(slice_equals(999, DOC_PAGE, 0, NULL, 0) &&
              slice_equals(999, DOC_CHROME, 0, NULL, 0) &&
              slice_len(999, DOC_PAGE, 0) == 0,
              "unknown text op 999 answers empty from either document");
        check(scriptflags_is(DOC_PAGE, 4242, kPageScriptFlags, sizeof(kPageScriptFlags)) &&
              scriptflags_is(DOC_CHROME, 4242, kChromeScriptFlags, sizeof(kChromeScriptFlags)),
              "arg1 ignored: far-out-of-range arg1 still answers the whole column (never one flag)");
        check(scriptflags_is(DOC_PAGE, 0, kPageScriptFlags, sizeof(kPageScriptFlags)) &&
              scriptflags_is(DOC_CHROME, 0, kChromeScriptFlags, sizeof(kChromeScriptFlags)) &&
              script_slice_is(DOC_TEXT_SCRIPTCODE, DOC_PAGE, 0, "var pageModule = 1;") &&
              script_slice_is(DOC_TEXT_SCRIPTCODE, DOC_CHROME, 0, "var chromeClassic = 4;") &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) == page_nodes2 &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) == chrome_nodes2 &&
              hokka_doc_state_op(DOC_SCRIPT_FLAG_COUNT, DOC_PAGE, 0, 0, 0) == 4 &&
              hokka_doc_state_op(DOC_SCRIPT_FLAG_COUNT, DOC_CHROME, 0, 0, 0) == 3 &&
              hokka_ledger_doc_bytes(DOC_PAGE) == page_bytes &&
              hokka_ledger_doc_bytes(DOC_CHROME) == chrome_bytes,
              "unknown-doc/op and ignored-arg1 slice reads mutate no columns, counts, bytes or nodes");
    }

    printf("RESULT %s\n", g_fail ? "FAIL" : "PASS");
    return g_fail ? 1 : 0;
}
