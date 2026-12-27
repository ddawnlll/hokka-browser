// probe-batch20.c — semantics probe for batch 20 residue (throwaway).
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

static void show_slice(const char *label, const uint8_t *ptr, int64_t len) {
    char buf[512];
    size_t n = 0;
    if (ptr && len > 0) {
        n = (size_t)len;
        if (n >= sizeof(buf) - 1) n = sizeof(buf) - 1;
        memcpy(buf, ptr, n);
    }
    buf[n] = '\0';
    printf("%s len=%lld '%s'\n", label, (long long)len, buf);
}

static uint32_t load_frame(const char *html, int64_t len) {
    hokka_doc_reset();
    sl_u8 text = {(uint8_t *)html, len};
    return hokka_load_html(text, 1024.0f);
}

static int input_rect_page(void) {
    uint32_t count = hokka_scene_count();
    for (uint32_t i = 0; i < count; i++) {
        SceneItem_g it = hokka_scene_item(i);
        if (it.kind_g == 1 && it.w_g > 50.0f) return (int)i;
    }
    return -1;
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
    int64_t slen = 0;
    const uint8_t *slice = 0;

    (void)hokka_doc_select(DOC_PAGE);
    printf("page load=%u img_count=%u\n", load_frame(kPageHtml, (int64_t)sizeof(kPageHtml) - 1),
           hokka_image_count());
    slice = hokka_image_src(0, &slen);
    show_slice("page img_src", slice, slen);
    uint64_t box = hokka_image_target_size(0, 120, 90, 1024.0f, 2.0f);
    printf("page target(120x90,v1024,dpr2)=%llu (w=%llu h=%llu)\n",
           (unsigned long long)box, (unsigned long long)(box >> 32),
           (unsigned long long)(box & 0xffffffffu));
    printf("page target nat0=%llu\n",
           (unsigned long long)hokka_image_target_size(0, 0, 0, 1024.0f, 1.0f));
    printf("page target oob=%llu\n",
           (unsigned long long)hokka_image_target_size(99, 120, 90, 1024.0f, 1.0f));
    slice = hokka_url_resolve(slice_of("https://example.com/a/b/c.html"),
                              slice_of("../d?x=1#f"), &slen);
    show_slice("url_resolve rel", slice, slen);
    slice = hokka_url_resolve(slice_of("https://example.com/a/"),
                              slice_of(""), &slen);
    show_slice("url_resolve empty-rel", slice, slen);
    slice = hokka_html5lib_tokens(slice_of("<p>hi</p>"), 0, slice_of(""), &slen);
    show_slice("tokens data", slice, slen);
    slice = hokka_html5lib_tokens(slice_of("<p>hi"), 0, slice_of(""), &slen);
    show_slice("tokens data-eof", slice, slen);

    int idx = input_rect_page();
    printf("page input idx=%d\n", idx);
    if (idx >= 0) {
        SceneItem_g it = hokka_scene_item((uint32_t)idx);
        float cx = it.x_g + it.w_g / 2.0f, cy = it.y_g + it.h_g / 2.0f;
        printf("page input rect x=%f y=%f w=%f h=%f cx=%f cy=%f\n",
               it.x_g, it.y_g, it.w_g, it.h_g, cx, cy);
        uint32_t at = hokka_input_at(cx, cy);
        printf("legacy input_at=%u focused=%u\n", at, hokka_input_focused());
        (void)hokka_input_key(0, (uint32_t)'h', &slen);
        (void)hokka_input_key(0, (uint32_t)'i', &slen);
        slice = hokka_input_value(&slen);
        show_slice("page value after hi", slice, slen);
        slice = hokka_input_key(13, 0, &slen);
        show_slice("page key Enter submit", slice, slen);
    }

    (void)hokka_doc_select(DOC_CHROME);
    printf("chrome load=%u img_count=%u\n", load_frame(kChromeHtml, (int64_t)sizeof(kChromeHtml) - 1),
           hokka_image_count());
    slice = hokka_image_src(0, &slen);
    show_slice("chrome img_src", slice, slen);
    box = hokka_image_target_size(0, 160, 100, 1024.0f, 2.0f);
    printf("chrome target(160x100,v1024,dpr2)=%llu (w=%llu h=%llu)\n",
           (unsigned long long)box, (unsigned long long)(box >> 32),
           (unsigned long long)(box & 0xffffffffu));
    idx = input_rect_page();
    printf("chrome input idx=%d\n", idx);
    if (idx >= 0) {
        SceneItem_g it = hokka_scene_item((uint32_t)idx);
        float cx = it.x_g + it.w_g / 2.0f, cy = it.y_g + it.h_g / 2.0f;
        printf("chrome input rect x=%f y=%f w=%f h=%f cx=%f cy=%f\n",
               it.x_g, it.y_g, it.w_g, it.h_g, cx, cy);
        uint32_t at = hokka_input_at(cx, cy);
        printf("legacy chrome input_at=%u focused=%u\n", at, hokka_input_focused());
        (void)hokka_input_key(0, (uint32_t)'x', &slen);
        slice = hokka_input_value(&slen);
        show_slice("chrome value after x", slice, slen);
        slice = hokka_form_submit(&slen);
        show_slice("chrome form_submit", slice, slen);
    }

    // set_meta_decoded effect leg: image-kind scene item appears after meta+recompute.
    (void)hokka_doc_select(DOC_PAGE);
    uint32_t before = hokka_scene_count();
    int img_before = 0;
    for (uint32_t i = 0; i < before; i++) {
        if (hokka_scene_item(i).kind_g == 3) img_before++;
    }
    printf("page scene kind3 before meta=%d count=%u\n", img_before, before);
    hokka_image_set_meta_decoded(0, 501, 120, 90, 120, 90, 0);
    (void)hokka_recompute_and_layout(1024.0f);
    int img_after = 0;
    uint32_t img_id_seen = 0;
    for (uint32_t i = 0; i < hokka_scene_count(); i++) {
        SceneItem_g it = hokka_scene_item(i);
        if (it.kind_g == 3) { img_after++; img_id_seen = it.img_id_g; }
    }
    printf("page scene kind3 after meta=%d img_id=%u count=%u\n", img_after,
           img_id_seen, hokka_scene_count());
    goose_exit();
    return 0;
}
