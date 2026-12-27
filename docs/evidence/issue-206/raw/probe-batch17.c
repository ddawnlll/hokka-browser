// Throwaway probe for batch-17 judge legs: scene inventory per
// document, hover dirty semantics, begin-select behavior.
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "hokka_core.h"

#define DOC_PAGE   0u
#define DOC_CHROME 1u
#define PTR_MOVE 0u
#define PTR_LEAVE 1u
#define PTR_NEEDS_LAYOUT 2u
#define PTR_BEGIN_SELECT 4u
#define PTR_SELECTION_RECT_COUNT 8u

static sl_u8 slice_of(const char *t) { sl_u8 s = {(uint8_t *)t, (int64_t)strlen(t)}; return s; }

static const char kPageHtml[] =
    "<html><head><style>"
    "p { color: #ff0000 } p:hover { color: #0000ff }"
    "</style></head><body>"
    "<p>page words here</p>"
    "<a href=\"next.html\">next</a>"
    "<img src=page.png>"
    "</body></html>";

static const char kPageSized[] =
    "<html><head><style>"
    "p { color: #ff0000 } p:hover { color: #0000ff }"
    "img { width: 40px; height: 30px }"
    "</style></head><body>"
    "<p>page words here</p>"
    "<a href=\"next.html\">next</a>"
    "<img src=page.png width=40 height=30>"
    "</body></html>";

static void dump_scene(const char *tag) {
    uint32_t n = hokka_scene_count();
    printf("%s scene_count=%u\n", tag, n);
    for (uint32_t i = 0; i < n; i++) {
        SceneItem_g it = hokka_scene_item(i);
        int64_t len = 0;
        const uint8_t *p = hokka_scene_text(i, &len);
        char buf[64];
        size_t m = (size_t)(len > 0 ? len : 0);
        if (m > sizeof(buf) - 1) m = sizeof(buf) - 1;
        if (p && m) memcpy(buf, p, m);
        buf[m] = '\0';
        printf("  [%u] kind=%u x=%.1f y=%.1f w=%.1f h=%.1f text='%s' doc=%u\n",
               i, it.kind_g, (double)it.x_g, (double)it.y_g, (double)it.w_g,
               (double)it.h_g, buf, it.doc_id_g);
    }
}

static uint32_t load_frame(const char *html) {
    hokka_doc_reset();
    sl_u8 t = {(uint8_t *)html, (int64_t)strlen(html)};
    return hokka_load_html(t, 800.0f);
}

int main(int argc, char **argv) {
    goose_init(argc, argv);
    (void)hokka_doc_select(DOC_PAGE);
    load_frame(kPageHtml);
    dump_scene("page-unsized");
    load_frame(kPageSized);
    dump_scene("page-sized");

    // Hover dirty semantics on the sized fixture.
    SceneItem_g it0 = hokka_scene_item(0);
    uint32_t tx = (uint32_t)((it0.x_g + 2.0f) * 1000.0f);
    uint32_t ty = (uint32_t)((it0.y_g + 2.0f) * 1000.0f);
    printf("item0 kind=%u point=%u,%u\n", it0.kind_g, tx, ty);
    (void)hokka_pointer_op(PTR_LEAVE, DOC_PAGE, 0, 0, 0);
    printf("after leave: needs_layout=%llu\n",
           (unsigned long long)hokka_pointer_op(PTR_NEEDS_LAYOUT, DOC_PAGE, 0, 0, 0));
    uint64_t cur = hokka_pointer_op(PTR_MOVE, DOC_PAGE, tx, ty, 0);
    printf("move->%llu needs_layout=%llu\n", (unsigned long long)cur,
           (unsigned long long)hokka_pointer_op(PTR_NEEDS_LAYOUT, DOC_PAGE, 0, 0, 0));
    uint64_t cur2 = hokka_pointer_op(PTR_MOVE, DOC_PAGE, tx, ty, 0);
    printf("move again->%llu needs_layout=%llu\n", (unsigned long long)cur2,
           (unsigned long long)hokka_pointer_op(PTR_NEEDS_LAYOUT, DOC_PAGE, 0, 0, 0));
    uint64_t bs = hokka_pointer_op(PTR_BEGIN_SELECT, DOC_PAGE, tx, ty, 0);
    printf("begin_select->%llu rects=%llu\n", (unsigned long long)bs,
           (unsigned long long)hokka_pointer_op(PTR_SELECTION_RECT_COUNT, DOC_PAGE, 0, 0, 0));
    (void)slice_of("");
    goose_exit();
    return 0;
}
