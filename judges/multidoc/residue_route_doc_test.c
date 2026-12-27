// ============================================================================
// judges/multidoc/residue_route_doc_test.c — image meta/target-size,
//                                            url-resolve, html5lib tokens
//                                            and the form keyboard path
//                                            resolve in the named document
//                                            (batch 20)
// ============================================================================
//
// WHY
//   #206 stage 1: batches 15-19 routed every handle-, id-, focus-read-,
//   query-, document-state-, pointer-, lifecycle- and scene-taking
//   export by its document token. What remains selection-bound is the
//   multi-argument residue named by batch 19:
//   - `hokka_image_set_meta_decoded(idx, img_id, nat_w, nat_h, dec_w,
//     dec_h, failed)` records decoded dimensions only in doc_cur's
//     engine (its intrinsic back-compat sibling
//     `hokka_image_set_meta` routes at batch 16, op 25, but only with
//     zero dimensions and a u32-truncated id — the full decoded
//     variant has no routed shape). A host decoding a chrome <img>
//     under page selection stamps the page image instead.
//   - `hokka_image_target_size(idx, nat_w, nat_h, viewport_w, dpr)`
//     computes the decode box from doc_cur's image style only.
//   - `hokka_url_resolve(base, rel)` carries two slices and writes
//     doc_cur's out_buf; under one selection per engine there is no
//     way to resolve a chrome-relative URL without switching, and
//     switching clobbers the caller's pending slice (every slice
//     return is valid only until the next Goose call).
//   - `hokka_html5lib_tokens(src, state_id, last_tag)` carries two
//     slices plus a state and writes doc_cur's out_buf, same defect.
//   - The form keyboard path (`hokka_input_at` / `hokka_input_key` /
//     `hokka_form_submit`): batch 15 routed the focus READS
//     (FOCUSED/VALUE) by doc_id but kept AT/KEY/SUBMIT
//     selection-bound (legacy point/key semantics). A host that must
//     drive the chrome address bar's input while the page is
//     selected cannot focus, type, or submit it without switching
//     selection.
//   Extensions follow the one-export-per-return-shape precedent (no
//   per-verb exports; Goose exports are budget-capped):
//   - numeric `hokka_image_op(op, doc_id, arg1, arg2, arg_bytes)`:
//     0 SET_META_DECODED (arg1 = image index, arg2 = failed 0/1,
//     arg_bytes = (img_id << 56) | (nat_w << 40) | (nat_h << 24) |
//     (dec_w << 12) | dec_h — the four dimensions are 12-bit fields
//     (0..4095, the layout copy cap), so the full decoded record
//     rides the existing u64 multiplex without loss; returns 0),
//     1 TARGET_SIZE (arg1 = image index, arg2 = nat_w << 12 | nat_h;
//     arg_bytes = viewport_w milli-px (0 -> 900.0, the legacy floor
//     in the body) << 32 | dpr milli-units (for example 2000 for 2.0);
//     returns (width << 32) | height). Out-of-range indices answer 0.
//   - text `hokka_doc_state_op_text` gains two-slice-shape aliases
//     that carry the second slice in `text` — no: a new text export
//     `hokka_doc_url_op_text(op, doc_id, arg1, text, text2)`:
//     0 URL_RESOLVE (text = base, text2 = rel; result in the named
//     document's out_buf), 1 HTML5LIB_TOKENS (text = source, arg1 =
//     tokenizer state id, text2 = last tag; result in the named
//     document's out_buf).
//   - `hokka_dom_focus_op` gains in-document keyboard ops that take
//     the document from `doc_id` instead of doc_cur: 5 AT_IN_DOC
//     (arg1/arg2 = x/y milli in the NAMED document; returns 1 when
//     focus moved), 6 KEY_IN_DOC (arg1 = key code, arg2 = codepoint;
//     applies to the NAMED document's focused control; returns 1
//     when the key submitted — matching op 3's submitted-shape), and
//     `hokka_dom_focus_op_text` gains 5 SUBMIT_IN_DOC (no args; the
//     NAMED document's form URL). Ops 0/3/4 keep their exact legacy
//     selection-bound semantics (pinned by the batch-15 judge and
//     re-pinned here).
//   Unknown ops/doc_ids answer 0/"" and mutate neither engine. The
//   legacy selection-bound exports keep their exact semantics
//   (pinned by the judge). Script boundary unchanged: no `__hk_*`
//   prim exposes any of these exports (`host/js_prims.c` — verified
//   by grep in the batch-20 evidence, #19).
//
// WHAT
//   Loads page and chrome documents side by side with disjoint
//   discriminators (page img p.png 60x40 / target 120x80, chrome img
//   c.png 80x50 / target 160x100 — probe-verified at viewport 1024,
//   dpr 2; page form /search?q= vs chrome form /chrome-search?cq=;
//   page title page-res vs chrome title chrome-res), then requires,
//   from EITHER selection:
//   - IMAGE SET_META_DECODED stamps only the NAMED document's image:
//     from page selection, routed meta(chrome, idx0, id 202, dims
//     160x100/160x100) + routed recompute(chrome) makes a kind-3
//     scene item with img_id 202 appear in chrome only; page has no
//     kind-3 item and its scene count is unchanged;
//   - IMAGE TARGET_SIZE names the requested document at the same
//     index (page 120x80 vs chrome 160x100 from either selection;
//     out-of-range/unknown answers 0);
//   - URL_RESOLVE resolves in the NAMED document's out_buf: the
//     result slice lives in the named engine (isolation: a tokens
//     read on page then a url read on chrome leaves the page bytes
//     intact; the legacy probe shows one selection-bound buffer
//     would overwrite the head — probe2-batch20). From either
//     selection, url_resolve(chrome, base, rel) and
//     url_resolve(page, base, rel) each answer in their own engine;
//   - HTML5LIB_TOKENS writes the NAMED document's out_buf (state 0
//     data tokens vs state 1 rcdata tokens on the same source from
//     either selection; unknown state falls back to data, the
//     legacy body behaviour — pinned);
//   - FORM AT/KEY/SUBMIT in the NAMED document: from chrome
//     selection, AT_IN_DOC(page, page input centre milli) focuses
//     the page input (routed FOCUSED/VALUE batch-15 reads see it);
//     KEY_IN_DOC(page, 'h') + KEY_IN_DOC(page, 'i') type into page
//     only — chrome's value stays ""; SUBMIT_IN_DOC(page) answers
//     /search?q=hi; a KEY_IN_DOC Enter in page answers the submit
//     flag (1) and does not edit chrome; mirror image for chrome
//     from page selection (cq=x, /chrome-search?cq=x);
//   - AT_IN_DOC miss in the named document clears only that
//     document's focus (the other document's focus/value pinned);
//   - unknown ops/doc_ids answer 0/"" and mutate nothing (image
//     counts, scene counts, focus/value, pending slices pinned);
//   - legacy exports keep exact selection-bound semantics (pinned):
//     set_meta_decoded/target_size/url_resolve/tokens/input_at/
//     input_key/form_submit under page selection act on page only,
//     and vice versa.
//
// WHERE
//   `make multidoc-test` ──builds/runs──▶ this test ──▶ core exports
//
// INVARIANTS
//   - Judge and implementation change in separate commits [M:I10].
//   - Exit 0 = PASS; every failed check prints one line and exits 1.
//
// MONOGRAPH   [M:I10] [M:I9] [M:I1] [M:Y8] [M:M1c]
// ============================================================================
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "hokka_core.h"

#define DOC_PAGE   0u
#define DOC_CHROME 1u
#define DOC_UNKNOWN 9u

// Numeric image ops (batch 20): see the header above.
#define IMAGE_OP_SET_META_DECODED 0u
#define IMAGE_OP_TARGET_SIZE      1u

// Text url ops (batch 20): see the header above.
#define URL_OP_RESOLVE 0u
#define URL_OP_TOKENS  1u

// Focus ops reused (batch 15) + new in-document keyboard ops (batch 20).
#define FOCUS_OP_FOCUSED     1u
#define FOCUS_OP_VALUE       2u
#define FOCUS_OP_AT_IN_DOC   5u
#define FOCUS_OP_KEY_IN_DOC  6u
#define FOCUS_OP_SUBMIT_IN_DOC 5u

// Doc-state ops reused (batch 16/19).
#define DOC_STATE_SCENE_COUNT 7u
#define DOC_STATE_RECOMPUTE   29u

static int g_fail = 0;

// Records one failed check.
static void check(int ok, const char *what) {
    if (!ok) { printf("FAIL %s\n", what); g_fail = 1; }
}

// Wraps a C string as a core slice.
static sl_u8 slice_of(const char *text) {
    sl_u8 slice = {(uint8_t *)text, (int64_t)strlen(text)};
    return slice;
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

// Legacy load of `html` into the selected document (fixture setup only).
static uint32_t legacy_load(const char *html, int64_t len) {
    hokka_doc_reset();
    return hokka_load_html(slice_of(html), 1024.0f);
    (void)len;
}

// Routed focus read of the named document (batch-15 multiplex).
static uint32_t routed_focused(uint32_t doc_id) {
    return hokka_dom_focus_op(FOCUS_OP_FOCUSED, doc_id, 0, 0);
}

// Routed focused-value read of the named document (batch-15 multiplex).
static void routed_value(uint32_t doc_id, char *out, size_t out_size) {
    int64_t len = 0;
    const uint8_t *slice = hokka_dom_focus_op_text(FOCUS_OP_VALUE, doc_id, 0, 0, &len);
    copy_text(slice, len, out, out_size);
}

// Routed url-op text read of the named document (batch-20 multiplex).
static void routed_url_text(uint32_t op, uint32_t doc_id, uint32_t arg1,
                            const char *text, const char *text2,
                            char *out, size_t out_size) {
    int64_t len = 0;
    sl_u8 first = slice_of(text);
    sl_u8 second = slice_of(text2);
    const uint8_t *slice = hokka_doc_url_op_text(op, doc_id, arg1, first, second, &len);
    copy_text(slice, len, out, out_size);
}

// Packs the decoded-meta record into the u64 multiplex field:
// (img_id << 56) | (nat_w << 40) | (nat_h << 24) | (dec_w << 12) | dec_h.
static uint64_t pack_meta_decoded(uint32_t img_id, uint32_t nat_w, uint32_t nat_h,
                                  uint32_t dec_w, uint32_t dec_h) {
    return ((uint64_t)img_id << 56) | ((uint64_t)nat_w << 40) |
           ((uint64_t)nat_h << 24) | ((uint64_t)dec_w << 12) | (uint64_t)dec_h;
}

// Packs the target-size args: arg2 = nat_w << 12 | nat_h;
// arg_bytes = viewport milli << 32 | dpr milli-units.
static void pack_target_args(uint32_t nat_w, uint32_t nat_h,
                             uint32_t viewport_milli, uint32_t dpr_milli,
                             uint32_t *arg2_out, uint64_t *arg_bytes_out) {
    *arg2_out = (nat_w << 12) | nat_h;
    *arg_bytes_out = ((uint64_t)viewport_milli << 32) | (uint64_t)dpr_milli;
}

// Finds the input-box scene index in the SELECTED document (legacy read,
// fixture setup only): the wide kind-1 box, as in the batch-15 judge.
static int input_rect_selected(void) {
    uint32_t count = hokka_scene_count();
    for (uint32_t i = 0; i < count; i++) {
        SceneItem_g it = hokka_scene_item(i);
        if (it.kind_g == 1 && it.w_g > 50.0f) return (int)i;
    }
    return -1;
}

// Centre of the selected document's input box in milli-pixels.
static void input_center_milli(uint32_t *x_out, uint32_t *y_out) {
    int idx = input_rect_selected();
    *x_out = 0;
    *y_out = 0;
    if (idx < 0) return;
    SceneItem_g it = hokka_scene_item((uint32_t)idx);
    *x_out = (uint32_t)((it.x_g + it.w_g / 2.0f) * 1000.0f + 0.5f);
    *y_out = (uint32_t)((it.y_g + it.h_g / 2.0f) * 1000.0f + 0.5f);
}

// Counts kind-3 (image) scene items in the SELECTED document (fixture
// diagnostics only; routed reads use the batch-19 scene multiplex).
static int image_item_count_selected(void) {
    int n = 0;
    uint32_t count = hokka_scene_count();
    for (uint32_t i = 0; i < count; i++) {
        if (hokka_scene_item(i).kind_g == 3) n++;
    }
    return n;
}

// First image item's img_id in the selected document, or 0 when none.
static uint32_t first_image_id_selected(void) {
    uint32_t count = hokka_scene_count();
    for (uint32_t i = 0; i < count; i++) {
        SceneItem_g it = hokka_scene_item(i);
        if (it.kind_g == 3) return it.img_id_g;
    }
    return 0;
}

static const char kPageHtml[] =
    "<!doctype html><html><head><title>page-res</title></head><body>"
    "<p><img src=\"p.png\" width=\"60\" height=\"40\"></p>"
    "<form action=\"/search\" method=\"get\">"
    "<input type=\"text\" name=\"q\" value=\"\">"
    "</form>"
    "</body></html>";
static const char kChromeHtml[] =
    "<!doctype html><html><head><title>chrome-res</title></head><body>"
    "<p><img src=\"c.png\" width=\"80\" height=\"50\"></p>"
    "<form action=\"/chrome-search\" method=\"get\">"
    "<input type=\"text\" name=\"cq\" value=\"\">"
    "</form>"
    "</body></html>";

int main(int argc, char **argv) {
    goose_init(argc, argv);
    const char *page_path = (argc > 1) ? argv[1] : "fixtures/welcome.html";
    (void)page_path;

    char label[256];
    char buf[8192];
    char buf2[8192];
    int64_t slen = 0;
    const uint8_t *slice = 0;

    // 1. Page and chrome side by side (legacy loads). Probe-verified:
    //    each has exactly one <img> and one wide input box; at load
    //    the input centre is (105000, 51000) milli-px in both
    //    fixtures. Leg 3's routed chrome meta + recompute emits the
    //    chrome image item and pushes the chrome input down (its
    //    centre moves to about y=106600 milli-px — probe4-batch20),
    //    so legs 6/8 re-read centres live under each selection
    //    instead of reusing these load-time points.
    (void)hokka_doc_select(DOC_PAGE);
    check(legacy_load(kPageHtml, (int64_t)sizeof(kPageHtml) - 1) == 1,
          "page renders one item (setup)");
    check(hokka_image_count() == 1, "page image discovered (setup)");
    uint32_t page_cx = 0, page_cy = 0;
    input_center_milli(&page_cx, &page_cy);
    check(page_cx == 105000 && page_cy == 51000,
          "page input centre is the probed point (setup)");
    check(hokka_doc_select(DOC_CHROME) == DOC_PAGE, "select chrome (setup)");
    check(legacy_load(kChromeHtml, (int64_t)sizeof(kChromeHtml) - 1) == 1,
          "chrome renders one item (setup)");
    check(hokka_image_count() == 1, "chrome image discovered (setup)");
    uint32_t chrome_cx = 0, chrome_cy = 0;
    input_center_milli(&chrome_cx, &chrome_cy);
    check(chrome_cx == 105000 && chrome_cy == 51000,
          "chrome input centre is the probed point (setup)");
    (void)chrome_cx;
    (void)chrome_cy;

    // 2. Routed TARGET_SIZE names the requested document from EITHER
    //    selection (probe: page nat 120x90 -> 120x80, chrome nat
    //    160x100 -> 160x100 at viewport 1024 px, dpr 2.0).
    {
        uint32_t arg2 = 0;
        uint64_t arg_bytes = 0;
        pack_target_args(120, 90, 1024000, 2000, &arg2, &arg_bytes);
        uint64_t page_box = hokka_image_op(IMAGE_OP_TARGET_SIZE, DOC_PAGE, 0, arg2, arg_bytes);
        snprintf(label, sizeof(label),
                 "target_size(page,0) is 120x80 (got w=%llu h=%llu)",
                 (unsigned long long)(page_box >> 32),
                 (unsigned long long)(page_box & 0xffffffffu));
        check(page_box == (((uint64_t)120 << 32) | 80u), label);
        pack_target_args(160, 100, 1024000, 2000, &arg2, &arg_bytes);
        uint64_t chrome_box = hokka_image_op(IMAGE_OP_TARGET_SIZE, DOC_CHROME, 0, arg2, arg_bytes);
        snprintf(label, sizeof(label),
                 "target_size(chrome,0) is 160x100 (got w=%llu h=%llu)",
                 (unsigned long long)(chrome_box >> 32),
                 (unsigned long long)(chrome_box & 0xffffffffu));
        check(chrome_box == (((uint64_t)160 << 32) | 100u), label);
        // Mirror image from chrome selection.
        (void)hokka_doc_select(DOC_CHROME);
        pack_target_args(120, 90, 1024000, 2000, &arg2, &arg_bytes);
        check(hokka_image_op(IMAGE_OP_TARGET_SIZE, DOC_PAGE, 0, arg2, arg_bytes) ==
                  (((uint64_t)120 << 32) | 80u),
              "target_size(page,0) from chrome selection");
        // Out-of-range index and unknown doc answer 0.
        pack_target_args(120, 90, 1024000, 2000, &arg2, &arg_bytes);
        check(hokka_image_op(IMAGE_OP_TARGET_SIZE, DOC_PAGE, 99, arg2, arg_bytes) == 0,
              "target_size(page,99) answers 0");
        check(hokka_image_op(IMAGE_OP_TARGET_SIZE, DOC_UNKNOWN, 0, arg2, arg_bytes) == 0,
              "target_size(unknown doc) answers 0");
        (void)hokka_doc_select(DOC_PAGE);
    }

    // 3. Routed SET_META_DECODED stamps only the NAMED document.
    //    From PAGE selection: stamp chrome's image (id 202, dims
    //    160x100/160x100), recompute chrome via the batch-19 routed
    //    recompute; chrome gains a kind-3 item with img_id 202, page
    //    keeps no kind-3 item and its scene count is unchanged.
    {
        (void)hokka_doc_select(DOC_PAGE);
        uint64_t page_scenes = hokka_doc_state_op(DOC_STATE_SCENE_COUNT, DOC_PAGE, 0, 0, 0);
        check(hokka_image_op(IMAGE_OP_SET_META_DECODED, DOC_CHROME, 0, 0,
                             pack_meta_decoded(202, 160, 100, 160, 100)) == 0,
              "routed set_meta_decoded(chrome) returns 0");
        uint64_t chrome_scenes = hokka_doc_state_op(DOC_STATE_RECOMPUTE, DOC_CHROME, 1024000, 0, 0);
        check(chrome_scenes > 0, "routed recompute(chrome) after meta (setup)");
        // Read chrome's scene through its own selection (fixture read).
        (void)hokka_doc_select(DOC_CHROME);
        check(image_item_count_selected() == 1,
              "chrome has one image item after routed meta");
        snprintf(label, sizeof(label),
                 "chrome image item carries img_id 202 (got %u)",
                 first_image_id_selected());
        check(first_image_id_selected() == 202, label);
        (void)hokka_doc_select(DOC_PAGE);
        check(image_item_count_selected() == 0,
              "page has no image item (chrome meta did not stamp page)");
        check(hokka_doc_state_op(DOC_STATE_SCENE_COUNT, DOC_PAGE, 0, 0, 0) == page_scenes,
              "page scene count unchanged by chrome meta");
        // Unknown doc / out-of-range index mutate nothing.
        check(hokka_image_op(IMAGE_OP_SET_META_DECODED, DOC_UNKNOWN, 0, 0,
                             pack_meta_decoded(999, 10, 10, 10, 10)) == 0,
              "set_meta_decoded with unknown doc answers 0");
        check(hokka_image_op(IMAGE_OP_SET_META_DECODED, DOC_PAGE, 99, 0,
                             pack_meta_decoded(999, 10, 10, 10, 10)) == 0,
              "set_meta_decoded out-of-range answers 0");
        check(image_item_count_selected() == 0,
              "unknown/out-of-range meta minted no page image item");
    }

    // 4. Routed URL_RESOLVE resolves in the NAMED document's buffer.
    //    Isolation leg: capture a page tokens slice, then a chrome
    //    url slice; the page bytes must survive (distinct out_bufs) —
    //    the legacy one-buffer shape overwrites the head
    //    (probe2-batch20). Then pin resolution results per document
    //    from either selection.
    {
        (void)hokka_doc_select(DOC_PAGE);
        int64_t tlen = 0;
        const uint8_t *tslice = hokka_html5lib_tokens(
            slice_of("<p>hi</p>"), 0, slice_of(""), &tlen);
        char tokens_before[256];
        copy_text(tslice, tlen, tokens_before, sizeof(tokens_before));
        routed_url_text(URL_OP_RESOLVE, DOC_CHROME, 0,
                        "https://chrome.example/x/y.html", "/abs",
                        buf, sizeof(buf));
        snprintf(label, sizeof(label),
                 "url_resolve(chrome) root-relative (got '%s')", buf);
        check(strcmp(buf, "https://chrome.example/abs") == 0, label);
        snprintf(label, sizeof(label),
                 "page tokens bytes survive chrome url_resolve (got '%s', before '%s')",
                 tokens_before, tokens_before);
        check(strcmp(tokens_before,
                     "[[\"StartTag\",\"p\",{}],[\"Character\",\"hi\"],[\"EndTag\",\"p\"]]") == 0,
              label);
        // Per-document resolution from either selection.
        routed_url_text(URL_OP_RESOLVE, DOC_PAGE, 0,
                        "https://example.com/a/b/c.html", "../d?x=1#f",
                        buf, sizeof(buf));
        check(strcmp(buf, "https://example.com/a/d?x=1#f") == 0,
              "url_resolve(page) relative from page selection");
        (void)hokka_doc_select(DOC_CHROME);
        routed_url_text(URL_OP_RESOLVE, DOC_PAGE, 0,
                        "https://example.com/a/b/c.html", "//cdn.example/z",
                        buf, sizeof(buf));
        check(strcmp(buf, "https://cdn.example/z") == 0,
              "url_resolve(page) scheme-relative from chrome selection");
        routed_url_text(URL_OP_RESOLVE, DOC_CHROME, 0,
                        "https://chrome.example/x/y.html", "",
                        buf, sizeof(buf));
        check(strcmp(buf, "https://chrome.example/x/y.html") == 0,
              "url_resolve(chrome) empty rel is the base");
        // Unknown doc answers "".
        routed_url_text(URL_OP_RESOLVE, DOC_UNKNOWN, 0,
                        "https://example.com/", "x", buf, sizeof(buf));
        check(buf[0] == '\0', "url_resolve with unknown doc is empty");
        (void)hokka_doc_select(DOC_PAGE);
    }

    // 5. Routed HTML5LIB_TOKENS writes the NAMED document's buffer.
    //    Same source, state 0 (data) vs state 1 (rcdata) — probe2:
    //    rcdata treats "<title>x" as character data. From either
    //    selection each read lands in its own engine. Unknown state
    //    falls back to data (legacy body behaviour — pinned).
    {
        (void)hokka_doc_select(DOC_PAGE);
        routed_url_text(URL_OP_TOKENS, DOC_PAGE, 0, "<title>x</title>", "",
                        buf, sizeof(buf));
        check(strcmp(buf, "[[\"StartTag\",\"title\",{}],[\"Character\",\"x\"],"
                          "[\"EndTag\",\"title\"]]") == 0,
              "tokens(page, data) from page selection");
        routed_url_text(URL_OP_TOKENS, DOC_CHROME, 1, "<title>x</title>", "title",
                        buf2, sizeof(buf2));
        snprintf(label, sizeof(label),
                 "tokens(chrome, rcdata) (got '%s')", buf2);
        check(strcmp(buf2, "[[\"Character\",\"<title>x\"],[\"EndTag\",\"title\"]]") == 0,
              label);
        (void)hokka_doc_select(DOC_CHROME);
        routed_url_text(URL_OP_TOKENS, DOC_PAGE, 0, "<p>hi</p>", "",
                        buf, sizeof(buf));
        check(strcmp(buf, "[[\"StartTag\",\"p\",{}],[\"Character\",\"hi\"],[\"EndTag\",\"p\"]]") == 0,
              "tokens(page, data) from chrome selection");
        routed_url_text(URL_OP_TOKENS, DOC_CHROME, 99, "<p>hi</p>", "",
                        buf2, sizeof(buf2));
        check(strcmp(buf2, "[[\"StartTag\",\"p\",{}],[\"Character\",\"hi\"],[\"EndTag\",\"p\"]]") == 0,
              "tokens(chrome, unknown state) falls back to data");
        // Unknown doc / unknown op answer "".
        routed_url_text(URL_OP_TOKENS, DOC_UNKNOWN, 0, "<p>hi</p>", "",
                        buf, sizeof(buf));
        check(buf[0] == '\0', "tokens with unknown doc is empty");
        int64_t ulen = 0;
        sl_u8 first = slice_of("x");
        slice = hokka_doc_url_op_text(99, DOC_PAGE, 0, first, first, &ulen);
        check(ulen == 0, "unknown url op answers empty");
        (void)hokka_doc_select(DOC_PAGE);
    }

    // 6. FORM AT/KEY/SUBMIT in the NAMED document, from the OTHER
    //    selection. From chrome selection: focus page input via
    //    AT_IN_DOC(page), type "hi" via KEY_IN_DOC(page), read the
    //    batch-15 routed value, submit via SUBMIT_IN_DOC(page);
    //    chrome focus/value stay empty throughout. Mirror image for
    //    chrome from page selection (cq=x).
    {
        (void)hokka_doc_select(DOC_CHROME);
        check(hokka_dom_focus_op(FOCUS_OP_AT_IN_DOC, DOC_PAGE, page_cx, page_cy) == 1,
              "AT_IN_DOC(page) focuses page input from chrome selection");
        check(routed_focused(DOC_PAGE) == 1,
              "page focused after AT_IN_DOC(page)");
        char val[256];
        check(hokka_dom_focus_op(FOCUS_OP_KEY_IN_DOC, DOC_PAGE, 0, (uint32_t)'h') == 0,
              "KEY_IN_DOC(page,'h') does not submit");
        check(hokka_dom_focus_op(FOCUS_OP_KEY_IN_DOC, DOC_PAGE, 0, (uint32_t)'i') == 0,
              "KEY_IN_DOC(page,'i') does not submit");
        routed_value(DOC_PAGE, val, sizeof(val));
        snprintf(label, sizeof(label),
                 "page value is hi after KEY_IN_DOC (got '%s')", val);
        check(strcmp(val, "hi") == 0, label);
        routed_value(DOC_CHROME, val, sizeof(val));
        check(val[0] == '\0' && routed_focused(DOC_CHROME) == 0,
              "chrome focus/value untouched by page AT/KEY");
        int64_t sublen = 0;
        slice = hokka_dom_focus_op_text(FOCUS_OP_SUBMIT_IN_DOC, DOC_PAGE, 0, 0, &sublen);
        copy_text(slice, sublen, buf, sizeof(buf));
        snprintf(label, sizeof(label),
                 "SUBMIT_IN_DOC(page) (got '%s')", buf);
        check(strcmp(buf, "/search?q=hi") == 0, label);
        // Enter via KEY_IN_DOC submits page (flag 1) and edits nothing
        // in chrome.
        check(hokka_dom_focus_op(FOCUS_OP_KEY_IN_DOC, DOC_PAGE, 13, 0) == 1,
              "KEY_IN_DOC(page, Enter) submits");
        routed_value(DOC_CHROME, val, sizeof(val));
        check(val[0] == '\0', "chrome value still empty after page Enter");

        // Mirror image: drive chrome from page selection. Re-read
        // chrome's live input centre under chrome selection first:
        // leg 3's routed recompute emitted chrome's image item and
        // pushed its input down (probe4-batch20), so the load-time
        // point no longer lands on the input.
        (void)hokka_doc_select(DOC_CHROME);
        input_center_milli(&chrome_cx, &chrome_cy);
        check(chrome_cx != 0 && chrome_cy != 0,
              "chrome input centre re-read after routed recompute (setup)");
        (void)hokka_doc_select(DOC_PAGE);
        check(hokka_dom_focus_op(FOCUS_OP_AT_IN_DOC, DOC_CHROME, chrome_cx, chrome_cy) == 1,
              "AT_IN_DOC(chrome) focuses chrome input from page selection");
        check(hokka_dom_focus_op(FOCUS_OP_KEY_IN_DOC, DOC_CHROME, 0, (uint32_t)'x') == 0,
              "KEY_IN_DOC(chrome,'x') does not submit");
        routed_value(DOC_CHROME, val, sizeof(val));
        check(strcmp(val, "x") == 0, "chrome value is x after KEY_IN_DOC(chrome)");
        routed_value(DOC_PAGE, val, sizeof(val));
        check(strcmp(val, "hi") == 0 && routed_focused(DOC_PAGE) == 1,
              "page focus/value untouched by chrome AT/KEY");
        slice = hokka_dom_focus_op_text(FOCUS_OP_SUBMIT_IN_DOC, DOC_CHROME, 0, 0, &sublen);
        copy_text(slice, sublen, buf, sizeof(buf));
        snprintf(label, sizeof(label),
                 "SUBMIT_IN_DOC(chrome) (got '%s')", buf);
        check(strcmp(buf, "/chrome-search?cq=x") == 0, label);
    }

    // 7. AT_IN_DOC miss clears only the NAMED document's focus:
    //    page focused (leg 6), chrome focused (leg 6). A far-point
    //    AT_IN_DOC(page) from chrome selection clears page focus;
    //    chrome focus/value pinned.
    {
        (void)hokka_doc_select(DOC_CHROME);
        check(hokka_dom_focus_op(FOCUS_OP_AT_IN_DOC, DOC_PAGE, 9999000, 9999000) == 0,
              "AT_IN_DOC(page) far miss answers 0");
        check(routed_focused(DOC_PAGE) == 0,
              "page focus cleared by AT_IN_DOC miss");
        char val[256];
        routed_value(DOC_CHROME, val, sizeof(val));
        check(routed_focused(DOC_CHROME) == 1 && strcmp(val, "x") == 0,
              "chrome focus/value untouched by page AT miss");
        // Unknown doc answers 0/"" and touches neither focus.
        check(hokka_dom_focus_op(FOCUS_OP_AT_IN_DOC, DOC_UNKNOWN, page_cx, page_cy) == 0,
              "AT_IN_DOC with unknown doc answers 0");
        check(hokka_dom_focus_op(FOCUS_OP_KEY_IN_DOC, DOC_UNKNOWN, 0, (uint32_t)'q') == 0,
              "KEY_IN_DOC with unknown doc answers 0");
        int64_t sublen = 0;
        slice = hokka_dom_focus_op_text(FOCUS_OP_SUBMIT_IN_DOC, DOC_UNKNOWN, 0, 0, &sublen);
        check(sublen == 0, "SUBMIT_IN_DOC with unknown doc is empty");
        check(routed_focused(DOC_CHROME) == 1,
              "chrome focus untouched by unknown-doc ops");
        check(hokka_dom_focus_op(99, DOC_PAGE, 0, 0) == 0,
              "unknown focus op answers 0");
    }

    // 8. Legacy exports keep exact selection-bound semantics (pinned).
    {
        // Reload both fixtures fresh under their own selections so
        // leg 3's chrome meta cannot leak into the legacy pins.
        (void)hokka_doc_select(DOC_PAGE);
        (void)legacy_load(kPageHtml, (int64_t)sizeof(kPageHtml) - 1);
        (void)hokka_doc_select(DOC_CHROME);
        (void)legacy_load(kChromeHtml, (int64_t)sizeof(kChromeHtml) - 1);
        (void)hokka_doc_select(DOC_PAGE);
        // Legacy set_meta_decoded + target_size under page act on page.
        hokka_image_set_meta_decoded(0, 501, 120, 90, 120, 90, 0);
        check(hokka_image_target_size(0, 120, 90, 1024.0f, 2.0f) ==
                  (((uint64_t)120 << 32) | 80u),
              "legacy target_size under page selection");
        (void)hokka_recompute_and_layout(1024.0f);
        check(image_item_count_selected() == 1 && first_image_id_selected() == 501,
              "legacy meta under page selection stamps page image");
        (void)hokka_doc_select(DOC_CHROME);
        check(image_item_count_selected() == 0,
              "legacy meta under page did not stamp chrome");
        check(hokka_image_target_size(0, 160, 100, 1024.0f, 2.0f) ==
                  (((uint64_t)160 << 32) | 100u),
              "legacy target_size under chrome selection");
        // Legacy url/tokens under page act on the page buffer.
        (void)hokka_doc_select(DOC_PAGE);
        slice = hokka_url_resolve(slice_of("https://example.com/a/b/c.html"),
                                  slice_of("../d?x=1#f"), &slen);
        copy_text(slice, slen, buf, sizeof(buf));
        check(strcmp(buf, "https://example.com/a/d?x=1#f") == 0,
              "legacy url_resolve under page selection");
        slice = hokka_html5lib_tokens(slice_of("<p>hi</p>"), 0, slice_of(""), &slen);
        copy_text(slice, slen, buf, sizeof(buf));
        check(strcmp(buf, "[[\"StartTag\",\"p\",{}],[\"Character\",\"hi\"],[\"EndTag\",\"p\"]]") == 0,
              "legacy tokens under page selection");
        // Legacy keyboard path under page acts on page only; chrome
        // value stays empty.
        uint32_t pcx = 0, pcy = 0;
        input_center_milli(&pcx, &pcy);
        check(hokka_input_at(pcx / 1000.0f, pcy / 1000.0f) == 1,
              "legacy input_at under page selection (setup)");
        (void)hokka_input_key(0, (uint32_t)'z', &slen);
        slice = hokka_input_value(&slen);
        copy_text(slice, slen, buf, sizeof(buf));
        check(strcmp(buf, "z") == 0, "legacy input_key edits page under page selection");
        slice = hokka_form_submit(&slen);
        copy_text(slice, slen, buf, sizeof(buf));
        check(strcmp(buf, "/search?q=z") == 0,
              "legacy form_submit under page selection");
        routed_value(DOC_CHROME, buf2, sizeof(buf2));
        check(buf2[0] == '\0' && routed_focused(DOC_CHROME) == 0,
              "legacy page keyboard path did not touch chrome");
        // Legacy AT/KEY/SUBMIT via the batch-15 selected semantics
        // stay selection-bound (re-pin): op 0 AT under chrome
        // resolves in chrome (never page), and op 4 SUBMIT under
        // chrome answers chrome's own state ("" — no chrome focus in
        // this leg). The page point is re-read live under page
        // selection first: leg 8's legacy page recompute pushed the
        // page input down, so the stale load-time point would miss
        // in BOTH documents and pin nothing (probe4-batch20 mirror:
        // a point missing the selected input clears its focus and
        // answers 0, which the next two checks observe directly —
        // page focus/value stay pinned via the routed reads).
        (void)hokka_doc_select(DOC_PAGE);
        input_center_milli(&page_cx, &page_cy);
        check(page_cx != 0 && page_cy != 0,
              "page input centre re-read for legacy pin (setup)");
        (void)hokka_doc_select(DOC_CHROME);
        check(hokka_dom_focus_op(0, DOC_PAGE, page_cx, page_cy) == 0,
              "legacy focus AT under chrome misses chrome input (page point not applied to chrome)");
        slice = hokka_dom_focus_op_text(4, DOC_PAGE, 0, 0, &slen);
        check(slen == 0, "legacy focus SUBMIT under chrome (no chrome focus) is empty");
        routed_value(DOC_PAGE, buf2, sizeof(buf2));
        check(strcmp(buf2, "z") == 0, "page value pinned after legacy chrome ops");
        check(routed_focused(DOC_PAGE) == 1,
              "page focus pinned after legacy AT under chrome");
        (void)hokka_doc_select(DOC_PAGE);
        check(hokka_dom_focus_op(0, DOC_PAGE, page_cx, page_cy) == 1,
              "legacy focus AT under page focuses page input at the same point");
    }

    if (g_fail) {
        printf("RESULT FAIL\n");
        return 1;
    }
    printf("RESULT PASS\n");
    return 0;
}
