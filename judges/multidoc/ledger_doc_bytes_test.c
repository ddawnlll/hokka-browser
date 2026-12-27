// ============================================================================
// judges/multidoc/ledger_doc_bytes_test.c — the ledger reports per document
// ============================================================================
//
// WHY
//   #206 stage 3: closing a document must be auditable per document. Today
//   `hokka_ledger_json()` merges chrome bytes into the page ledger only
//   when the page is selected (`browser_ui_bytes` returns 0 for chrome),
//   and there is no way to ask what one document alone holds without
//   switching selection and trusting the merged total. A host trimming
//   memory on close needs per-document bytes it can record before/after.
//
// WHAT
//   Loads a page and a chrome document side by side, then checks
//   `hokka_ledger_doc_bytes(doc)`: the live document reports > 0, the
//   other document reports > 0 while it holds content, and after
//   `hokka_doc_reset()` (close) the closed document reports exactly 0
//   while the survivor's bytes are unchanged. A never-loaded document
//   and an out-of-range id also report 0. `hokka_ledger_json()` must
//   carry `"page_bytes"` and `"browser_ui_bytes"` with the same values
//   from either selection (chrome bytes are charged to the page ledger
//   only, never double-counted: the chrome-selected ledger reports
//   `browser_ui_bytes` 0 and carries its own bytes via the API).
//
// WHERE
//   `make multidoc-test` ──builds/runs──▶ this test ──▶ core exports
//
// INVARIANTS
//   - Judge and implementation change in separate commits [M:I10].
//   - Exit 0 = PASS; every failed check prints one line and exits 1.
//
// MONOGRAPH   [M:I10] [M:HOKKA_LEDGER] [M:I1] [M:I9]
// ============================================================================
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "hokka_core.h"

#define DOC_PAGE   0u
#define DOC_CHROME 1u

static int g_fail = 0;

// Records one failed check.
static void check(int ok, const char *what) {
    if (!ok) { printf("FAIL %s\n", what); g_fail = 1; }
}

// Finds `"key": <number>` in ledger JSON text; returns -1 when absent.
static int64_t json_number(const char *text, const char *key) {
    char needle[64];
    snprintf(needle, sizeof(needle), "\"%s\":", key);
    const char *hit = strstr(text, needle);
    if (!hit) return -1;
    return strtoll(hit + strlen(needle), NULL, 10);
}

// Copies the selected document's ledger JSON into a NUL-terminated buffer.
static char *ledger_text(void) {
    int64_t n = 0;
    const uint8_t *s = hokka_ledger_json(&n);
    char *text = (char *)malloc((size_t)n + 1);
    if (!text) return NULL;
    memcpy(text, s, (size_t)n);
    text[n] = '\0';
    return text;
}

// Loads `html` into the selected document at a 1024 px viewport.
static uint32_t load(const char *html, int64_t len) {
    hokka_doc_reset();
    sl_u8 s = { (uint8_t *)html, len };
    return hokka_load_html(s, 1024.0f);
}

static const char kChrome[] =
    "<!doctype html><html><head><style>"
    "body{margin:0;font:13px sans-serif;background:#202124;color:#e8eaed}"
    "nav{display:flex;gap:8px;padding:6px}button{padding:2px 8px}"
    "</style></head><body><nav><button id=back>Back</button>"
    "<button id=fwd>Forward</button><input id=addr value=\"hokka://chrome\">"
    "<span id=tab>Tab 1</span></nav></body></html>";

int main(int argc, char **argv) {
    goose_init(argc, argv);
    const char *page_path = (argc > 1) ? argv[1] : "fixtures/welcome.html";

    FILE *f = fopen(page_path, "rb");
    if (!f) { fprintf(stderr, "missing %s\n", page_path); return 2; }
    fseek(f, 0, SEEK_END);
    long plen = ftell(f);
    fseek(f, 0, SEEK_SET);
    char *page = (char *)malloc((size_t)plen);
    if (!page || fread(page, 1, (size_t)plen, f) != (size_t)plen) { fclose(f); return 2; }
    fclose(f);

    /* Before anything loads, both documents are empty. */
    check(hokka_ledger_doc_bytes(DOC_PAGE) == 0, "fresh page document reports 0 bytes");
    check(hokka_ledger_doc_bytes(DOC_CHROME) == 0, "fresh chrome document reports 0 bytes");
    check(hokka_ledger_doc_bytes(99) == 0, "out-of-range document reports 0 bytes");

    /* Load both documents side by side. */
    check(load(page, plen) > 0, "page renders");
    hokka_doc_select(DOC_CHROME);
    check(load(kChrome, (int64_t)sizeof(kChrome) - 1) > 0, "chrome renders");
    hokka_doc_select(DOC_PAGE);

    uint64_t page_bytes = hokka_ledger_doc_bytes(DOC_PAGE);
    uint64_t chrome_bytes = hokka_ledger_doc_bytes(DOC_CHROME);
    check(page_bytes > 0, "live page reports > 0 bytes");
    check(chrome_bytes > 0, "live chrome reports > 0 bytes from page selection");

    /* The JSON ledger carries both figures, whichever document is selected. */
    char *text = ledger_text();
    check(text && json_number(text, "page_bytes") == (int64_t)page_bytes,
          "page ledger JSON carries page_bytes");
    check(text && json_number(text, "browser_ui_bytes") == (int64_t)chrome_bytes,
          "page ledger JSON carries browser_ui_bytes");
    free(text);

    hokka_doc_select(DOC_CHROME);
    text = ledger_text();
    check(text && json_number(text, "page_bytes") == (int64_t)page_bytes,
          "chrome ledger JSON carries page_bytes");
    check(text && json_number(text, "browser_ui_bytes") == 0,
          "chrome ledger does not double-count its own bytes");
    free(text);
    hokka_doc_select(DOC_PAGE);

    /* Closing chrome reports 0 for chrome and leaves the page untouched. */
    hokka_doc_select(DOC_CHROME);
    hokka_doc_reset();
    check(hokka_ledger_doc_bytes(DOC_CHROME) == 0, "closed chrome reports 0 bytes");
    check(hokka_ledger_doc_bytes(DOC_PAGE) == page_bytes,
          "page bytes unchanged by chrome close");
    hokka_doc_select(DOC_PAGE);
    text = ledger_text();
    check(text && json_number(text, "browser_ui_bytes") == 0,
          "page ledger JSON reports closed chrome as 0");
    free(text);

    /* Closing the page reports 0 for the page; the survivor (reloaded) chrome
       still reports its own bytes. */
    hokka_doc_reset();
    check(hokka_ledger_doc_bytes(DOC_PAGE) == 0, "closed page reports 0 bytes");
    hokka_doc_select(DOC_CHROME);
    check(load(kChrome, (int64_t)sizeof(kChrome) - 1) > 0, "chrome reloads after page close");
    check(hokka_ledger_doc_bytes(DOC_CHROME) == chrome_bytes,
          "chrome bytes unchanged by page close");
    check(hokka_ledger_doc_bytes(DOC_PAGE) == 0, "page still closed after chrome reload");

    free(page);
    if (g_fail) return 1;
    printf("ledger_doc_bytes (#206) PASS: page=%llu chrome=%llu bytes, close returns 0\n",
           (unsigned long long)page_bytes, (unsigned long long)chrome_bytes);
    return 0;
}
