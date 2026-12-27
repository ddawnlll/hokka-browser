// probe2-batch20.c — second semantics probe (throwaway).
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

static const char kPageHtml[] =
    "<!doctype html><html><head><title>page-res</title></head><body>"
    "<p><img src=\"p.png\" width=\"60\" height=\"40\"></p>"
    "<form action=\"/search\" method=\"get\">"
    "<input type=\"text\" name=\"q\" value=\"\">"
    "</form>"
    "</body></html>";

int main(int argc, char **argv) {
    goose_init(argc, argv);
    int64_t slen = 0;
    const uint8_t *slice = 0;

    (void)hokka_doc_select(DOC_PAGE);
    uint32_t scenes = load_frame(kPageHtml, (int64_t)sizeof(kPageHtml) - 1);
    printf("load scenes=%u\n", scenes);
    printf("image_count=%u\n", hokka_image_count());
    slice = hokka_url_resolve(slice_of("https://chrome.example/x/y.html"),
                              slice_of("/abs"), &slen);
    show_slice("url root-relative", slice, slen);
    slice = hokka_url_resolve(slice_of("https://example.com/a/b/c.html"),
                              slice_of("//cdn.example/z"), &slen);
    show_slice("url scheme-relative", slice, slen);
    slice = hokka_html5lib_tokens(slice_of("<title>x</title>"), 1, slice_of("title"), &slen);
    show_slice("tokens rcdata title", slice, slen);
    slice = hokka_html5lib_tokens(slice_of("<p>hi</p>"), 99, slice_of(""), &slen);
    show_slice("tokens state99", slice, slen);

    // out_buf interference: legacy tokens under page, then legacy url
    // under page clobbers same buffer (control for isolation legs).
    slice = hokka_html5lib_tokens(slice_of("<p>hi</p>"), 0, slice_of(""), &slen);
    const uint8_t *saved = slice;
    int64_t saved_len = slen;
    char before[128];
    memset(before, 0, sizeof(before));
    memcpy(before, saved, (size_t)saved_len);
    printf("saved tokens ptr=%p len=%lld '%s'\n", (void *)saved,
           (long long)saved_len, before);
    slice = hokka_url_resolve(slice_of("https://example.com/a/"), slice_of(""), &slen);
    printf("after url_resolve saved bytes still '%.*s' (len %lld)\n",
           (int)saved_len, saved, (long long)saved_len);

    // AT miss clears focus.
    uint32_t count = hokka_scene_count();
    int idx = -1;
    for (uint32_t i = 0; i < count; i++) {
        SceneItem_g it = hokka_scene_item(i);
        if (it.kind_g == 1 && it.w_g > 50.0f) { idx = (int)i; break; }
    }
    printf("input idx=%d\n", idx);
    if (idx >= 0) {
        SceneItem_g it = hokka_scene_item((uint32_t)idx);
        uint32_t at = hokka_input_at(it.x_g + it.w_g / 2.0f, it.y_g + it.h_g / 2.0f);
        printf("at=%u focused=%u\n", at, hokka_input_focused());
        uint32_t miss = hokka_input_at(9999.0f, 9999.0f);
        printf("miss=%u focused_after=%u\n", miss, hokka_input_focused());
    }
    goose_exit();
    return 0;
}
