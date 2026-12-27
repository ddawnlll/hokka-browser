// ============================================================================
// judges/multidoc/sem_doc_id_test.c — every Semantic IR node names its document
// ============================================================================
//
// WHY
//   #206 stage 2: Scene IR items already carry `doc_id` (batch 5) so a host
//   can compose both documents in one frame, and nodes/attributes report
//   theirs (batch 7), but Semantic IR nodes do not. A platform accessibility
//   bridge consuming both documents' semantic JSON cannot tell a page node
//   from a chrome node without trusting which document was selected when it
//   fetched the snapshot — the same defect the earlier batches fixed.
//
// WHAT
//   Loads a page and a chrome document side by side, then requires every
//   node in each document's `hokka_semantic_json()` to carry that document's
//   id: page nodes `"doc_id": 0`, chrome nodes `"doc_id": 1`. The check
//   parses the emitted JSON text (no struct member is asserted), so it pins
//   the observable contract a bridge actually consumes. Both documents are
//   re-read after the other loads: switching selection must not restamp the
//   surviving document's nodes.
//
// WHERE
//   `make multidoc-test` ──builds/runs──▶ this test ──▶ core exports
//
// INVARIANTS
//   - Judge and implementation change in separate commits [M:I10].
//   - Exit 0 = PASS; every failed check prints one line and exits 1.
//
// MONOGRAPH   [M:I10] [M:I9] [M:I1] [M:HANDLE]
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

// Loads `html` into the selected document at a 1024 px viewport.
static uint32_t load_frame(const char *html, int64_t len) {
    hokka_doc_reset();
    sl_u8 text = { (uint8_t *)html, len };
    return hokka_load_html(text, 1024.0f);
}

static const char kChromeHtml[] =
    "<!doctype html><html><head><style>"
    "body{margin:0;font:13px sans-serif;background:#202124;color:#e8eaed}"
    "nav{display:flex;gap:8px;padding:6px}button{padding:2px 8px}"
    "</style></head><body><nav><button id=back>Back</button>"
    "<button id=fwd>Forward</button><input id=addr value=\"hokka://chrome\">"
    "<span id=tab>Tab 1</span></nav></body></html>";

// True when every semantic node of the selected document carries
// `"doc_id": <want>`: the JSON must mention it, must never mention the
// other document's id, and the semantic node count must be positive.
static int semantic_carries_only(uint32_t want) {
    int64_t len = 0;
    const uint8_t *json = hokka_semantic_json(&len);
    if (!json || len <= 0) return 0;
    char *text = (char *)malloc((size_t)len + 1);
    if (!text) return 0;
    memcpy(text, json, (size_t)len);
    text[len] = '\0';

    char needle[32];
    uint32_t other = (want == DOC_PAGE) ? DOC_CHROME : DOC_PAGE;
    char other_needle[32];
    snprintf(needle, sizeof(needle), "\"doc_id\": %u", want);
    snprintf(other_needle, sizeof(other_needle), "\"doc_id\": %u", other);

    int mentions_want = strstr(text, needle) != NULL;
    int mentions_other = strstr(text, other_needle) != NULL;
    int nodes = (int)hokka_semantic_count();
    free(text);
    return mentions_want && !mentions_other && nodes > 0;
}

int main(int argc, char **argv) {
    goose_init(argc, argv);
    const char *page_path = (argc > 1) ? argv[1] : "fixtures/welcome.html";

    FILE *page_file = fopen(page_path, "rb");
    if (!page_file) { fprintf(stderr, "missing %s\n", page_path); return 2; }
    fseek(page_file, 0, SEEK_END);
    long page_len = ftell(page_file);
    fseek(page_file, 0, SEEK_SET);
    char *page_html = (char *)malloc((size_t)page_len);
    if (!page_html || fread(page_html, 1, (size_t)page_len, page_file) != (size_t)page_len) {
        fclose(page_file); return 2;
    }
    fclose(page_file);

    // 1. The page alone: every semantic node names DOC_PAGE.
    check(load_frame(page_html, page_len) > 0, "page renders");
    check(semantic_carries_only(DOC_PAGE), "every page semantic node carries doc_id 0");

    // 2. The chrome document next to it: every semantic node names
    //    DOC_CHROME (the discriminating leg; 0 is the zero default).
    check(hokka_doc_select(DOC_CHROME) == DOC_PAGE, "select chrome returns previous doc");
    check(load_frame(kChromeHtml, (int64_t)sizeof(kChromeHtml) - 1) > 0, "chrome renders");
    check(semantic_carries_only(DOC_CHROME), "every chrome semantic node carries doc_id 1");

    // 3. Identity survives switching: the page snapshot still names the
    //    page after chrome loaded, and vice versa.
    hokka_doc_select(DOC_PAGE);
    check(semantic_carries_only(DOC_PAGE), "page semantic nodes still carry doc_id 0 after chrome");
    hokka_doc_select(DOC_CHROME);
    check(semantic_carries_only(DOC_CHROME), "chrome semantic nodes still carry doc_id 1 after page");

    free(page_html);
    if (g_fail) return 1;
    printf("sem_doc_id (#206) PASS: page semantic nodes doc_id 0, chrome semantic nodes doc_id 1\n");
    return 0;
}
