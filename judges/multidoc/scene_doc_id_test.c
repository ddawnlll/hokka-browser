// ============================================================================
// judges/multidoc/scene_doc_id_test.c — every Scene IR item names its document
// ============================================================================
//
// WHY
//   #206 stage 2: Scene IR items must carry `doc_id` so a host can compose
//   two documents in one frame. Today `hokka_scene_item()` returns items
//   with no document identity, so a host that batches page and chrome
//   items cannot tell them apart except by trusting which document was
//   selected when it fetched them.
//
// WHAT
//   Loads fixtures/welcome.html as the page (DOC_PAGE = 0) and a small
//   chrome document (DOC_CHROME = 1), then checks every item of each
//   document carries that document's id in `doc_id` (core/types.goose
//   SceneItem, exposed as `doc_id_g` in the generated header), through
//   both `hokka_scene_item()` and the `hokka_scene_json()` text. The
//   page carries 0 trivially by default, so the chrome leg (id 1) is the
//   discriminating one.
//
// WHERE
//   `make multidoc-test` ──builds/runs──▶ this test ──▶ core exports
//
// INVARIANTS
//   - Judge and implementation change in separate commits [M:I10].
//   - Exit 0 = PASS; every failed check prints one line and exits 1.
//
// MONOGRAPH   [M:I10] [M:I9] [M:I1]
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

// True when every scene item of the selected document carries `want`.
static int all_items_tagged(uint32_t want) {
    uint32_t n = hokka_scene_count();
    if (n == 0) return 0;
    for (uint32_t i = 0; i < n; i++) {
        SceneItem_g it = hokka_scene_item(i);
        if (it.doc_id_g != want) return 0;
    }
    return 1;
}

// True when the scene JSON mentions `"doc_id": <want>`.
static int json_mentions_doc_id(uint32_t want) {
    char needle[32];
    snprintf(needle, sizeof(needle), "\"doc_id\": %u", want);
    int64_t n = 0;
    const uint8_t *s = hokka_scene_json(&n);
    /* Copy to a NUL-terminated scratch: the export slice is not terminated. */
    char *text = (char *)malloc((size_t)n + 1);
    if (!text) return 0;
    memcpy(text, s, (size_t)n);
    text[n] = '\0';
    int found = strstr(text, needle) != NULL;
    free(text);
    return found;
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

    /* 1. The page: every item is tagged DOC_PAGE (0). */
    check(hokka_doc_current() == DOC_PAGE, "page is selected at start");
    check(load(page, plen) > 0, "page renders scene items");
    check(all_items_tagged(DOC_PAGE), "every page item carries doc_id 0");
    check(json_mentions_doc_id(DOC_PAGE), "page scene JSON carries doc_id 0");

    /* 2. The chrome document next to it: every item is tagged DOC_CHROME (1). */
    check(hokka_doc_select(DOC_CHROME) == DOC_PAGE, "select chrome returns previous doc");
    check(load(kChrome, (int64_t)sizeof(kChrome) - 1) > 0, "chrome renders scene items");
    check(all_items_tagged(DOC_CHROME), "every chrome item carries doc_id 1");
    check(json_mentions_doc_id(DOC_CHROME), "chrome scene JSON carries doc_id 1");

    /* 3. Back on the page, its items still carry the page id. */
    hokka_doc_select(DOC_PAGE);
    check(all_items_tagged(DOC_PAGE), "page items still carry doc_id 0 after chrome");

    free(page);
    if (g_fail) return 1;
    printf("scene_doc_id (#206) PASS: page items doc_id %u, chrome items doc_id %u\n",
           DOC_PAGE, DOC_CHROME);
    return 0;
}
