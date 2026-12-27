// Probe (batch 30): does `html { font-size: X }` stamp eng.root_font_size
// per document, and does a `rem`-sized box observe it as a side effect?
// Prints the first kind-1 rect height of the named document (batch-27
// vh discriminator reuse) and the node count, from either selection.
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "hokka_core.h"

#define DOC_PAGE    0u
#define DOC_CHROME  1u

static const char kPageHtml[] =
    "<!doctype html><html><head><title>probe-page</title>"
    "<style>html{font-size:20.5px} div{height:2rem;width:10px;background:#f00}</style>"
    "</head><body><div></div></body></html>";
static const char kChromeHtml[] =
    "<!doctype html><html><head><title>probe-chrome</title>"
    "<style>html{font-size:9.25px} div{height:2rem;width:10px;background:#00f}</style>"
    "</head><body><div></div></body></html>";
static const char kDefaultHtml[] =
    "<!doctype html><html><head><title>probe-default</title>"
    "<style>div{height:2rem;width:10px;background:#0f0}</style>"
    "</head><body><div></div></body></html>";

static uint32_t legacy_load(const char *html) {
    sl_u8 s = {(uint8_t *)html, (int64_t)strlen(html)};
    hokka_doc_reset();
    return hokka_load_html(s, 800.0f);
}

static float first_rect_height_of(uint32_t doc_id) {
    uint64_t count = hokka_doc_state_op(7, doc_id, 0, 0, 0);
    for (uint64_t i = 0; i < count; i++) {
        SceneItem_g item = hokka_scene_item_op(doc_id, (uint32_t)i);
        if (item.kind_g == 1) return item.h_g;
    }
    return -1.0f;
}

int main(int argc, char **argv) {
    goose_init(argc, argv);
    printf("sizeof SceneItem_g = %zu\n", sizeof(SceneItem_g));

    (void)hokka_doc_select(DOC_PAGE);
    legacy_load(kPageHtml);
    (void)hokka_doc_select(DOC_CHROME);
    legacy_load(kChromeHtml);

    printf("page rect h   = %f (want 41.0 if root=20.5)\n", first_rect_height_of(DOC_PAGE));
    printf("chrome rect h = %f (want 18.5 if root=9.25)\n", first_rect_height_of(DOC_CHROME));
    printf("page nodes    = %llu\n", (unsigned long long)hokka_doc_state_op(0, DOC_PAGE, 0, 0, 0));
    printf("chrome nodes  = %llu\n", (unsigned long long)hokka_doc_state_op(0, DOC_CHROME, 0, 0, 0));

    // Default fixture (no html font-size): root must read 16.0 -> 2rem = 32.
    (void)hokka_doc_select(DOC_PAGE);
    legacy_load(kDefaultHtml);
    printf("default rect h = %f (want 32.0 if root=16.0)\n", first_rect_height_of(DOC_PAGE));

    // Reset pinned behavior: what does a reset-then-2rem document give?
    (void)hokka_doc_select(DOC_PAGE);
    legacy_load(kPageHtml);
    printf("page(20.5) again h = %f\n", first_rect_height_of(DOC_PAGE));
    (void)hokka_doc_lifecycle_op(0, DOC_PAGE, 0, 0, 0); /* routed RESET page */
    printf("after routed reset: page nodes = %llu\n",
           (unsigned long long)hokka_doc_state_op(0, DOC_PAGE, 0, 0, 0));
    legacy_load(kDefaultHtml);
    printf("after reset+default h = %f (want 32.0 if reset restores 16.0)\n",
           first_rect_height_of(DOC_PAGE));

    // Unknown doc_id sanity on an existing routed read (op 7 scene count).
    printf("unknown scene count = %llu (want 0)\n",
           (unsigned long long)hokka_doc_state_op(7, 9u, 0, 0, 0));
    return 0;
}
