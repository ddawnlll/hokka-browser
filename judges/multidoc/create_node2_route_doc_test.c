// ============================================================================
// judges/multidoc/create_node2_route_doc_test.c — two-slice node mint
//                                                   resolves in the named
//                                                   document (batch 24)
// ============================================================================
//
// WHY
//   #206 stage 1: batches 15-23 routed every document-taking family by
//   its document token — except one mint still carries a second slice the
//   named-document route cannot transport. `hokka_dom_create_node(kind,
//   name, data)` mints only in the SELECTED engine
//   (`core/hokka.goose` `hokka_dom_create_node__doc`), and the script-time
//   caller passes BOTH slices: `DOMImplementation.createProcessingInstruction`
//   calls `__hk_create_node(K_PI, target, data)` (host/v8-host/src/
//   dom_api.js), i.e. name = PI target, data = PI data; doctype and
//   element mints likewise pass name and data. The batch-15
//   named-document route (`hokka_dom_doc_query` op 4 CREATE_NODE) has
//   exactly one slice slot (`text`) and passes data="" to
//   `hokka_dom_create_node__doc(eng, kind, text, "")`, so a host minting
//   a chrome PI (or any two-slice node) in the named document from page
//   selection silently loses the data slice — for PI/TEXT/COMMENT kinds
//   the body stores ONLY `data`, so the minted node is empty. The fix
//   rides the existing two-slice multiplex (batch-20
//   `hokka_doc_url_op_text`, the shape built for two-slice exports):
//   op 2 CREATE_NODE2 (kind = node kind, text = name, text2 = data)
//   delegates to the existing `hokka_dom_create_node__doc` body
//   unchanged in the document `doc_id` names from either selection;
//   the multiplex answers the minted handle as decimal digits over
//   its slice return (the batch-16 op-12 "1"/"0" precedent — the host
//   parses the digits back), and "" for unknown ops/doc_ids. No new
//   export, no signature change; the legacy
//   `hokka_dom_create_node` and the batch-15 op-4 route keep their exact
//   semantics (both pinned by the judge, mirroring the batch-23
//   legacy pin). Script boundary unchanged: no `__hk_*` prim exposes
//   `hokka_doc_url_op_text` (grep-verified in host/js_prims.c, #19);
//   `hk_js_create_node` keeps the legacy selection-bound export.
//
// WHAT
//   Resets page and chrome side by side (both engines empty), then
//   requires, from EITHER selection:
//   - op 2 CREATE_NODE2 mints a PI in the named document carrying its
//     data: the returned handle is alive, names the requested document
//     (`hokka_dom_node_doc_id`), is kind PI (`hokka_dom_node_info`
//     op 0), its data reads back exactly (`hokka_dom_data_op` op 0,
//     the batch-15 read), and the OTHER document's node count is
//     unchanged;
//   - mirror: the same mint for the other document from the other
//     selection names its own document with its own data; both
//     documents stay independently readable from either selection;
//   - a two-slice TEXT mint carries its data in the named document
//     (the kind op 4 already covers for name-shaped data, here with
//     an explicit empty name — the script `createTextNode('')` shape);
//   - unknown op and unknown doc_id answer 0 and mint nothing in
//     either engine (node counts pinned across the refusals);
//   - legacy pins: `hokka_dom_create_node` stays selection-bound (a
//     PI minted under chrome selection names chrome with both slices
//     — the script path, unchanged), and batch-15 op 4 keeps its
//     pinned shape (text rides as the node's data for TEXT kinds).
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

// Batch-20 two-slice multiplex op (pinned) + batch-24 create-node op.
#define DOC_URL_OP_CREATE_NODE2  2u

// Batch-15 document-query op 4 (pinned: one slice, data="").
#define DOC_QUERY_OP_CREATE_NODE 4u

// Batch-16 numeric node-count op (pinned; selection-independent counts).
#define DOC_STATE_OP_NODES       0u

// core/types.goose node kinds (host C surface passes raw ids).
#define NODE_ELEMENT 1u
#define NODE_TEXT    2u
#define NODE_PI      6u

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

// True when handle `h`'s node data (data_op op 0) equals `want`.
static int data_eq(uint64_t h, const char *want) {
    int64_t len = 0;
    const uint8_t *slice = hokka_dom_data_op(0, h, slice_of(""), &len);
    return slice_eq(slice, len, want);
}

// Parses the decimal handle digits a slice-returning multiplex
// answered (batch-16 op-12 precedent); 0 for "" or non-digits.
static uint64_t parse_handle(const uint8_t *ptr, int64_t len) {
    if (!ptr || len <= 0) return 0;
    uint64_t value = 0;
    for (int64_t i = 0; i < len; ++i) {
        if (ptr[i] < '0' || ptr[i] > '9') return 0;
        value = value * 10u + (uint64_t)(ptr[i] - '0');
    }
    return value;
}

// Mints a node via the batch-24 two-slice route (handle digits ->
// u64, 0 on refusal).
static uint64_t create_node2(uint32_t doc_id, uint32_t kind,
                             const char *name, const char *data) {
    int64_t len = 0;
    const uint8_t *slice = hokka_doc_url_op_text(DOC_URL_OP_CREATE_NODE2, doc_id,
                                                 kind, slice_of(name),
                                                 slice_of(data), &len);
    return parse_handle(slice, len);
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

    // 1. Both engines empty side by side.
    (void)hokka_doc_select(DOC_PAGE);
    hokka_doc_reset();
    (void)hokka_doc_select(DOC_CHROME);
    hokka_doc_reset();
    check(nodes_of(DOC_PAGE) == 0 && nodes_of(DOC_CHROME) == 0,
          "both documents empty after reset (setup)");

    // 2. Routed two-slice PI mint from PAGE selection names chrome:
    //    kind PI, data carried, page untouched.
    (void)hokka_doc_select(DOC_PAGE);
    uint64_t chrome_pi = create_node2(DOC_CHROME, NODE_PI,
                                      "xml-stylesheet", "chrome-data");
    snprintf(label, sizeof(label),
             "create_node2(chrome, PI) from page selection mints a live chrome PI "
             "carrying its data (handle=%llu)",
             (unsigned long long)chrome_pi);
    check(chrome_pi != 0 && hokka_dom_is_alive(chrome_pi) == 1 &&
          hokka_dom_node_doc_id(chrome_pi) == DOC_CHROME &&
          hokka_dom_node_info(chrome_pi, 0) == NODE_PI &&
          data_eq(chrome_pi, "chrome-data"), label);
    check(nodes_of(DOC_PAGE) == 0 && nodes_of(DOC_CHROME) == 1,
          "page untouched by chrome PI mint; chrome count is 1");

    // 3. Mirror image from CHROME selection: page gets its PI with its
    //    own data; the chrome PI is untouched and both stay readable.
    uint64_t page_pi = create_node2(DOC_PAGE, NODE_PI,
                                    "xml-stylesheet", "page-data");
    snprintf(label, sizeof(label),
             "create_node2(page, PI) from chrome selection mints a live page PI "
             "carrying its data (handle=%llu)",
             (unsigned long long)page_pi);
    check(page_pi != 0 && hokka_dom_is_alive(page_pi) == 1 &&
          hokka_dom_node_doc_id(page_pi) == DOC_PAGE &&
          hokka_dom_node_info(page_pi, 0) == NODE_PI &&
          data_eq(page_pi, "page-data"), label);
    check(data_eq(chrome_pi, "chrome-data") &&
          nodes_of(DOC_PAGE) == 1 && nodes_of(DOC_CHROME) == 1,
          "chrome PI untouched by page mint; each keeps its own data");
    (void)hokka_doc_select(DOC_PAGE);
    check(data_eq(chrome_pi, "chrome-data") && data_eq(page_pi, "page-data"),
          "both routed PIs readable from page selection");

    // 4. Two-slice TEXT mint with an empty name (the script
    //    createTextNode shape) carries its data in the named document.
    uint64_t chrome_text_node = create_node2(DOC_CHROME, NODE_TEXT,
                                             "", "chrome-text");
    snprintf(label, sizeof(label),
             "create_node2(chrome, TEXT) carries its data (handle=%llu)",
             (unsigned long long)chrome_text_node);
    check(chrome_text_node != 0 && hokka_dom_node_doc_id(chrome_text_node) == DOC_CHROME &&
          hokka_dom_node_info(chrome_text_node, 0) == NODE_TEXT &&
          data_eq(chrome_text_node, "chrome-text"), label);
    check(nodes_of(DOC_PAGE) == 1 && nodes_of(DOC_CHROME) == 2,
          "page untouched by chrome text mint");

    // 5. Unknown op / unknown doc_id refuse and mint nothing anywhere.
    {
        int64_t refuse_len = 0;
        const uint8_t *refuse_slice = hokka_doc_url_op_text(
            99, DOC_PAGE, NODE_PI, slice_of("t"), slice_of("d"), &refuse_len);
        check(parse_handle(refuse_slice, refuse_len) == 0 &&
              create_node2(DOC_UNKNOWN, NODE_PI, "t", "d") == 0,
              "unknown op / unknown doc_id create_node2 answer 0");
    }
    check(nodes_of(DOC_PAGE) == 1 && nodes_of(DOC_CHROME) == 2,
          "refused create_node2 mints nothing in either document");

    // 6. Legacy pin: hokka_dom_create_node stays selection-bound —
    //    under chrome selection a PI mint names chrome (with both
    //    slices, the script path); batch 24 widens nothing there.
    (void)hokka_doc_select(DOC_CHROME);
    uint64_t legacy_chrome = hokka_dom_create_node(NODE_PI, slice_of("xml-stylesheet"),
                                                   slice_of("legacy-chrome"));
    check(legacy_chrome != 0 && hokka_dom_node_doc_id(legacy_chrome) == DOC_CHROME &&
          data_eq(legacy_chrome, "legacy-chrome") && nodes_of(DOC_PAGE) == 1,
          "legacy create_node under chrome mints in chrome only, both slices (pinned)");
    (void)hokka_doc_select(DOC_PAGE);
    uint64_t legacy_page = hokka_dom_create_node(NODE_TEXT, slice_of(""),
                                                 slice_of("legacy-page"));
    check(legacy_page != 0 && hokka_dom_node_doc_id(legacy_page) == DOC_PAGE &&
          data_eq(legacy_page, "legacy-page") && nodes_of(DOC_CHROME) == 3,
          "legacy create_node under page mints in page only (pinned)");

    // 7. Batch-15 op-4 pin: the one-slice route still mints in the
    //    named document — at kind 1 (ELEMENT) its text slice rides as
    //    the node's name/data (the body stores `name` for ELEMENT and
    //    only `data` for PI/TEXT/COMMENT, which is exactly why op 4
    //    cannot carry a PI mint; the batch-15 judge passes kind 1).
    uint64_t op4_node = hokka_dom_doc_query(DOC_QUERY_OP_CREATE_NODE, DOC_PAGE,
                                            slice_of("op4-data"), NODE_ELEMENT);
    check(op4_node != 0 && hokka_dom_node_doc_id(op4_node) == DOC_PAGE &&
          hokka_dom_node_info(op4_node, 0) == NODE_ELEMENT &&
          data_eq(op4_node, "op4-data"),
          "batch-15 op-4 create_node pin unchanged (one-slice shape)");

    if (g_fail) {
        printf("RESULT FAIL\n");
        return 1;
    }
    printf("RESULT PASS\n");
    return 0;
}
