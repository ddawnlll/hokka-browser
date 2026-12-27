// ============================================================================
// judges/multidoc/node_info_doc_test.c — node info resolves in its own document
// ============================================================================
//
// WHY
//   #206 stage 1: batch 7 made a node's owning document *reportable*
//   (`hokka_dom_node_doc_id`) without consulting `doc_cur`, but the tree
//   queries behind it still trust the current selection:
//   `hokka_dom_node_info(handle, op)` resolves the handle only in the
//   selected engine. A host-side record (DevTools, the shell accessibility
//   walk, `hk_js_node_info` for a script in either realm) that carries a
//   page handle across a chrome selection therefore reads garbage or 0 —
//   the same defect batch 7 fixed for the doc_id query, one layer down.
//   Handles already name their engine in the top bit (batch 7), so the
//   query can route the same way `hokka_dom_doc_id_query` does.
//
// WHAT
//   Loads a page and a chrome document side by side, walks each tree with
//   `hokka_dom_node_info` ops 2 (first child), 5 (next sibling) and 6
//   (attr count), and requires the identical walk to succeed from EITHER
//   selection: a page handle read while chrome is selected still yields
//   the page's children/attrs (never 0, never chrome handles), and vice
//   versa. Also pins: children returned for a chrome handle carry the
//   chrome tag (`hokka_dom_node_doc_id` == DOC_CHROME) even when read
//   from page selection, parent links round-trip cross-selection, and a
//   null handle still reports 0.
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

// Walks the subtree rooted at `root` with node_info ops 2/5/6 and requires
// every visited node to name `want_doc_id` and the walk to reach at least
// one child and one attribute-carrying element. `root` may belong to the
// unselected document: routing must not depend on `doc_cur`.
static void check_walk(uint64_t root, uint32_t want_doc_id, const char *what) {
    check(root != 0, what);
    if (root == 0) return;
    check(hokka_dom_node_doc_id(root) == want_doc_id, "walk root names its document");
    uint64_t stack[4096];
    int depth = 0;
    stack[depth++] = root;
    uint32_t nodes_seen = 0;
    uint32_t children_seen = 0;
    uint32_t attrs_seen = 0;
    while (depth > 0) {
        uint64_t handle_value = stack[--depth];
        check(hokka_dom_node_doc_id(handle_value) == want_doc_id,
              "node_info walk stays inside its document");
        nodes_seen += 1;
        if (hokka_dom_node_info(handle_value, 6) > 0) attrs_seen += 1;
        uint64_t child = hokka_dom_node_info(handle_value, 2);
        while (child != 0) {
            children_seen += 1;
            if (depth < 4096) stack[depth++] = child;
            child = hokka_dom_node_info(child, 5);
        }
    }
    check(nodes_seen > 0, "node_info walk reached nodes");
    check(children_seen > 0, "node_info walk reached children cross-selection");
    check(attrs_seen > 0, "node_info walk reached attributed elements cross-selection");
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

    // 1. Page alone: the walk works in its own selection (baseline leg).
    check(load_frame(page_html, page_len) > 0, "page renders");
    uint64_t page_root = hokka_dom_doc_root();
    check_walk(page_root, DOC_PAGE, "page root resolves in the page");

    // 2. Chrome next to it: the walk works in chrome selection.
    check(hokka_doc_select(DOC_CHROME) == DOC_PAGE, "select chrome returns previous doc");
    check(load_frame(kChromeHtml, (int64_t)sizeof(kChromeHtml) - 1) > 0, "chrome renders");
    uint64_t chrome_root = hokka_dom_doc_root();
    uint64_t chrome_addr = hokka_dom_get_by_id((sl_u8){ (uint8_t *)"addr", 4 });
    check(chrome_addr != 0, "chrome finds its own #addr");
    check_walk(chrome_root, DOC_CHROME, "chrome root resolves in chrome");

    // 3. Discriminating legs: each document's handles stay readable while
    //    the OTHER document is selected. Pre-fix, node_info resolves only
    //    in the selected engine, so the unselected document's walk dies
    //    at the root (first child 0) or reads the wrong tree.
    check_walk(page_root, DOC_PAGE, "page walk survives chrome selection");
    if (chrome_addr != 0) {
        check(hokka_dom_node_info(chrome_addr, 6) >= 2,
              "chrome #addr attr count readable from chrome selection");
    }
    hokka_doc_select(DOC_PAGE);
    check_walk(chrome_root, DOC_CHROME, "chrome walk survives page selection");
    if (chrome_addr != 0) {
        check(hokka_dom_node_info(chrome_addr, 6) >= 2,
              "chrome #addr attr count readable from page selection");
        // Parent link round-trips back to a chrome-tagged handle.
        uint64_t parent = hokka_dom_node_info(chrome_addr, 1);
        check(parent != 0 && hokka_dom_node_doc_id(parent) == DOC_CHROME,
              "chrome #addr parent is a chrome handle from page selection");
    }
    check(hokka_dom_node_info(0, 2) == 0, "null handle still reports no child");

    free(page_html);
    if (g_fail) return 1;
    printf("node_info_doc (#206) PASS: node_info resolves in the handle's owning document, selection-independent\n");
    return 0;
}
