// probe4-batch20.c — routed legs replay probe (throwaway).
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "hokka_core.h"

#define DOC_PAGE 0u
#define DOC_CHROME 1u

static sl_u8 slice_of(const char *text) {
    sl_u8 slice = {(uint8_t *)text, (int64_t)strlen(text)};
    return slice;
}

static uint32_t load_frame(const char *html, int64_t len) {
    hokka_doc_reset();
    sl_u8 text = {(uint8_t *)html, len};
    return hokka_load_html(text, 1024.0f);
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

static uint64_t pack_meta_decoded(uint32_t img_id, uint32_t nat_w, uint32_t nat_h,
                                  uint32_t dec_w, uint32_t dec_h) {
    return ((uint64_t)img_id << 56) | ((uint64_t)nat_w << 40) |
           ((uint64_t)nat_h << 24) | ((uint64_t)dec_w << 12) | (uint64_t)dec_h;
}

int main(int argc, char **argv) {
    goose_init(argc, argv);
    int64_t slen = 0;

    (void)hokka_doc_select(DOC_PAGE);
    printf("page load=%u\n", load_frame(kPageHtml, (int64_t)sizeof(kPageHtml) - 1));
    (void)hokka_doc_select(DOC_CHROME);
    printf("chrome load=%u\n", load_frame(kChromeHtml, (int64_t)sizeof(kChromeHtml) - 1));

    // Leg 3 replay: routed meta(chrome) + routed recompute(chrome).
    (void)hokka_doc_select(DOC_PAGE);
    uint64_t r = hokka_image_op(0, DOC_CHROME, 0, 0,
                                pack_meta_decoded(202, 160, 100, 160, 100));
    printf("routed meta(chrome) ret=%llu\n", (unsigned long long)r);
    uint64_t scenes = hokka_doc_state_op(29, DOC_CHROME, 1024000, 0, 0);
    printf("routed recompute(chrome) scenes=%llu\n", (unsigned long long)scenes);
    (void)hokka_doc_select(DOC_CHROME);
    uint32_t count = hokka_scene_count();
    printf("chrome scene_count(own sel)=%u\n", count);
    for (uint32_t i = 0; i < count; i++) {
        SceneItem_g it = hokka_scene_item(i);
        printf("  [%u] kind=%u x=%f y=%f w=%f h=%f dom_slot=%u img=%u\n", i,
               it.kind_g, it.x_g, it.y_g, it.w_g, it.h_g, it.dom_slot_g, it.img_id_g);
    }
    // AT_IN_DOC(chrome) from page selection at (105000,51000).
    (void)hokka_doc_select(DOC_PAGE);
    uint32_t at = hokka_dom_focus_op(5, DOC_CHROME, 105000, 51000);
    printf("AT_IN_DOC(chrome) from page sel=%u focused_chrome=%u\n", at,
           hokka_dom_focus_op(1, DOC_CHROME, 0, 0));
    (void)hokka_dom_focus_op(6, DOC_CHROME, 0, (uint32_t)'x');
    const uint8_t *v = hokka_dom_focus_op_text(2, DOC_CHROME, 0, 0, &slen);
    printf("chrome value after KEY_IN_DOC x: len=%lld '%.*s'\n", (long long)slen,
           (int)slen, v);
    // Legacy AT under chrome selection at same point.
    (void)hokka_doc_select(DOC_CHROME);
    uint32_t lat = hokka_input_at(105.0f, 51.0f);
    printf("legacy input_at under chrome sel=%u focused=%u\n", lat,
           hokka_input_focused());
    // Legacy focus_op AT (op 0) under chrome selection, doc=PAGE.
    uint32_t fat = hokka_dom_focus_op(0, DOC_PAGE, 105000, 51000);
    printf("focus_op AT(doc=PAGE) under chrome sel=%u focused_chrome=%u\n", fat,
           hokka_input_focused());
    (void)hokka_doc_select(DOC_PAGE);
    printf("page focused after all=%u\n", hokka_dom_focus_op(1, DOC_PAGE, 0, 0));
    goose_exit();
    return 0;
}
