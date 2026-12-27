// ============================================================================
// judges/multidoc/doc_lifecycle_route_doc_test.c — document lifecycle
//                                                resolves in the named
//                                                document (batch 18)
// ============================================================================
//
// WHY
//   #206 stage 1: batches 7-17 routed every handle-, id-, focus-, query-,
//   document-state- and pointer-taking export by its document token.
//   What remains is the document lifecycle itself: `hokka_doc_reset`,
//   `hokka_load_html`, `hokka_parse_html_only`, `hokka_set_doc_charset`,
//   `hokka_set_js_enabled`, `hokka_set_preferred_dark` and
//   `hokka_stress_alloc` all act only on `doc_cur`'s engine, because
//   they take no handle or id to route by. A trusted host driver that
//   must rebuild, reset, or reconfigure the chrome document while the
//   page is selected (or vice versa) silently rebuilds the SELECTED
//   document: it can wipe the page it meant to keep, decode chrome
//   bytes with the page's charset, or flip the page's scripting mode.
//   One multiplexed export follows the batch-15/16/17 precedent (no
//   per-verb exports; Goose exports are budget-capped), one per input
//   shape:
//   - `hokka_doc_lifecycle_op(op, doc_id, arg1, arg2, arg_bytes)` ->
//     u64: 0 RESET, 1 LOAD_HTML (arg1/arg2 = viewport width milli-px,
//     arg_bytes = source length — the source bytes ride the text
//     multiplex because a u64 cannot carry a slice), 2 PARSE_HTML_ONLY
//     (arg_bytes = source length), 3 SET_JS_ENABLED (arg1 = 0/1),
//     4 SET_PREFERRED_DARK (arg1 = 0/1), 5 STRESS_ALLOC (arg1 = bytes;
//     returns the stored length). LOAD_HTML and PARSE_HTML_ONLY return
//     the named document's node/scene count from their `__doc` bodies
//     unchanged.
//   - `hokka_doc_lifecycle_op_text(op, doc_id, arg1, arg2, text)`:
//     0 LOAD_HTML and 1 PARSE_HTML_ONLY with the source bytes in
//     `text` (arg1/arg2 = viewport width milli-px for LOAD; PARSE
//     ignores them), 2 SET_DOC_CHARSET (text = charset label).
//   Unknown ops/doc_ids answer 0/"" and touch neither engine. The
//   legacy selection-bound exports keep their exact semantics (pinned
//   by the judge) — shells keep working unchanged; the routed surface
//   widens only the trusted C/Rust host surface. Script boundary
//   unchanged: no `__hk_*` prim exposes either new export (host/
//   js_prims.c has no lifecycle prim at all, #19).
//
// WHAT
//   Loads page and chrome documents side by side with disjoint
//   discriminators (page title "page-life" / text "page words";
//   chrome title "chrome-life" / text "chrome words"), including a
//   <noscript> fixture whose parsed shape differs by scripting mode
//   (js-off: <p> is an element; js-on: it is raw text inside an
//   <elem>), a `color-scheme: dark` canvas fixture, and a
//   windows-1254 byte fixture (0xFD decodes to U+0131 with the
//   charset, U+FFFD without — probe: raw/probe-batch18.c). Then
//   requires, from EITHER selection:
//   - LOAD_HTML rebuilds only the NAMED document (the other keeps its
//     title and node count), via both the op+text shape and the
//     numeric shape (whose empty source must be a harmless parse that
//     still lands in the named document only);
//   - PARSE_HTML_ONLY parses only the NAMED document (no styles, no
//     scene) and leaves the other untouched;
//   - RESET closes only the NAMED document (its ledger bytes and
//     routed title drop to 0/""); the survivor's bytes, title and
//     nodes are pinned unchanged;
//   - SET_JS_ENABLED flips only the NAMED document's scripting mode:
//     a noscript fixture loaded (legacy, under its own selection)
//     after the routed flip shows the flipped shape in that document
//     and the unflipped shape in the other;
//   - SET_DOC_CHARSET arms only the NAMED document: a 0xFD fixture
//     decodes to U+0131 there and stays U+FFFD in the other document;
//   - SET_PREFERRED_DARK flips only the NAMED document's canvas
//     after a recompute under its own selection (the batch-17
//     routed layout alone never restyles — probe2-batch18), the
//     other document's canvas pinned;
//   - STRESS_ALLOC stores only in the NAMED document (return value
//     is the stored length; the grow is honest — the stress buffer
//     is not ledger-accounted, pinned by an unchanged ledger total);
//   - unknown ops/doc_ids answer 0/"" and mutate nothing (titles,
//     node counts, canvas and selection pinned);
//   - legacy exports keep exact selection-bound semantics (pinned):
//     under page selection `hokka_doc_reset`/`hokka_load_html`/
//     `hokka_set_js_enabled` affect page only and vice versa —
//     batch 18 cannot silently widen them.
//
// WHERE
//   `make multidoc-test` ──builds/runs──▶ this test ──▶ core exports
//
// INVARIANTS
//   - Judge and implementation change in separate commits [M:I10].
//   - Exit 0 = PASS; every failed check prints one line and exits 1.
//
// MONOGRAPH   [M:I10] [M:I9] [M:I1] [M:Y8] [M:HOKKA_UI]
// ============================================================================
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "hokka_core.h"

#define DOC_PAGE   0u
#define DOC_CHROME 1u
#define DOC_UNKNOWN 9u

// Numeric lifecycle ops (batch 18): see the header above.
#define LIFE_RESET           0u
#define LIFE_LOAD_HTML       1u
#define LIFE_PARSE_HTML_ONLY 2u
#define LIFE_SET_JS_ENABLED  3u
#define LIFE_SET_DARK        4u
#define LIFE_STRESS_ALLOC    5u

// Text lifecycle ops (batch 18): see the header above.
#define LIFE_TEXT_LOAD_HTML  0u
#define LIFE_TEXT_PARSE_ONLY 1u
#define LIFE_TEXT_SET_CHARSET 2u

// Routed doc_state ops reused for verification reads (batch 16).
#define DOC_STATE_NODE_COUNT 0u
#define DOC_STATE_LAYOUT     20u

// Routed doc_state_op_text ops reused for verification reads.
#define DOC_STATE_TEXT_TITLE 0u
#define DOC_STATE_TEXT_DUMP  9u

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
    sl_u8 slice = {(uint8_t *)text, (int64_t)strlen(text)};
    return slice;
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

// Routed title read of the named document (batch 16 text op 0).
static void routed_title(uint32_t doc_id, char *out, size_t out_size) {
    int64_t len = 0;
    const uint8_t *slice =
        hokka_doc_state_op_text(DOC_STATE_TEXT_TITLE, doc_id, 0, slice_of(""), &len);
    copy_text(slice, len, out, out_size);
}

// Routed node count of the named document (batch 16 numeric op 0).
static uint64_t routed_nodes(uint32_t doc_id) {
    return hokka_doc_state_op(DOC_STATE_NODE_COUNT, doc_id, 0, 0, 0);
}

// Routed DOM dump of the named document (batch 16 text op 9).
static void routed_dump(uint32_t doc_id, char *out, size_t out_size) {
    int64_t len = 0;
    const uint8_t *slice =
        hokka_doc_state_op_text(DOC_STATE_TEXT_DUMP, doc_id, 0, slice_of(""), &len);
    copy_text(slice, len, out, out_size);
}

// Routed layout of the named document (batch 16 numeric op 20).
static void routed_layout(uint32_t doc_id) {
    (void)hokka_doc_state_op(DOC_STATE_LAYOUT, doc_id, 800000, 0, 0);
}

// Legacy load of `html` into the selected document (fixture setup only).
static uint32_t legacy_load(const char *html) {
    hokka_doc_reset();
    return hokka_load_html(slice_of(html), 800.0f);
}

static const char kPageHtml[] =
    "<html><head><title>page-life</title></head><body>"
    "<p>page words</p></body></html>";
static const char kChromeHtml[] =
    "<html><head><title>chrome-life</title></head><body>"
    "<p>chrome words</p></body></html>";
static const char kNoscriptHtml[] =
    "<html><body><noscript><p>noscript-text</p></noscript>"
    "<p>main</p></body></html>";
static const char kDarkHtml[] =
    "<html><head><style>"
    "@media (prefers-color-scheme: dark){ body { background: #101010 } }"
    "p { color: #ffffff }</style></head><body><p>darkprobe</p></body></html>";

// windows-1254 fixture built at runtime: "<p>char" + 0xFD + "</p>..."
static int64_t build_charset_fixture(char *out, size_t out_size) {
    const char *pre = "<html><body><p>char";
    const char *post = "</p></body></html>";
    size_t pre_len = strlen(pre), post_len = strlen(post);
    if (pre_len + 1 + post_len + 1 > out_size) return -1;
    memcpy(out, pre, pre_len);
    out[pre_len] = (char)0xfd;
    memcpy(out + pre_len + 1, post, post_len);
    out[pre_len + 1 + post_len] = '\0';
    return (int64_t)(pre_len + 1 + post_len);
}

int main(int argc, char **argv) {
    goose_init(argc, argv);
    const char *page_path = (argc > 1) ? argv[1] : "fixtures/welcome.html";
    (void)page_path;

    char label[256];
    char buf[8192];
    char buf2[8192];
    int64_t slen = 0;
    const uint8_t *slice = 0;

    // 1. Page and chrome documents side by side (legacy loads).
    (void)hokka_doc_select(DOC_PAGE);
    check(legacy_load(kPageHtml) > 0, "page renders (setup)");
    check(hokka_doc_select(DOC_CHROME) == DOC_PAGE, "select chrome (setup)");
    check(legacy_load(kChromeHtml) > 0, "chrome renders (setup)");
    routed_title(DOC_PAGE, buf, sizeof(buf));
    check(strcmp(buf, "page-life") == 0, "page title pinned by routed read (setup)");
    routed_title(DOC_CHROME, buf, sizeof(buf));
    check(strcmp(buf, "chrome-life") == 0, "chrome title pinned by routed read (setup)");
    uint64_t page_nodes0 = routed_nodes(DOC_PAGE);
    uint64_t chrome_nodes0 = routed_nodes(DOC_CHROME);
    check(page_nodes0 > 0 && chrome_nodes0 > 0, "both documents have nodes (setup)");

    // 2. Routed LOAD_HTML (text shape) rebuilds only the NAMED doc.
    {
        const char *page_v2 =
            "<html><head><title>page-v2</title></head><body>"
            "<p>page v2 words</p><p>extra</p></body></html>";
        (void)hokka_doc_lifecycle_op_text(
            LIFE_TEXT_LOAD_HTML, DOC_PAGE, 800000, 0, slice_of(page_v2), &slen);
        uint64_t got = (slen == 1) ? 1 : 0;
        snprintf(label, sizeof(label),
                 "routed load(page) returns scene count >0 (got %llu)",
                 (unsigned long long)got);
        check(got > 0, label);
        routed_title(DOC_PAGE, buf, sizeof(buf));
        snprintf(label, sizeof(label), "page title is page-v2 (got '%s')", buf);
        check(strcmp(buf, "page-v2") == 0, label);
        routed_title(DOC_CHROME, buf, sizeof(buf));
        snprintf(label, sizeof(label),
                 "chrome title untouched by page load (got '%s')", buf);
        check(strcmp(buf, "chrome-life") == 0, label);
        check(routed_nodes(DOC_CHROME) == chrome_nodes0,
              "chrome node count untouched by page load");
        uint64_t page_nodes_v2 = routed_nodes(DOC_PAGE);
        check(page_nodes_v2 > page_nodes0, "page node count grew with v2 fixture");
        page_nodes0 = page_nodes_v2;
    }
    // Mirror image from the OTHER selection (still page selected here is
    // irrelevant: invoke chrome load while page is selected).
    {
        const char *chrome_v2 =
            "<html><head><title>chrome-v2</title></head><body>"
            "<p>chrome v2 words</p><p>extra</p></body></html>";
        (void)hokka_doc_lifecycle_op_text(
            LIFE_TEXT_LOAD_HTML, DOC_CHROME, 800000, 0, slice_of(chrome_v2), &slen);
        routed_title(DOC_CHROME, buf, sizeof(buf));
        snprintf(label, sizeof(label), "chrome title is chrome-v2 (got '%s')", buf);
        check(strcmp(buf, "chrome-v2") == 0, label);
        routed_title(DOC_PAGE, buf, sizeof(buf));
        check(strcmp(buf, "page-v2") == 0,
              "page title untouched by chrome load from page selection");
        check(routed_nodes(DOC_PAGE) == page_nodes0,
              "page node count untouched by chrome load");
        chrome_nodes0 = routed_nodes(DOC_CHROME);
    }

    // 3. Routed PARSE_HTML_ONLY parses only the NAMED document.
    {
        const char *parse_fixture =
            "<html><head><title>parsed-only</title></head><body>"
            "<p>parsed words</p></body></html>";
        uint64_t chrome_before = routed_nodes(DOC_CHROME);
        (void)hokka_doc_lifecycle_op_text(
            LIFE_TEXT_PARSE_ONLY, DOC_PAGE, 0, 0, slice_of(parse_fixture), &slen);
        uint64_t page_nodes = routed_nodes(DOC_PAGE);
        snprintf(label, sizeof(label),
                 "routed parse(page) flag is 1 and nodes >0 (flag len %lld, nodes %llu)",
                 (long long)slen, (unsigned long long)page_nodes);
        check(slen == 1 && page_nodes > 0, label);
        routed_title(DOC_PAGE, buf, sizeof(buf));
        check(strcmp(buf, "parsed-only") == 0,
              "page title is parsed-only after routed parse");
        // Parse-only leaves styles/scene empty in the named doc: the
        // routed scene count (batch-16 op 7) must be 0 for page.
        check(hokka_doc_state_op(7, DOC_PAGE, 0, 0, 0) == 0,
              "page scene empty after parse-only");
        check(routed_nodes(DOC_CHROME) == chrome_before,
              "chrome node count untouched by page parse-only");
        routed_title(DOC_CHROME, buf, sizeof(buf));
        check(strcmp(buf, "chrome-v2") == 0,
              "chrome title untouched by page parse-only");
        // Restore page with a full load for later legs (legacy, under
        // page selection — fixture setup, not the leg under test).
        (void)hokka_doc_select(DOC_PAGE);
        (void)legacy_load(kPageHtml);
        (void)hokka_doc_select(DOC_CHROME);
        routed_title(DOC_PAGE, buf, sizeof(buf));
        check(strcmp(buf, "page-life") == 0, "page restored (setup)");
    }

    // 4. Routed SET_JS_ENABLED flips only the NAMED document.
    //    Chrome gets js ON via the routed op while PAGE is selected;
    //    then each document loads the noscript fixture under its own
    //    selection (legacy load is setup) and the routed dump pins
    //    the shape: js-on keeps "<p>noscript-text</p>" as raw text of
    //    an <elem>; js-off makes <p> a real element (probe-verified).
    {
        (void)hokka_doc_select(DOC_PAGE);
        (void)hokka_doc_lifecycle_op(LIFE_SET_JS_ENABLED, DOC_CHROME, 1, 0, 0);
        (void)hokka_doc_select(DOC_CHROME);
        (void)legacy_load(kNoscriptHtml);
        routed_dump(DOC_CHROME, buf, sizeof(buf));
        snprintf(label, sizeof(label),
                 "chrome noscript is raw text (js routed ON)");
        check(strstr(buf, "#text \"<p>noscript-text</p>\"") != NULL, label);
        (void)hokka_doc_select(DOC_PAGE);
        (void)legacy_load(kNoscriptHtml);
        routed_dump(DOC_PAGE, buf, sizeof(buf));
        snprintf(label, sizeof(label),
                 "page noscript keeps <p> element (js still OFF)");
        check(strstr(buf, "<p> [slot=") != NULL &&
              strstr(buf, "#text \"noscript-text\"") != NULL, label);
    }

    // 5. Routed SET_DOC_CHARSET arms only the NAMED document.
    //    Page gets windows-1254 via the routed op while CHROME is
    //    selected; 0xFD then decodes to U+0131 (c4 b1) in the page
    //    dump and to U+FFFD (ef bf bd) in the chrome dump.
    {
        char fixture[128];
        int64_t fixture_len = build_charset_fixture(fixture, sizeof(fixture));
        check(fixture_len > 0, "charset fixture built (setup)");
        (void)hokka_doc_select(DOC_CHROME);
        (void)hokka_doc_lifecycle_op_text(
            LIFE_TEXT_SET_CHARSET, DOC_PAGE, 0, 0, slice_of("windows-1254"), &slen);
        (void)hokka_doc_select(DOC_PAGE);
        hokka_doc_reset();
        (void)hokka_load_html((sl_u8){(uint8_t *)fixture, fixture_len}, 800.0f);
        routed_dump(DOC_PAGE, buf, sizeof(buf));
        snprintf(label, sizeof(label),
                 "page 0xFD decoded via routed windows-1254 (U+0131)");
        check(memmem(buf, strlen(buf), "\xc4\xb1", 2) != NULL, label);
        (void)hokka_doc_select(DOC_CHROME);
        hokka_doc_reset();
        (void)hokka_load_html((sl_u8){(uint8_t *)fixture, fixture_len}, 800.0f);
        routed_dump(DOC_CHROME, buf, sizeof(buf));
        snprintf(label, sizeof(label),
                 "chrome 0xFD stays U+FFFD (no charset armed there)");
        check(memmem(buf, strlen(buf), "\xc4\xb1", 2) == NULL &&
              memmem(buf, strlen(buf), "\xef\xbf\xbd", 3) != NULL, label);
    }

    // 6. Routed SET_PREFERRED_DARK flips only the NAMED document.
    //    Both docs load the dark-canvas fixture light; dark routed to
    //    page only (while chrome selected), then each doc recomputes
    //    via routed layout (batch-16 op 20) and its routed canvas
    //    (batch-16 op 26) must name its own scheme.
    {
        (void)hokka_doc_select(DOC_PAGE);
        (void)legacy_load(kDarkHtml);
        (void)hokka_doc_select(DOC_CHROME);
        (void)legacy_load(kDarkHtml);
        uint64_t page_canvas0 = hokka_doc_state_op(26, DOC_PAGE, 0, 0, 0);
        uint64_t chrome_canvas0 = hokka_doc_state_op(26, DOC_CHROME, 0, 0, 0);
        check(page_canvas0 == 0xffffffffULL && chrome_canvas0 == 0xffffffffULL,
              "both canvases light before routed dark (setup)");
        (void)hokka_doc_lifecycle_op(LIFE_SET_DARK, DOC_PAGE, 1, 0, 0);
        // Verification (probe2-batch18 A2/A3): the batch-16 routed
        // LAYOUT op never recomputes styles, so the dark canvas only
        // materialises on the RECOMPUTE path. Recompute each document
        // under its OWN selection (legacy setup call), then read the
        // routed canvas: the flag must have landed in page only.
        (void)hokka_doc_select(DOC_PAGE);
        (void)hokka_recompute_and_layout(800.0f);
        (void)hokka_doc_select(DOC_CHROME);
        (void)hokka_recompute_and_layout(800.0f);
        uint64_t page_canvas = hokka_doc_state_op(26, DOC_PAGE, 0, 0, 0);
        uint64_t chrome_canvas = hokka_doc_state_op(26, DOC_CHROME, 0, 0, 0);
        snprintf(label, sizeof(label),
                 "page canvas dark after routed dark+layout (got %08llx)",
                 (unsigned long long)page_canvas);
        check(page_canvas == 0xff101010ULL, label);
        snprintf(label, sizeof(label),
                 "chrome canvas still light (got %08llx)",
                 (unsigned long long)chrome_canvas);
        check(chrome_canvas == 0xffffffffULL, label);
    }

    // 7. Routed STRESS_ALLOC stores only in the NAMED document.
    //    The stress buffer is NOT ledger-accounted (pinned honestly):
    //    the ledger total of the named document is unchanged by the
    //    grow, and the other document's total is unchanged too.
    {
        uint64_t page_total0 = hokka_doc_state_op(19, DOC_PAGE, 0, 0, 0);
        uint64_t chrome_total0 = hokka_doc_state_op(19, DOC_CHROME, 0, 0, 0);
        uint64_t got = hokka_doc_lifecycle_op(LIFE_STRESS_ALLOC, DOC_CHROME, 4096, 0, 0);
        snprintf(label, sizeof(label),
                 "routed stress(chrome,4096) returns 4096 (got %llu)",
                 (unsigned long long)got);
        check(got == 4096, label);
        check(hokka_doc_state_op(19, DOC_PAGE, 0, 0, 0) == page_total0,
              "page ledger total untouched by chrome stress");
        check(hokka_doc_state_op(19, DOC_CHROME, 0, 0, 0) == chrome_total0,
              "chrome ledger total unchanged by stress (buffer not accounted)");
        uint64_t got0 = hokka_doc_lifecycle_op(LIFE_STRESS_ALLOC, DOC_CHROME, 0, 0, 0);
        check(got0 == 0, "routed stress(chrome,0) clears and returns 0");
    }

    // 8. Routed RESET closes only the NAMED document.
    {
        // Re-establish titled fixtures (earlier sections replaced both
        // documents); the reset legs below pin title survival.
        (void)hokka_doc_select(DOC_PAGE);
        (void)legacy_load(kPageHtml);
        (void)hokka_doc_select(DOC_CHROME);
        (void)legacy_load(kChromeHtml);
        (void)hokka_doc_select(DOC_PAGE);
        uint64_t page_bytes0 = hokka_ledger_doc_bytes(DOC_PAGE);
        uint64_t chrome_bytes0 = hokka_ledger_doc_bytes(DOC_CHROME);
        check(page_bytes0 > 0 && chrome_bytes0 > 0,
              "both documents hold ledger bytes (setup)");
        (void)hokka_doc_lifecycle_op(LIFE_RESET, DOC_CHROME, 0, 0, 0);
        check(hokka_ledger_doc_bytes(DOC_CHROME) == 0,
              "chrome ledger bytes 0 after routed reset");
        routed_title(DOC_CHROME, buf, sizeof(buf));
        check(buf[0] == '\0', "chrome title empty after routed reset");
        check(routed_nodes(DOC_CHROME) == 0, "chrome nodes 0 after routed reset");
        check(hokka_ledger_doc_bytes(DOC_PAGE) == page_bytes0,
              "page ledger bytes unchanged by chrome reset");
        routed_title(DOC_PAGE, buf, sizeof(buf));
        check(buf[0] != '\0', "page title survives chrome reset");
        // Mirror: reset page while chrome is selected.
        (void)hokka_doc_lifecycle_op(LIFE_RESET, DOC_PAGE, 0, 0, 0);
        check(hokka_ledger_doc_bytes(DOC_PAGE) == 0,
              "page ledger bytes 0 after routed reset (chrome selected)");
        check(routed_nodes(DOC_PAGE) == 0, "page nodes 0 after routed reset");
    }

    // 9. Numeric LOAD_HTML shape (arg_bytes = 0 here) is a harmless
    //    empty parse in the NAMED document only: it answers the node
    //    count of an empty document in that document and leaves the
    //    other document's nodes pinned. (The byte-carrying shape is
    //    the text multiplex pinned in section 2.)
    {
        (void)hokka_doc_select(DOC_PAGE);
        (void)legacy_load(kPageHtml);
        (void)hokka_doc_select(DOC_CHROME);
        (void)legacy_load(kChromeHtml);
        uint64_t chrome_nodes = routed_nodes(DOC_CHROME);
        // An empty source still parses to a 4-node skeleton document
        // (probe2-batch18 C: legacy load_html("") -> scene 0, nodes
        // 4); the numeric shape must return that same scene count
        // and land the skeleton in page only.
        uint64_t got = hokka_doc_lifecycle_op(LIFE_LOAD_HTML, DOC_PAGE, 800000, 0, 0);
        snprintf(label, sizeof(label),
                 "numeric load(page,empty) returns scene 0 (got %llu), nodes 4",
                 (unsigned long long)got);
        check(got == 0 && routed_nodes(DOC_PAGE) == 4, label);
        check(routed_nodes(DOC_CHROME) == chrome_nodes,
              "chrome nodes untouched by numeric page load");
        (void)hokka_doc_select(DOC_PAGE);
        (void)legacy_load(kPageHtml);
        (void)hokka_doc_select(DOC_CHROME);
        (void)legacy_load(kChromeHtml);
    }

    // 10. Unknown ops/doc_ids answer 0/"" and mutate nothing.
    {
        routed_title(DOC_PAGE, buf, sizeof(buf));
        strcpy(buf2, buf);
        uint64_t page_nodes = routed_nodes(DOC_PAGE);
        uint64_t chrome_nodes = routed_nodes(DOC_CHROME);
        check(hokka_doc_lifecycle_op(99, DOC_PAGE, 1, 0, 0) == 0,
              "unknown numeric op answers 0");
        check(hokka_doc_lifecycle_op(LIFE_RESET, DOC_UNKNOWN, 0, 0, 0) == 0,
              "reset with unknown doc_id answers 0");
        check(hokka_doc_lifecycle_op(LIFE_SET_JS_ENABLED, DOC_UNKNOWN, 1, 0, 0) == 0,
              "set-js with unknown doc_id answers 0");
        check(hokka_doc_lifecycle_op(LIFE_LOAD_HTML, DOC_UNKNOWN, 800000, 0, 0) == 0,
              "numeric load with unknown doc_id answers 0");
        slice = hokka_doc_lifecycle_op_text(99, DOC_PAGE, 0, 0, slice_of(kPageHtml), &slen);
        check(slen == 0, "unknown text op answers \"\"");
        slice = hokka_doc_lifecycle_op_text(
            LIFE_TEXT_LOAD_HTML, DOC_UNKNOWN, 800000, 0, slice_of(kChromeHtml), &slen);
        check(slen == 0, "text load with unknown doc_id answers \"\"");
        slice = hokka_doc_lifecycle_op_text(
            LIFE_TEXT_SET_CHARSET, DOC_UNKNOWN, 0, 0, slice_of("windows-1254"), &slen);
        check(slen == 0, "charset with unknown doc_id answers \"\"");
        (void)hokka_doc_lifecycle_op(LIFE_RESET, DOC_PAGE + 2, 0, 0, 0);
        check(routed_nodes(DOC_PAGE) == page_nodes &&
              routed_nodes(DOC_CHROME) == chrome_nodes,
              "unknown doc_id resets mutate nothing");
        routed_title(DOC_PAGE, buf, sizeof(buf));
        check(strcmp(buf, buf2) == 0, "page title unchanged by unknown ops");
        // Unknown-doc charset must not have armed either document:
        // a fresh 0xFD load in page (under page selection, legacy)
        // still decodes to U+FFFD.
        {
            char fixture[128];
            int64_t fixture_len = build_charset_fixture(fixture, sizeof(fixture));
            (void)hokka_doc_select(DOC_PAGE);
            hokka_doc_reset();
            (void)hokka_load_html((sl_u8){(uint8_t *)fixture, fixture_len}, 800.0f);
            routed_dump(DOC_PAGE, buf, sizeof(buf));
            check(memmem(buf, strlen(buf), "\xc4\xb1", 2) == NULL,
                  "unknown-doc charset armed neither document");
            (void)hokka_doc_select(DOC_PAGE);
            (void)legacy_load(kPageHtml);
            (void)hokka_doc_select(DOC_CHROME);
            (void)legacy_load(kChromeHtml);
        }
    }

    // 11. Legacy exports keep exact selection-bound semantics (pinned).
    {
        // Legacy load/reset act on the SELECTED document only.
        (void)hokka_doc_select(DOC_PAGE);
        (void)legacy_load(kPageHtml);
        (void)hokka_doc_select(DOC_CHROME);
        (void)legacy_load(kChromeHtml);
        uint64_t chrome_nodes = routed_nodes(DOC_CHROME);
        (void)hokka_doc_select(DOC_PAGE);
        hokka_doc_reset();
        check(routed_nodes(DOC_PAGE) == 0, "legacy reset clears selected page");
        check(routed_nodes(DOC_CHROME) == chrome_nodes,
              "legacy reset under page selection leaves chrome untouched");
        (void)hokka_doc_select(DOC_CHROME);
        hokka_doc_reset();
        check(routed_nodes(DOC_CHROME) == 0, "legacy reset clears selected chrome");
        // Legacy set_js_enabled flips the selected document only:
        // set OFF under page selection must not clear chrome's routed
        // ON (chrome noscript stays raw text); the page noscript then
        // parses as elements (legacy load, setup).
        (void)hokka_doc_select(DOC_PAGE);
        (void)legacy_load(kPageHtml);
        (void)hokka_doc_select(DOC_CHROME);
        (void)legacy_load(kChromeHtml);
        hokka_set_js_enabled(0); // under chrome selection: chrome OFF now
        (void)hokka_doc_select(DOC_PAGE);
        (void)legacy_load(kNoscriptHtml);
        routed_dump(DOC_PAGE, buf, sizeof(buf));
        check(strstr(buf, "<p> [slot=") != NULL,
              "legacy js flag: page noscript element (page OFF)");
        (void)hokka_doc_select(DOC_CHROME);
        (void)legacy_load(kNoscriptHtml);
        routed_dump(DOC_CHROME, buf, sizeof(buf));
        check(strstr(buf, "<p> [slot=") != NULL,
              "legacy js flag: chrome noscript element after legacy OFF");
    }

    if (g_fail) {
        printf("RESULT FAIL\n");
        return 1;
    }
    printf("RESULT PASS\n");
    return 0;
}
