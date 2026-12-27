// ============================================================================
// judges/multidoc/budget_bytes_route_doc_test.c — the per-document
//                                                 ledger budget
//                                                 resolves in the named
//                                                 document (batch 34)
// ============================================================================
//
// WHY
//   #206 stage 1: batches 31-33 gave the last per-document stamped
//   host scalars a named-document read (`hokka_doc_mode_op`:
//   quirks / scripting / js_enabled / preferred_dark /
//   semantic_epoch). One per-document u64 still has no direct read
//   at all:
//   - `Engine.budget_bytes` (core/types.goose) — the 1 GiB Hokka
//     memory contract [M:0.5.2§6.3] stamped into every ledger JSON
//     snapshot (core/lifecycle.goose `ledger_to_json`): a trusted
//     host driver composing page+chrome under one selection cannot
//     read back either document's budget without switching
//     selection and parsing the ledger JSON (the host's own
//     `budget_bytes` settings parsing, host/devtools_core.c, does
//     exactly that, per selection). The total-accounted figure it
//     divides the budget against is clipped per document
//     (`hokka_ledger_doc_bytes`, stage 3), but the budget itself —
//     the denominator of the per-document ledger report — resolves
//     only in the selected document.
//   The budget is one u64 and rides the batch-31 numeric multiplex
//   as one new op (no new export, no widening of the
//   batch-16-pinned hokka_doc_state_op, no signature change):
//     op 5 -> the named document's live `budget_bytes` as u64.
//   Ops 0-4 keep their exact batch-31/32/33 semantics (pinned by
//   the batch-31/32/33 judges and re-pinned here). An unknown
//   doc_id answers 0 and an unknown op answers 0; neither mutates
//   either engine (reading the budget writes nothing). No legacy
//   read export exists for this scalar — only the selected
//   document's ledger JSON carries it — so nothing changes
//   semantics; the read widens only the trusted C/Rust host
//   surface.
//
// WHAT
//   Loads page and chrome documents side by side (legacy loads
//   under each selection — fixture setup), then requires, from
//   EITHER selection:
//   - op 5 names the requested document: it answers each
//     document's live budget, equal to the `budget_bytes` parsed
//     from that document's own routed ledger JSON (batch-16 text
//     op 10, independent cross-check — a selected-document read
//     would have to switch selection and reparse);
//   - a routed load/reset of one document changes only that
//     document's accounted bytes (`hokka_ledger_doc_bytes`, the
//     stage-3 per-document clip, pinned): the budget is host
//     contract config like `js_enabled`, so it stands at the
//     1 GiB contract figure across a routed reset/load in either
//     document, and reading it never writes either engine
//     (both budgets and node counts pinned across repeated reads);
//   - unknown doc_id / unknown op answer 0 and mutate nothing
//     (both budgets and node counts pinned across the refusal);
//   - legacy pins: batch-31/32/33 ops 0-4 (quirks / scripting /
//     js_enabled / preferred_dark / semantic_epoch) are
//     untouched, and the legacy selection-bound
//     `hokka_doc_reset` keeps the selected document's budget at
//     the contract figure.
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

// Batch-18 routed lifecycle ops used here: reset (numeric), plus the
// batch-16 routed text read of the ledger JSON.
#define LIFE_RESET        0u
#define DOC_LEDGER_JSON   10u

// Batch-16 routed node-count read (op 0).
#define DOC_NODE_COUNT    0u

// Doc-mode ops (batches 31-34): 0 quirks, 1 scripting, 2 js_enabled,
// 3 preferred_dark, 4 semantic_epoch, 5 budget_bytes (batch 34).
#define MODE_QUIRKS          0u
#define MODE_SCRIPTING       1u
#define MODE_JS_ENABLED      2u
#define MODE_PREFERRED_DARK  3u
#define MODE_SEMANTIC_EPOCH  4u
#define MODE_BUDGET_BYTES    5u

// The 1 GiB Hokka contract figure stamped in Engine.budget_bytes
// (core/types.goose, [M:0.5.2§6.3]).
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

// Parses the `budget_bytes` field out of a ledger JSON snapshot text
// (0 when unparseable).
static uint64_t parse_budget_bytes(const char *text) {
    const char *field = strstr(text, "\"budget_bytes\": ");
    return field ? strtoull(field + strlen("\"budget_bytes\": "), NULL, 10) : 0;
}

// Returns document `doc_id`'s `budget_bytes` parsed from its routed
// ledger JSON (batch-16 text op 10) — the independent cross-check
// for the op-5 read. The snapshot is copied before the next core
// call can overwrite the named document's out_buf.
static uint64_t routed_budget_bytes(uint32_t doc_id) {
    int64_t len = 0;
    const uint8_t *json = hokka_doc_state_op_text(DOC_LEDGER_JSON, doc_id, 0,
                                                  slice_of(""), &len);
    if (!json || len <= 0) return 0;
    char *text = (char *)malloc((size_t)len + 1);
    if (!text) return 0;
    memcpy(text, json, (size_t)len);
    text[len] = '\0';
    uint64_t budget = parse_budget_bytes(text);
    free(text);
    return budget;
}

// Disjoint fixtures (doctype so quirks answers NoQuirks for the
// legacy pins; a button each so the two documents differ in node
// count and accounted bytes).
static const char kPageHtml[] =
    "<!doctype html><html><head><title>page-budget</title></head>"
    "<body><p>page words</p><button id=pagebtn>PageBtn</button></body></html>";
static const char kChromeHtml[] =
    "<!doctype html><html><head><title>chrome-budget</title></head>"
    "<body><p>chrome words here and there</p><button id=chromebtn>ChromeBtn"
    "</button><ul><li>one</li><li>two</li></ul></body></html>";

int main(int argc, char **argv) {
    goose_init(argc, argv);
    const char *page_path = (argc > 1) ? argv[1] : "fixtures/welcome.html";
    (void)page_path;

    char label[256];

    // 1. Page and chrome side by side (legacy loads under each
    //    selection — fixture setup). Op 5 names each document's
    //    live budget from page selection, cross-checked against
    //    the `budget_bytes` in each document's own routed ledger
    //    JSON; both stand at the 1 GiB contract figure.
    uint64_t page_budget0 = 0;
    uint64_t chrome_budget0 = 0;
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

        page_budget0 = hokka_doc_mode_op(MODE_BUDGET_BYTES, DOC_PAGE);
        chrome_budget0 = hokka_doc_mode_op(MODE_BUDGET_BYTES, DOC_CHROME);
        snprintf(label, sizeof(label),
                 "doc_mode_op(budget_bytes, page) is the live page budget "
                 "from page selection (got %llu, want %llu)",
                 (unsigned long long)page_budget0,
                 (unsigned long long)routed_budget_bytes(DOC_PAGE));
        check(page_budget0 != 0 && page_budget0 == routed_budget_bytes(DOC_PAGE), label);
        snprintf(label, sizeof(label),
                 "doc_mode_op(budget_bytes, chrome) is the live chrome budget "
                 "from page selection (got %llu, want %llu)",
                 (unsigned long long)chrome_budget0,
                 (unsigned long long)routed_budget_bytes(DOC_CHROME));
        check(chrome_budget0 != 0 && chrome_budget0 == routed_budget_bytes(DOC_CHROME), label);
        check(page_budget0 == BUDGET_CONTRACT_BYTES &&
              chrome_budget0 == BUDGET_CONTRACT_BYTES,
              "both budgets stand at the 1 GiB contract figure");
    }

    // 2. Mirror image from chrome selection: op 5 still names each
    //    document's own budget; repeated reads never write either
    //    engine (budgets and node counts pinned across the reads).
    {
        (void)hokka_doc_select(DOC_CHROME);
        uint64_t page_nodes0 = hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0);
        uint64_t chrome_nodes0 = hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0);
        check(hokka_doc_mode_op(MODE_BUDGET_BYTES, DOC_PAGE) == page_budget0 &&
              hokka_doc_mode_op(MODE_BUDGET_BYTES, DOC_CHROME) == chrome_budget0,
              "doc_mode_op(budget_bytes) names each document from chrome selection (pinned)");
        check(hokka_doc_mode_op(MODE_BUDGET_BYTES, DOC_PAGE) == page_budget0 &&
              hokka_doc_mode_op(MODE_BUDGET_BYTES, DOC_CHROME) == chrome_budget0 &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) == page_nodes0 &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) == chrome_nodes0,
              "repeated budget reads never bump a budget or a node count");
        (void)hokka_doc_select(DOC_PAGE);
    }

    // 3. A routed RESET (pinned return 1) of the page from page
    //    selection: the budget is host contract config (like
    //    js_enabled, batch 31), so dom_reset never touches it —
    //    the page budget stands at the contract figure while the
    //    accounted bytes clip to 0 and chrome stands pinned
    //    throughout.
    {
        uint64_t chrome_bytes0 = hokka_ledger_doc_bytes(DOC_CHROME);
        uint64_t chrome_nodes0 = hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0);
        uint64_t w = hokka_doc_lifecycle_op(LIFE_RESET, DOC_PAGE, 0, 0, 0);
        check(w == 1, "routed RESET return stays 1 (pinned)");
        check(hokka_doc_mode_op(MODE_BUDGET_BYTES, DOC_PAGE) == BUDGET_CONTRACT_BYTES,
              "page budget stands at the contract figure across a routed reset");
        check(hokka_ledger_doc_bytes(DOC_PAGE) == 0,
              "accounted page bytes clip to 0 after the routed reset (pinned)");
        check(hokka_doc_mode_op(MODE_BUDGET_BYTES, DOC_CHROME) == chrome_budget0 &&
              hokka_ledger_doc_bytes(DOC_CHROME) == chrome_bytes0 &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) == chrome_nodes0,
              "page reset leaves chrome budget, bytes and nodes pinned");
    }

    // 4. Mirror image from chrome selection: a routed reset of
    //    chrome leaves chrome's budget standing and the (closed)
    //    page's budget standing too — the budget is not parse
    //    state, so closing a document does not zero it.
    {
        (void)hokka_doc_select(DOC_CHROME);
        uint64_t w = hokka_doc_lifecycle_op(LIFE_RESET, DOC_CHROME, 0, 0, 0);
        check(w == 1, "routed chrome RESET return stays 1 (pinned)");
        check(hokka_doc_mode_op(MODE_BUDGET_BYTES, DOC_CHROME) == BUDGET_CONTRACT_BYTES &&
              hokka_doc_mode_op(MODE_BUDGET_BYTES, DOC_PAGE) == BUDGET_CONTRACT_BYTES,
              "budgets stand across the routed chrome reset from chrome selection");
        check(hokka_ledger_doc_bytes(DOC_CHROME) == 0,
              "accounted chrome bytes clip to 0 after the routed reset (pinned)");
        (void)hokka_doc_select(DOC_PAGE);
    }

    // 5. Unknown doc_id / unknown op answer 0 and mutate nothing
    //    (budgets snapshotted immediately before, node counts and
    //    accounted bytes pinned across the refusal).
    {
        uint64_t page_nodes = hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0);
        uint64_t chrome_nodes = hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0);
        uint64_t page_bytes = hokka_ledger_doc_bytes(DOC_PAGE);
        uint64_t chrome_bytes = hokka_ledger_doc_bytes(DOC_CHROME);
        check(hokka_doc_mode_op(MODE_BUDGET_BYTES, DOC_UNKNOWN) == 0,
              "doc_mode_op(budget_bytes) with unknown doc_id answers 0");
        check(hokka_doc_mode_op(99, DOC_PAGE) == 0 &&
              hokka_doc_mode_op(99, DOC_CHROME) == 0,
              "doc_mode_op with unknown op answers 0");
        check(hokka_doc_mode_op(MODE_BUDGET_BYTES, DOC_PAGE) == BUDGET_CONTRACT_BYTES &&
              hokka_doc_mode_op(MODE_BUDGET_BYTES, DOC_CHROME) == BUDGET_CONTRACT_BYTES &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) == page_nodes &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) == chrome_nodes &&
              hokka_ledger_doc_bytes(DOC_PAGE) == page_bytes &&
              hokka_ledger_doc_bytes(DOC_CHROME) == chrome_bytes,
              "unknown-doc/op doc_mode_op mutates no budget, nodes or bytes");
    }

    // 6. Legacy pins: batch-31/32/33 ops 0-4 stand untouched on
    //    both documents (doctype NoQuirks, scripting Disabled, js
    //    never armed, dark never stamped, epochs advanced by the
    //    legs above but still per-document counters), and the
    //    legacy selection-bound reset keeps the selected
    //    document's budget at the contract figure.
    {
        check(hokka_doc_mode_op(MODE_QUIRKS, DOC_PAGE) == 0 &&
              hokka_doc_mode_op(MODE_SCRIPTING, DOC_PAGE) == 0 &&
              hokka_doc_mode_op(MODE_JS_ENABLED, DOC_PAGE) == 0 &&
              hokka_doc_mode_op(MODE_PREFERRED_DARK, DOC_PAGE) == 0 &&
              hokka_doc_mode_op(MODE_QUIRKS, DOC_CHROME) == 0 &&
              hokka_doc_mode_op(MODE_SCRIPTING, DOC_CHROME) == 0 &&
              hokka_doc_mode_op(MODE_JS_ENABLED, DOC_CHROME) == 0 &&
              hokka_doc_mode_op(MODE_PREFERRED_DARK, DOC_CHROME) == 0,
              "batch-31/32 mode ops stand untouched (pinned)");
        check(hokka_doc_mode_op(MODE_SEMANTIC_EPOCH, DOC_PAGE) != 0 &&
              hokka_doc_mode_op(MODE_SEMANTIC_EPOCH, DOC_CHROME) != 0,
              "batch-33 semantic-epoch op still answers (pinned)");
        (void)hokka_doc_select(DOC_PAGE);
        hokka_doc_reset();
        check(hokka_doc_mode_op(MODE_BUDGET_BYTES, DOC_PAGE) == BUDGET_CONTRACT_BYTES &&
              hokka_doc_mode_op(MODE_BUDGET_BYTES, DOC_CHROME) == BUDGET_CONTRACT_BYTES,
              "legacy reset keeps both budgets at the contract figure (pinned)");
    }

    if (g_fail) {
        printf("RESULT FAIL\n");
        return 1;
    }
    printf("RESULT PASS\n");
    return 0;
}
