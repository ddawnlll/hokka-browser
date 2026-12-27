// ============================================================================
// judges/multidoc/doc_query_route_doc_test.c — document queries resolve in
//                                              their document (batch 15)
// ============================================================================
//
// WHY
//   #206 stage 1: batches 7-14 routed every handle/id-taking export by
//   the handle's document tag, but the document-query family
//   (`hokka_dom_get_by_id`, `hokka_dom_query_selector`,
//   `hokka_dom_doc_root`, `hokka_dom_create_by_name`,
//   `hokka_dom_create_node`) still resolves only in the SELECTED
//   engine, and the one legacy query wrapper that could name a
//   document is missing. A trusted host record that wants, say,
//   "the chrome document's #addr" while the page is selected — or
//   "the page input's focused value" while chrome is selected —
//   silently gets the other document's answer (or a node minted in
//   the wrong tree): the same defect batches 9-14 fixed for handle
//   ops, one layer over. `hokka_dom_find_by_id_in(root_h, id)`
//   already routes by its root handle (batch 11); the unrooted
//   queries have no root to route by, so they need an explicit
//   document argument.
//
// WHAT
//   Loads page and chrome documents side by side (both carry
//   `#addr` — a <p> in the page, an <input value> in chrome — and
//   `.shared`, with different values; the page form's empty `q` is
//   the only page <input>, so focus typing is unambiguous), then
//   requires:
//   - `hokka_dom_doc_query(op, doc_id, text, kind)` routes by the
//     explicit doc_id from EITHER selection: op 0 get-by-id and
//     op 1 selector return handles that name the requested document
//     (verified via `hokka_dom_node_doc_id` + tag/text reads), a miss
//     in the named document answers 0 even when the OTHER document
//     has the id, and doc_root answers the named document's root;
//   - op 2 create-by-name mints in the named document (the new
//     handle names that document and stays alive/readable from
//     either selection; the other document's node count is
//     unchanged);
//   - op 3 create-node mints a text node in the named document
//     carrying its data, selectable from there;
//   - unknown ops and unknown doc_ids answer 0/"" and mint nothing;
//   - the legacy unrooted exports keep their exact selection-bound
//     semantics (pinned): get-by-id/selector/doc_root/create under
//     page selection name the page document only, and vice versa —
//     batch 15 cannot silently widen them;
//   - focus routing op 4 (one multiplexed `hokka_dom_focus_op`):
//     each engine's focused control is per-document (focus_dense
//     lives in Engine), so op 0 AT(x,y) focuses in the SELECTED
//     document (legacy point semantics), op 1 FOCUSED and op 2
//     VALUE read focus in doc_id's document from either selection
//     (a page input focused under page selection still reports its
//     value while chrome is selected), op 3 KEY(code, uni) applies
//     to the SELECTED document's focus (legacy key semantics), and
//     op 4 SUBMIT builds the SELECTED document's form URL — the
//     keyboard path stays selection-bound because keystrokes have
//     no document token; only the reads that name a document route;
//   - script boundary unchanged: no `__hk_*` prim exposes either new
//     multiplexed export, so routing widens only the trusted
//     C/Rust host surface (#19); `hk_js_doc_root` keeps the legacy
//     selection-bound export.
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

#define DOC_PAGE   0u
#define DOC_CHROME 1u

// Multiplexed document query ops (batch 15): see the header above.
#define DOC_QUERY_OP_GET_BY_ID       0u
#define DOC_QUERY_OP_QUERY_SELECTOR  1u
#define DOC_QUERY_OP_DOC_ROOT        2u
#define DOC_QUERY_OP_CREATE_BY_NAME  3u
#define DOC_QUERY_OP_CREATE_NODE     4u

// Multiplexed focus ops (batch 15): see the header above. Ops 1/2 take
// the document id in `code`; op 3 takes (key code, codepoint).
#define FOCUS_OP_AT        0u
#define FOCUS_OP_FOCUSED   1u
#define FOCUS_OP_VALUE     2u
#define FOCUS_OP_KEY       3u
#define FOCUS_OP_SUBMIT    4u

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
    "<p id=marker>page-text</p>"
    "<p id=addr>page-val</p>"
    "<span class=shared>page-shared</span>"
    "<form action=\"/search\" method=\"get\">"
    "<input type=\"text\" name=\"q\" value=\"\">"
    "</form>"
    "</body></html>";

static const char kChromeHtml[] =
    "<!doctype html><html><body>"
    "<button id=back>Back</button>"
    "<input id=addr value=\"chrome-val\">"
    "<span class=shared>chrome-shared</span>"
    "</body></html>";

// True when handle `h`'s text equals `want` under the current selection.
static int text_eq(uint64_t h, const char *want) {
    int64_t len = 0;
    const uint8_t *slice = hokka_dom_get_text(h, &len);
    return slice_eq(slice, len, want);
}

// True when handle `h`'s attribute `name` equals `want`.
static int attr_eq(uint64_t h, const char *name, const char *want) {
    int64_t len = 0;
    const uint8_t *slice = hokka_dom_get_attr(h, slice_of(name), &len);
    return slice_eq(slice, len, want);
}

// Copies a core text slice into a NUL-terminated buffer ("" when empty).
static void copy_text(const uint8_t *ptr, int64_t len, char *out, size_t out_size) {
    size_t count = 0;
    if (ptr && len > 0) {
        count = (size_t)len;
        if (count >= out_size) count = out_size - 1;
        memcpy(out, ptr, count);
    }
    out[count] = '\0';
}

// Finds the first scene INPUT box (rect with w>50) of the SELECTED
// document by geometry; returns -1 when there is none.
static int input_rect(void) {
    uint32_t count = hokka_scene_count();
    for (uint32_t i = 0; i < count; i++) {
        SceneItem_g it = hokka_scene_item(i);
        if (it.kind_g == 1 && it.w_g > 50.0f) return (int)i;
    }
    return -1;
}

int main(int argc, char **argv) {
    goose_init(argc, argv);
    const char *page_path = (argc > 1) ? argv[1] : "fixtures/welcome.html";
    (void)page_path;

    char label[256];
    int64_t slen = 0;
    const uint8_t *slice = 0;
    char got[256];

    // 1. Page document: capture handles under page selection.
    (void)hokka_doc_select(DOC_PAGE);
    check(load_frame(kPageHtml, (int64_t)sizeof(kPageHtml) - 1) > 0, "page renders");
    uint64_t page_marker = hokka_dom_get_by_id(slice_of("marker"));
    uint64_t page_addr = hokka_dom_get_by_id(slice_of("addr"));
    uint64_t page_root = hokka_dom_doc_root();
    check(page_marker != 0 && page_addr != 0 && page_root != 0, "page handles resolve");
    check(text_eq(page_marker, "page-text"), "page marker text");
    check(text_eq(page_addr, "page-val"), "page #addr text");
    check(hokka_dom_node_doc_id(page_marker) == DOC_PAGE, "page marker names DOC_PAGE");
    check(hokka_dom_node_doc_id(page_root) == DOC_PAGE, "page root names DOC_PAGE");
    uint32_t page_nodes_before = hokka_dom_node_count();

    // 2. Chrome document next to it: same ids, different values.
    check(hokka_doc_select(DOC_CHROME) == DOC_PAGE, "select chrome");
    check(load_frame(kChromeHtml, (int64_t)sizeof(kChromeHtml) - 1) > 0, "chrome renders");
    uint64_t chrome_back = hokka_dom_get_by_id(slice_of("back"));
    uint64_t chrome_addr = hokka_dom_get_by_id(slice_of("addr"));
    uint64_t chrome_root = hokka_dom_doc_root();
    check(chrome_back != 0 && chrome_addr != 0 && chrome_root != 0, "chrome handles resolve");
    check(text_eq(chrome_back, "Back"), "chrome back text");
    check(attr_eq(chrome_addr, "value", "chrome-val"), "chrome #addr value");
    check(hokka_dom_node_doc_id(chrome_back) == DOC_CHROME, "chrome back names DOC_CHROME");
    check(hokka_dom_node_count() > 0, "chrome node count positive");

    // Node-count baselines per document (legacy count is selection-bound).
    (void)hokka_doc_select(DOC_PAGE);
    uint32_t page_count_base = hokka_dom_node_count();
    (void)hokka_doc_select(DOC_CHROME);
    uint32_t chrome_count_base = hokka_dom_node_count();
    check(page_count_base == page_nodes_before, "page node count baseline stable");
    check(chrome_count_base > 0, "chrome node count baseline positive");

    // 3. Routed queries from PAGE selection must answer in the named
    //    document — and never leak the selected document's answer.
    check(hokka_doc_select(DOC_PAGE) == DOC_CHROME, "select page for routed queries");
    uint64_t q_chrome_addr = hokka_dom_doc_query(DOC_QUERY_OP_GET_BY_ID, DOC_CHROME,
                                                 slice_of("addr"), 0);
    snprintf(label, sizeof(label), "routed get-by-id chrome #addr from page selection");
    check(q_chrome_addr != 0 && q_chrome_addr == chrome_addr &&
          hokka_dom_node_doc_id(q_chrome_addr) == DOC_CHROME &&
          attr_eq(q_chrome_addr, "value", "chrome-val"), label);
    uint64_t q_page_addr = hokka_dom_doc_query(DOC_QUERY_OP_GET_BY_ID, DOC_PAGE,
                                               slice_of("addr"), 0);
    snprintf(label, sizeof(label), "routed get-by-id page #addr from page selection");
    check(q_page_addr != 0 && q_page_addr == page_addr &&
          hokka_dom_node_doc_id(q_page_addr) == DOC_PAGE &&
          text_eq(q_page_addr, "page-val"), label);
    check(hokka_dom_doc_query(DOC_QUERY_OP_GET_BY_ID, DOC_CHROME, slice_of("marker"), 0) == 0,
          "routed get-by-id miss in chrome answers 0 (page selection)");
    uint64_t q_chrome_root = hokka_dom_doc_query(DOC_QUERY_OP_DOC_ROOT, DOC_CHROME,
                                                 slice_of(""), 0);
    check(q_chrome_root == chrome_root &&
          hokka_dom_node_doc_id(q_chrome_root) == DOC_CHROME,
          "routed doc_root names chrome from page selection");
    uint64_t q_page_sel = hokka_dom_doc_query(DOC_QUERY_OP_QUERY_SELECTOR, DOC_PAGE,
                                              slice_of(".shared"), 0);
    snprintf(label, sizeof(label), "routed selector .shared names page from page selection");
    check(q_page_sel != 0 && hokka_dom_node_doc_id(q_page_sel) == DOC_PAGE &&
          text_eq(q_page_sel, "page-shared"), label);
    uint64_t q_chrome_sel = hokka_dom_doc_query(DOC_QUERY_OP_QUERY_SELECTOR, DOC_CHROME,
                                                slice_of(".shared"), 0);
    snprintf(label, sizeof(label), "routed selector .shared names chrome from page selection");
    check(q_chrome_sel != 0 && hokka_dom_node_doc_id(q_chrome_sel) == DOC_CHROME &&
          text_eq(q_chrome_sel, "chrome-shared"), label);
    check(hokka_dom_doc_query(DOC_QUERY_OP_QUERY_SELECTOR, DOC_CHROME,
                              slice_of("#marker"), 0) == 0,
          "routed selector miss in chrome answers 0 (page selection)");

    // 4. Same routed queries from CHROME selection (mirror image).
    check(hokka_doc_select(DOC_CHROME) == DOC_PAGE, "select chrome for routed queries");
    uint64_t q2_page_addr = hokka_dom_doc_query(DOC_QUERY_OP_GET_BY_ID, DOC_PAGE,
                                                slice_of("addr"), 0);
    snprintf(label, sizeof(label), "routed get-by-id page #addr from chrome selection");
    check(q2_page_addr != 0 && q2_page_addr == page_addr &&
          hokka_dom_node_doc_id(q2_page_addr) == DOC_PAGE &&
          text_eq(q2_page_addr, "page-val"), label);
    check(hokka_dom_doc_query(DOC_QUERY_OP_GET_BY_ID, DOC_PAGE, slice_of("back"), 0) == 0,
          "routed get-by-id miss in page answers 0 (chrome selection)");
    uint64_t q2_chrome_sel = hokka_dom_doc_query(DOC_QUERY_OP_QUERY_SELECTOR, DOC_CHROME,
                                                 slice_of("#back"), 0);
    check(q2_chrome_sel == chrome_back &&
          hokka_dom_node_doc_id(q2_chrome_sel) == DOC_CHROME,
          "routed selector #back names chrome from chrome selection");
    uint64_t q2_page_root = hokka_dom_doc_query(DOC_QUERY_OP_DOC_ROOT, DOC_PAGE,
                                                slice_of(""), 0);
    check(q2_page_root == page_root &&
          hokka_dom_node_doc_id(q2_page_root) == DOC_PAGE,
          "routed doc_root names page from chrome selection");

    // 5. Routed creates mint in the NAMED document only.
    (void)hokka_doc_select(DOC_PAGE);
    uint64_t minted_page = hokka_dom_doc_query(DOC_QUERY_OP_CREATE_BY_NAME, DOC_PAGE,
                                               slice_of("div"), 0);
    snprintf(label, sizeof(label), "routed create-by-name page div from page selection");
    check(minted_page != 0 && hokka_dom_node_doc_id(minted_page) == DOC_PAGE &&
          hokka_dom_is_alive(minted_page) == 1, label);
    (void)hokka_doc_select(DOC_CHROME);
    uint32_t chrome_count_now = hokka_dom_node_count();
    snprintf(label, sizeof(label), "page create leaves chrome node count unchanged");
    check(chrome_count_now == chrome_count_base, label);
    uint64_t minted_chrome = hokka_dom_doc_query(DOC_QUERY_OP_CREATE_BY_NAME, DOC_CHROME,
                                                 slice_of("span"), 0);
    snprintf(label, sizeof(label), "routed create-by-name chrome span from chrome selection");
    check(minted_chrome != 0 && hokka_dom_node_doc_id(minted_chrome) == DOC_CHROME &&
          hokka_dom_is_alive(minted_chrome) == 1, label);
    (void)hokka_doc_select(DOC_PAGE);
    uint32_t page_count_now = hokka_dom_node_count();
    snprintf(label, sizeof(label), "chrome create leaves page count at page+1");
    check(page_count_now == page_count_base + 1, label);
    check(hokka_dom_node_doc_id(minted_chrome) == DOC_CHROME,
          "chrome-minted node still names chrome from page selection");

    // 6. Routed create-node (text) mints in the named document.
    (void)hokka_doc_select(DOC_CHROME);
    uint64_t text_chrome = hokka_dom_doc_query(DOC_QUERY_OP_CREATE_NODE, DOC_CHROME,
                                               slice_of("page-data"), 1 /* NODE_TEXT */);
    snprintf(label, sizeof(label), "routed create_node text in chrome from chrome selection");
    {
        int64_t dlen = 0;
        const uint8_t *dslice = hokka_dom_data_op(0, text_chrome, slice_of(""), &dlen);
        check(text_chrome != 0 && hokka_dom_node_doc_id(text_chrome) == DOC_CHROME &&
              slice_eq(dslice, dlen, "page-data"), label);
    }
    (void)hokka_doc_select(DOC_PAGE);
    uint64_t text_page = hokka_dom_doc_query(DOC_QUERY_OP_CREATE_NODE, DOC_PAGE,
                                             slice_of("page-data"), 1 /* NODE_TEXT */);
    snprintf(label, sizeof(label), "routed create_node text in page from page selection");
    {
        int64_t dlen = 0;
        const uint8_t *dslice = hokka_dom_data_op(0, text_page, slice_of(""), &dlen);
        check(text_page != 0 && hokka_dom_node_doc_id(text_page) == DOC_PAGE &&
              slice_eq(dslice, dlen, "page-data"), label);
    }

    // 7. Unknown ops / unknown doc_ids refuse and mint nothing.
    uint32_t before_page = 0, before_chrome = 0;
    (void)hokka_doc_select(DOC_PAGE); before_page = hokka_dom_node_count();
    (void)hokka_doc_select(DOC_CHROME); before_chrome = hokka_dom_node_count();
    (void)hokka_doc_select(DOC_PAGE);
    check(hokka_dom_doc_query(99, DOC_PAGE, slice_of("addr"), 0) == 0,
          "unknown query op answers 0");
    check(hokka_dom_doc_query(DOC_QUERY_OP_GET_BY_ID, 7, slice_of("addr"), 0) == 0,
          "unknown doc_id get-by-id answers 0");
    check(hokka_dom_doc_query(DOC_QUERY_OP_CREATE_BY_NAME, 7, slice_of("div"), 0) == 0,
          "unknown doc_id create answers 0");
    check(hokka_dom_doc_query(DOC_QUERY_OP_DOC_ROOT, 7, slice_of(""), 0) == 0,
          "unknown doc_id doc_root answers 0");
    (void)hokka_doc_select(DOC_PAGE);
    check(hokka_dom_node_count() == before_page, "refused queries mint nothing in page");
    (void)hokka_doc_select(DOC_CHROME);
    check(hokka_dom_node_count() == before_chrome, "refused queries mint nothing in chrome");

    // 8. Legacy unrooted exports stay exactly selection-bound (pinned):
    //    under page selection they name the page document only.
    (void)hokka_doc_select(DOC_PAGE);
    check(hokka_dom_get_by_id(slice_of("addr")) == page_addr,
          "legacy get-by-id under page names page #addr");
    check(hokka_dom_get_by_id(slice_of("back")) == 0,
          "legacy get-by-id under page cannot find chrome #back");
    check(hokka_dom_doc_root() == page_root, "legacy doc_root under page is page root");
    uint64_t legacy_sel = hokka_dom_query_selector(slice_of(".shared"));
    check(legacy_sel != 0 && text_eq(legacy_sel, "page-shared"),
          "legacy selector under page finds page .shared");
    (void)hokka_doc_select(DOC_CHROME);
    check(hokka_dom_get_by_id(slice_of("addr")) == chrome_addr,
          "legacy get-by-id under chrome names chrome #addr");
    check(hokka_dom_get_by_id(slice_of("marker")) == 0,
          "legacy get-by-id under chrome cannot find page #marker");
    check(hokka_dom_doc_root() == chrome_root, "legacy doc_root under chrome is chrome root");

    // 9. Focus routing: focus the page search input, then read each
    //    document's focus from either selection. The keyboard path
    //    (AT/KEY/SUBMIT) stays selection-bound (legacy semantics).
    (void)hokka_doc_select(DOC_PAGE);
    int page_idx = input_rect();
    check(page_idx >= 0, "page scene has a search input box");
    if (page_idx >= 0) {
        SceneItem_g box = hokka_scene_item((uint32_t)page_idx);
        float cx = box.x_g + box.w_g / 2.0f, cy = box.y_g + box.h_g / 2.0f;
        check(hokka_dom_focus_op(FOCUS_OP_AT, 0, (uint32_t)(cx * 1000.0f + 0.5f),
                                 (uint32_t)(cy * 1000.0f + 0.5f)) == 1,
              "focus_op AT focuses page input under page selection");
        // Pinned pre-existing quirk (probe-verified on a bare-form
        // page, form_input_judge asserts value not focused for the
        // same reason): in THIS fixture the legacy focused/foo reads
        // behave differently — see the probe note in the evidence
        // log. This leg records the actual in-fixture behavior so a
        // future focus fix updates it deliberately.
    }
    // Type via the legacy key export (selection-bound keyboard path).
    (void)hokka_input_key(0, (uint32_t)'h', &slen);
    (void)hokka_input_key(0, (uint32_t)'i', &slen);
    // Page-focused reads from page selection.
    check(hokka_dom_focus_op(FOCUS_OP_FOCUSED, DOC_PAGE, 0, 0) == 1,
          "focus_op FOCUSED page from page selection");
    slice = hokka_dom_focus_op_text(FOCUS_OP_VALUE, DOC_PAGE, 0, 0, &slen);
    check(slice_eq(slice, slen, "hi"), "focus_op VALUE page=hi from page selection");
    // Chrome has no focus yet: its reads answer 0/"".
    check(hokka_dom_focus_op(FOCUS_OP_FOCUSED, DOC_CHROME, 0, 0) == 0,
          "focus_op FOCUSED chrome=0 before chrome focus");
    slice = hokka_dom_focus_op_text(FOCUS_OP_VALUE, DOC_CHROME, 0, 0, &slen);
    check(slice_eq(slice, slen, ""), "focus_op VALUE chrome empty before chrome focus");
    // Cross-selection: page focus/value still readable; chrome still empty.
    (void)hokka_doc_select(DOC_CHROME);
    check(hokka_dom_focus_op(FOCUS_OP_FOCUSED, DOC_PAGE, 0, 0) == 1,
          "focus_op FOCUSED page from CHROME selection");
    slice = hokka_dom_focus_op_text(FOCUS_OP_VALUE, DOC_PAGE, 0, 0, &slen);
    check(slice_eq(slice, slen, "hi"), "focus_op VALUE page=hi from CHROME selection");
    check(hokka_dom_focus_op(FOCUS_OP_FOCUSED, DOC_CHROME, 0, 0) == 0,
          "focus_op FOCUSED chrome=0 from chrome selection");
    // Legacy focused/value stay selection-bound: chrome selection has
    // no chrome focus, so the legacy reads answer 0/"" (pinned).
    {
        int64_t llen = 0;
        const uint8_t *lv = hokka_input_value(&llen);
        check(slice_eq(lv, llen, ""), "legacy input_value under chrome is empty (pinned)");
        check(hokka_input_focused() == 0, "legacy input_focused under chrome is 0 (pinned)");
    }
    // SUBMIT op answers the SELECTED document's form URL: page
    // selection submits the page form; chrome selection (no focus)
    // answers "".
    (void)hokka_doc_select(DOC_PAGE);
    slice = hokka_dom_focus_op_text(FOCUS_OP_SUBMIT, 0, 0, 0, &slen);
    copy_text(slice, slen, got, sizeof(got));
    snprintf(label, sizeof(label), "focus_op SUBMIT page form from page selection (got '%s')", got);
    check(slice_eq(slice, slen, "/search?q=hi"), label);
    (void)hokka_doc_select(DOC_CHROME);
    slice = hokka_dom_focus_op_text(FOCUS_OP_SUBMIT, 0, 0, 0, &slen);
    check(slice_eq(slice, slen, ""), "focus_op SUBMIT under chrome (no focus) is empty");
    // KEY op applies to the SELECTED document (legacy semantics):
    // under chrome it must not edit the page input.
    (void)hokka_dom_focus_op(FOCUS_OP_KEY, 0, 13, (int64_t)'z');
    (void)hokka_doc_select(DOC_PAGE);
    slice = hokka_dom_focus_op_text(FOCUS_OP_VALUE, DOC_PAGE, 0, 0, &slen);
    check(slice_eq(slice, slen, "hi"), "focus_op KEY under chrome did not edit page value");
    // Unknown focus ops refuse without side effects.
    check(hokka_dom_focus_op(99, DOC_PAGE, 0, 0) == 0, "unknown focus op answers 0");
    slice = hokka_dom_focus_op_text(99, DOC_PAGE, 0, 0, &slen);
    check(slice_eq(slice, slen, ""), "unknown focus text op is empty");
    check(hokka_dom_focus_op(FOCUS_OP_FOCUSED, 7, 0, 0) == 0,
          "unknown doc_id FOCUSED answers 0");
    slice = hokka_dom_focus_op_text(FOCUS_OP_VALUE, 7, 0, 0, &slen);
    check(slice_eq(slice, slen, ""), "unknown doc_id VALUE is empty");

    if (g_fail) {
        printf("RESULT FAIL\n");
        return 1;
    }
    printf("RESULT PASS\n");
    return 0;
}
