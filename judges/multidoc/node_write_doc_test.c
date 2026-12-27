// ============================================================================
// judges/multidoc/node_write_doc_test.c — node writes resolve in their document
// ============================================================================
//
// WHY
//   #206 stage 1: batches 9+10 routed the read-side handle queries
//   (node_info, get_text, get_attr, tag_name, is_alive, attr_at) to the
//   engine the handle's document tag names, but the handle-taking writes
//   beside them still trust the `doc_cur` selection:
//   `hokka_dom_set_text`, `hokka_dom_set_attr`, `hokka_dom_attr_mut`
//   (remove), `hokka_dom_data_op` (ops 0-3), `hokka_dom_tree_op`
//   (contains/remove/insert), `hokka_dom_find_by_id_in`,
//   `hokka_dom_append_child`, `hokka_dom_unlink`,
//   `hokka_dom_destroy_children` and `hokka_dom_destroy` resolve only in
//   the selected engine. A trusted host record (a shell/DevTools
//   inspector, or a host driver carrying handles from either document)
//   that repairs a page node while chrome is selected therefore silently
//   mutates nothing — handles already name their engine, so the writes
//   can route exactly like the reads.
//
// WHAT
//   Loads page and chrome documents side by side, captures handles and
//   their in-selection answers, then selects the OTHER document and
//   requires the identical writes to land in the handle's own document:
//   set_text, set_attr, attr_mut remove, data_op set/get, tree_op
//   contains/remove/insert, find_by_id_in, append_child, unlink,
//   destroy_children and destroy. The other leg runs in reverse:
//   chrome nodes mutate from page selection. Each mutation is verified
//   by reading back through the batch-10 routed reads in the mutating
//   selection. Also pins: a null/stale/foreign handle still answers 0
//   and mutates nothing, the owning document's node count is untouched
//   by foreign-handle attempts, and a mixed-document tree_op is refused
//   (0) with neither document changed — the core resolves a tree
//   operation only when every handle names the same engine.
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

#define NODE_ELEMENT 1u
#define NODE_TEXT    2u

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

// Loads `html` into the selected document at a 1024 px viewport.
static uint32_t load_frame(const char *html, int64_t len) {
    hokka_doc_reset();
    sl_u8 text = { (uint8_t *)html, len };
    return hokka_load_html(text, 1024.0f);
}

static const char kPageHtml[] =
    "<!doctype html><html><body>"
    "<p id=marker title=before>page-text</p>"
    "<div id=box><span id=inner>inner-text</span></div>"
    "</body></html>";

static const char kChromeHtml[] =
    "<!doctype html><html><body>"
    "<nav><button id=back title=chrome-before>Back</button>"
    "<input id=addr value=\"hokka://chrome\">"
    "<span id=tab>Tab 1</span></nav>"
    "</body></html>";

// True when handle `h`'s text equals `want` under the current selection
// (the batch-10 routed read resolves in the handle's own document).
static int text_eq(uint64_t h, const char *want) {
    int64_t len = 0;
    const uint8_t *slice = hokka_dom_get_text(h, &len);
    return slice_eq(slice, len, want);
}

// True when handle `h`'s attribute `name` equals `want` now.
static int attr_eq(uint64_t h, const char *name, const char *want) {
    int64_t len = 0;
    const uint8_t *slice = hokka_dom_get_attr(h, slice_of(name), &len);
    return slice_eq(slice, len, want);
}

int main(int argc, char **argv) {
    goose_init(argc, argv);
    const char *page_path = (argc > 1) ? argv[1] : "fixtures/welcome.html";
    (void)page_path;

    // 1. Page document: capture handles in page selection.
    check(load_frame(kPageHtml, (int64_t)sizeof(kPageHtml) - 1) > 0, "page renders");
    uint64_t page_marker = hokka_dom_get_by_id(slice_of("marker"));
    uint64_t page_box = hokka_dom_get_by_id(slice_of("box"));
    uint64_t page_inner = hokka_dom_get_by_id(slice_of("inner"));
    uint64_t page_root = hokka_dom_doc_root();
    check(page_marker != 0 && page_box != 0 && page_inner != 0, "page handles resolve");
    check(text_eq(page_marker, "page-text"), "page marker text captured");
    check(attr_eq(page_marker, "title", "before"), "page marker title captured");
    page_root = hokka_dom_doc_root();
    check(page_root != 0, "page root resolves");

    // 2. Chrome document next to it: capture handles in chrome selection.
    check(hokka_doc_select(DOC_CHROME) == DOC_PAGE, "select chrome returns previous doc");
    check(load_frame(kChromeHtml, (int64_t)sizeof(kChromeHtml) - 1) > 0, "chrome renders");
    uint64_t chrome_back = hokka_dom_get_by_id(slice_of("back"));
    uint64_t chrome_tab = hokka_dom_get_by_id(slice_of("tab"));
    uint64_t chrome_root = hokka_dom_doc_root();
    check(chrome_back != 0 && chrome_tab != 0 && chrome_root != 0, "chrome handles resolve");
    check(text_eq(chrome_back, "Back"), "chrome back text captured");
    check(attr_eq(chrome_back, "title", "chrome-before"), "chrome back title captured");

    // 3. Baseline in own selections (all legs must already pass): each
    //    document mutates in its own selection.
    check(hokka_dom_set_attr(chrome_back, slice_of("title"), slice_of("chrome-after")) == 1,
          "baseline chrome set_attr in chrome selection");
    check(attr_eq(chrome_back, "title", "chrome-after"), "baseline chrome title landed");

    check(hokka_doc_select(DOC_PAGE) == DOC_CHROME, "select page returns previous doc");
    check(hokka_dom_set_attr(page_marker, slice_of("title"), slice_of("page-after")) == 1,
          "baseline page set_attr in page selection");
    check(attr_eq(page_marker, "title", "page-after"), "baseline page title landed");

    // 4. Discriminating legs: the OTHER document is selected; each write
    //    must still land in the handle's own document. Chrome selection
    //    is active for the page legs, page selection for the chrome legs.
    //    Pre-fix every write below resolves only in the selected engine,
    //    so the cross-selection writes mutate nothing (return 0).
    check(hokka_doc_select(DOC_CHROME) == DOC_PAGE, "select chrome for page legs");

    // set_text + set_attr + attr_mut remove on the page marker.
    check(hokka_dom_set_text(page_marker, slice_of("page-edited")) == 1,
          "page set_text from chrome selection");
    check(text_eq(page_marker, "page-edited"), "page set_text landed (read from chrome selection)");
    check(hokka_dom_set_attr(page_marker, slice_of("title"), slice_of("page-edited-title")) == 1,
          "page set_attr from chrome selection");
    check(attr_eq(page_marker, "title", "page-edited-title"),
          "page set_attr landed (read from chrome selection)");
    check(hokka_dom_attr_mut(0, page_marker, slice_of("title")) == 1,
          "page has_attr from chrome selection");
    check(hokka_dom_attr_mut(1, page_marker, slice_of("title")) == 1,
          "page remove_attr from chrome selection");
    check(attr_eq(page_marker, "title", ""), "page remove_attr landed");

    // data_op: get/set character data on a detached page text node.
    // (data_op op 1 rewrites the node's own data slice; a text node
    // created for this leg keeps the check independent of set_text's
    // child-replacement semantics.)
    check(hokka_doc_select(DOC_PAGE) == DOC_CHROME, "select page to mint data node");
    uint64_t page_textnode = hokka_dom_create_node(NODE_TEXT, slice_of(""), slice_of("page-data-original"));
    check(page_textnode != 0, "page text node created");
    check(hokka_dom_node_info(page_textnode, 0) == NODE_TEXT, "created node is a text node");
    check(hokka_doc_select(DOC_CHROME) == DOC_PAGE, "select chrome for data_op legs");
    {
        int64_t len = 0;
        const uint8_t *slice = hokka_dom_data_op(0, page_textnode, slice_of(""), &len);
        check(slice_eq(slice, len, "page-data-original"),
              "page data_op get from chrome selection");
    }
    {
        int64_t len = 0;
        const uint8_t *slice = hokka_dom_data_op(1, page_textnode, slice_of("page-data-set"), &len);
        check(slice_eq(slice, len, ""), "page data_op set returns empty");
    }
    {
        int64_t len = 0;
        const uint8_t *slice = hokka_dom_data_op(0, page_textnode, slice_of(""), &len);
        check(slice_eq(slice, len, "page-data-set"),
              "page data_op get after set from chrome selection");
    }

    // tree_op contains/remove/insert + find_by_id_in + append_child.
    check(hokka_dom_tree_op(2, page_box, page_inner, 0) == 1,
          "page contains from chrome selection");
    check(hokka_dom_find_by_id_in(page_root, slice_of("inner")) == page_inner,
          "page find_by_id_in rooted at page root from chrome selection");
    check(hokka_dom_tree_op(1, page_box, page_inner, 0) == 1,
          "page remove_child from chrome selection");
    check(hokka_dom_tree_op(2, page_box, page_inner, 0) == 0,
          "page contains false after cross-selection remove");
    check(hokka_dom_append_child(page_box, page_inner) == 1,
          "page append_child from chrome selection");
    check(hokka_dom_tree_op(2, page_box, page_inner, 0) == 1,
          "page contains true after cross-selection append");

    // 5. Reverse legs: page selection active; chrome nodes mutate.
    check(hokka_doc_select(DOC_PAGE) == DOC_CHROME, "select page for chrome legs");
    check(hokka_dom_set_text(chrome_back, slice_of("Chrome-edited")) == 1,
          "chrome set_text from page selection");
    check(text_eq(chrome_back, "Chrome-edited"), "chrome set_text landed (read from page selection)");
    check(hokka_dom_set_attr(chrome_back, slice_of("title"), slice_of("chrome-edited-title")) == 1,
          "chrome set_attr from page selection");
    check(attr_eq(chrome_back, "title", "chrome-edited-title"),
          "chrome set_attr landed (read from page selection)");
    check(hokka_dom_attr_mut(1, chrome_back, slice_of("title")) == 1,
          "chrome remove_attr from page selection");
    check(hokka_dom_tree_op(2, chrome_root, chrome_tab, 0) == 1,
          "chrome contains from page selection");

    // 6. Lifecycle from the other selection: unlink keeps the handle,
    //    destroy kills it, destroy_children empties the subtree. Page
    //    nodes are used from chrome selection and read back routed.
    //    (Creation follows the selection, so mint the page nodes in page
    //    selection first. Page selection is already active after leg 5.)
    uint64_t life_parent = hokka_dom_create_element(0, 9); // tag 9 = div
    uint64_t life_child = hokka_dom_create_element(life_parent, 10); // tag 10 = span
    check(life_parent != 0 && life_child != 0, "lifecycle nodes created in page");
    check(hokka_dom_append_child(page_box, life_parent) == 1, "lifecycle parent appended in page");
    check(hokka_doc_select(DOC_CHROME) == DOC_PAGE, "select chrome for routed lifecycle");

    check(hokka_dom_unlink(life_child) == 1, "page unlink from chrome selection");
    check(hokka_dom_is_alive(life_child) == 1, "unlinked page handle still alive");
    check(hokka_dom_set_text(life_child, slice_of("life-text")) == 1,
          "page set_text on unlinked node from chrome selection");
    check(hokka_dom_append_child(life_parent, life_child) == 1,
          "page re-append unlinked node from chrome selection");

    check(hokka_dom_destroy_children(life_parent) == 2,
          "page destroy_children from chrome selection removes child and its text");
    check(hokka_dom_is_alive(life_child) == 0, "destroyed child handle stale from chrome selection");
    check(text_eq(life_child, ""), "destroyed child reads empty from chrome selection");

    uint64_t doomed = hokka_dom_create_element(0, 9); // chrome detached node (chrome selected)
    check(doomed != 0, "chrome detached node created");
    check(hokka_dom_destroy(doomed) == 1, "chrome destroy in chrome selection");
    check(hokka_dom_is_alive(doomed) == 0, "destroyed chrome handle stale");

    check(hokka_dom_destroy(life_parent) == 1, "page destroy from chrome selection");
    check(hokka_dom_is_alive(life_parent) == 0, "destroyed page handle stale from chrome selection");

    check(hokka_doc_select(DOC_PAGE) == DOC_CHROME, "select page for foreign-handle legs");
    uint32_t page_nodes_before = hokka_dom_node_count();

    // 7. Null/stale/foreign handles mutate nothing: every write answers
    //    0 and both documents keep their captured answers and counts.
    check(hokka_dom_set_text(0, slice_of("x")) == 0, "null set_text refused");
    check(hokka_dom_set_attr(0, slice_of("title"), slice_of("x")) == 0, "null set_attr refused");
    check(hokka_dom_attr_mut(1, 0, slice_of("title")) == 0, "null remove_attr refused");
    check(hokka_dom_tree_op(2, 0, page_inner, 0) == 0, "null tree_op refused");
    check(hokka_dom_find_by_id_in(0, slice_of("inner")) == 0, "null find_by_id_in refused");
    check(hokka_dom_append_child(0, page_inner) == 0, "null append_child refused");
    check(hokka_dom_unlink(0) == 0, "null unlink refused");
    check(hokka_dom_destroy_children(0) == 0, "null destroy_children refused");
    check(hokka_dom_destroy(0) == 0, "null destroy refused");
    check(hokka_dom_set_text(doomed, slice_of("x")) == 0, "stale set_text refused");
    check(hokka_dom_destroy(doomed) == 0, "stale destroy refused");

    // Foreign forged handle (chrome-shaped, gen 1, slot 0..3): no chrome
    // engine is selected and the shaped handles must not mutate page
    // nodes or invent chrome writes through the routed core when the
    // handle names no live node in either engine. (A forged handle that
    // coincides with a live chrome node resolves in the chrome engine
    // by construction — the script boundary is pinned separately by
    // v8_forged_handle_test; here we pin the no-live-node forgery.)
    uint64_t forged_dead = ((uint64_t)0x80000001ull << 32) | 0x3fffffffULL;
    check(hokka_dom_set_text(forged_dead, slice_of("x")) == 0, "forged dead set_text refused");
    check(hokka_dom_destroy(forged_dead) == 0, "forged dead destroy refused");

    check(hokka_dom_node_count() == page_nodes_before,
          "foreign/null writes left page node count untouched");
    check(text_eq(page_marker, "page-edited"), "page marker unchanged by foreign attempts");
    check(text_eq(chrome_back, "Chrome-edited"), "chrome back unchanged by foreign attempts");

    // 8. Mixed-document tree operation: refused (0), neither document
    //    changes. Parent in page, child in chrome.
    check(hokka_dom_tree_op(2, page_box, chrome_tab, 0) == 0,
          "mixed-document contains refused");
    check(hokka_dom_append_child(page_box, chrome_tab) == 0,
          "mixed-document append_child refused");
    check(hokka_dom_tree_op(0, page_box, chrome_tab, 0) == 0,
          "mixed-document insert_before refused");
    check(hokka_dom_node_count() == page_nodes_before,
          "mixed-document attempts left page node count untouched");
    check(text_eq(chrome_tab, "Tab 1"), "chrome tab unchanged by mixed attempts");

    if (g_fail) return 1;
    printf("node_write_doc (#206) PASS: node writes resolve in the handle's owning document, selection-independent\n");
    return 0;
}
