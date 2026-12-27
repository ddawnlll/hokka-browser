// ============================================================================
// judges/multidoc/semantic_epoch_route_doc_test.c — the live
//                                                   semantic epoch
//                                                   resolves in the named
//                                                   document (batch 33)
// ============================================================================
//
// WHY
//   #206 stage 1: batches 31-32 gave the last per-document stamped
//   host scalars a named-document read (`hokka_doc_mode_op`:
//   quirks / scripting / js_enabled / preferred_dark). One
//   per-document u64 still has no direct read at all:
//   - `Engine.semantic_epoch` (core/types.goose) — the Semantic IR
//     snapshot counter stamped into every `ref_epoch` field
//     (core/semantic.goose) and consumed by
//     `hokka_semantic_resolve_ref` (batch-12 routed): a ref resolves
//     only when the caller's epoch equals the OWNING document's
//     live epoch. A trusted host driver composing page+chrome under
//     one selection cannot read back either document's epoch
//     without switching selection and parsing the semantic JSON
//     snapshot (the batch-12 judge's `semantic_epoch_now` helper
//     does exactly that, per selection) — and a routed reset of the
//     other document advances its epoch underneath arecord the
//     first selection no longer names.
//   The epoch is one u64 and rides the batch-31 numeric multiplex
//   as one new op (no new export, no widening of the
//   batch-16-pinned hokka_doc_state_op, no signature change):
//     op 4 -> the named document's live `semantic_epoch` as u64.
//   Ops 0-3 keep their exact batch-31/32 semantics (pinned by the
//   batch-31/32 judges and re-pinned here). An unknown doc_id
//   answers 0 and an unknown op answers 0; neither mutates either
//   engine (reading the epoch never bumps it — only dom_reset
//   does, +1 per reset in that document only). No legacy read
//   export exists for this scalar, so nothing changes semantics;
//   the read widens only the trusted C/Rust host surface.
//   Script boundary unchanged: no `__hk_*` prim exposes
//   `hokka_doc_mode_op` (grep-verified in host/js_prims.c, 0 hits,
//   #19).
//
// WHAT
//   Loads page and chrome documents side by side (legacy loads under
//   each selection — fixture setup), then requires, from EITHER
//   selection:
//   - op 4 names the requested document: it answers each document's
//     live epoch, equal to the `ref_epoch` parsed from that
//     document's own semantic JSON snapshot (independent
//     cross-check, selected-document read as in batch 12);
//   - a routed RESET (batch-18 lifecycle op 0, pinned return 1)
//     advances ONLY the named document's epoch, by exactly 1 (the
//     dom_reset stamp), from either selection; the other document's
//     epoch and node count are pinned throughout;
//   - a routed LOAD_HTML (batch-18 text op 0) into the named
//     document advances only that document's epoch by exactly 1
//     (the parse's internal reset) and its refs resolve with the
//     NEW epoch from the other selection while the stale epoch is
//     refused (batch-12 resolver, pinned);
//   - unknown doc_id / unknown op answer 0 and mutate nothing
//     (both epochs and node counts pinned across the refusal, and
//     repeated op-4 reads never bump an epoch);
//   - legacy pins: batch-31/32 ops 0-3 (quirks / scripting /
//     js_enabled / preferred_dark) are untouched, and the legacy
//     selection-bound `hokka_doc_reset` still advances only the
//     selected document's epoch.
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

// Batch-18 routed lifecycle ops used here: reset (numeric) and
// load-html (text).
#define LIFE_RESET        0u
#define LIFE_TEXT_LOAD    0u

// Batch-16 routed node-count read (op 0).
#define DOC_NODE_COUNT    0u

// Doc-mode ops (batches 31/32/33): 0 quirks, 1 scripting,
// 2 js_enabled, 3 preferred_dark, 4 semantic_epoch (batch 33).
#define MODE_QUIRKS          0u
#define MODE_SCRIPTING       1u
#define MODE_JS_ENABLED      2u
#define MODE_PREFERRED_DARK  3u
#define MODE_SEMANTIC_EPOCH  4u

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

// Parses the `ref_epoch` field out of a semantic JSON snapshot text
// (0 when unparseable).
static uint64_t parse_ref_epoch(const char *text) {
    const char *field = strstr(text, "\"ref_epoch\": ");
    return field ? strtoull(field + strlen("\"ref_epoch\": "), NULL, 10) : 0;
}

// Returns the SELECTED document's Semantic IR `ref_epoch`, parsing
// the JSON snapshot a bridge actually consumes (0 when
// unparseable). The snapshot is copied before the next core call
// can overwrite it.
static uint64_t selected_semantic_epoch(void) {
    int64_t len = 0;
    const uint8_t *json = hokka_semantic_json(&len);
    if (!json || len <= 0) return 0;
    char *text = (char *)malloc((size_t)len + 1);
    if (!text) return 0;
    memcpy(text, json, (size_t)len);
    text[len] = '\0';
    uint64_t epoch = parse_ref_epoch(text);
    free(text);
    return epoch;
}

// Returns document `doc_id`'s `ref_epoch` parsed from its routed
// semantic JSON (batch-16 text op 8) — the independent cross-check
// for the op-4 read. The snapshot is copied before the next core
// call can overwrite the named document's out_buf.
static uint64_t routed_semantic_epoch(uint32_t doc_id) {
    int64_t len = 0;
    const uint8_t *json = hokka_doc_state_op_text(8, doc_id, 0, slice_of(""), &len);
    if (!json || len <= 0) return 0;
    char *text = (char *)malloc((size_t)len + 1);
    if (!text) return 0;
    memcpy(text, json, (size_t)len);
    text[len] = '\0';
    uint64_t epoch = parse_ref_epoch(text);
    free(text);
    return epoch;
}

// Disjoint fixtures (doctype so quirks answers NoQuirks for the
// legacy pins; a button each so semantic refs can resolve).
static const char kPageHtml[] =
    "<!doctype html><html><head><title>page-epoch</title></head>"
    "<body><p>page words</p><button id=pagebtn>PageBtn</button></body></html>";
static const char kChromeHtml[] =
    "<!doctype html><html><head><title>chrome-epoch</title></head>"
    "<body><p>chrome words</p><button id=chromebtn>ChromeBtn</button></body></html>";

int main(int argc, char **argv) {
    goose_init(argc, argv);
    const char *page_path = (argc > 1) ? argv[1] : "fixtures/welcome.html";
    (void)page_path;

    char label[256];
    int64_t slice_len = 0;

    // 1. Page and chrome side by side (legacy loads under each
    //    selection — fixture setup). Op 4 names each document's
    //    live epoch from page selection, cross-checked against the
    //    `ref_epoch` in each document's own semantic JSON; each
    //    document's ref resolves with its routed epoch (batch-12
    //    resolver, pinned).
    uint64_t page_button = 0;
    uint64_t chrome_button = 0;
    uint64_t page_epoch0 = 0;
    uint64_t chrome_epoch0 = 0;
    {
        (void)hokka_doc_select(DOC_PAGE);
        check(legacy_load(kPageHtml) > 0, "page loads (setup)");
        page_button = hokka_dom_get_by_id(slice_of("pagebtn"));
        check(page_button != 0, "page button resolves (setup)");
        (void)hokka_doc_select(DOC_CHROME);
        check(legacy_load(kChromeHtml) > 0, "chrome loads (setup)");
        chrome_button = hokka_dom_get_by_id(slice_of("chromebtn"));
        check(chrome_button != 0, "chrome button resolves (setup)");
        (void)hokka_doc_select(DOC_PAGE);

        page_epoch0 = hokka_doc_mode_op(MODE_SEMANTIC_EPOCH, DOC_PAGE);
        chrome_epoch0 = hokka_doc_mode_op(MODE_SEMANTIC_EPOCH, DOC_CHROME);
        snprintf(label, sizeof(label),
                 "doc_mode_op(semantic_epoch, page) is the live page epoch "
                 "from page selection (got %llu, want %llu)",
                 (unsigned long long)page_epoch0,
                 (unsigned long long)routed_semantic_epoch(DOC_PAGE));
        check(page_epoch0 != 0 && page_epoch0 == routed_semantic_epoch(DOC_PAGE), label);
        snprintf(label, sizeof(label),
                 "doc_mode_op(semantic_epoch, chrome) is the live chrome epoch "
                 "from page selection (got %llu, want %llu)",
                 (unsigned long long)chrome_epoch0,
                 (unsigned long long)routed_semantic_epoch(DOC_CHROME));
        check(chrome_epoch0 != 0 && chrome_epoch0 == routed_semantic_epoch(DOC_CHROME), label);
        check(hokka_semantic_resolve_ref(page_epoch0, page_button) == page_button,
              "page ref resolves with the routed page epoch (pinned)");
        check(hokka_semantic_resolve_ref(chrome_epoch0, chrome_button) == chrome_button,
              "chrome ref resolves with the routed chrome epoch from page selection (pinned)");
    }

    // 2. A routed RESET (pinned return 1) advances ONLY the named
    //    document's epoch, by exactly 1 (the dom_reset stamp), from
    //    page selection; chrome's epoch and nodes are pinned.
    {
        uint64_t chrome_nodes0 = hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0);
        uint64_t chrome_epoch_before = hokka_doc_mode_op(MODE_SEMANTIC_EPOCH, DOC_CHROME);
        uint64_t w = hokka_doc_lifecycle_op(LIFE_RESET, DOC_PAGE, 0, 0, 0);
        check(w == 1, "routed RESET return stays 1 (pinned)");
        uint64_t page_epoch_now = hokka_doc_mode_op(MODE_SEMANTIC_EPOCH, DOC_PAGE);
        snprintf(label, sizeof(label),
                 "routed reset advances page epoch by exactly 1 (got %llu, want %llu)",
                 (unsigned long long)page_epoch_now, (unsigned long long)(page_epoch0 + 1));
        check(page_epoch_now == page_epoch0 + 1, label);
        check(hokka_doc_mode_op(MODE_SEMANTIC_EPOCH, DOC_CHROME) == chrome_epoch_before &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) == chrome_nodes0,
              "page reset leaves chrome epoch and nodes pinned");
        page_epoch0 = page_epoch_now;
    }

    // 3. Mirror image from chrome selection: a routed reset of
    //    chrome advances only chrome's epoch, by exactly 1.
    {
        (void)hokka_doc_select(DOC_CHROME);
        uint64_t page_nodes0 = hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0);
        uint64_t w = hokka_doc_lifecycle_op(LIFE_RESET, DOC_CHROME, 0, 0, 0);
        check(w == 1, "routed chrome RESET return stays 1 (pinned)");
        uint64_t chrome_epoch_now = hokka_doc_mode_op(MODE_SEMANTIC_EPOCH, DOC_CHROME);
        snprintf(label, sizeof(label),
                 "routed reset advances chrome epoch by exactly 1 from chrome selection "
                 "(got %llu, want %llu)",
                 (unsigned long long)chrome_epoch_now, (unsigned long long)(chrome_epoch0 + 1));
        check(chrome_epoch_now == chrome_epoch0 + 1, label);
        check(hokka_doc_mode_op(MODE_SEMANTIC_EPOCH, DOC_PAGE) == page_epoch0 &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) == page_nodes0,
              "chrome reset leaves page epoch and nodes pinned");
        chrome_epoch0 = chrome_epoch_now;
        (void)hokka_doc_select(DOC_PAGE);
    }

    // 4. A routed LOAD_HTML (batch-18 text op 0) into the page
    //    while CHROME is selected advances only the page epoch, by
    //    exactly 1 (the parse's internal reset); the rebuilt page's
    //    ref resolves with the NEW routed epoch from chrome
    //    selection and the stale epoch is refused (batch-12 pins).
    {
        (void)hokka_doc_select(DOC_CHROME);
        (void)hokka_doc_lifecycle_op_text(LIFE_TEXT_LOAD, DOC_PAGE, 800000, 0,
                                          slice_of(kPageHtml), &slice_len);
        uint64_t page_epoch_now = hokka_doc_mode_op(MODE_SEMANTIC_EPOCH, DOC_PAGE);
        snprintf(label, sizeof(label),
                 "routed load advances page epoch by exactly 1 (got %llu, want %llu)",
                 (unsigned long long)page_epoch_now, (unsigned long long)(page_epoch0 + 1));
        check(page_epoch_now == page_epoch0 + 1, label);
        check(hokka_doc_mode_op(MODE_SEMANTIC_EPOCH, DOC_CHROME) == chrome_epoch0,
              "page load leaves chrome epoch pinned");
        page_epoch0 = page_epoch_now;

        (void)hokka_doc_select(DOC_PAGE);
        page_button = hokka_dom_get_by_id(slice_of("pagebtn"));
        check(page_button != 0, "rebuilt page button resolves (setup)");
        check(selected_semantic_epoch() == page_epoch0 &&
              page_epoch0 == routed_semantic_epoch(DOC_PAGE),
              "page epoch agrees across selected JSON, routed JSON and op 4");
        (void)hokka_doc_select(DOC_CHROME);
        check(hokka_semantic_resolve_ref(page_epoch0, page_button) == page_button,
              "rebuilt page ref resolves with the new routed epoch from chrome selection");
        check(hokka_semantic_resolve_ref(page_epoch0 - 1, page_button) == 0,
              "stale page epoch refused after the routed load (pinned)");
        (void)hokka_doc_select(DOC_PAGE);
    }

    // 5. Mirror routed load: chrome while PAGE is selected. Both
    //    epochs now stand at the same figure by coincidence of the
    //    leg sequence — the read still names each document's own
    //    live counter, cross-checked against each routed JSON.
    {
        (void)hokka_doc_lifecycle_op_text(LIFE_TEXT_LOAD, DOC_CHROME, 800000, 0,
                                          slice_of(kChromeHtml), &slice_len);
        uint64_t chrome_epoch_now = hokka_doc_mode_op(MODE_SEMANTIC_EPOCH, DOC_CHROME);
        snprintf(label, sizeof(label),
                 "routed load advances chrome epoch by exactly 1 (got %llu, want %llu)",
                 (unsigned long long)chrome_epoch_now, (unsigned long long)(chrome_epoch0 + 1));
        check(chrome_epoch_now == chrome_epoch0 + 1, label);
        check(hokka_doc_mode_op(MODE_SEMANTIC_EPOCH, DOC_PAGE) == page_epoch0,
              "chrome load leaves page epoch pinned");
        chrome_epoch0 = chrome_epoch_now;

        (void)hokka_doc_select(DOC_CHROME);
        chrome_button = hokka_dom_get_by_id(slice_of("chromebtn"));
        check(chrome_button != 0, "rebuilt chrome button resolves (setup)");
        check(selected_semantic_epoch() == chrome_epoch0 &&
              chrome_epoch0 == routed_semantic_epoch(DOC_CHROME),
              "chrome epoch agrees across selected JSON, routed JSON and op 4");
        (void)hokka_doc_select(DOC_PAGE);
        check(hokka_semantic_resolve_ref(chrome_epoch0, chrome_button) == chrome_button,
              "rebuilt chrome ref resolves with the new routed epoch from page selection");
    }

    // 6. Unknown doc_id / unknown op answer 0 and mutate nothing
    //    (epochs and node counts snapshotted immediately before);
    //    repeated op-4 reads never bump an epoch.
    {
        uint64_t page_nodes = hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0);
        uint64_t chrome_nodes = hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0);
        check(hokka_doc_mode_op(MODE_SEMANTIC_EPOCH, DOC_PAGE) == page_epoch0 &&
              hokka_doc_mode_op(MODE_SEMANTIC_EPOCH, DOC_PAGE) == page_epoch0,
              "repeated op-4 reads never bump the page epoch");
        check(hokka_doc_mode_op(MODE_SEMANTIC_EPOCH, DOC_UNKNOWN) == 0,
              "doc_mode_op(semantic_epoch) with unknown doc_id answers 0");
        check(hokka_doc_mode_op(99, DOC_PAGE) == 0 &&
              hokka_doc_mode_op(99, DOC_CHROME) == 0,
              "doc_mode_op with unknown op answers 0");
        check(hokka_doc_mode_op(MODE_SEMANTIC_EPOCH, DOC_PAGE) == page_epoch0 &&
              hokka_doc_mode_op(MODE_SEMANTIC_EPOCH, DOC_CHROME) == chrome_epoch0 &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) == page_nodes &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) == chrome_nodes,
              "unknown-doc/op doc_mode_op mutates no epoch and no nodes");
    }

    // 7. Legacy pins: batch-31/32 ops 0-3 stand untouched on both
    //    documents (doctype NoQuirks, scripting Disabled, js never
    //    armed, dark never stamped), and the legacy
    //    selection-bound reset advances only the selected
    //    document's epoch.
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
        (void)hokka_doc_select(DOC_PAGE);
        hokka_doc_reset();
        uint64_t page_epoch_now = hokka_doc_mode_op(MODE_SEMANTIC_EPOCH, DOC_PAGE);
        snprintf(label, sizeof(label),
                 "legacy reset advances only the selected page epoch by 1 (got %llu, want %llu)",
                 (unsigned long long)page_epoch_now, (unsigned long long)(page_epoch0 + 1));
        check(page_epoch_now == page_epoch0 + 1, label);
        check(hokka_doc_mode_op(MODE_SEMANTIC_EPOCH, DOC_CHROME) == chrome_epoch0,
              "legacy page reset leaves chrome epoch pinned (pinned)");
    }

    if (g_fail) {
        printf("RESULT FAIL\n");
        return 1;
    }
    printf("RESULT PASS\n");
    return 0;
}
