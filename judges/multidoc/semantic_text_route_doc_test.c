// ============================================================================
// judges/multidoc/semantic_text_route_doc_test.c — the Semantic IR
//                              NAME and HREF slice bytes resolve
//                              in the named document (batch 75)
// ============================================================================
//
// WHY
//   #206 stage 1: batch 66 routed the SemanticNode RECORDS by
//   value (numeric ops 175-184: role/level/flags/parent/dom_slot/
//   doc_id/name_off/name_len/href_off/href_len), batch 49 the
//   `sem_text` arena length (op 61), and batches 70-74 routed the
//   rule, doctype, Style, attrs-pool, css-layer, css-var, atom
//   and node bytes — but no named-document read answers a
//   semantic record's NAME bytes (`sem_text[name_off ..
//   +name_len]`, or on the record-0 Engine node the DocMeta title
//   span in `text_buf` — the exact dual-arena rule
//   `semantic_to_json` / `semantic_table` apply under selection)
//   or its HREF bytes (`text_buf[href_off .. +href_len]`, a
//   link's href val slice; off-links stamp 0/0). So a host
//   composing page+chrome under one selection can count either
//   document's records and audit every name/href range yet never
//   learn the accessible name or link target a record carries
//   without switching selection and re-deriving them from the
//   selection-bound semantic JSON/table bridges. The two slices
//   ride the batch-16 text document-state multiplex as two new
//   ops (no new export, no widening of any pinned op, no
//   signature change), keyed by the record index in arg1 (the
//   batch-66 record-keyed precedent):
//       text op 45 -> `semantic[arg1]` name slice
//                     (record 0: `text_buf[name_off .. +name_len]`
//                     — the title span; later records:
//                     `sem_text[name_off .. +name_len]`)
//       text op 46 -> `semantic[arg1]` href slice
//                     `text_buf[href_off .. +href_len]`
//   Text ops 45-46 are the next free slots after text op 44
//   (node text, batch 74); text ops 0-44 keep their exact
//   semantics (pinned by the batch-16..74 judges and re-pinned
//   here for text op 0 (title binding leg) and the numeric ops
//   0/8/61/175-184). An out-of-range index answers "" (the count
//   op 8 distinguishes a live zero-length slice from a closed
//   document); an unknown doc_id answers ""; an unknown op
//   answers ""; none of the two mutates either engine (reading
//   a slice writes nothing — in particular the reads never
//   `ensure_semantic`-build, so a freshly loaded document
//   nobody has built yet answers "" at every index). The trusted
//   host API only: no `__hk_*` prim exposes
//   `hokka_doc_state_op_text` (#19, grep-verified in
//   host/js_prims.c).
//
// WHAT
//   Loads disjoint documents side by side (page: title
//   `page-semtext`, h1 `PageHead`, p `Page words here.`, link
//   `PageLink` href `https://example.test/page-link`, button
//   `PageBtn`; chrome: title `chrome-semtext`, h2 `ChromeHead`,
//   p `Chrome words here.`, link `ChromeLink` href
//   `https://example.test/chrome-link`, no button), builds each
//   document's Semantic IR via the routed op-8 count (fixture
//   setup — the slice reads themselves never build), then
//   requires, from EITHER selection:
//   - text ops 45-46 name each document's bytes exactly, found by
//     scanning each document's records (projection order is
//     verified by role word, never assumed for names) — and no
//     page slice equals a chrome slice or vice versa (no page
//     record's name is `ChromeHead`/`ChromeLink`/`Chrome words
//     here.`/`chrome-semtext`, no chrome record's name is the
//     page mirror; no page href is the chrome URL or vice versa).
//     Record 0's name is its own document's title (the text_buf
//     leg of the dual-arena rule); the heading/link/button
//     records' names sit in `sem_text` (the other leg);
//   - the slices agree with the range words the batch-66 record
//     reads carry (name_off/len ops 181-182, href_off/len ops
//     183-184 — lengths equal the fixture strings; a non-link
//     record's href_off/href_len stamp 0/0 and its href slice
//     answers "") and with the selection-bound answers where
//     they exist (`hokka_semantic_json` under each document's
//     own selection carries that document's names/href and not
//     the other document's);
//   - selection-independent: the same slices read identically
//     from either selection, and each document's own title
//     (text op 0) names only itself;
//   - pure-read control: on a FRESH load (no build yet) text ops
//     45-46 answer "" at every index and build nothing (op 61
//     still 0); on a built document repeated slice reads move
//     no slice, no record count, arena length, node count, or
//     accounted bytes in either engine;
//   - `dom_reset` (routed LIFE_RESET) clears `semantic` and
//     `sem_text`/`text_buf` in the NAMED document only: ops
//     45-46 answer "" at every index there (count op 8 pinned
//     0 — the PURE probe, never the building op), while the
//     other document pins exactly. Reloads re-project on the
//     next op-8 build in that document only (mirror image);
//   - legacy pin: numeric ops 0/8/61/175-184 and text op 0 stand
//     untouched; unknown doc_id / unknown text op (999) /
//     out-of-range index answer "" and mutate nothing (all
//     slices, counts and both accounted bytes pinned across the
//     refusals); no `__hk_*` prim exposes
//     `hokka_doc_state_op_text` (#19, grep-verified).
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

// Batch-16/49/66 pinned reads re-pinned here (legacy pin leg):
// 0 nodes, 8 semantic count (BUILDS), 61 sem_text bytes.
#define DOC_NODE_COUNT     0u
#define DOC_SEMANTIC_COUNT 8u
#define DOC_SEM_TEXT       61u

// Batch-66 SemanticNode range words re-pinned here (range pin leg).
#define DOC_SEM_ROLE     175u
#define DOC_SEM_LEVEL    176u
#define DOC_SEM_NAME_LEN 182u
#define DOC_SEM_HREF_LEN 184u

// Batch-16 text op pinned here (title binding leg).
#define DOC_TEXT_TITLE 0u

// Batch-75 semantic slices: 45 name, 46 href.
#define DOC_TEXT_SEM_NAME 45u
#define DOC_TEXT_SEM_HREF 46u

// A11yRole declaration-order words (core/types.goose).
#define ROLE_ENGINE  0u
#define ROLE_HEADING 1u
#define ROLE_LINK    10u
#define ROLE_BUTTON  11u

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

// True when text op `op`'s slice of record `idx` in `doc_id`
// byte-equals `want` (the batch-70..74 slice_is shape).
static int slice_is(uint32_t op, uint32_t doc_id, uint32_t idx,
                    const char *want) {
    int64_t len = -1;
    const uint8_t *slice =
        hokka_doc_state_op_text(op, doc_id, idx, slice_of(""), &len);
    size_t want_len = strlen(want);
    if (len < 0 || (size_t)len != want_len) { return 0; }
    if (want_len == 0) { return 1; }
    return slice && memcmp(slice, want, want_len) == 0;
}

// True when some record in `doc_id` answers `want` on text op
// `op`, scanning the family count (op `count_op`) records; on
// success stores the record index in `*found_idx`. The scan
// bounds at the count, so it never reads out of range. NOTE: the
// count op used for semantic scans (8) BUILDS the IR — callers
// scan only after an explicit setup build, and the pure-read
// legs probe op 61 / named slices without ever asking op 8.
static int slice_exists(uint32_t doc_id, uint32_t op, uint32_t count_op,
                        const char *want, uint32_t *found_idx) {
    uint64_t count = hokka_doc_state_op(count_op, doc_id, 0, 0, 0);
    for (uint64_t i = 0; i < count; i++) {
        if (slice_is(op, doc_id, (uint32_t)i, want)) {
            if (found_idx) { *found_idx = (uint32_t)i; }
            return 1;
        }
    }
    return 0;
}

// True when record `idx`'s semantic-name slice (text op 45) in
// `doc_id` byte-equals `want`.
static int sem_name_is(uint32_t doc_id, uint32_t idx, const char *want) {
    return slice_is(DOC_TEXT_SEM_NAME, doc_id, idx, want);
}

// True when record `idx`'s semantic-href slice (text op 46) in
// `doc_id` byte-equals `want`.
static int sem_href_is(uint32_t doc_id, uint32_t idx, const char *want) {
    return slice_is(DOC_TEXT_SEM_HREF, doc_id, idx, want);
}

// Copies a core text slice into a NUL-terminated buffer ("" when
// empty); the slice may contain no terminator, so copy exactly
// `len` bytes.
static void slice_copy(const uint8_t *ptr, int64_t len, char *out,
                       size_t cap) {
    if (ptr == NULL || len <= 0 || cap == 0) {
        if (cap > 0) { out[0] = '\0'; }
        return;
    }
    size_t n = (size_t)len;
    if (n >= cap) { n = cap - 1; }
    memcpy(out, ptr, n);
    out[n] = '\0';
}

// Disjoint fixtures (probe-verified, batch 66 shape): each document
// carries its own title (record-0 name in text_buf), its own
// heading text, paragraph text, link text + href, and (page only)
// a button. Names/URLs are unique per document so cross-document
// absence is checkable by scanning.
static const char kPageHtml[] =
    "<!doctype html><html lang=en><head><title>page-semtext</title></head><body>"
    "<h1>PageHead</h1><p>Page words here.</p>"
    "<a href=\"https://example.test/page-link\">PageLink</a>"
    "<button>PageBtn</button>"
    "</body></html>";
static const char kChromeHtml[] =
    "<!doctype html><html lang=en><head><title>chrome-semtext</title></head><body>"
    "<h2>ChromeHead</h2><p>Chrome words here.</p>"
    "<a href=\"https://example.test/chrome-link\">ChromeLink</a>"
    "</body></html>";

static const char kPageTitle[] = "page-semtext";
static const char kChromeTitle[] = "chrome-semtext";
static const char kPageHref[] = "https://example.test/page-link";
static const char kChromeHref[] = "https://example.test/chrome-link";

// Found record indices (filled in leg 1; reused by later legs).
static uint32_t g_page_head_record, g_page_link_record, g_page_button_record;
static uint32_t g_chrome_head_record, g_chrome_link_record;

// First record index in `doc_id` with the given role word, or -1.
// `count` comes from a prior setup build (op 8 asked explicitly).
static int find_role(uint32_t doc_id, uint64_t count, uint64_t role) {
    for (uint64_t i = 0; i < count; i++) {
        if (hokka_doc_state_op(DOC_SEM_ROLE, doc_id, (uint32_t)i, 0, 0) == role) {
            return (int)i;
        }
    }
    return -1;
}

int main(int argc, char **argv) {
    goose_init(argc, argv);
    const char *page_path = (argc > 1) ? argv[1] : "fixtures/welcome.html";
    (void)page_path;

    uint64_t page_count = 0, chrome_count = 0;

    // 1. Page and chrome side by side (legacy loads under each
    //    selection — fixture setup), then the routed op-8 builds
    //    project each document's Semantic IR (setup only; the
    //    slice reads themselves never build). Text ops 45-46
    //    name each document's bytes exactly; presence is proven
    //    by scanning (projection order never assumed for names),
    //    and the batch-66 range words on each found record agree
    //    with the slices. Cross-document absence is pinned both
    //    ways. Record 0 pins the text_buf (title) leg; the
    //    heading/link/button records pin the sem_text leg.
    {
        (void)hokka_doc_select(DOC_PAGE);
        check(legacy_load(kPageHtml) > 0, "page loads (setup)");
        (void)hokka_doc_select(DOC_CHROME);
        check(legacy_load(kChromeHtml) > 0, "chrome loads (setup)");
        (void)hokka_doc_select(DOC_PAGE);
        check(hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) > 0 &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) > 0,
              "both documents carry nodes (setup pins)");
        // Pure-read pre-build probe: fresh loads answer "" without
        // building (op 61 still 0 in both engines).
        check(sem_name_is(DOC_PAGE, 0, "") && sem_name_is(DOC_CHROME, 0, "") &&
              sem_href_is(DOC_PAGE, 0, "") && sem_href_is(DOC_CHROME, 0, "") &&
              hokka_doc_state_op(DOC_SEM_TEXT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_SEM_TEXT, DOC_CHROME, 0, 0, 0) == 0,
              "fresh loads: text ops 45-46 answer empty, sem_text still 0 (pure reads build nothing)");
        page_count = hokka_doc_state_op(DOC_SEMANTIC_COUNT, DOC_PAGE, 0, 0, 0);
        chrome_count = hokka_doc_state_op(DOC_SEMANTIC_COUNT, DOC_CHROME, 0, 0, 0);
        check(page_count > 0 && chrome_count > 0 &&
              hokka_doc_state_op(DOC_SEM_TEXT, DOC_PAGE, 0, 0, 0) > 0 &&
              hokka_doc_state_op(DOC_SEM_TEXT, DOC_CHROME, 0, 0, 0) > 0,
              "routed op-8 builds project both documents (setup)");
        check(sem_name_is(DOC_PAGE, 0, kPageTitle) &&
              sem_name_is(DOC_CHROME, 0, kChromeTitle) &&
              sem_href_is(DOC_PAGE, 0, "") && sem_href_is(DOC_CHROME, 0, ""),
              "record-0 names are each document's title (text_buf leg); hrefs empty");
        {
            int page_head = find_role(DOC_PAGE, page_count, ROLE_HEADING);
            int chrome_head = find_role(DOC_CHROME, chrome_count, ROLE_HEADING);
            int page_link = find_role(DOC_PAGE, page_count, ROLE_LINK);
            int chrome_link = find_role(DOC_CHROME, chrome_count, ROLE_LINK);
            int page_button = find_role(DOC_PAGE, page_count, ROLE_BUTTON);
            int chrome_button = find_role(DOC_CHROME, chrome_count, ROLE_BUTTON);
            check(page_head > 0 && chrome_head > 0 && page_link > 0 &&
                  chrome_link > 0 && page_button > 0 && chrome_button < 0,
                  "heading/link/button records found by role (setup pins)");
            if (page_head > 0 && chrome_head > 0 && page_link > 0 &&
                chrome_link > 0 && page_button > 0) {
                g_page_head_record = (uint32_t)page_head;
                g_page_link_record = (uint32_t)page_link;
                g_page_button_record = (uint32_t)page_button;
                g_chrome_head_record = (uint32_t)chrome_head;
                g_chrome_link_record = (uint32_t)chrome_link;
            }
        }
        check(sem_name_is(DOC_PAGE, g_page_head_record, "PageHead") &&
              sem_name_is(DOC_PAGE, g_page_link_record, "PageLink") &&
              sem_name_is(DOC_PAGE, g_page_button_record, "PageBtn") &&
              sem_name_is(DOC_CHROME, g_chrome_head_record, "ChromeHead") &&
              sem_name_is(DOC_CHROME, g_chrome_link_record, "ChromeLink"),
              "heading/link/button names name each document's fixtures exactly");
        check(slice_exists(DOC_PAGE, DOC_TEXT_SEM_NAME, DOC_SEMANTIC_COUNT,
                           "Page words here.", NULL) &&
              slice_exists(DOC_CHROME, DOC_TEXT_SEM_NAME, DOC_SEMANTIC_COUNT,
                           "Chrome words here.", NULL),
              "paragraph names name each document's text exactly");
        check(sem_href_is(DOC_PAGE, g_page_link_record, kPageHref) &&
              sem_href_is(DOC_CHROME, g_chrome_link_record, kChromeHref) &&
              sem_href_is(DOC_PAGE, g_page_head_record, "") &&
              sem_href_is(DOC_PAGE, g_page_button_record, "") &&
              sem_href_is(DOC_CHROME, g_chrome_head_record, ""),
              "link hrefs name each document's URL exactly; non-links answer empty");
        {
            uint64_t page_name_len = hokka_doc_state_op(
                DOC_SEM_NAME_LEN, DOC_PAGE, g_page_head_record, 0, 0);
            uint64_t page_href_len = hokka_doc_state_op(
                DOC_SEM_HREF_LEN, DOC_PAGE, g_page_link_record, 0, 0);
            uint64_t chrome_name_len = hokka_doc_state_op(
                DOC_SEM_NAME_LEN, DOC_CHROME, 0, 0, 0);
            uint64_t chrome_href_len = hokka_doc_state_op(
                DOC_SEM_HREF_LEN, DOC_CHROME, g_chrome_link_record, 0, 0);
            check(page_name_len == strlen("PageHead") &&
                  page_href_len == strlen(kPageHref) &&
                  chrome_name_len == strlen(kChromeTitle) &&
                  chrome_href_len == strlen(kChromeHref),
                  "batch-66 range words agree with the slices (legacy pin)");
        }
        {
            // Selection-bound cross-check (fixture verification
            // only): semantic JSON under each document's own
            // selection carries its own names/href, not the
            // other's. The named slices above must own the same
            // bytes (checked directly, not via JSON).
            char json_buf[4096];
            int64_t jlen = 0;
            const uint8_t *page_json = hokka_semantic_json(&jlen);
            slice_copy(page_json, jlen, json_buf, sizeof(json_buf));
            int page_json_ok =
                strstr(json_buf, "\"PageHead\"") != NULL &&
                strstr(json_buf, "\"PageLink\"") != NULL &&
                strstr(json_buf, kPageHref) != NULL &&
                strstr(json_buf, "\"ChromeHead\"") == NULL &&
                strstr(json_buf, kChromeHref) == NULL;
            (void)hokka_doc_select(DOC_CHROME);
            jlen = 0;
            const uint8_t *chrome_json = hokka_semantic_json(&jlen);
            slice_copy(chrome_json, jlen, json_buf, sizeof(json_buf));
            int chrome_json_ok =
                strstr(json_buf, "\"ChromeHead\"") != NULL &&
                strstr(json_buf, "\"ChromeLink\"") != NULL &&
                strstr(json_buf, kChromeHref) != NULL &&
                strstr(json_buf, "\"PageHead\"") == NULL &&
                strstr(json_buf, kPageHref) == NULL;
            (void)hokka_doc_select(DOC_PAGE);
            check(page_json_ok && chrome_json_ok &&
                  sem_name_is(DOC_PAGE, g_page_head_record, "PageHead") &&
                  sem_href_is(DOC_CHROME, g_chrome_link_record, kChromeHref),
                  "selection-bound JSON owns the same bytes the named slices answer");
        }
        check(!slice_exists(DOC_PAGE, DOC_TEXT_SEM_NAME, DOC_SEMANTIC_COUNT,
                            "ChromeHead", NULL) &&
              !slice_exists(DOC_PAGE, DOC_TEXT_SEM_NAME, DOC_SEMANTIC_COUNT,
                            "ChromeLink", NULL) &&
              !slice_exists(DOC_PAGE, DOC_TEXT_SEM_NAME, DOC_SEMANTIC_COUNT,
                            "Chrome words here.", NULL) &&
              !slice_exists(DOC_PAGE, DOC_TEXT_SEM_NAME, DOC_SEMANTIC_COUNT,
                            kChromeTitle, NULL) &&
              !slice_exists(DOC_PAGE, DOC_TEXT_SEM_HREF, DOC_SEMANTIC_COUNT,
                            kChromeHref, NULL) &&
              !slice_exists(DOC_CHROME, DOC_TEXT_SEM_NAME, DOC_SEMANTIC_COUNT,
                            "PageHead", NULL) &&
              !slice_exists(DOC_CHROME, DOC_TEXT_SEM_NAME, DOC_SEMANTIC_COUNT,
                            "PageLink", NULL) &&
              !slice_exists(DOC_CHROME, DOC_TEXT_SEM_NAME, DOC_SEMANTIC_COUNT,
                            kPageTitle, NULL) &&
              !slice_exists(DOC_CHROME, DOC_TEXT_SEM_HREF, DOC_SEMANTIC_COUNT,
                            kPageHref, NULL),
              "cross-document absence: no record carries the other document's name or href");
    }

    // 2. Slice binding + selection independence: each document's
    //    own title (text op 0, read in the named document) names
    //    only itself; the slices read identically from either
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
        check(sem_name_is(DOC_PAGE, 0, kPageTitle) &&
              sem_name_is(DOC_PAGE, g_page_head_record, "PageHead") &&
              sem_href_is(DOC_PAGE, g_page_link_record, kPageHref) &&
              sem_name_is(DOC_CHROME, g_chrome_link_record, "ChromeLink"),
              "slices identical from chrome selection (selection-independent)");
        (void)hokka_doc_select(DOC_PAGE);
        check(sem_name_is(DOC_CHROME, 0, kChromeTitle) &&
              sem_href_is(DOC_CHROME, g_chrome_link_record, kChromeHref) &&
              sem_name_is(DOC_PAGE, g_page_button_record, "PageBtn"),
              "slices identical from page selection (selection-independent)");
    }

    // 3. Pure-read control: repeated slice reads move no slice,
    //    record count, arena length, node count, or accounted
    //    bytes in either engine. (Counts re-read via op 8 here
    //    only because the IR already stands built — a rebuild
    //    would re-project identical records; the no-build
    //    property itself is pinned pre-build in leg 1.)
    {
        uint64_t page_nodes0 = hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0);
        uint64_t chrome_nodes0 = hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0);
        uint64_t page_semtext0 = hokka_doc_state_op(DOC_SEM_TEXT, DOC_PAGE, 0, 0, 0);
        uint64_t chrome_semtext0 = hokka_doc_state_op(DOC_SEM_TEXT, DOC_CHROME, 0, 0, 0);
        uint64_t page_bytes0 = hokka_ledger_doc_bytes(DOC_PAGE);
        uint64_t chrome_bytes0 = hokka_ledger_doc_bytes(DOC_CHROME);
        (void)sem_name_is(DOC_PAGE, g_page_head_record, "PageHead");
        (void)sem_href_is(DOC_PAGE, g_page_link_record, kPageHref);
        (void)sem_name_is(DOC_CHROME, 0, kChromeTitle);
        check(sem_name_is(DOC_PAGE, g_page_head_record, "PageHead") &&
              sem_href_is(DOC_PAGE, g_page_link_record, kPageHref) &&
              sem_name_is(DOC_CHROME, g_chrome_link_record, "ChromeLink") &&
              hokka_doc_state_op(DOC_SEM_TEXT, DOC_PAGE, 0, 0, 0) == page_semtext0 &&
              hokka_doc_state_op(DOC_SEM_TEXT, DOC_CHROME, 0, 0, 0) == chrome_semtext0 &&
              hokka_doc_state_op(DOC_SEMANTIC_COUNT, DOC_PAGE, 0, 0, 0) == page_count &&
              hokka_doc_state_op(DOC_SEMANTIC_COUNT, DOC_CHROME, 0, 0, 0) == chrome_count &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) == page_nodes0 &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) == chrome_nodes0 &&
              hokka_ledger_doc_bytes(DOC_PAGE) == page_bytes0 &&
              hokka_ledger_doc_bytes(DOC_CHROME) == chrome_bytes0,
              "repeated slice reads never mutate slices, counts, bytes or nodes");
    }

    // 4. `dom_reset` (routed LIFE_RESET) clears `semantic`,
    //    `sem_text` and `text_buf` in the NAMED document only:
    //    text ops 45-46 answer "" at every index there (record
    //    count 0 — probed PURELY via op 61 == 0 and the empty
    //    slices, never via the building op 8), while the other
    //    document pins exactly. Reloads re-project on the next
    //    op-8 build in that document only. Mirror image.
    {
        (void)hokka_doc_select(DOC_PAGE);
        uint64_t w = hokka_doc_lifecycle_op(LIFE_RESET, DOC_PAGE, 0, 0, 0);
        check(w == 1, "routed page RESET return stays 1 (pinned)");
        check(hokka_doc_state_op(DOC_SEM_TEXT, DOC_PAGE, 0, 0, 0) == 0 &&
              sem_name_is(DOC_PAGE, 0, "") &&
              sem_name_is(DOC_PAGE, 7, "") &&
              sem_href_is(DOC_PAGE, 0, "") &&
              sem_href_is(DOC_PAGE, 7, "") &&
              sem_name_is(DOC_PAGE, g_page_head_record, ""),
              "page closed: no records, slices answer empty (sem_text 0, pure probe)");
        check(sem_name_is(DOC_CHROME, 0, kChromeTitle) &&
              sem_name_is(DOC_CHROME, g_chrome_head_record, "ChromeHead") &&
              sem_href_is(DOC_CHROME, g_chrome_link_record, kChromeHref),
              "page reset leaves chrome slices pinned");
        check(legacy_load(kPageHtml) > 0, "page reloads (setup)");
        page_count = hokka_doc_state_op(DOC_SEMANTIC_COUNT, DOC_PAGE, 0, 0, 0);
        {
            int reloaded_head = find_role(DOC_PAGE, page_count, ROLE_HEADING);
            int reloaded_link = find_role(DOC_PAGE, page_count, ROLE_LINK);
            check(page_count > 0 && reloaded_head > 0 && reloaded_link > 0 &&
                  sem_name_is(DOC_PAGE, 0, kPageTitle) &&
                  sem_name_is(DOC_PAGE, (uint32_t)reloaded_head, "PageHead") &&
                  sem_href_is(DOC_PAGE, (uint32_t)reloaded_link, kPageHref),
                  "reloaded page re-projects fresh slices in that document only");
            if (reloaded_head > 0 && reloaded_link > 0) {
                g_page_head_record = (uint32_t)reloaded_head;
                g_page_link_record = (uint32_t)reloaded_link;
            }
        }
        check(sem_name_is(DOC_CHROME, g_chrome_head_record, "ChromeHead") &&
              sem_href_is(DOC_CHROME, g_chrome_link_record, kChromeHref),
              "page reload leaves chrome slices pinned");

        (void)hokka_doc_select(DOC_CHROME);
        w = hokka_doc_lifecycle_op(LIFE_RESET, DOC_CHROME, 0, 0, 0);
        check(w == 1, "routed chrome RESET return stays 1 (pinned)");
        check(hokka_doc_state_op(DOC_SEM_TEXT, DOC_CHROME, 0, 0, 0) == 0 &&
              sem_name_is(DOC_CHROME, 0, "") &&
              sem_href_is(DOC_CHROME, 0, "") &&
              sem_name_is(DOC_CHROME, g_chrome_head_record, ""),
              "chrome closed: no records, slices answer empty (sem_text 0, pure probe)");
        check(sem_name_is(DOC_PAGE, 0, kPageTitle) &&
              sem_name_is(DOC_PAGE, g_page_head_record, "PageHead") &&
              sem_href_is(DOC_PAGE, g_page_link_record, kPageHref),
              "chrome reset leaves page slices pinned");
        check(legacy_load(kChromeHtml) > 0, "chrome reloads (setup)");
        chrome_count = hokka_doc_state_op(DOC_SEMANTIC_COUNT, DOC_CHROME, 0, 0, 0);
        {
            int reloaded_head = find_role(DOC_CHROME, chrome_count, ROLE_HEADING);
            int reloaded_link = find_role(DOC_CHROME, chrome_count, ROLE_LINK);
            check(chrome_count > 0 && reloaded_head > 0 && reloaded_link > 0 &&
                  sem_name_is(DOC_CHROME, 0, kChromeTitle) &&
                  sem_name_is(DOC_CHROME, (uint32_t)reloaded_head, "ChromeHead") &&
                  sem_href_is(DOC_CHROME, (uint32_t)reloaded_link, kChromeHref),
                  "reloaded chrome re-projects fresh slices in that document only");
            if (reloaded_head > 0 && reloaded_link > 0) {
                g_chrome_head_record = (uint32_t)reloaded_head;
                g_chrome_link_record = (uint32_t)reloaded_link;
            }
        }
        check(sem_name_is(DOC_PAGE, g_page_head_record, "PageHead"),
              "chrome reload leaves page slices pinned");
        (void)hokka_doc_select(DOC_PAGE);
    }

    // 5. Legacy pin + refusals: numeric ops 0/8/61/175-184 and
    //    text op 0 stand untouched (re-pinned in legs 1/2/4);
    //    unknown doc_id answers "" for both slice ops, an
    //    unknown text op (999) answers "" from either document,
    //    a far-out-of-range index answers ""; none of the
    //    refusals mutates anything (all slices, counts and both
    //    accounted bytes pinned across them).
    {
        uint64_t page_nodes = hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0);
        uint64_t chrome_nodes = hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0);
        uint64_t page_semtext = hokka_doc_state_op(DOC_SEM_TEXT, DOC_PAGE, 0, 0, 0);
        uint64_t chrome_semtext = hokka_doc_state_op(DOC_SEM_TEXT, DOC_CHROME, 0, 0, 0);
        uint64_t page_bytes = hokka_ledger_doc_bytes(DOC_PAGE);
        uint64_t chrome_bytes = hokka_ledger_doc_bytes(DOC_CHROME);
        check(page_nodes > 0 && chrome_nodes > 0 && page_semtext > 0 &&
              chrome_semtext > 0 &&
              hokka_doc_state_op(DOC_SEM_ROLE, DOC_PAGE, 0, 0, 0) == ROLE_ENGINE &&
              hokka_doc_state_op(DOC_SEM_ROLE, DOC_CHROME, 0, 0, 0) == ROLE_ENGINE,
              "batch-16/49/66 pinned reads stand (counts, arena lengths, record 0)");
        check(sem_name_is(DOC_UNKNOWN, 0, "") &&
              sem_href_is(DOC_UNKNOWN, 0, ""),
              "text ops 45-46 with unknown doc_id answer empty");
        check(slice_is(999, DOC_PAGE, 0, "") &&
              slice_is(999, DOC_CHROME, 0, ""),
              "unknown text op 999 answers empty from either document");
        check(sem_name_is(DOC_PAGE, 4242, "") &&
              sem_href_is(DOC_PAGE, 4242, "") &&
              sem_name_is(DOC_CHROME, 4242, "") &&
              sem_href_is(DOC_CHROME, 4242, ""),
              "far-out-of-range index answers empty slices");
        check(sem_name_is(DOC_PAGE, g_page_head_record, "PageHead") &&
              sem_href_is(DOC_CHROME, g_chrome_link_record, kChromeHref) &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) == page_nodes &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) == chrome_nodes &&
              hokka_doc_state_op(DOC_SEM_TEXT, DOC_PAGE, 0, 0, 0) == page_semtext &&
              hokka_doc_state_op(DOC_SEM_TEXT, DOC_CHROME, 0, 0, 0) == chrome_semtext &&
              hokka_ledger_doc_bytes(DOC_PAGE) == page_bytes &&
              hokka_ledger_doc_bytes(DOC_CHROME) == chrome_bytes,
              "unknown-doc/op/index slice reads mutate no slices, counts, bytes or nodes");
    }

    printf("RESULT %s\n", g_fail ? "FAIL" : "PASS");
    return g_fail ? 1 : 0;
}
