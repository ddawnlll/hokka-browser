// ============================================================================
// judges/multidoc/sandbox_limits_route_doc_test.c — the per-document
//                                                 sandbox limits resolve
//                                                 in the named document
//                                                 (batch 35)
// ============================================================================
//
// WHY
//   #206 stage 1: batches 31-34 gave the last per-document stamped
//   host scalars a named-document read (`hokka_doc_mode_op`:
//   quirks / scripting / js_enabled / preferred_dark /
//   semantic_epoch / budget_bytes). The per-document sandbox
//   contract still has no read at all:
//   - `Engine.limits` (`SandboxLimits`, core/limits.goose) — the
//     per-document resource ceilings (max_nodes, max_attrs,
//     max_text_bytes, max_atoms, max_depth, max_tokens,
//     max_css_rules, max_css_decls, max_css_bytes,
//     max_stylesheets, max_import_depth, max_display_cmds,
//     max_display_text_bytes, max_layout_boxes, max_layout_lines,
//     max_layout_runs) stamped by `init_document` on every parse
//     (core/html_dom.goose) and enforced throughout the parser,
//     style and semantic walks: a trusted host driver composing
//     page+chrome under one selection cannot read back either
//     document's live ceilings without switching selection — and
//     even then only by inferring them from parse failures. The
//     per-document accounted bytes are clipped
//     (`hokka_ledger_doc_bytes`, stage 3) and the budget denominator
//     names its document (batch 34, op 5), but the ceilings those
//     bytes are charged against resolve in no document.
//   Each ceiling is one u32 and rides the batch-31 numeric
//   multiplex as new ops (no new export, no widening of the
//   batch-16-pinned hokka_doc_state_op, no signature change):
//     op 6  -> the named document's live `limits.max_nodes`
//     op 7  -> ... `limits.max_attrs`
//     op 8  -> ... `limits.max_text_bytes`
//     op 9  -> ... `limits.max_atoms`
//     op 10 -> ... `limits.max_depth`
//     op 11 -> ... `limits.max_tokens`
//     op 12 -> ... `limits.max_css_rules`
//     op 13 -> ... `limits.max_css_decls`
//     op 14 -> ... `limits.max_css_bytes`
//     op 15 -> ... `limits.max_stylesheets`
//     op 16 -> ... `limits.max_import_depth`
//     op 17 -> ... `limits.max_display_cmds`
//     op 18 -> ... `limits.max_display_text_bytes`
//     op 19 -> ... `limits.max_layout_boxes`
//     op 20 -> ... `limits.max_layout_lines`
//     op 21 -> ... `limits.max_layout_runs`
//   Ops 0-5 keep their exact batch-31..34 semantics (pinned by the
//   batch-31/32/33/34 judges and re-pinned here). An unknown
//   doc_id answers 0 and an unknown op answers 0; neither mutates
//   either engine (reading a ceiling writes nothing). No legacy
//   read export exists for these fields — only parse-failure
//   behaviour reveals them — so nothing changes semantics; the
//   read widens only the trusted C/Rust host surface.
//
// WHAT
//   Loads page and chrome documents side by side (legacy loads
//   under each selection — fixture setup), then requires, from
//   EITHER selection:
//   - each ceiling op names the requested document: it answers
//     that document's live figure, equal for page and chrome (the
//     `SandboxLimits { .. }` defaults `init_document` stamps on
//     every parse today — 262144 nodes, 524288 attrs, 33554432
//     text bytes, 65536 atoms, 512 depth, 1048576 tokens, 65536
//     css rules, 262144 css decls, 8388608 css bytes, 32
//     stylesheets, 4 import depth, 131072 display cmds, 8388608
//     display text bytes, 262144 layout boxes, 262144 layout
//     lines, 524288 layout runs);
//   - a routed reset closes a document but never touches the
//     ceilings: `dom_reset` does not clear `limits` and
//     `init_document` restamps the same defaults on the next
//     parse, so every figure stands at its default across a
//     routed reset/load in either document, a closed document
//     still reports its ceilings, and reading them never writes
//     either engine (all 16 ceilings and both node counts pinned
//     across repeated reads; the other document pinned across
//     each reset);
//   - unknown doc_id / unknown op answer 0 and mutate nothing
//     (all ceilings and node counts pinned across the refusal);
//   - legacy pins: batch-31..34 ops 0-5 (quirks / scripting /
//     js_enabled / preferred_dark / semantic_epoch /
//     budget_bytes) are untouched, and the legacy selection-bound
//     `hokka_doc_reset` keeps the selected document's ceilings at
//     their defaults.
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

// Batch-18 routed lifecycle ops used here: reset (numeric).
#define LIFE_RESET        0u

// Batch-16 routed node-count read (op 0).
#define DOC_NODE_COUNT    0u

// Doc-mode ops (batches 31-35): 0 quirks, 1 scripting, 2 js_enabled,
// 3 preferred_dark, 4 semantic_epoch, 5 budget_bytes (batch 34),
// 6-21 the sixteen SandboxLimits ceilings (batch 35).
#define MODE_QUIRKS          0u
#define MODE_SCRIPTING       1u
#define MODE_JS_ENABLED      2u
#define MODE_PREFERRED_DARK  3u
#define MODE_SEMANTIC_EPOCH  4u
#define MODE_BUDGET_BYTES    5u
#define MODE_MAX_NODES       6u
#define MODE_MAX_ATTRS       7u
#define MODE_MAX_TEXT_BYTES  8u
#define MODE_MAX_ATOMS       9u
#define MODE_MAX_DEPTH       10u
#define MODE_MAX_TOKENS      11u
#define MODE_MAX_CSS_RULES   12u
#define MODE_MAX_CSS_DECLS   13u
#define MODE_MAX_CSS_BYTES   14u
#define MODE_MAX_STYLESHEETS 15u
#define MODE_MAX_IMPORT_DEPTH 16u
#define MODE_MAX_DISPLAY_CMDS 17u
#define MODE_MAX_DISPLAY_TEXT_BYTES 18u
#define MODE_MAX_LAYOUT_BOXES 19u
#define MODE_MAX_LAYOUT_LINES 20u
#define MODE_MAX_LAYOUT_RUNS  21u
#define MODE_LIMIT_FIRST     MODE_MAX_NODES
#define MODE_LIMIT_LAST      MODE_MAX_LAYOUT_RUNS
#define MODE_LIMIT_COUNT     16

// The `SandboxLimits { .. }` defaults (core/limits.goose) that
// `init_document` stamps on every parse today, in op order.
static const uint32_t kLimitDefaults[MODE_LIMIT_COUNT] = {
    262144u,   // max_nodes        (op 6)
    524288u,   // max_attrs        (op 7)
    33554432u, // max_text_bytes   (op 8)
    65536u,    // max_atoms        (op 9)
    512u,      // max_depth        (op 10)
    1048576u,  // max_tokens       (op 11)
    65536u,    // max_css_rules    (op 12)
    262144u,   // max_css_decls    (op 13)
    8388608u,  // max_css_bytes    (op 14)
    32u,       // max_stylesheets  (op 15)
    4u,        // max_import_depth (op 16)
    131072u,   // max_display_cmds (op 17)
    8388608u,  // max_display_text_bytes (op 18)
    262144u,   // max_layout_boxes (op 19)
    262144u,   // max_layout_lines (op 20)
    524288u,   // max_layout_runs  (op 21)
};

// The 1 GiB Hokka contract figure stamped in Engine.budget_bytes
// (core/types.goose, [M:0.5.2§6.3]); batch-34 pin.
#define BUDGET_CONTRACT_BYTES 1073741824ULL

static int g_fail = 0;

// Records one failed check.
static void check(int ok, const char *what) {
    if (!ok) { printf("FAIL %s\n", what); g_fail = 1; }
}

// Wraps a C string as a core slice.
static sl_u8 slice_of(const char *text) {
    sl_u8 slice = { (uint8_t *)text, (int64_t)strlen(text) };
    return slice;
}

// Legacy load of `html` into the selected document (fixture setup only).
static uint32_t legacy_load(const char *html) {
    sl_u8 text = slice_of(html);
    hokka_doc_reset();
    return hokka_load_html(text, 800.0f);
}

// True when every one of the sixteen ceiling ops answers its
// `SandboxLimits { .. }` default for document `doc_id`.
static int limits_match_defaults(uint32_t doc_id) {
    for (int i = 0; i < MODE_LIMIT_COUNT; i++) {
        if (hokka_doc_mode_op(MODE_LIMIT_FIRST + (uint32_t)i, doc_id) !=
            kLimitDefaults[i]) {
            return 0;
        }
    }
    return 1;
}

// True when document `doc_id`'s sixteen ceilings equal the snapshot
// taken in `saved` (op order).
static int limits_match_saved(uint32_t doc_id, const uint64_t saved[MODE_LIMIT_COUNT]) {
    for (int i = 0; i < MODE_LIMIT_COUNT; i++) {
        if (hokka_doc_mode_op(MODE_LIMIT_FIRST + (uint32_t)i, doc_id) != saved[i]) {
            return 0;
        }
    }
    return 1;
}

// Snapshots document `doc_id`'s sixteen ceilings into `saved`
// (op order).
static void limits_snapshot(uint32_t doc_id, uint64_t saved[MODE_LIMIT_COUNT]) {
    for (int i = 0; i < MODE_LIMIT_COUNT; i++) {
        saved[i] = hokka_doc_mode_op(MODE_LIMIT_FIRST + (uint32_t)i, doc_id);
    }
}

// Disjoint fixtures (doctype so quirks answers NoQuirks for the
// legacy pins; a button each so the two documents differ in node
// count and accounted bytes).
static const char kPageHtml[] =
    "<!doctype html><html><head><title>page-limits</title></head>"
    "<body><p>page words</p><button id=pagebtn>PageBtn</button></body></html>";
static const char kChromeHtml[] =
    "<!doctype html><html><head><title>chrome-limits</title></head>"
    "<body><p>chrome words here and there</p><button id=chromebtn>ChromeBtn"
    "</button><ul><li>one</li><li>two</li></ul></body></html>";

int main(int argc, char **argv) {
    goose_init(argc, argv);
    const char *page_path = (argc > 1) ? argv[1] : "fixtures/welcome.html";
    (void)page_path;

    char label[256];

    // 1. Page and chrome side by side (legacy loads under each
    //    selection — fixture setup). Each ceiling op names its
    //    document's live figure from page selection: all sixteen
    //    stand at their `SandboxLimits { .. }` defaults for both
    //    documents.
    uint64_t page_limits0[MODE_LIMIT_COUNT];
    uint64_t chrome_limits0[MODE_LIMIT_COUNT];
    {
        (void)hokka_doc_select(DOC_PAGE);
        check(legacy_load(kPageHtml) > 0, "page loads (setup)");
        check(hokka_dom_get_by_id(slice_of("pagebtn")) != 0,
              "page button resolves (setup)");
        (void)hokka_doc_select(DOC_CHROME);
        check(legacy_load(kChromeHtml) > 0, "chrome loads (setup)");
        check(hokka_dom_get_by_id(slice_of("chromebtn")) != 0,
              "chrome button resolves (setup)");
        (void)hokka_doc_select(DOC_PAGE);

        limits_snapshot(DOC_PAGE, page_limits0);
        limits_snapshot(DOC_CHROME, chrome_limits0);
        for (int i = 0; i < MODE_LIMIT_COUNT; i++) {
            snprintf(label, sizeof(label),
                     "doc_mode_op(limit op %u, page) is the live page ceiling "
                     "from page selection (got %llu, want %llu)",
                     MODE_LIMIT_FIRST + (uint32_t)i,
                     (unsigned long long)page_limits0[i],
                     (unsigned long long)kLimitDefaults[i]);
            check(page_limits0[i] == kLimitDefaults[i], label);
            snprintf(label, sizeof(label),
                     "doc_mode_op(limit op %u, chrome) is the live chrome ceiling "
                     "from page selection (got %llu, want %llu)",
                     MODE_LIMIT_FIRST + (uint32_t)i,
                     (unsigned long long)chrome_limits0[i],
                     (unsigned long long)kLimitDefaults[i]);
            check(chrome_limits0[i] == kLimitDefaults[i], label);
        }
    }

    // 2. Mirror image from chrome selection: every ceiling op
    //    still names each document's own figure; repeated reads
    //    never write either engine (all sixteen ceilings and both
    //    node counts pinned across the reads).
    {
        (void)hokka_doc_select(DOC_CHROME);
        uint64_t page_nodes0 = hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0);
        uint64_t chrome_nodes0 = hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0);
        check(limits_match_saved(DOC_PAGE, page_limits0) &&
              limits_match_saved(DOC_CHROME, chrome_limits0),
              "limit ops name each document from chrome selection (pinned)");
        check(limits_match_saved(DOC_PAGE, page_limits0) &&
              limits_match_saved(DOC_CHROME, chrome_limits0) &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) == page_nodes0 &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) == chrome_nodes0,
              "repeated limit reads never bump a ceiling or a node count");
        (void)hokka_doc_select(DOC_PAGE);
    }

    // 3. A routed RESET (pinned return 1) of the page from page
    //    selection: the ceilings are host contract config restamped
    //    by init_document on every parse, not parse state, so
    //    `dom_reset` never touches them — every page ceiling stands
    //    at its default while the accounted bytes clip to 0 and
    //    chrome stands pinned throughout.
    {
        uint64_t chrome_bytes0 = hokka_ledger_doc_bytes(DOC_CHROME);
        uint64_t chrome_nodes0 = hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0);
        uint64_t w = hokka_doc_lifecycle_op(LIFE_RESET, DOC_PAGE, 0, 0, 0);
        check(w == 1, "routed RESET return stays 1 (pinned)");
        check(limits_match_defaults(DOC_PAGE),
              "page ceilings stand at their defaults across a routed reset");
        check(hokka_ledger_doc_bytes(DOC_PAGE) == 0,
              "accounted page bytes clip to 0 after the routed reset (pinned)");
        check(limits_match_saved(DOC_CHROME, chrome_limits0) &&
              hokka_ledger_doc_bytes(DOC_CHROME) == chrome_bytes0 &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) == chrome_nodes0,
              "page reset leaves chrome ceilings, bytes and nodes pinned");
    }

    // 4. Mirror image from chrome selection: a routed reset of
    //    chrome leaves chrome's ceilings standing and the (closed)
    //    page's ceilings standing too — the ceilings are not parse
    //    state, so closing a document does not zero them.
    {
        (void)hokka_doc_select(DOC_CHROME);
        uint64_t w = hokka_doc_lifecycle_op(LIFE_RESET, DOC_CHROME, 0, 0, 0);
        check(w == 1, "routed chrome RESET return stays 1 (pinned)");
        check(limits_match_defaults(DOC_CHROME) && limits_match_defaults(DOC_PAGE),
              "ceilings stand across the routed chrome reset from chrome selection");
        check(hokka_ledger_doc_bytes(DOC_CHROME) == 0,
              "accounted chrome bytes clip to 0 after the routed reset (pinned)");
        (void)hokka_doc_select(DOC_PAGE);
    }

    // 5. Unknown doc_id / unknown op answer 0 and mutate nothing
    //    (ceilings snapshotted immediately before, node counts and
    //    accounted bytes pinned across the refusal).
    {
        uint64_t page_nodes = hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0);
        uint64_t chrome_nodes = hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0);
        uint64_t page_bytes = hokka_ledger_doc_bytes(DOC_PAGE);
        uint64_t chrome_bytes = hokka_ledger_doc_bytes(DOC_CHROME);
        int all_zero = 1;
        for (int i = 0; i < MODE_LIMIT_COUNT; i++) {
            if (hokka_doc_mode_op(MODE_LIMIT_FIRST + (uint32_t)i, DOC_UNKNOWN) != 0) {
                all_zero = 0;
            }
        }
        check(all_zero,
              "doc_mode_op(limit ops) with unknown doc_id answers 0");
        check(hokka_doc_mode_op(99, DOC_PAGE) == 0 &&
              hokka_doc_mode_op(99, DOC_CHROME) == 0,
              "doc_mode_op with unknown op answers 0");
        check(limits_match_saved(DOC_PAGE, page_limits0) &&
              limits_match_saved(DOC_CHROME, chrome_limits0) &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) == page_nodes &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) == chrome_nodes &&
              hokka_ledger_doc_bytes(DOC_PAGE) == page_bytes &&
              hokka_ledger_doc_bytes(DOC_CHROME) == chrome_bytes,
              "unknown-doc/op doc_mode_op mutates no ceiling, nodes or bytes");
    }

    // 6. Legacy pins: batch-31..34 ops 0-5 stand untouched on both
    //    documents (doctype NoQuirks, scripting Disabled, js never
    //    armed, dark never stamped, epochs advanced by the legs
    //    above but still per-document counters, both budgets at
    //    the contract figure), and the legacy selection-bound
    //    reset keeps the selected document's ceilings at their
    //    defaults.
    {
        check(hokka_doc_mode_op(MODE_QUIRKS, DOC_PAGE) == 0 &&
              hokka_doc_mode_op(MODE_SCRIPTING, DOC_PAGE) == 0 &&
              hokka_doc_mode_op(MODE_JS_ENABLED, DOC_PAGE) == 0 &&
              hokka_doc_mode_op(MODE_PREFERRED_DARK, DOC_PAGE) == 0 &&
              hokka_doc_mode_op(MODE_BUDGET_BYTES, DOC_PAGE) == BUDGET_CONTRACT_BYTES &&
              hokka_doc_mode_op(MODE_QUIRKS, DOC_CHROME) == 0 &&
              hokka_doc_mode_op(MODE_SCRIPTING, DOC_CHROME) == 0 &&
              hokka_doc_mode_op(MODE_JS_ENABLED, DOC_CHROME) == 0 &&
              hokka_doc_mode_op(MODE_PREFERRED_DARK, DOC_CHROME) == 0 &&
              hokka_doc_mode_op(MODE_BUDGET_BYTES, DOC_CHROME) == BUDGET_CONTRACT_BYTES,
              "batch-31..34 mode ops stand untouched (pinned)");
        check(hokka_doc_mode_op(MODE_SEMANTIC_EPOCH, DOC_PAGE) != 0 &&
              hokka_doc_mode_op(MODE_SEMANTIC_EPOCH, DOC_CHROME) != 0,
              "batch-33 semantic-epoch op still answers (pinned)");
        (void)hokka_doc_select(DOC_PAGE);
        hokka_doc_reset();
        check(limits_match_defaults(DOC_PAGE) && limits_match_defaults(DOC_CHROME),
              "legacy reset keeps both ceilings at their defaults (pinned)");
    }

    if (g_fail) {
        printf("RESULT FAIL\n");
        return 1;
    }
    printf("RESULT PASS\n");
    return 0;
}
