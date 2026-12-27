// ============================================================================
// judges/multidoc/node_doc_id_test.c — every node and attribute names its document
// ============================================================================
//
// WHY
//   #206 stage 1: `doc_id` must reach nodes, attributes and text ranges so a
//   variable number of documents (iframes, DOMParser) can share arrays told
//   apart by id. Today a host-side record built from DOM queries cannot ask
//   which document a node or attribute belongs to without trusting which
//   document was selected when it fetched it — the same defect batch 5
//   fixed for Scene IR items.
//
// WHAT
//   Loads a page and a chrome document side by side, then checks
//   `hokka_dom_node_doc_id(handle)` and `hokka_dom_attr_doc_id(handle, idx)`
//   return the owning document: every node the parser mints in the page
//   reports DOC_PAGE (0) and every chrome node reports DOC_CHROME (1),
//   likewise the attributes idx 0..attr_count-1 of elements carrying them.
//   A stale (destroyed) handle and an out-of-range attribute index report
//   the invalid sentinel (0xFFFFFFFF), never a neighbouring document's id.
//   Resolved from the handle's document tag at query time (the top bit of
//   the handle names the engine), so the stamp cannot drift from the
//   engine that owns the arrays.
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
#define DOC_INVALID 0xFFFFFFFFu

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

// Checks every live node reached by the DOM walk of the selected document
// carries `want_doc_id`, and every attribute of every element does too.
// Walk uses hokka_dom_node_info ops 2 (first child), 5 (next sibling),
// 0 (kind), 6 (attr count) and handle 0 as the empty sentinel.
static void check_document_tree(uint32_t want_doc_id, const char *what) {
    uint64_t root = hokka_dom_doc_root();
    check(root != 0, what);
    if (root == 0) return;
    // Explicit stack of handles to visit.
    uint64_t stack[4096];
    int depth = 0;
    stack[depth++] = root;
    uint32_t nodes_seen = 0;
    uint32_t attrs_seen = 0;
    while (depth > 0) {
        uint64_t handle_value = stack[--depth];
        check(hokka_dom_node_doc_id(handle_value) == want_doc_id, "node carries its document id");
        nodes_seen += 1;
        uint64_t attr_count = hokka_dom_node_info(handle_value, 6);
        for (uint64_t attr_index = 0; attr_index < attr_count; attr_index++) {
            check(hokka_dom_attr_doc_id(handle_value, (uint32_t)attr_index) == want_doc_id,
                  "attribute carries its document id");
            attrs_seen += 1;
        }
        uint64_t child = hokka_dom_node_info(handle_value, 2);
        while (child != 0) {
            if (depth < 4096) stack[depth++] = child;
            child = hokka_dom_node_info(child, 5);
        }
    }
    check(nodes_seen > 0, "document tree walk reached nodes");
    check(attrs_seen > 0, "document tree walk reached attributes");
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

    // 1. The page alone: every minted node and attribute names DOC_PAGE,
    //    resolvable from either selection (handle carries its document).
    check(load_frame(page_html, page_len) > 0, "page renders");
    check_document_tree(DOC_PAGE, "page root handle resolves in the page");
    uint64_t page_root = hokka_dom_doc_root();
    check(hokka_dom_node_doc_id(page_root) == DOC_PAGE, "page root names the page");

    // 2. The chrome document next to it: every node and attribute names
    //    DOC_CHROME, the discriminating leg (DOC_PAGE is the zero default).
    check(hokka_doc_select(DOC_CHROME) == DOC_PAGE, "select chrome returns previous doc");
    check(load_frame(kChromeHtml, (int64_t)sizeof(kChromeHtml) - 1) > 0, "chrome renders");
    check_document_tree(DOC_CHROME, "chrome root handle resolves in chrome");
    uint64_t chrome_addr = hokka_dom_get_by_id((sl_u8){ (uint8_t *)"addr", 4 });
    check(chrome_addr != 0, "chrome finds its own #addr");
    if (chrome_addr != 0) {
        // #addr carries id + value attributes in this fixed fixture.
        check(hokka_dom_node_info(chrome_addr, 6) >= 2, "chrome #addr carries attributes");
        check(hokka_dom_attr_doc_id(chrome_addr, 0) == DOC_CHROME, "chrome attr 0 names chrome");
        check(hokka_dom_attr_doc_id(chrome_addr, 0xFFFFFFFEu) == DOC_INVALID,
              "out-of-range attribute index reports invalid");
    }

    // 3. Identity is selection-independent: page handles still name the
    //    page while chrome is selected, and vice versa.
    check(hokka_dom_node_doc_id(page_root) == DOC_PAGE,
          "page root still names the page from chrome selection");
    hokka_doc_select(DOC_PAGE);
    check(hokka_dom_node_doc_id(page_root) == DOC_PAGE, "page root names the page in page selection");
    if (chrome_addr != 0) {
        check(hokka_dom_node_doc_id(chrome_addr) == DOC_CHROME,
              "chrome #addr still names chrome from page selection");
    }
    check(hokka_dom_node_doc_id(0) == DOC_INVALID, "null handle reports invalid");

    // 4. A destroyed handle names no document.
    uint64_t doomed = hokka_dom_create_by_name((sl_u8){ (uint8_t *)"div", 3 });
    check(doomed != 0, "created a node to destroy");
    check(hokka_dom_node_doc_id(doomed) == DOC_PAGE, "fresh node names the page");
    check(hokka_dom_destroy(doomed) == 1, "node destroyed");
    check(hokka_dom_node_doc_id(doomed) == DOC_INVALID, "destroyed handle reports invalid");

    free(page_html);
    if (g_fail) return 1;
    printf("node_doc_id (#206) PASS: page nodes/attrs doc 0, chrome nodes/attrs doc 1, selection-independent\n");
    return 0;
}
