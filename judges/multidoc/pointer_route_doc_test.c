// ============================================================================
// judges/multidoc/pointer_route_doc_test.c — pointer, selection and
//                                            hit-test resolve in the named
//                                            document (batch 17)
// ============================================================================
//
// WHY
//   #206 stage 1: batches 7-16 routed every handle-, id-, focus-, query-
//   and document-state-taking export by its document token. The pointer
//   family in core/pointer.goose is the largest remaining selection-
//   bound surface. Hover and text selection are per-engine state
//   (eng.hover_dense, eng.sel_anchor/focus/rects live in Engine), yet
//   every export resolves only in doc_cur's engine:
//   `hokka_pointer_move/leave/needs_layout/select_click/begin_select/
//   extend_select`, `hokka_selection_all/clear/rect_count/rect/text`,
//   and `hokka_hit_test_owner` (pointer.goose) plus
//   `hokka_hit_test_href/attr/image` (hokka.goose). A trusted host
//   driver hit-testing the chrome document (or reading the page
//   selection) under the other selection silently hit-tests the
//   SELECTED document: the chrome command button reports the page's
//   cursor, a chrome selection reads as the page's text, and
//   `hokka_hit_test_owner` mints a handle stamped for the wrong
//   engine. Three multiplexed exports follow the batch-15/16
//   precedent (no per-verb exports; Goose exports are budget-capped),
//   one per return shape:
//   - `hokka_pointer_op(op, doc_id, arg1, arg2, arg_bytes)` -> u64:
//     0 MOVE (arg1/arg2 = x/y milli, returns the cursor kind),
//     1 LEAVE, 2 NEEDS_LAYOUT, 3 SELECT_CLICK (arg_bytes = click
//     count; 0 behaves as a plain click), 4 BEGIN_SELECT,
//     5 EXTEND_SELECT, 6 SELECTION_ALL, 7 SELECTION_CLEAR,
//     8 SELECTION_RECT_COUNT, 10 HIT_TEST_OWNER (handle minted in
//     the named document) — all in the document `doc_id` names.
//   - `hokka_pointer_op_text(op, doc_id, arg1, arg2, text)`: slice
//     ops — 0 HIT_TEST_HREF, 1 HIT_TEST_ATTR (text = attribute
//     name), 2 HIT_TEST_IMAGE (arg1/arg2 = x/y milli for all three),
//     3 SELECTION_TEXT.
//   - `hokka_pointer_op_rect(doc_id, idx)` -> SelRect: the rect
//     cannot ride the u64 multiplex without losing float geometry,
//     so this one family gets a struct-returning multiplex.
//   Unknown ops/doc_ids answer 0/""/zero-rect and touch neither
//   engine (other document's hover, selection and dirty flags
//   pinned). The legacy exports keep their exact selection-bound
//   semantics (pinned by the judge) — shells keep working unchanged;
//   the routed surface widens only the trusted C/Rust host surface.
//   Script boundary unchanged: no `__hk_*` prim exposes any of the
//   three exports (host/js_prims.c has no pointer/selection prim
//   at all, #19).
//
// WHAT
//   Loads page and chrome documents side by side with disjoint
//   discriminators (page link `next.html` + text "page words here" +
//   <img src=page.png>; chrome text "chrome words here" + button
//   data-hokka-command=chrome-cmd + <img src=chrome.png>), then
//   requires:
//   - MOVE/LEAVE/NEEDS_LAYOUT name the requested document from
//     EITHER selection (page link = CURSOR_POINTER, text =
//     CURSOR_TEXT; a chrome-only hover move dirties only chrome's
//     needs-layout flag — the page flag, consumed by a relayout
//     first, is pinned unchanged);
//   - selection writes (BEGIN_SELECT / EXTEND_SELECT / SELECT_CLICK
//     incl. double-click word select / SELECTION_ALL / CLEAR) land
//     in the NAMED document only (other document's rect count and
//     text pinned unchanged), and the reads (RECT_COUNT / RECT /
//     TEXT) name the requested document from either selection;
//   - HIT_TEST_OWNER mints in the NAMED document (the handle's
//     doc_id names it) from either selection;
//   - HIT_TEST_HREF / ATTR / IMAGE name the requested document from
//     either selection (page link href, chrome data-hokka-command,
//     per-document image src; a miss in the named document is ""
//     even where the other document hits at the same point — and
//     never the other document's value);
//   - unknown ops/doc_ids answer 0/""/zero-rect and mutate nothing
//     (both selections and rect counts pinned);
//   - legacy exports keep exact selection-bound semantics (pinned):
//     under page selection `hokka_pointer_move`/`hokka_selection_text`
//     name page only and vice versa — batch 17 cannot silently widen
//     them.
//
// WHERE
//   `make multidoc-test` ──builds/runs──▶ this test ──▶ core exports
//
// INVARIANTS
//   - Judge and implementation change in separate commits [M:I10].
//   - Exit 0 = PASS; every failed check prints one line and exits 1.
//
// MONOGRAPH   [M:I10] [M:I9] [M:I1] [M:Y8] [M:HOKKA_UI]
// ============================================================================
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "hokka_core.h"

#define DOC_PAGE   0u
#define DOC_CHROME 1u

// Cursor kinds (core/pointer.goose): ARROW 0, POINTER 1, TEXT 2.
#define CURSOR_ARROW   0u
#define CURSOR_POINTER 1u
#define CURSOR_TEXT    2u

// Numeric pointer ops (batch 17): see the header above.
#define PTR_MOVE                 0u
#define PTR_LEAVE                1u
#define PTR_NEEDS_LAYOUT         2u
#define PTR_SELECT_CLICK         3u
#define PTR_BEGIN_SELECT         4u
#define PTR_EXTEND_SELECT        5u
#define PTR_SELECTION_ALL        6u
#define PTR_SELECTION_CLEAR      7u
#define PTR_SELECTION_RECT_COUNT 8u
#define PTR_HIT_TEST_OWNER       10u

// Text pointer ops (batch 17): see the header above.
#define PTR_TEXT_HREF      0u
#define PTR_TEXT_ATTR      1u
#define PTR_TEXT_IMAGE     2u
#define PTR_TEXT_SELECTION 3u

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

// True when `text` contains `needle`.
static int contains(const char *text, const char *needle) {
    return text && strstr(text, needle) != NULL;
}

// Wraps a C string as a core slice.
static sl_u8 slice_of(const char *text) {
    sl_u8 slice = {(uint8_t *)text, (int64_t)strlen(text)};
    return slice;
}

// Loads `html` into the selected document at an 800 px viewport.
static uint32_t load_frame(const char *html, int64_t len) {
    hokka_doc_reset();
    sl_u8 text = {(uint8_t *)html, len};
    return hokka_load_html(text, 800.0f);
}

static const char kPageHtml[] =
    "<html><head><style>"
    "p { color: #ff0000 } p:hover { color: #0000ff }"
    "img { width: 40px; height: 30px }"
    "</style></head><body>"
    "<p>page words here</p>"
    "<a href=\"next.html\">next</a>"
    "<img src=page.png width=40 height=30>"
    "</body></html>";

static const char kChromeHtml[] =
    "<html><head><style>"
    "p { color: #00ff00 } p:hover { color: #ffff00 }"
    "img { width: 40px; height: 30px }"
    "</style></head><body>"
    "<p>chrome words here</p>"
    "<button data-hokka-command=\"chrome-cmd\">cmd</button>"
    "<img src=chrome.png width=40 height=30>"
    "</body></html>";

// Finds the first scene text item whose text contains `needle` under
// the CURRENT selection (legacy scene read). Returns its index or -1.
static int find_text_item(const char *needle) {
    uint32_t count = hokka_scene_count();
    for (uint32_t i = 0; i < count; i++) {
        SceneItem_g it = hokka_scene_item(i);
        if (it.kind_g != 2) continue;
        int64_t len = 0;
        const uint8_t *p = hokka_scene_text(i, &len);
        if (len > 0 && p) {
            char buf[128];
            size_t n = (size_t)len < sizeof(buf) - 1 ? (size_t)len : sizeof(buf) - 1;
            memcpy(buf, p, n);
            buf[n] = '\0';
            if (strstr(buf, needle)) return (int)i;
        }
    }
    return -1;
}

// Point (x, y) milli-coordinates 2 px inside scene item `idx` under
// the current selection.
static void item_point(uint32_t idx, uint32_t *x_milli, uint32_t *y_milli) {
    SceneItem_g it = hokka_scene_item(idx);
    *x_milli = (uint32_t)((it.x_g + 2.0f) * 1000.0f);
    *y_milli = (uint32_t)((it.y_g + 2.0f) * 1000.0f);
}

// Copies a core text slice into a NUL-terminated buffer.
static void copy_text(const uint8_t *ptr, int64_t len, char *out, size_t out_size) {
    size_t n = 0;
    if (ptr && len > 0) {
        n = (size_t)len;
        if (n >= out_size) n = out_size - 1;
        memcpy(out, ptr, n);
    }
    out[n] = '\0';
}

// Reads the named document's selection text through the routed op.
static void routed_selection_text(uint32_t doc_id, char *out, size_t out_size) {
    int64_t len = 0;
    const uint8_t *slice =
        hokka_pointer_op_text(PTR_TEXT_SELECTION, doc_id, 0, 0, slice_of(""), &len);
    copy_text(slice, len, out, out_size);
}

int main(int argc, char **argv) {
    goose_init(argc, argv);
    const char *page_path = (argc > 1) ? argv[1] : "fixtures/welcome.html";
    (void)page_path;

    char label[256];
    char buf[8192];
    int64_t slen = 0;
    const uint8_t *slice = 0;

    // 1. Page document under page selection; capture geometry probes.
    (void)hokka_doc_select(DOC_PAGE);
    check(load_frame(kPageHtml, (int64_t)sizeof(kPageHtml) - 1) > 0, "page renders");
    // An <img> emits a SCENE_IMAGE item only once the host supplies
    // decoded dimensions (layout_img_inline early-returns on
    // img_id == 0): record meta under the owning selection and
    // relayout BEFORE capturing any geometry probe (the relayout
    // rebuilds the scene, so pre-meta points would be stale).
    check(hokka_image_count() == 1, "page image discovered (probe)");
    hokka_image_set_meta_decoded(0, 101, 40, 30, 40, 30, 0);
    (void)hokka_recompute_and_layout(800.0f);
    int page_words = find_text_item("page words");
    int page_link = find_text_item("next");
    check(page_words >= 0 && page_link >= 0, "page text runs present (probe)");
    uint32_t pw_x = 0, pw_y = 0, pl_x = 0, pl_y = 0;
    if (page_words >= 0) item_point((uint32_t)page_words, &pw_x, &pw_y);
    if (page_link >= 0) item_point((uint32_t)page_link, &pl_x, &pl_y);
    uint32_t page_img_x = 0, page_img_y = 0;
    {
        uint32_t count = hokka_scene_count();
        for (uint32_t i = 0; i < count; i++) {
            SceneItem_g it = hokka_scene_item(i);
            if (it.kind_g == 3) {
                page_img_x = (uint32_t)((it.x_g + 2.0f) * 1000.0f);
                page_img_y = (uint32_t)((it.y_g + 2.0f) * 1000.0f);
                break;
            }
        }
    }
    check(page_img_x > 0, "page image item present (probe)");

    // 2. Chrome document next to it; same shape, different values.
    check(hokka_doc_select(DOC_CHROME) == DOC_PAGE, "select chrome");
    check(load_frame(kChromeHtml, (int64_t)sizeof(kChromeHtml) - 1) > 0, "chrome renders");
    check(hokka_image_count() == 1, "chrome image discovered (probe)");
    hokka_image_set_meta_decoded(0, 202, 40, 30, 40, 30, 0);
    (void)hokka_recompute_and_layout(800.0f);
    int chrome_words = find_text_item("chrome words");
    int chrome_cmd = find_text_item("cmd");
    check(chrome_words >= 0 && chrome_cmd >= 0, "chrome text runs present (probe)");
    uint32_t cw_x = 0, cw_y = 0, cc_x = 0, cc_y = 0;
    if (chrome_words >= 0) item_point((uint32_t)chrome_words, &cw_x, &cw_y);
    if (chrome_cmd >= 0) item_point((uint32_t)chrome_cmd, &cc_x, &cc_y);
    uint32_t chrome_img_x = 0, chrome_img_y = 0;
    {
        uint32_t count = hokka_scene_count();
        for (uint32_t i = 0; i < count; i++) {
            SceneItem_g it = hokka_scene_item(i);
            if (it.kind_g == 3) {
                chrome_img_x = (uint32_t)((it.x_g + 2.0f) * 1000.0f);
                chrome_img_y = (uint32_t)((it.y_g + 2.0f) * 1000.0f);
                break;
            }
        }
    }
    check(chrome_img_x > 0, "chrome image item present (probe)");

    // 3. MOVE/LEAVE/NEEDS_LAYOUT name the requested document from
    //    PAGE selection (mirror image from chrome in section 4).
    (void)hokka_doc_select(DOC_PAGE);
    (void)hokka_pointer_op(PTR_LEAVE, DOC_PAGE, 0, 0, 0);
    (void)hokka_pointer_op(PTR_LEAVE, DOC_CHROME, 0, 0, 0);
    uint64_t page_nl_before = hokka_pointer_op(PTR_NEEDS_LAYOUT, DOC_PAGE, 0, 0, 0);
    snprintf(label, sizeof(label), "move(page text)=TEXT from page selection");
    check(hokka_pointer_op(PTR_MOVE, DOC_PAGE, pw_x, pw_y, 0) == CURSOR_TEXT, label);
    snprintf(label, sizeof(label), "move(page link)=POINTER from page selection");
    check(hokka_pointer_op(PTR_MOVE, DOC_PAGE, pl_x, pl_y, 0) == CURSOR_POINTER, label);
    // NEEDS_LAYOUT semantics (pointer_selection_judge): the flag is
    // scene_dirty — set by the first hover change, sticky until a
    // relayout, and NOT cleared by reading it. Pin the routing
    // contract instead: a chrome-only hover change must not SET the
    // page flag. Consume the page flag via a relayout under page
    // selection first (probe-verified), then a chrome move must
    // leave the page flag 0 while chrome's own flag reads 1.
    (void)hokka_recompute_and_layout(800.0f);
    page_nl_before = hokka_pointer_op(PTR_NEEDS_LAYOUT, DOC_PAGE, 0, 0, 0);
    snprintf(label, sizeof(label), "page needs_layout consumed by relayout (got %llu)",
             (unsigned long long)page_nl_before);
    check(page_nl_before == 0, label);
    snprintf(label, sizeof(label), "move(chrome text)=TEXT from page selection");
    check(hokka_pointer_op(PTR_MOVE, DOC_CHROME, cw_x, cw_y, 0) == CURSOR_TEXT, label);
    snprintf(label, sizeof(label),
             "chrome hover move dirties chrome only (page flag %llu -> %llu)",
             (unsigned long long)page_nl_before,
             (unsigned long long)hokka_pointer_op(PTR_NEEDS_LAYOUT, DOC_PAGE, 0, 0, 0));
    check(hokka_pointer_op(PTR_NEEDS_LAYOUT, DOC_PAGE, 0, 0, 0) == page_nl_before &&
          hokka_pointer_op(PTR_NEEDS_LAYOUT, DOC_CHROME, 0, 0, 0) == 1, label);
    // Off-document point answers ARROW in both documents (control).
    check(hokka_pointer_op(PTR_MOVE, DOC_PAGE, 500000, 5000000, 0) == CURSOR_ARROW &&
          hokka_pointer_op(PTR_MOVE, DOC_CHROME, 500000, 5000000, 0) == CURSOR_ARROW,
          "move far off both documents is ARROW (control)");

    // 4. MOVE names the requested document from CHROME selection.
    (void)hokka_pointer_op(PTR_LEAVE, DOC_PAGE, 0, 0, 0);
    (void)hokka_pointer_op(PTR_LEAVE, DOC_CHROME, 0, 0, 0);
    (void)hokka_doc_select(DOC_CHROME);
    check(hokka_pointer_op(PTR_MOVE, DOC_PAGE, pw_x, pw_y, 0) == CURSOR_TEXT,
          "move(page text)=TEXT from chrome selection");
    check(hokka_pointer_op(PTR_MOVE, DOC_PAGE, pl_x, pl_y, 0) == CURSOR_POINTER,
          "move(page link)=POINTER from chrome selection");
    check(hokka_pointer_op(PTR_MOVE, DOC_CHROME, cw_x, cw_y, 0) == CURSOR_TEXT,
          "move(chrome text)=TEXT from chrome selection");
    (void)hokka_pointer_op(PTR_LEAVE, DOC_PAGE, 0, 0, 0);
    (void)hokka_pointer_op(PTR_LEAVE, DOC_CHROME, 0, 0, 0);

    // 5. Selection writes land in the NAMED document only; reads name
    //    the requested document from either selection.
    (void)hokka_doc_select(DOC_CHROME);
    snprintf(label, sizeof(label), "begin_select(page text)=1 from chrome selection");
    check(hokka_pointer_op(PTR_BEGIN_SELECT, DOC_PAGE, pw_x, pw_y, 0) == 1, label);
    uint64_t page_rects = hokka_pointer_op(PTR_SELECTION_RECT_COUNT, DOC_PAGE, 0, 0, 0);
    // A plain click collapses anchor==focus, so sel_rects rebuilds
    // empty (probe-verified: begin_select then rect_count == 0 on
    // the legacy path too); the rect appears on EXTEND below.
    snprintf(label, sizeof(label), "page rect count after begin is 0 (got %llu)",
             (unsigned long long)page_rects);
    check(page_rects == 0, label);
    check(hokka_pointer_op(PTR_SELECTION_RECT_COUNT, DOC_CHROME, 0, 0, 0) == 0,
          "chrome rect count still 0 after page begin_select");
    check(hokka_pointer_op(PTR_EXTEND_SELECT, DOC_PAGE, pl_x, pl_y, 0) == 1,
          "extend_select(page) from chrome selection");
    page_rects = hokka_pointer_op(PTR_SELECTION_RECT_COUNT, DOC_PAGE, 0, 0, 0);
    snprintf(label, sizeof(label), "page rect count after extend >0 (got %llu)",
             (unsigned long long)page_rects);
    check(page_rects >= 1, label);
    routed_selection_text(DOC_PAGE, buf, sizeof(buf));
    snprintf(label, sizeof(label), "page selection text names page (got '%s')", buf);
    check(contains(buf, "page words") && !contains(buf, "chrome words"), label);
    routed_selection_text(DOC_CHROME, buf, sizeof(buf));
    check(buf[0] == '\0', "chrome selection text empty (nothing selected there)");
    {
        SelRect_g r = hokka_pointer_op_rect(DOC_PAGE, 0);
        snprintf(label, sizeof(label), "page rect(0) is a live rect (y=%f h=%f)",
                 (double)r.y_g, (double)r.h_g);
        check(r.h_g > 0.0f && r.w_g > 0.0f, label);
        SelRect_g z = hokka_pointer_op_rect(DOC_CHROME, 0);
        check(z.x_g == 0.0f && z.y_g == 0.0f && z.w_g == 0.0f && z.h_g == 0.0f,
              "chrome rect(0) is the zero rect (nothing selected)");
    }
    // Chrome selection from PAGE selection; page untouched.
    (void)hokka_doc_select(DOC_PAGE);
    check(hokka_pointer_op(PTR_SELECTION_ALL, DOC_CHROME, 0, 0, 0) == 1,
          "selection_all(chrome) from page selection");
    routed_selection_text(DOC_CHROME, buf, sizeof(buf));
    snprintf(label, sizeof(label), "chrome selection text names chrome (got '%s')", buf);
    check(contains(buf, "chrome words") && !contains(buf, "page words"), label);
    routed_selection_text(DOC_PAGE, buf, sizeof(buf));
    check(contains(buf, "page words"),
          "page selection unchanged by chrome select_all");
    // Clear names the document only.
    (void)hokka_pointer_op(PTR_SELECTION_CLEAR, DOC_CHROME, 0, 0, 0);
    check(hokka_pointer_op(PTR_SELECTION_RECT_COUNT, DOC_CHROME, 0, 0, 0) == 0,
          "chrome rects cleared by routed clear");
    check(hokka_pointer_op(PTR_SELECTION_RECT_COUNT, DOC_PAGE, 0, 0, 0) >= 1,
          "page rects kept after chrome clear");
    // Double-click word select rides SELECT_CLICK with click_count=2
    // in arg_bytes; the page point sits 2 px into "page words here",
    // so the word is "page".
    check(hokka_pointer_op(PTR_SELECT_CLICK, DOC_PAGE, pw_x, pw_y, 2) == 1,
          "select_click(page, word) from page selection");
    routed_selection_text(DOC_PAGE, buf, sizeof(buf));
    snprintf(label, sizeof(label), "word select(page) is 'page' (got '%s')", buf);
    check(strcmp(buf, "page") == 0, label);
    // Plain click (count 1) collapses to a caret; off-text begin in
    // chrome answers 0 and clears only chrome (already empty).
    check(hokka_pointer_op(PTR_SELECT_CLICK, DOC_PAGE, pw_x, pw_y, 1) == 1,
          "select_click(page, plain) from page selection");
    check(hokka_pointer_op(PTR_BEGIN_SELECT, DOC_CHROME, 500000, 5000000, 0) == 0,
          "begin_select(chrome, off text)=0");
    // Restore a real page selection for the pins below.
    check(hokka_pointer_op(PTR_SELECTION_ALL, DOC_PAGE, 0, 0, 0) == 1,
          "selection_all(page) restores the page selection");

    // 6. HIT_TEST_OWNER mints in the NAMED document.
    (void)hokka_doc_select(DOC_CHROME);
    uint64_t owner_page = hokka_pointer_op(PTR_HIT_TEST_OWNER, DOC_PAGE, pw_x, pw_y, 0);
    snprintf(label, sizeof(label), "hit_test_owner(page text) minted (got %llu)",
             (unsigned long long)owner_page);
    check(owner_page != 0, label);
    check(hokka_dom_node_doc_id(owner_page) == DOC_PAGE,
          "hit_test_owner(page) handle names the page document");
    uint64_t owner_chrome = hokka_pointer_op(PTR_HIT_TEST_OWNER, DOC_CHROME, cw_x, cw_y, 0);
    check(owner_chrome != 0 && hokka_dom_node_doc_id(owner_chrome) == DOC_CHROME,
          "hit_test_owner(chrome) handle names the chrome document");
    (void)hokka_doc_select(DOC_PAGE);
    uint64_t owner_chrome2 = hokka_pointer_op(PTR_HIT_TEST_OWNER, DOC_CHROME, cc_x, cc_y, 0);
    check(owner_chrome2 != 0 && hokka_dom_node_doc_id(owner_chrome2) == DOC_CHROME,
          "hit_test_owner(chrome cmd) names chrome from page selection");
    check(hokka_pointer_op(PTR_HIT_TEST_OWNER, DOC_PAGE, 500000, 5000000, 0) == 0,
          "hit_test_owner(page, off page)=0");

    // 7. HIT_TEST_HREF / ATTR / IMAGE name the requested document.
    (void)hokka_doc_select(DOC_CHROME);
    slice = hokka_pointer_op_text(PTR_TEXT_HREF, DOC_PAGE, pl_x, pl_y, slice_of(""), &slen);
    snprintf(label, sizeof(label), "href(page link) from chrome selection (len %lld)",
             (long long)slen);
    check(slice_eq(slice, slen, "next.html"), label);
    slice = hokka_pointer_op_text(PTR_TEXT_HREF, DOC_CHROME, pl_x, pl_y, slice_of(""), &slen);
    check(slice_eq(slice, slen, ""),
          "href(chrome at page-link point) empty (chrome has no link there)");
    slice = hokka_pointer_op_text(PTR_TEXT_HREF, DOC_CHROME, cc_x, cc_y, slice_of(""), &slen);
    check(slice_eq(slice, slen, ""), "href(chrome button) empty (not a link)");
    slice = hokka_pointer_op_text(PTR_TEXT_ATTR, DOC_CHROME, cc_x, cc_y,
                                  slice_of("data-hokka-command"), &slen);
    snprintf(label, sizeof(label), "attr(chrome cmd) from chrome selection (len %lld)",
             (long long)slen);
    check(slice_eq(slice, slen, "chrome-cmd"), label);
    slice = hokka_pointer_op_text(PTR_TEXT_ATTR, DOC_PAGE, cc_x, cc_y,
                                  slice_of("data-hokka-command"), &slen);
    check(slice_eq(slice, slen, ""),
          "attr(page at chrome-cmd point) empty (page has no such attr there)");
    slice = hokka_pointer_op_text(PTR_TEXT_IMAGE, DOC_PAGE, page_img_x, page_img_y,
                                  slice_of(""), &slen);
    snprintf(label, sizeof(label), "image(page) from chrome selection (len %lld)",
             (long long)slen);
    check(slice_eq(slice, slen, "page.png"), label);
    slice = hokka_pointer_op_text(PTR_TEXT_IMAGE, DOC_CHROME, chrome_img_x, chrome_img_y,
                                  slice_of(""), &slen);
    check(slice_eq(slice, slen, "chrome.png"), "image(chrome) from chrome selection");
    // At the PAGE image point, chrome answers with its own image (the
    // layouts have the same shape) or a miss — never "page.png".
    slice = hokka_pointer_op_text(PTR_TEXT_IMAGE, DOC_CHROME, page_img_x, page_img_y,
                                  slice_of(""), &slen);
    check(!slice_eq(slice, slen, "page.png") &&
          (slice_eq(slice, slen, "chrome.png") || slice_eq(slice, slen, "")),
          "image(chrome at page-image point) names chrome only or misses");

    // 8. Unknown ops / unknown doc_ids refuse and mutate nothing.
    uint64_t page_rects_before =
        hokka_pointer_op(PTR_SELECTION_RECT_COUNT, DOC_PAGE, 0, 0, 0);
    uint64_t chrome_rects_before =
        hokka_pointer_op(PTR_SELECTION_RECT_COUNT, DOC_CHROME, 0, 0, 0);
    check(hokka_pointer_op(99, DOC_PAGE, pw_x, pw_y, 0) == 0, "unknown numeric op answers 0");
    check(hokka_pointer_op(99, DOC_CHROME, cw_x, cw_y, 0) == 0,
          "unknown numeric op answers 0 (chrome)");
    check(hokka_pointer_op(PTR_MOVE, 7, pw_x, pw_y, 0) == CURSOR_ARROW,
          "unknown doc_id move answers ARROW (0)");
    check(hokka_pointer_op(PTR_SELECTION_ALL, 7, 0, 0, 0) == 0,
          "unknown doc_id select_all answers 0");
    check(hokka_pointer_op(PTR_HIT_TEST_OWNER, 7, pw_x, pw_y, 0) == 0,
          "unknown doc_id owner answers 0");
    slice = hokka_pointer_op_text(99, DOC_PAGE, pw_x, pw_y, slice_of(""), &slen);
    check(slice_eq(slice, slen, ""), "unknown text op is empty");
    slice = hokka_pointer_op_text(PTR_TEXT_HREF, 7, pl_x, pl_y, slice_of(""), &slen);
    check(slice_eq(slice, slen, ""), "unknown doc_id href is empty");
    slice = hokka_pointer_op_text(PTR_TEXT_SELECTION, 7, 0, 0, slice_of(""), &slen);
    check(slice_eq(slice, slen, ""), "unknown doc_id selection text is empty");
    {
        SelRect_g z = hokka_pointer_op_rect(7, 0);
        check(z.x_g == 0.0f && z.y_g == 0.0f && z.w_g == 0.0f && z.h_g == 0.0f,
              "unknown doc_id rect is the zero rect");
        SelRect_g oob = hokka_pointer_op_rect(DOC_PAGE, 9999);
        check(oob.x_g == 0.0f && oob.y_g == 0.0f && oob.w_g == 0.0f && oob.h_g == 0.0f,
              "out-of-range rect is the zero rect");
    }
    check(hokka_pointer_op(PTR_SELECTION_RECT_COUNT, DOC_PAGE, 0, 0, 0) == page_rects_before &&
          hokka_pointer_op(PTR_SELECTION_RECT_COUNT, DOC_CHROME, 0, 0, 0) == chrome_rects_before,
          "refused ops leave both selections stable");
    routed_selection_text(DOC_PAGE, buf, sizeof(buf));
    check(contains(buf, "page words"), "page selection survived refused ops");

    // 9. Legacy exports stay exactly selection-bound (pinned).
    (void)hokka_doc_select(DOC_PAGE);
    check(hokka_pointer_move(pw_x / 1000.0f, pw_y / 1000.0f) == CURSOR_TEXT,
          "legacy move under page names page (pinned)");
    slice = hokka_selection_text(&slen);
    copy_text(slice, slen, buf, sizeof(buf));
    check(contains(buf, "page words"), "legacy selection text under page names page (pinned)");
    (void)hokka_doc_select(DOC_CHROME);
    check(hokka_pointer_move(cw_x / 1000.0f, cw_y / 1000.0f) == CURSOR_TEXT,
          "legacy move under chrome names chrome (pinned)");
    check(hokka_selection_rect_count() == 0,
          "legacy rect count under chrome sees chrome's empty selection (pinned)");
    slice = hokka_selection_text(&slen);
    check(slen == 0, "legacy selection text under chrome is chrome's (empty, pinned)");
    (void)hokka_doc_select(DOC_PAGE);
    check(hokka_selection_rect_count() >= 1,
          "page selection intact under page after pinned legacy reads");

    if (g_fail) {
        printf("RESULT FAIL\n");
        return 1;
    }
    printf("RESULT PASS\n");
    return 0;
}
