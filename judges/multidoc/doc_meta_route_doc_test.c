// ============================================================================
// judges/multidoc/doc_meta_route_doc_test.c — the per-document
//                                             document metadata resolves
//                                             in the named document
//                                             (batch 36)
// ============================================================================
//
// WHY
//   #206 stage 1: batches 31-35 gave the last per-document stamped
//   host scalars a named-document read (`hokka_doc_mode_op`:
//   quirks / scripting / js_enabled / preferred_dark /
//   semantic_epoch / budget_bytes / the sixteen SandboxLimits
//   ceilings). The per-document document metadata still has no
//   named-document read except the title:
//   - `Engine.doc_meta` (`DocMeta`, core/types.goose) — the
//     per-document stamped `lang` (from `<html lang>`),
//     `description` and `robots` (from `<meta name=... content=...>`),
//     and `canonical` (from `<link rel=canonical href=...>`) ranges
//     in `text_buf`, stamped by `record_element_meta` on every parse
//     (core/html.goose) and serialized into the Semantic IR document
//     record (core/semantic.goose): a trusted host driver composing
//     page+chrome under one selection can read either document's
//     title in place (batch-16 text op 0) but cannot read either
//     document's lang, description, canonical or robots without
//     switching selection and parsing the semantic JSON.
//   Each field is one text_buf slice and rides the batch-16 text
//   multiplex as new ops (no new export, no widening of any pinned
//   op, no signature change):
//     op 21 -> the named document's live `doc_meta.lang_*` slice
//     op 22 -> ... `doc_meta.desc_*` slice (description)
//     op 23 -> ... `doc_meta.canonical_*` slice
//     op 24 -> ... `doc_meta.robots_*` slice
//   Ops 0-20 keep their exact batch-16..27 semantics (pinned by
//   the batch-16/19/25/27 judges and re-pinned here for op 0). An
//   unknown doc_id answers "" and an unknown op answers ""; neither
//   mutates either engine (reading a meta slice writes nothing).
//   No legacy read export exists for these four fields — only the
//   semantic JSON document record reveals them — so nothing changes
//   semantics; the read widens only the trusted C/Rust host surface.
//
// WHAT
//   Loads page and chrome documents side by side with disjoint
//   metadata (lang en-US/tr-TR, description "page description"/
//   "chrome description here", canonical https://example.test/page
//   resp. https://example.test/chrome, robots index,follow /
//   noindex,nofollow — chrome deliberately omits robots so its
//   slice is ""), then requires, from EITHER selection:
//   - each meta op names the requested document: it answers that
//     document's stamped range exactly, equal to the matching field
//     of that document's routed semantic JSON document record;
//   - a routed reset closes a document: `dom_reset` restamps
//     `DocMeta { .. }` (all-zero ranges), so every meta slice of
//     the named document answers "" after the reset while the other
//     document's slices and node count stay pinned; the title
//     (op 0, pinned) likewise answers "" in the closed document;
//   - unknown doc_id / unknown op answer "" and mutate nothing
//     (all four meta slices and both node counts pinned across
//     the refusal; repeated reads never write either engine);
//   - legacy pin: the legacy selection-bound `hokka_doc_title`
//     keeps its exact selection-bound semantics, and batch-31..35
//     mode ops 0-21 stand untouched.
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

// Batch-31..35 doc-mode ops re-pinned here: 0 quirks, 5 budget_bytes.
#define MODE_QUIRKS       0u
#define MODE_BUDGET_BYTES 5u

// Batch-16..27 text ops: 0 title (re-pinned), 21-24 the four
// remaining DocMeta slices (batch 36).
#define DOC_TEXT_TITLE        0u
#define DOC_TEXT_LANG         21u
#define DOC_TEXT_DESCRIPTION  22u
#define DOC_TEXT_CANONICAL    23u
#define DOC_TEXT_ROBOTS       24u
#define DOC_META_FIRST        DOC_TEXT_LANG
#define DOC_META_COUNT        4

// The 1 GiB Hokka contract figure stamped in Engine.budget_bytes
// (core/types.goose, [M:0.5.2§6.3]); batch-34 pin.
#define BUDGET_CONTRACT_BYTES 1073741824ULL

static int g_fail = 0;

// Records one failed check.
static void check(int ok, const char *what) {
    if (!ok) { printf("FAIL %s\n", what); g_fail = 1; }
}

// True when the core slice equals `want` exactly.
static int slice_eq(const uint8_t *ptr, int64_t len, const char *want) {
    size_t want_len = strlen(want);
    if (len < 0 || (uint64_t)len != want_len) return 0;
    if (want_len == 0) return 1;
    return ptr && memcmp(ptr, want, want_len) == 0;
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

// Copies a core text slice into a NUL-terminated buffer.
static void copy_text(const uint8_t *ptr, int64_t len, char *out, size_t out_size) {
    size_t n = 0;
    if (ptr && len > 0) {
        n = (size_t)len;
        if (n >= out_size) n = out_size - 1;
        memcpy(out, ptr, n);
    }
    out[n] = '\0';
}

// True when a routed semantic-JSON text slice contains `needle`.
static int semantic_contains(uint32_t doc_id, const char *needle) {
    int64_t slen = 0;
    char buf[16384];
    const uint8_t *slice =
        hokka_doc_state_op_text(8u /* DOC_TEXT_SEMANTIC_JSON */, doc_id, 0,
                                slice_of(""), &slen);
    copy_text(slice, slen, buf, sizeof(buf));
    return strstr(buf, needle) != NULL;
}

// Disjoint fixtures (doctype so quirks answers NoQuirks for the mode
// pins; a button each; chrome deliberately omits <meta name=robots>
// so its robots slice is "").
static const char kPageHtml[] =
    "<!doctype html><html lang=\"en-US\"><head><title>page-meta</title>"
    "<meta name=\"description\" content=\"page description\">"
    "<meta name=\"robots\" content=\"index,follow\">"
    "<link rel=\"canonical\" href=\"https://example.test/page\">"
    "</head><body><p>page words</p><button id=pagebtn>PageBtn</button>"
    "</body></html>";
static const char kChromeHtml[] =
    "<!doctype html><html lang=\"tr-TR\"><head><title>chrome-meta</title>"
    "<meta name=\"description\" content=\"chrome description here\">"
    "<link rel=\"canonical\" href=\"https://example.test/chrome\">"
    "</head><body><p>chrome words here and there</p>"
    "<button id=chromebtn>ChromeBtn</button>"
    "<ul><li>one</li><li>two</li></ul></body></html>";

int main(int argc, char **argv) {
    goose_init(argc, argv);
    const char *page_path = (argc > 1) ? argv[1] : "fixtures/welcome.html";
    (void)page_path;

    char label[512];
    int64_t slen = 0;
    const uint8_t *slice = 0;

    // 1. Page and chrome side by side (legacy loads under each
    //    selection — fixture setup). Each meta op names its
    //    document's stamped slice from page selection, and agrees
    //    with that document's routed semantic JSON document record.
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

        slice = hokka_doc_state_op_text(DOC_TEXT_LANG, DOC_PAGE, 0, slice_of(""), &slen);
        snprintf(label, sizeof(label), "doc_state_op_text(lang, page) from page selection");
        check(slice_eq(slice, slen, "en-US"), label);
        slice = hokka_doc_state_op_text(DOC_TEXT_LANG, DOC_CHROME, 0, slice_of(""), &slen);
        check(slice_eq(slice, slen, "tr-TR"),
              "doc_state_op_text(lang, chrome) from page selection");
        slice = hokka_doc_state_op_text(DOC_TEXT_DESCRIPTION, DOC_PAGE, 0, slice_of(""), &slen);
        check(slice_eq(slice, slen, "page description"),
              "doc_state_op_text(description, page) from page selection");
        slice = hokka_doc_state_op_text(DOC_TEXT_DESCRIPTION, DOC_CHROME, 0, slice_of(""), &slen);
        check(slice_eq(slice, slen, "chrome description here"),
              "doc_state_op_text(description, chrome) from page selection");
        slice = hokka_doc_state_op_text(DOC_TEXT_CANONICAL, DOC_PAGE, 0, slice_of(""), &slen);
        check(slice_eq(slice, slen, "https://example.test/page"),
              "doc_state_op_text(canonical, page) from page selection");
        slice = hokka_doc_state_op_text(DOC_TEXT_CANONICAL, DOC_CHROME, 0, slice_of(""), &slen);
        check(slice_eq(slice, slen, "https://example.test/chrome"),
              "doc_state_op_text(canonical, chrome) from page selection");
        slice = hokka_doc_state_op_text(DOC_TEXT_ROBOTS, DOC_PAGE, 0, slice_of(""), &slen);
        check(slice_eq(slice, slen, "index,follow"),
              "doc_state_op_text(robots, page) from page selection");
        slice = hokka_doc_state_op_text(DOC_TEXT_ROBOTS, DOC_CHROME, 0, slice_of(""), &slen);
        check(slice_eq(slice, slen, ""),
              "doc_state_op_text(robots, chrome) is empty (never stamped)");
        slice = hokka_doc_state_op_text(DOC_TEXT_TITLE, DOC_PAGE, 0, slice_of(""), &slen);
        check(slice_eq(slice, slen, "page-meta"),
              "doc_state_op_text(title, page) still names page (pinned op 0)");
        slice = hokka_doc_state_op_text(DOC_TEXT_TITLE, DOC_CHROME, 0, slice_of(""), &slen);
        check(slice_eq(slice, slen, "chrome-meta"),
              "doc_state_op_text(title, chrome) still names chrome (pinned op 0)");

        // Agreement with each document's routed semantic JSON
        // document record (the only pre-batch-36 read path).
        check(semantic_contains(DOC_PAGE, "\"lang\": \"en-US\"") &&
              semantic_contains(DOC_PAGE, "\"description\": \"page description\"") &&
              semantic_contains(DOC_PAGE, "\"canonical\": \"https://example.test/page\"") &&
              semantic_contains(DOC_PAGE, "\"robots\": \"index,follow\""),
              "page semantic document record carries the four stamped fields (pinned)");
        check(semantic_contains(DOC_CHROME, "\"lang\": \"tr-TR\"") &&
              semantic_contains(DOC_CHROME, "\"description\": \"chrome description here\"") &&
              semantic_contains(DOC_CHROME, "\"canonical\": \"https://example.test/chrome\""),
              "chrome semantic document record carries its stamped fields (pinned)");
    }

    // 2. Mirror image from chrome selection: every meta op still
    //    names each document's own slice; repeated reads never
    //    write either engine (all four slices and both node counts
    //    pinned across the reads).
    {
        (void)hokka_doc_select(DOC_CHROME);
        uint64_t page_nodes0 = hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0);
        uint64_t chrome_nodes0 = hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0);
        slice = hokka_doc_state_op_text(DOC_TEXT_LANG, DOC_PAGE, 0, slice_of(""), &slen);
        int ok = slice_eq(slice, slen, "en-US");
        slice = hokka_doc_state_op_text(DOC_TEXT_LANG, DOC_CHROME, 0, slice_of(""), &slen);
        ok = ok && slice_eq(slice, slen, "tr-TR");
        slice = hokka_doc_state_op_text(DOC_TEXT_DESCRIPTION, DOC_PAGE, 0, slice_of(""), &slen);
        ok = ok && slice_eq(slice, slen, "page description");
        slice = hokka_doc_state_op_text(DOC_TEXT_ROBOTS, DOC_CHROME, 0, slice_of(""), &slen);
        ok = ok && slice_eq(slice, slen, "");
        check(ok, "meta ops name each document from chrome selection (pinned)");
        check(hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) == page_nodes0 &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) == chrome_nodes0,
              "repeated meta reads never bump a node count");
        (void)hokka_doc_select(DOC_PAGE);
    }

    // 3. A routed RESET (pinned return 1) of the page from page
    //    selection: `dom_reset` restamps `DocMeta { .. }`, so every
    //    page meta slice (and the pinned title op) answers "" while
    //    chrome stands pinned throughout.
    {
        uint64_t chrome_nodes0 = hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0);
        uint64_t w = hokka_doc_lifecycle_op(LIFE_RESET, DOC_PAGE, 0, 0, 0);
        check(w == 1, "routed RESET return stays 1 (pinned)");
        int all_empty = 1;
        for (uint32_t op = DOC_META_FIRST; op < DOC_META_FIRST + DOC_META_COUNT; op++) {
            slice = hokka_doc_state_op_text(op, DOC_PAGE, 0, slice_of(""), &slen);
            if (!slice_eq(slice, slen, "")) all_empty = 0;
        }
        slice = hokka_doc_state_op_text(DOC_TEXT_TITLE, DOC_PAGE, 0, slice_of(""), &slen);
        all_empty = all_empty && slice_eq(slice, slen, "");
        check(all_empty,
              "page meta slices (and title op) answer empty across a routed reset");
        check(hokka_ledger_doc_bytes(DOC_PAGE) == 0,
              "accounted page bytes clip to 0 after the routed reset (pinned)");
        slice = hokka_doc_state_op_text(DOC_TEXT_LANG, DOC_CHROME, 0, slice_of(""), &slen);
        int chrome_ok = slice_eq(slice, slen, "tr-TR");
        slice = hokka_doc_state_op_text(DOC_TEXT_DESCRIPTION, DOC_CHROME, 0, slice_of(""), &slen);
        chrome_ok = chrome_ok && slice_eq(slice, slen, "chrome description here");
        check(chrome_ok &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) == chrome_nodes0,
              "page reset leaves chrome meta slices and nodes pinned");
    }

    // 4. Mirror image from chrome selection: a routed reset of
    //    chrome leaves chrome's meta slices empty and the (closed)
    //    page's meta slices empty too.
    {
        (void)hokka_doc_select(DOC_CHROME);
        uint64_t w = hokka_doc_lifecycle_op(LIFE_RESET, DOC_CHROME, 0, 0, 0);
        check(w == 1, "routed chrome RESET return stays 1 (pinned)");
        int all_empty = 1;
        for (uint32_t op = DOC_META_FIRST; op < DOC_META_FIRST + DOC_META_COUNT; op++) {
            slice = hokka_doc_state_op_text(op, DOC_CHROME, 0, slice_of(""), &slen);
            if (!slice_eq(slice, slen, "")) all_empty = 0;
            slice = hokka_doc_state_op_text(op, DOC_PAGE, 0, slice_of(""), &slen);
            if (!slice_eq(slice, slen, "")) all_empty = 0;
        }
        check(all_empty,
              "meta slices stand empty across the routed chrome reset from chrome selection");
        check(hokka_ledger_doc_bytes(DOC_CHROME) == 0,
              "accounted chrome bytes clip to 0 after the routed reset (pinned)");
        (void)hokka_doc_select(DOC_PAGE);
    }

    // 5. Unknown doc_id / unknown op answer "" and mutate nothing
    //    (meta slices snapshotted immediately before, node counts
    //    and accounted bytes pinned across the refusal).
    {
        // Rebuild both fixtures so the refusal leg pins live slices.
        check(legacy_load(kPageHtml) > 0, "page reloads (setup)");
        (void)hokka_doc_select(DOC_CHROME);
        check(legacy_load(kChromeHtml) > 0, "chrome reloads (setup)");
        (void)hokka_doc_select(DOC_PAGE);
        uint64_t page_nodes = hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0);
        uint64_t chrome_nodes = hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0);
        uint64_t page_bytes = hokka_ledger_doc_bytes(DOC_PAGE);
        uint64_t chrome_bytes = hokka_ledger_doc_bytes(DOC_CHROME);
        int all_empty = 1;
        for (uint32_t op = DOC_META_FIRST; op < DOC_META_FIRST + DOC_META_COUNT; op++) {
            slice = hokka_doc_state_op_text(op, DOC_UNKNOWN, 0, slice_of(""), &slen);
            if (!slice_eq(slice, slen, "")) all_empty = 0;
        }
        check(all_empty,
              "doc_state_op_text(meta ops) with unknown doc_id answers empty");
        slice = hokka_doc_state_op_text(99, DOC_PAGE, 0, slice_of(""), &slen);
        int unknown_op_empty = slice_eq(slice, slen, "");
        slice = hokka_doc_state_op_text(99, DOC_CHROME, 0, slice_of(""), &slen);
        unknown_op_empty = unknown_op_empty && slice_eq(slice, slen, "");
        check(unknown_op_empty, "doc_state_op_text with unknown op answers empty");
        slice = hokka_doc_state_op_text(DOC_TEXT_LANG, DOC_PAGE, 0, slice_of(""), &slen);
        int pinned = slice_eq(slice, slen, "en-US");
        slice = hokka_doc_state_op_text(DOC_TEXT_LANG, DOC_CHROME, 0, slice_of(""), &slen);
        pinned = pinned && slice_eq(slice, slen, "tr-TR");
        check(pinned &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) == page_nodes &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) == chrome_nodes &&
              hokka_ledger_doc_bytes(DOC_PAGE) == page_bytes &&
              hokka_ledger_doc_bytes(DOC_CHROME) == chrome_bytes,
              "unknown-doc/op meta reads mutate no slice, nodes or bytes");
    }

    // 6. Legacy pin: the legacy selection-bound `hokka_doc_title`
    //    keeps its exact selection-bound semantics, and the
    //    batch-31..35 mode ops stand untouched on both documents.
    {
        slice = hokka_doc_title(&slen);
        check(slice_eq(slice, slen, "page-meta"),
              "legacy title under page names page (pinned)");
        (void)hokka_doc_select(DOC_CHROME);
        slice = hokka_doc_title(&slen);
        check(slice_eq(slice, slen, "chrome-meta"),
              "legacy title under chrome names chrome (pinned)");
        (void)hokka_doc_select(DOC_PAGE);
        check(hokka_doc_mode_op(MODE_QUIRKS, DOC_PAGE) == 0 &&
              hokka_doc_mode_op(MODE_BUDGET_BYTES, DOC_PAGE) == BUDGET_CONTRACT_BYTES &&
              hokka_doc_mode_op(MODE_QUIRKS, DOC_CHROME) == 0 &&
              hokka_doc_mode_op(MODE_BUDGET_BYTES, DOC_CHROME) == BUDGET_CONTRACT_BYTES,
              "batch-31..35 mode ops stand untouched (pinned)");
    }

    if (g_fail) {
        printf("RESULT FAIL\n");
        return 1;
    }
    printf("RESULT PASS\n");
    return 0;
}
