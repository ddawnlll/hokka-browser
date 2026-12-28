// ============================================================================
// judges/multidoc/varsub_route_doc_test.c — the var() SUBSTITUTION
//                              SCRATCH bytes resolve in the named
//                              document (batch 76)
// ============================================================================
//
// WHY
//   #206 stage 1: batch 50 routed the LENGTH of the var()
//   substitution scratch (`eng.var_sub_buf.len`, numeric op 72),
//   and batches 70-75 routed every record SLICE (rule, doctype,
//   Style, attrs-pool, css-layer, css-var, atom, node, semantic
//   name/href) — but no named-document read answers the scratch
//   BYTES themselves. `substitute_vars` (core/css.goose) stages
//   each raw declaration value into `eng.var_sub_buf` while it
//   resolves `var()` references through it (up to 8 passes), and
//   the buffer is left holding the LAST value so staged — the
//   post-cascade residue a host composing page+chrome under one
//   selection can measure (op 72) yet never read without
//   switching selection and re-deriving it from the cascade's
//   own substitution results. The bytes ride the batch-16 text
//   document-state multiplex as one new op (no new export, no
//   widening of any pinned op, no signature change), keyed by
//   nothing (arg1 unused — the scratch is a whole-buffer slice,
//   the text-op-0 whole-document precedent):
//       text op 47 -> `var_sub_buf[..]` of the document
//                     `doc_id` names
//   Text op 47 is the next free slot after text op 46 (semantic
//   href, batch 75); text ops 0-46 keep their exact semantics
//   (pinned by the batch-16..75 judges and re-pinned here for
//   text op 0 (title binding leg) and the numeric ops 0/72).
//   An empty scratch (a document whose cascade never staged a
//   `var()`-bearing declaration) answers "" (op 72
//   distinguishes live-empty from closed only by count for the
//   residue idiom — see below); an unknown doc_id answers "";
//   an unknown op answers ""; none of the answers mutates
//   either engine (reading the scratch writes nothing —
//   `substitute_vars` is never re-run).
//
// WHAT
//   Loads disjoint documents side by side (page: `:root` custom
//   property `--pg-mark`, `p{color: var(--pg-mark)}` and
//   `div{border-color: var(--pg-mark, green)}`; chrome: the
//   chrome mirror with `--ch-mark`, `var(--ch-mark)` and
//   `var(--ch-mark, purple)`; probes verified against the base
//   build: after load each document's `var_sub_buf` residue is
//   exactly its LAST staged raw declaration — page
//   `var(--pg-mark, green)` (21 bytes), chrome
//   `var(--ch-mark, purple)` (22 bytes) — the numeric op-72
//   lengths), then requires, from EITHER selection:
//   - text op 47 answers each document's residue bytes exactly
//     (full-buffer equality, and byte length == numeric op 72),
//     and no page residue equals the chrome residue or vice
//     versa at any arg1 (the op ignores arg1 — leg 5 pins the
//     arg1-independence with a nonzero arg1);
//   - selection-independent: the same residues read identically
//     from either selection, and each document's own title
//     (text op 0) names only itself;
//   - pure-read control: repeated slice reads move no residue,
//     node count, op-72 length, or accounted bytes in either
//     engine, and a document with NO `var()` decl in its sheet
//     answers "" with op 72 == 0 (a live empty scratch);
//   - residue pin: `dom_reset` (routed LIFE_RESET) NEVER clears
//     `var_sub_buf` (the batch-48/50 residue idiom — cleared
//     only by the next `substitute_vars` staging pass), so a
//     closed document KEEPS answering its residue bytes with
//     op 72 unchanged, while the other document pins exactly;
//     reloads re-cascade and restage fresh bytes in that
//     document only (mirror image);
//   - legacy pin: numeric ops 0/72 and text op 0 stand
//     untouched; unknown doc_id / unknown text op (999)
//     answer "" and mutate nothing (residues, counts and both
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
// 0 nodes, 72 var_sub_buf bytes.
#define DOC_NODE_COUNT  0u
#define DOC_VAR_SUB_LEN 72u

// Batch-16 text op pinned here (title binding leg).
#define DOC_TEXT_TITLE 0u

// Batch-76 var-substitution scratch slice: 47 var_sub_buf.
#define DOC_TEXT_VAR_SUB 47u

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

// True when the batch-76 scratch slice (text op 47) of `doc_id`
// with the given `arg1` byte-equals `want` (arg1 must be ignored —
// the scratch is a whole-buffer slice). NOTE: the scratch is NOT
// a record family — no count op indexes it — so there is no scan
// helper; absence is pinned by full-buffer equality + length.
static int varsub_is(uint32_t doc_id, uint32_t arg1, const char *want) {
    int64_t len = -1;
    const uint8_t *slice =
        hokka_doc_state_op_text(DOC_TEXT_VAR_SUB, doc_id, arg1,
                                slice_of(""), &len);
    size_t want_len = strlen(want);
    if (len < 0 || (size_t)len != want_len) { return 0; }
    if (want_len == 0) { return 1; }
    return slice && memcmp(slice, want, want_len) == 0;
}

// Disjoint fixtures (probe-verified, batch-70..75 shape): each
// document declares its own custom property and consumes it via
// two `var()` declarations; the LAST staged raw declaration is
// the `div` border-color in both, so the post-load residue is a
// distinct known string per document.
static const char kPageHtml[] =
    "<!doctype html><html><head><title>page-varsub</title><style>"
    ":root{--pg-mark: pagevalue}"
    "p{color: var(--pg-mark)}"
    "div{border-color: var(--pg-mark, green)}"
    "</style></head><body><p>Page body.</p><div>Page div.</div></body></html>";
static const char kChromeHtml[] =
    "<!doctype html><html><head><title>chrome-varsub</title><style>"
    ":root{--ch-mark: chromevalue}"
    "p{color: var(--ch-mark)}"
    "div{border-color: var(--ch-mark, purple)}"
    "</style></head><body><p>Chrome body.</p><div>Chrome div.</div></body></html>";

// A stylesheet with NO `var()` consumption (`substitute_vars`
// never stages): the residue must stay empty with op 72 == 0.
static const char kPlainHtml[] =
    "<!doctype html><html><head><title>plain-varsub</title><style>"
    "p{color: red}"
    "</style></head><body><p>Plain body.</p></body></html>";

static const char kPageTitle[] = "page-varsub";
static const char kChromeTitle[] = "chrome-varsub";
static const char kPageResidue[] = "var(--pg-mark, green)";
static const char kChromeResidue[] = "var(--ch-mark, purple)";

int main(int argc, char **argv) {
    goose_init(argc, argv);
    const char *page_path = (argc > 1) ? argv[1] : "fixtures/welcome.html";
    (void)page_path;

    uint64_t page_len = 0, chrome_len = 0;

    // 1. Page and chrome side by side (legacy loads under each
    //    selection — fixture setup). Loads run the style pass
    //    eagerly, so each document's cascade has staged its
    //    `var()` declarations by the time the loads return
    //    (probe-verified residues: the numeric op-72 lengths).
    //    Text op 47 answers each document's residue bytes
    //    exactly, and its byte length equals that document's
    //    op-72 length. Cross-document absence is pinned by
    //    full-buffer inequality (a whole-buffer family has no
    //    scan — see varsub_is).
    {
        (void)hokka_doc_select(DOC_PAGE);
        check(legacy_load(kPageHtml) > 0, "page loads (setup)");
        (void)hokka_doc_select(DOC_CHROME);
        check(legacy_load(kChromeHtml) > 0, "chrome loads (setup)");
        (void)hokka_doc_select(DOC_PAGE);
        check(hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) > 0 &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) > 0,
              "both documents carry nodes (setup pins)");
        page_len = hokka_doc_state_op(DOC_VAR_SUB_LEN, DOC_PAGE, 0, 0, 0);
        chrome_len = hokka_doc_state_op(DOC_VAR_SUB_LEN, DOC_CHROME, 0, 0, 0);
        check(page_len == strlen(kPageResidue) &&
              chrome_len == strlen(kChromeResidue),
              "op-72 lengths pin the probed residues (setup pins)");
        check(varsub_is(DOC_PAGE, 0, kPageResidue) &&
              varsub_is(DOC_CHROME, 0, kChromeResidue),
              "text op 47 answers each document's residue bytes exactly");
        check(!varsub_is(DOC_PAGE, 0, kChromeResidue) &&
              !varsub_is(DOC_CHROME, 0, kPageResidue) &&
              !varsub_is(DOC_PAGE, 0, "") &&
              !varsub_is(DOC_CHROME, 0, ""),
              "cross-document absence: no residue equals the other document's, nor empty");
    }

    // 2. Slice binding + selection independence: each document's
    //    own title (text op 0, read in the named document) names
    //    only itself; the residues read identically from either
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
        check(varsub_is(DOC_PAGE, 0, kPageResidue) &&
              varsub_is(DOC_CHROME, 0, kChromeResidue),
              "residues identical from chrome selection (selection-independent)");
        (void)hokka_doc_select(DOC_PAGE);
        check(varsub_is(DOC_PAGE, 0, kPageResidue) &&
              varsub_is(DOC_CHROME, 0, kChromeResidue),
              "residues identical from page selection (selection-independent)");
    }

    // 3. Pure-read control: repeated slice reads move no
    //    residue, op-72 length, node count, or accounted bytes
    //    in either engine. A document with no `var()` decl
    //    answers "" with op 72 == 0 (live empty scratch) and
    //    reads likewise never stage anything there either.
    {
        uint64_t page_nodes0 = hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0);
        uint64_t chrome_nodes0 = hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0);
        uint64_t page_bytes0 = hokka_ledger_doc_bytes(DOC_PAGE);
        uint64_t chrome_bytes0 = hokka_ledger_doc_bytes(DOC_CHROME);
        (void)varsub_is(DOC_PAGE, 0, kPageResidue);
        (void)varsub_is(DOC_CHROME, 0, kChromeResidue);
        check(varsub_is(DOC_PAGE, 0, kPageResidue) &&
              varsub_is(DOC_CHROME, 0, kChromeResidue) &&
              hokka_doc_state_op(DOC_VAR_SUB_LEN, DOC_PAGE, 0, 0, 0) == page_len &&
              hokka_doc_state_op(DOC_VAR_SUB_LEN, DOC_CHROME, 0, 0, 0) == chrome_len &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) == page_nodes0 &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) == chrome_nodes0 &&
              hokka_ledger_doc_bytes(DOC_PAGE) == page_bytes0 &&
              hokka_ledger_doc_bytes(DOC_CHROME) == chrome_bytes0,
              "repeated slice reads never mutate residues, counts, bytes or nodes");
        (void)hokka_doc_select(DOC_CHROME);
        check(legacy_load(kPlainHtml) > 0, "plain chrome loads (setup)");
        check(varsub_is(DOC_CHROME, 0, "") &&
              hokka_doc_state_op(DOC_VAR_SUB_LEN, DOC_CHROME, 0, 0, 0) == 0,
              "var()-free document: residue empty, op 72 == 0 (live empty scratch)");
        (void)varsub_is(DOC_CHROME, 0, "");
        check(varsub_is(DOC_CHROME, 0, "") &&
              hokka_doc_state_op(DOC_VAR_SUB_LEN, DOC_CHROME, 0, 0, 0) == 0 &&
              varsub_is(DOC_PAGE, 0, kPageResidue),
              "reads never stage an empty scratch; page residue untouched");
        (void)hokka_doc_select(DOC_PAGE);
        check(legacy_load(kChromeHtml) > 0, "chrome var() fixture reloads (setup)");
        (void)hokka_doc_select(DOC_CHROME);
        check(legacy_load(kChromeHtml) > 0, "chrome var() fixture stands in chrome (setup)");
        (void)hokka_doc_select(DOC_PAGE);
        page_len = hokka_doc_state_op(DOC_VAR_SUB_LEN, DOC_PAGE, 0, 0, 0);
        chrome_len = hokka_doc_state_op(DOC_VAR_SUB_LEN, DOC_CHROME, 0, 0, 0);
        check(page_len == strlen(kPageResidue) &&
              chrome_len == strlen(kChromeResidue) &&
              varsub_is(DOC_PAGE, 0, kPageResidue) &&
              varsub_is(DOC_CHROME, 0, kChromeResidue),
              "both var() residues restand after the plain-document probe (setup pins)");
    }

    // 4. Residue pin: `dom_reset` (routed LIFE_RESET) NEVER
    //    clears `var_sub_buf` (the batch-48/50 residue idiom —
    //    cleared only by the next `substitute_vars` staging
    //    pass), so a closed document KEEPS answering its
    //    residue bytes with op 72 unchanged, while the other
    //    document pins exactly. Reloads re-cascade and restage
    //    fresh bytes in that document only. Mirror image.
    {
        (void)hokka_doc_select(DOC_PAGE);
        uint64_t w = hokka_doc_lifecycle_op(LIFE_RESET, DOC_PAGE, 0, 0, 0);
        check(w == 1, "routed page RESET return stays 1 (pinned)");
        check(hokka_doc_state_op(DOC_VAR_SUB_LEN, DOC_PAGE, 0, 0, 0) == page_len &&
              varsub_is(DOC_PAGE, 0, kPageResidue),
              "page closed: residue STANDS (op 72 unchanged — dom_reset never clears the scratch)");
        check(varsub_is(DOC_CHROME, 0, kChromeResidue) &&
              hokka_doc_state_op(DOC_VAR_SUB_LEN, DOC_CHROME, 0, 0, 0) == chrome_len,
              "page reset leaves chrome residue pinned");
        check(legacy_load(kPageHtml) > 0, "page reloads (setup)");
        page_len = hokka_doc_state_op(DOC_VAR_SUB_LEN, DOC_PAGE, 0, 0, 0);
        check(page_len == strlen(kPageResidue) &&
              varsub_is(DOC_PAGE, 0, kPageResidue),
              "reloaded page restages its residue in that document only");
        check(varsub_is(DOC_CHROME, 0, kChromeResidue),
              "page reload leaves chrome residue pinned");

        (void)hokka_doc_select(DOC_CHROME);
        w = hokka_doc_lifecycle_op(LIFE_RESET, DOC_CHROME, 0, 0, 0);
        check(w == 1, "routed chrome RESET return stays 1 (pinned)");
        check(hokka_doc_state_op(DOC_VAR_SUB_LEN, DOC_CHROME, 0, 0, 0) == chrome_len &&
              varsub_is(DOC_CHROME, 0, kChromeResidue),
              "chrome closed: residue STANDS (op 72 unchanged — dom_reset never clears the scratch)");
        check(varsub_is(DOC_PAGE, 0, kPageResidue),
              "chrome reset leaves page residue pinned");
        check(legacy_load(kChromeHtml) > 0, "chrome reloads (setup)");
        chrome_len = hokka_doc_state_op(DOC_VAR_SUB_LEN, DOC_CHROME, 0, 0, 0);
        check(chrome_len == strlen(kChromeResidue) &&
              varsub_is(DOC_CHROME, 0, kChromeResidue),
              "reloaded chrome restages its residue in that document only");
        check(varsub_is(DOC_PAGE, 0, kPageResidue),
              "chrome reload leaves page residue pinned");
        (void)hokka_doc_select(DOC_PAGE);
    }

    // 5. Legacy pin + refusals: numeric ops 0/72 and text op 0
    //    stand untouched (re-pinned in legs 1/2/4); unknown
    //    doc_id answers "" for the slice op, an unknown text op
    //    (999) answers "" from either document, arg1 is IGNORED
    //    (whole-buffer slice — a nonzero arg1 answers the same
    //    residue, never a record); none of the refusals mutates
    //    anything (residues, counts and both accounted bytes
    //    pinned across them).
    {
        uint64_t page_nodes = hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0);
        uint64_t chrome_nodes = hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0);
        uint64_t page_bytes = hokka_ledger_doc_bytes(DOC_PAGE);
        uint64_t chrome_bytes = hokka_ledger_doc_bytes(DOC_CHROME);
        check(page_nodes > 0 && chrome_nodes > 0 &&
              hokka_doc_state_op(DOC_VAR_SUB_LEN, DOC_PAGE, 0, 0, 0) == page_len &&
              hokka_doc_state_op(DOC_VAR_SUB_LEN, DOC_CHROME, 0, 0, 0) == chrome_len,
              "batch-16/50 pinned reads stand (counts, scratch lengths)");
        check(varsub_is(DOC_UNKNOWN, 0, ""),
              "text op 47 with unknown doc_id answers empty");
        check(slice_is(999, DOC_PAGE, "") &&
              slice_is(999, DOC_CHROME, ""),
              "unknown text op 999 answers empty from either document");
        check(varsub_is(DOC_PAGE, 4242, kPageResidue) &&
              varsub_is(DOC_CHROME, 4242, kChromeResidue),
              "arg1 ignored: far-out-of-range arg1 still answers the whole residue (never a record)");
        check(varsub_is(DOC_PAGE, 0, kPageResidue) &&
              varsub_is(DOC_CHROME, 0, kChromeResidue) &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) == page_nodes &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) == chrome_nodes &&
              hokka_doc_state_op(DOC_VAR_SUB_LEN, DOC_PAGE, 0, 0, 0) == page_len &&
              hokka_doc_state_op(DOC_VAR_SUB_LEN, DOC_CHROME, 0, 0, 0) == chrome_len &&
              hokka_ledger_doc_bytes(DOC_PAGE) == page_bytes &&
              hokka_ledger_doc_bytes(DOC_CHROME) == chrome_bytes,
              "unknown-doc/op and ignored-arg1 slice reads mutate no residues, counts, bytes or nodes");
    }

    printf("RESULT %s\n", g_fail ? "FAIL" : "PASS");
    return g_fail ? 1 : 0;
}
