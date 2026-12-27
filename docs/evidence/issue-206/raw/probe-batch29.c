// probe-batch29: why does first_rect_height_of return -1 for the
// batch-29 vh fixtures loaded through the routed height load?
// Dumps per-document scene counts, item kinds/heights, and the
// viewport pairs so the judge fixture can be corrected on evidence.
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "hokka_core.h"

#define DOC_PAGE  0u
#define DOC_CHROME 1u

static const char kPageHtml[] =
    "<!doctype html><html><head><title>page-viewport</title>"
    "<style>div{height:50vh;width:10px;background:#f00}</style>"
    "</head><body><div></div></body></html>";

int main(int argc, char **argv) {
    goose_init(argc, argv);
    (void)hokka_doc_select(DOC_PAGE);
    sl_u8 s = {(uint8_t *)kPageHtml, (int64_t)strlen(kPageHtml)};
    int64_t len = 0;
    const uint8_t *r = hokka_doc_lifecycle_op_text(3, DOC_PAGE, 1024500u, 1200250u, s, &len);
    printf("routed load reply len=%lld bytes=%.*s\n", (long long)len,
           (int)(len > 0 ? len : 0), len > 0 ? (const char *)r : "");
    uint64_t scenes = hokka_doc_state_op(7, DOC_PAGE, 0, 0, 0);
    uint64_t nodes = hokka_doc_state_op(0, DOC_PAGE, 0, 0, 0);
    printf("page scenes=%llu nodes=%llu\n", (unsigned long long)scenes,
           (unsigned long long)nodes);
    for (uint64_t i = 0; i < scenes && i < 12; i++) {
        SceneItem_g it = hokka_scene_item_op(DOC_PAGE, (uint32_t)i);
        printf("  item %llu kind=%u x=%f y=%f w=%f h=%f\n",
               (unsigned long long)i, it.kind_g, it.x_g, it.y_g, it.w_g, it.h_g);
    }
    ViewportSize_g vp = hokka_viewport_op(DOC_PAGE);
    printf("page viewport %f x %f\n", vp.width_px_g, vp.height_px_g);
    printf("page content_height_op=%f\n", hokka_content_height_op(DOC_PAGE));
    return 0;
}
