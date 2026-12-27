// probe3-batch20.c — chrome input geometry probe (throwaway).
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

static void dump_scene(const char *label) {
    uint32_t count = hokka_scene_count();
    printf("%s scene_count=%u\n", label, count);
    for (uint32_t i = 0; i < count; i++) {
        SceneItem_g it = hokka_scene_item(i);
        printf("  [%u] kind=%u x=%f y=%f w=%f h=%f dom_slot=%u img=%u text_len=%u\n",
               i, it.kind_g, it.x_g, it.y_g, it.w_g, it.h_g, it.dom_slot_g,
               it.img_id_g, it.text_len_g);
    }
}

int main(int argc, char **argv) {
    goose_init(argc, argv);
    int64_t slen = 0;

    (void)hokka_doc_select(DOC_PAGE);
    printf("page load=%u\n", load_frame(kPageHtml, (int64_t)sizeof(kPageHtml) - 1));
    dump_scene("PAGE (fresh)");
    (void)hokka_doc_select(DOC_CHROME);
    printf("chrome load=%u\n", load_frame(kChromeHtml, (int64_t)sizeof(kChromeHtml) - 1));
    dump_scene("CHROME (fresh)");

    // Legacy AT on chrome's own selection at the probed centre.
    uint32_t at = hokka_input_at(105.0f, 51.0f);
    printf("chrome legacy input_at(105,51)=%u focused=%u\n", at, hokka_input_focused());
    (void)hokka_input_key(0, (uint32_t)'x', &slen);
    const uint8_t *v = hokka_input_value(&slen);
    printf("chrome legacy value after x: len=%lld '%.*s'\n", (long long)slen,
           (int)slen, v);
    // Scan for a point that focuses: try centres of every kind-1 item.
    uint32_t count = hokka_scene_count();
    for (uint32_t i = 0; i < count; i++) {
        SceneItem_g it = hokka_scene_item(i);
        if (it.kind_g == 1) {
            float cx = it.x_g + it.w_g / 2.0f, cy = it.y_g + it.h_g / 2.0f;
            uint32_t a = hokka_input_at(cx, cy);
            printf("chrome kind1[%u] centre(%f,%f) at=%u focused=%u\n", i, cx, cy,
                   a, hokka_input_focused());
        }
    }
    goose_exit();
    return 0;
}
