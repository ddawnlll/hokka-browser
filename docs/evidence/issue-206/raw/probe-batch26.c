// Throwaway probe 3 for batch 26 (#206): batch-20 op0/op1 truncation,
// sequential statements only (no multi-arg printf evaluation traps).
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "hokka_core.h"

#define DOC_PAGE   0u
#define DOC_CHROME 1u

static sl_u8 slice_of(const char *text) {
    sl_u8 slice = {(uint8_t *)text, (int64_t)strlen(text)};
    return slice;
}

// First kind-3 item img_id in the SELECTED document, or 0xFFFFFFFF.
static uint32_t first_image_id_selected(void) {
    uint32_t count = hokka_scene_count();
    for (uint32_t i = 0; i < count; i++) {
        SceneItem_g it = hokka_scene_item(i);
        if (it.kind_g == 3) return it.img_id_g;
    }
    return 0xFFFFFFFFu;
}

static void first_image_box_selected(float *w_out, float *h_out) {
    uint32_t count = hokka_scene_count();
    *w_out = 0.0f; *h_out = 0.0f;
    for (uint32_t i = 0; i < count; i++) {
        SceneItem_g it = hokka_scene_item(i);
        if (it.kind_g == 3) { *w_out = it.w_g; *h_out = it.h_g; return; }
    }
}

static uint64_t pack_meta_op0(uint32_t id, uint32_t nw, uint32_t nh, uint32_t dw, uint32_t dh) {
    return ((uint64_t)id << 56) | ((uint64_t)nw << 40) | ((uint64_t)nh << 24) |
           ((uint64_t)dw << 12) | (uint64_t)dh;
}

static const char kNoAttrHtml[] =
    "<!doctype html><html><head><title>p</title></head><body>"
    "<p><img src=\"p.png\"></p>"
    "</body></html>";

static const char kBigCssHtml[] =
    "<!doctype html><html><head><title>p</title></head><body>"
    "<p><img src=\"big.png\" style=\"width:6000px;height:5400px\"></p>"
    "</body></html>";

int main(int argc, char **argv) {
    goose_init(argc, argv);
    float bw = 0.0f, bh = 0.0f;

    // A: legacy no-attr meta nat 5000x4500 -> box?
    (void)hokka_doc_select(DOC_PAGE);
    hokka_doc_reset();
    (void)hokka_load_html(slice_of(kNoAttrHtml), 1024.0f);
    hokka_image_set_meta_decoded(0, 104296, 5000, 4500, 5000, 4500, 0);
    (void)hokka_recompute_and_layout(1024.0f);
    first_image_box_selected(&bw, &bh);
    printf("A legacy no-attr: id=%u box=%.1fx%.1f\n", first_image_id_selected(), (double)bw, (double)bh);

    // B: batch-20 op0 routed to chrome from page selection, same record.
    (void)hokka_doc_select(DOC_CHROME);
    hokka_doc_reset();
    (void)hokka_load_html(slice_of(kNoAttrHtml), 1024.0f);
    (void)hokka_doc_select(DOC_PAGE);
    (void)hokka_image_op(0, DOC_CHROME, 0, 0, pack_meta_op0(104296, 5000, 4500, 5000, 4500));
    (void)hokka_doc_state_op(29, DOC_CHROME, 1024000, 0, 0);
    (void)hokka_doc_select(DOC_CHROME);
    first_image_box_selected(&bw, &bh);
    printf("B op0 routed chrome: id=%u box=%.1fx%.1f\n", first_image_id_selected(), (double)bw, (double)bh);
    (void)hokka_doc_select(DOC_PAGE);
    printf("B page id=%u\n", first_image_id_selected());

    // C: legacy target_size big-CSS nat 5000x4500 viewport 1024 dpr 1.
    (void)hokka_doc_select(DOC_PAGE);
    hokka_doc_reset();
    (void)hokka_load_html(slice_of(kBigCssHtml), 1024.0f);
    uint64_t legacy = hokka_image_target_size(0, 5000, 4500, 1024.0f, 1.0f);
    printf("C legacy target: w=%llu h=%llu\n",
           (unsigned long long)(legacy >> 32), (unsigned long long)(legacy & 0xffffffffu));

    // D: batch-20 op1 routed, packed the batch-20 way (12-bit fields).
    uint32_t arg2a = (5000u << 12) | 4500u;
    uint64_t argb = ((uint64_t)1024000u << 32) | 1000u;
    uint64_t routed = hokka_image_op(1, DOC_PAGE, 0, arg2a, argb);
    printf("D op1 routed (arg2=%u): w=%llu h=%llu\n", arg2a,
           (unsigned long long)(routed >> 32), (unsigned long long)(routed & 0xffffffffu));
    return 0;
}
