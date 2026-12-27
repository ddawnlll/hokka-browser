// ============================================================================
// judges/multidoc/root_mint_route_doc_test.c — an unparented element mints
//                                              as the named document's root
//                                              (batch 23)
// ============================================================================
//
// WHY
//   #206 stage 1: batches 15-22 routed every document-taking family by its
//   document token — except one mint. `hokka_dom_create_element(0, tag)`
//   (parent 0) mints only in the SELECTED engine, and when that engine has
//   no root it also stamps the new node as `doc_root` (core/hokka.goose
//   `hokka_dom_create_element__doc`): the `doc_root` side effect is the
//   only root-stamping mint in the core, and the batch-15 named-document
//   route (`hokka_dom_doc_query` ops 3/4) never performs it — op 3
//   `create_by_name` and op 4 `create_node` mint detached nodes in the
//   named document but leave `doc_root` at NONE_U32. So a trusted host
//   driver that resets (or never loaded) the chrome document and wants to
//   mint its root element while the page is selected cannot do so without
//   switching selection — and switching selection clobbers the caller's
//   pending slices (every slice return is valid only until the next Goose
//   call) and runs the page's root-stamping instead. The fix is one more
//   op on the existing multiplex, no new export and no signature change:
//   `hokka_dom_doc_query` op 5 CREATE_ELEMENT_ROOT (kind = tag id, the
//   caller's `kind` slot) delegates to the existing
//   `hokka_dom_create_element__doc(eng, 0, tag)` body unchanged — mint,
//   tag-lookup, doc_root-if-empty — in the document `doc_id` names from
//   either selection. The legacy `hokka_dom_create_element(0, tag)` keeps
//   its exact selection-bound semantics (pinned by the judge, mirroring
//   the batch-12 pin that parent 0 mints in the selected document).
//   Script boundary unchanged: no `__hk_*` prim exposes
//   `hokka_dom_doc_query` (grep-verified in host/js_prims.c, #19) —
//   routing widens only the trusted C/Rust host surface.
//
// WHAT
//   Resets page and chrome side by side (both engines empty, both
//   `doc_root` NONE_U32), then requires, from EITHER selection:
//   - op 5 CREATE_ELEMENT_ROOT mints the named document's root: the
//     returned handle is alive, names the requested document
//     (`hokka_dom_node_doc_id`), is an element (`hokka_dom_node_info`
//     op 0), carries the requested tag (`hokka_dom_tag_name`), and is
//     exactly what `hokka_dom_doc_query` op 2 DOC_ROOT (and, under that
//     document's own selection, the legacy `hokka_dom_doc_root`) answers
//     for that document, while the OTHER document's root stays 0 and its
//     node count is unchanged;
//   - a second op-5 mint in the same (now rooted) document mints a
//     detached element and does NOT move the root (the body's
//     doc_root-if-empty rule, pinned): doc_root still answers the first
//     minted root;
//   - op 5 still answers 0 for an unknown doc_id and mints nothing in
//     either engine (node counts pinned across the refusal);
//   - legacy pin: `hokka_dom_create_element(0, tag)` under chrome
//     selection still mints (and roots, when empty) in chrome only, and
//     under page selection in page only — batch 23 widens nothing there.
//
// WHERE
//   `make multidoc-test` ──builds/runs──▶ this test ──▶ core exports
//
// INVARIANTS
//   - Judge and implementation change in separate commits [M:I10].
//   - Exit 0 = PASS; every failed check prints one line and exits 1.
//
// MONOGRAPH   [M:I10] [M:I9] [M:I1] [M:HANDLE] [M:Y8]
// ============================================================================
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "hokka_core.h"

#define DOC_PAGE    0u
#define DOC_CHROME  1u
#define DOC_UNKNOWN 9u

// Batch-15 document-query ops (pinned) + batch-23 root-mint op.
#define DOC_QUERY_OP_DOC_ROOT          2u
#define DOC_QUERY_OP_CREATE_ROOT       5u

// Batch-16 numeric node-count op (pinned; selection-independent counts).
#define DOC_STATE_OP_NODES             0u

#define NODE_ELEMENT 1u
// core/types.goose tag constants (host C surface passes raw ids).
#define TAG_DIV      9u
#define TAG_SPAN     10u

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

// True when handle `h`'s tag name equals `want`.
static int tag_eq(uint64_t h, const char *want) {
    int64_t len = 0;
    const uint8_t *slice = hokka_dom_tag_name(h, &len);
    return slice_eq(slice, len, want);
}

// Routed node count of the document `doc_id` names (selection-free).
static uint64_t nodes_of(uint32_t doc_id) {
    return hokka_doc_state_op(DOC_STATE_OP_NODES, doc_id, 0, 0, 0);
}

int main(int argc, char **argv) {
    goose_init(argc, argv);
    const char *page_path = (argc > 1) ? argv[1] : "fixtures/welcome.html";
    (void)page_path;

    char label[256];
    sl_u8 empty = slice_of("");

    // 1. Both engines empty side by side; node counts 0, roots 0.
    (void)hokka_doc_select(DOC_PAGE);
    hokka_doc_reset();
    (void)hokka_doc_select(DOC_CHROME);
    hokka_doc_reset();
    check(nodes_of(DOC_PAGE) == 0 && nodes_of(DOC_CHROME) == 0,
          "both documents empty after reset (setup)");
    check(hokka_dom_doc_query(DOC_QUERY_OP_DOC_ROOT, DOC_PAGE, empty, 0) == 0 &&
          hokka_dom_doc_query(DOC_QUERY_OP_DOC_ROOT, DOC_CHROME, empty, 0) == 0,
          "both doc_roots empty after reset (setup)");

    // 2. Routed root mint from PAGE selection names chrome: the new
    //    handle is chrome's root; the page stays rootless and empty.
    (void)hokka_doc_select(DOC_PAGE);
    uint64_t chrome_root = hokka_dom_doc_query(DOC_QUERY_OP_CREATE_ROOT, DOC_CHROME,
                                               empty, TAG_DIV);
    snprintf(label, sizeof(label),
             "create_root(chrome, div) from page selection mints a live chrome div "
             "(handle=%llu)",
             (unsigned long long)chrome_root);
    check(chrome_root != 0 && hokka_dom_is_alive(chrome_root) == 1 &&
          hokka_dom_node_doc_id(chrome_root) == DOC_CHROME &&
          hokka_dom_node_info(chrome_root, 0) == NODE_ELEMENT &&
          tag_eq(chrome_root, "div"), label);
    check(hokka_dom_doc_query(DOC_QUERY_OP_DOC_ROOT, DOC_CHROME, empty, 0) == chrome_root,
          "routed doc_root(chrome) is the minted root (page selection)");
    check(hokka_dom_doc_query(DOC_QUERY_OP_DOC_ROOT, DOC_PAGE, empty, 0) == 0 &&
          nodes_of(DOC_PAGE) == 0,
          "page root and count untouched by chrome root mint");
    check(nodes_of(DOC_CHROME) == 1, "chrome node count is the minted root alone");

    // 3. Mirror image from CHROME selection: page gets its root; the
    //    chrome root and counts are untouched.
    uint64_t page_root = hokka_dom_doc_query(DOC_QUERY_OP_CREATE_ROOT, DOC_PAGE,
                                             empty, TAG_SPAN);
    snprintf(label, sizeof(label),
             "create_root(page, span) from chrome selection mints a live page span "
             "(handle=%llu)",
             (unsigned long long)page_root);
    check(page_root != 0 && hokka_dom_is_alive(page_root) == 1 &&
          hokka_dom_node_doc_id(page_root) == DOC_PAGE &&
          hokka_dom_node_info(page_root, 0) == NODE_ELEMENT &&
          tag_eq(page_root, "span"), label);
    check(hokka_dom_doc_query(DOC_QUERY_OP_DOC_ROOT, DOC_PAGE, empty, 0) == page_root,
          "routed doc_root(page) is the minted root (chrome selection)");
    check(hokka_dom_doc_query(DOC_QUERY_OP_DOC_ROOT, DOC_CHROME, empty, 0) == chrome_root &&
          nodes_of(DOC_CHROME) == 1 && nodes_of(DOC_PAGE) == 1,
          "chrome root and counts untouched by page root mint");
    // Legacy doc_root under each document's own selection names its root.
    (void)hokka_doc_select(DOC_PAGE);
    check(hokka_dom_doc_root() == page_root, "legacy doc_root under page is page root");
    (void)hokka_doc_select(DOC_CHROME);
    check(hokka_dom_doc_root() == chrome_root, "legacy doc_root under chrome is chrome root");

    // 4. Second unparented mint in an already-rooted document is
    //    detached and does not move the root (doc_root-if-empty, pinned).
    uint64_t chrome_second = hokka_dom_doc_query(DOC_QUERY_OP_CREATE_ROOT, DOC_CHROME,
                                                 empty, TAG_SPAN);
    check(chrome_second != 0 && chrome_second != chrome_root &&
          hokka_dom_node_doc_id(chrome_second) == DOC_CHROME &&
          hokka_dom_node_info(chrome_second, 1) == 0,
          "second create_root(chrome) mints a detached chrome element");
    check(hokka_dom_doc_query(DOC_QUERY_OP_DOC_ROOT, DOC_CHROME, empty, 0) == chrome_root &&
          nodes_of(DOC_CHROME) == 2,
          "second mint leaves chrome root in place (pinned)");

    // 5. Unknown doc_id refuses and mints nothing anywhere.
    check(hokka_dom_doc_query(DOC_QUERY_OP_CREATE_ROOT, DOC_UNKNOWN, empty, TAG_DIV) == 0,
          "create_root with unknown doc_id answers 0");
    check(nodes_of(DOC_PAGE) == 1 && nodes_of(DOC_CHROME) == 2 &&
          hokka_dom_doc_query(DOC_QUERY_OP_DOC_ROOT, DOC_PAGE, empty, 0) == page_root &&
          hokka_dom_doc_query(DOC_QUERY_OP_DOC_ROOT, DOC_CHROME, empty, 0) == chrome_root,
          "unknown-doc create_root mutates neither document");

    // 6. Legacy pin: hokka_dom_create_element(0, tag) stays bound to the
    //    selection (batch 12/23 widen nothing there) — under chrome it
    //    mints in chrome only, under page in page only.
    (void)hokka_doc_select(DOC_CHROME);
    uint64_t legacy_chrome = hokka_dom_create_element(0, TAG_DIV);
    check(legacy_chrome != 0 && hokka_dom_node_doc_id(legacy_chrome) == DOC_CHROME &&
          nodes_of(DOC_PAGE) == 1,
          "legacy create_element(0) under chrome mints in chrome only (pinned)");
    (void)hokka_doc_select(DOC_PAGE);
    uint64_t legacy_page = hokka_dom_create_element(0, TAG_DIV);
    check(legacy_page != 0 && hokka_dom_node_doc_id(legacy_page) == DOC_PAGE &&
          nodes_of(DOC_CHROME) == 3,
          "legacy create_element(0) under page mints in page only (pinned)");
    check(tag_eq(legacy_chrome, "div") && tag_eq(legacy_page, "div"),
          "legacy unparented mints carry their tag");

    if (g_fail) {
        printf("RESULT FAIL\n");
        return 1;
    }
    printf("RESULT PASS\n");
    return 0;
}
