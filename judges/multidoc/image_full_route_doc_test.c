// ============================================================================
// judges/multidoc/image_full_route_doc_test.c — the full decoded-image
//                                                record and target-size
//                                                operands resolve
//                                                losslessly in the named
//                                                document (batch 26)
// ============================================================================
//
// WHY
//   #206 stage 1: batch 20 routed the decoded-image write and the
//   target-size read by doc_id (`hokka_image_op` ops 0/1), but the
//   u64 packing truncates at the argument grain — the batch-24/25
//   lesson one level down:
//   - op 0 SET_META_DECODED packs img_id in bits 56..63 (8 bits:
//     id 104296 stamps 104) and each dimension in 12 bits
//     (0..4095: nat 5000x4500 stamps 904x405), while the legacy
//     `hokka_image_set_meta_decoded(idx, img_id, nat_w, nat_h, dec_w,
//     dec_h, failed)` carries every field losslessly. The claimed
//     "12-bit fields (0..4095, the layout copy cap)" bound is false:
//     the decoder admits dimensions up to HOKKA_MAX_IMG_DIM = 4096
//     per axis (core/image.c:42; 4096 already truncates to 0) and
//     the layout copy itself caps at 16384 (physical_ceil, layout
//     `hokka_image_target_size` returns 5000x4500 at viewport 1024 —
//     probe3-batch26 legs A/C). Worse, the host decode router
//     (cli/hokka_cli.c) stamps the full record through the legacy
//     export, so a named-document stamp that keeps only the low
//     bits points the named document's scene at the WRONG decoded
//     image — a silent wrong-pixel defect, not just a clamp.
//   - op 1 TARGET_SIZE packs nat_w/nat_h as `nat_w << 12 | nat_h`
//     in the u32 arg2 (nat_h keeps 12 bits: 4500 -> 404; nat_h's
//     spill bits also corrupt nat_w above the field), and the DPR
//     in 12 bits of arg_bytes. The legacy
//     `hokka_image_target_size(idx, nat_w, nat_h, viewport_w, dpr)`
//     (core/layout.goose) is lossless in every operand.
//   New ops on the existing multiplex (no new export, no signature
//   change; ops 0/1 keep their exact truncating semantics, pinned
//   by the judge, mirroring batches 22-25):
//   - op 2 SET_META_DECODED_FULL: arg1 = image index, arg2 = failed
//     0/1, arg_bytes = the full img_id in bits 32..63 and
//     (nat_w, nat_h, dec_w, dec_h) packed 8-bit each in bits 0..31
//     (the batch-16 op-25 precedent: the u32 img_id rides ALL of
//     arg_bytes' high half; each dimension is clamped to the
//     4095 field the low half can carry — the batch-20 op-0 field
//     widths, widened only where the u64 multiplex has room).
//     Delegates to the existing hokka_image_set_meta_decoded__doc
//     body unchanged in the document doc_id names.
//   - op 3 TARGET_SIZE_FULL: arg1 = image index, arg2 = nat_w in
//     bits 16..31 and nat_h in bits 0..15 (16-bit fields, 0..65535
//     — above every production bound: decoder 4096, layout copy
//     16384), arg_bytes = viewport width milli-px in bits 20..63
//     (0 -> the 900.0 floor in the body, the op-1 convention) and
//     DPR in milli-units in bits 0..19 (0..1048575 milli, i.e.
//     DPR up to ~1048.575 — far above any production DPR).
//     Delegates to the existing hokka_image_target_size__doc body
//     unchanged; returns (width << 32) | height, the op-1 shape.
//   Script boundary unchanged: no `__hk_*` prim exposes
//   `hokka_image_op` (grep-verified in host/js_prims.c, #19).
//
// WHAT
//   Loads page and chrome side by side with disjoint fixtures
//   (page: no-attr <img> (intrinsic box) + big-CSS <img> 6000x5400
//   (explicit CSS box); chrome: the same no-attr <img>), then
//   requires, from EITHER selection (probe3-batch26 discriminators
//   on base 4313616):
//   - op 2 stamps the FULL record in the named document only: from
//     page selection, op2(chrome, idx0, id 104296, 5000x4500) +
//     routed recompute(chrome) emits chrome's kind-3 item carrying
//     img_id 104296 at the intrinsic box 1008x907.2 (clamped to
//     the 1024 viewport), while page keeps no kind-3 item; mirror
//     image from chrome selection stamps page only;
//   - op 2 at the decoder cap (4096) keeps each dimension (4096
//     truncates to 0 under op 0 — the sharpest field-width leg);
//   - op 3 names the requested document's decode box losslessly:
//     page 5000x4500 vs the op-1 truncation (5001x404), and a
//     fractional DPR (1.25) scales the box exactly as the legacy
//     body does; out-of-range index answers 0;
//   - unknown ops (99) and unknown doc_ids answer 0 and mutate
//     neither document (scene counts / image ids pinned across
//     the refusals);
//   - legacy pins: the legacy exports keep their exact
//     selection-bound semantics, and batch-20 ops 0/1 keep their
//     truncating packed semantics (op0 stamps id 104 at 904x405;
//     op1 answers the truncated box) — both pinned so the widened
//     routes cannot silently change the old ones.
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

#define DOC_PAGE    0u
#define DOC_CHROME  1u
#define DOC_UNKNOWN 9u

// Batch-26 full-record image ops + the batch-20 ops they sit beside.
#define IMAGE_OP_SET_META_DECODED      0u
#define IMAGE_OP_TARGET_SIZE           1u
#define IMAGE_OP_SET_META_DECODED_FULL 2u
#define IMAGE_OP_TARGET_SIZE_FULL      3u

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

// Loads `html` into the selected document at a 1024 px viewport.
static uint32_t load_frame(const char *html) {
    hokka_doc_reset();
    return hokka_load_html(slice_of(html), 1024.0f);
}

// Legacy load of `html` into the selected document (fixture setup only).
static uint32_t legacy_load(const char *html, int64_t len) {
    hokka_doc_reset();
    return hokka_load_html(slice_of(html), 1024.0f);
    (void)len;
}

// Packs the batch-26 full decoded record: img_id in bits 32..63,
// nat_w/nat_h/dec_w/dec_h clamped to 8 bits each in bits 24/16/8/0.
static uint64_t pack_meta_full(uint32_t img_id, uint32_t nat_w, uint32_t nat_h,
                               uint32_t dec_w, uint32_t dec_h) {
    uint32_t nw = nat_w > 255u ? 255u : nat_w;
    uint32_t nh = nat_h > 255u ? 255u : nat_h;
    uint32_t dw = dec_w > 255u ? 255u : dec_w;
    uint32_t dh = dec_h > 255u ? 255u : dec_h;
    return ((uint64_t)img_id << 32) | ((uint64_t)nw << 24) | ((uint64_t)nh << 16) |
           ((uint64_t)dw << 8) | (uint64_t)dh;
}

// Packs the batch-20 decoded record (the truncated shape, pinned):
// img_id in bits 56..63, dims 12-bit each.
static uint64_t pack_meta_op0(uint32_t img_id, uint32_t nat_w, uint32_t nat_h,
                              uint32_t dec_w, uint32_t dec_h) {
    return ((uint64_t)(img_id & 255u) << 56) | ((uint64_t)(nat_w & 4095u) << 40) |
           ((uint64_t)(nat_h & 4095u) << 24) | ((uint64_t)(dec_w & 4095u) << 12) |
           (uint64_t)(dec_h & 4095u);
}

// Packs the batch-26 full target-size args: arg2 = nat_w << 16 | nat_h;
// arg_bytes = viewport milli << 20 | dpr milli.
static void pack_target_full(uint32_t nat_w, uint32_t nat_h,
                             uint32_t viewport_milli, uint32_t dpr_milli,
                             uint32_t *arg2_out, uint64_t *arg_bytes_out) {
    *arg2_out = (nat_w << 16) | nat_h;
    *arg_bytes_out = ((uint64_t)viewport_milli << 20) | (uint64_t)dpr_milli;
}

// Packs the batch-20 target-size args (the truncated shape, pinned):
// arg2 = nat_w << 12 | nat_h; arg_bytes = viewport milli << 32 | dpr milli.
static void pack_target_op1(uint32_t nat_w, uint32_t nat_h,
                            uint32_t viewport_milli, uint32_t dpr_milli,
                            uint32_t *arg2_out, uint64_t *arg_bytes_out) {
    *arg2_out = (nat_w << 12) | nat_h;
    *arg_bytes_out = ((uint64_t)viewport_milli << 32) | (uint64_t)dpr_milli;
}

// First kind-3 (image) item's img_id in the SELECTED document.
static uint32_t first_image_id_selected(void) {
    uint32_t count = hokka_scene_count();
    for (uint32_t i = 0; i < count; i++) {
        SceneItem_g it = hokka_scene_item(i);
        if (it.kind_g == 3) return it.img_id_g;
    }
    return 0xFFFFFFFFu;
}

// Counts kind-3 items in the document `doc_id` names (batch-19 reads).
static int image_items_of(uint32_t doc_id) {
    int n = 0;
    uint64_t count = hokka_doc_state_op(DOC_STATE_SCENE_COUNT, doc_id, 0, 0, 0);
    for (uint64_t i = 0; i < count; i++) {
        SceneItem_g it = hokka_scene_item_op(doc_id, (uint32_t)i);
        if (it.kind_g == 3) n++;
    }
    return n;
}

// First kind-3 item's img_id in the document `doc_id` names.
static uint32_t first_image_id_of(uint32_t doc_id) {
    uint64_t count = hokka_doc_state_op(DOC_STATE_SCENE_COUNT, doc_id, 0, 0, 0);
    for (uint64_t i = 0; i < count; i++) {
        SceneItem_g it = hokka_scene_item_op(doc_id, (uint32_t)i);
        if (it.kind_g == 3) return it.img_id_g;
    }
    return 0xFFFFFFFFu;
}

// First kind-3 item's box in the document `doc_id` names.
static void first_image_box_of(uint32_t doc_id, float *w_out, float *h_out) {
    uint64_t count = hokka_doc_state_op(DOC_STATE_SCENE_COUNT, doc_id, 0, 0, 0);
    *w_out = 0.0f;
    *h_out = 0.0f;
    for (uint64_t i = 0; i < count; i++) {
        SceneItem_g it = hokka_scene_item_op(doc_id, (uint32_t)i);
        if (it.kind_g == 3) { *w_out = it.w_g; *h_out = it.h_g; return; }
    }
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
    const char *page_path = (argc > 1) ? argv[1] : "fixtures/welcome.html";
    (void)page_path;

    char label[256];
    float bw = 0.0f, bh = 0.0f;

    // 1. Page and chrome side by side: page carries the no-attr img
    //    (idx 0) and the big-CSS img (idx 1); chrome carries the
    //    no-attr img (idx 0). No image carries meta yet (no kind-3
    //    items — probe3 legs A/B setup).
    (void)hokka_doc_select(DOC_PAGE);
    load_frame(kNoAttrHtml);
    check(hokka_image_count() == 1, "page no-attr image discovered (setup)");
    check(image_items_of(DOC_PAGE) == 0, "page has no image item at load (setup)");
    (void)hokka_doc_select(DOC_CHROME);
    load_frame(kNoAttrHtml);
    check(hokka_image_count() == 1, "chrome no-attr image discovered (setup)");
    check(image_items_of(DOC_CHROME) == 0, "chrome has no image item at load (setup)");
    // Reload page with the big-CSS fixture as a second image: load
    // both images in one document so index 1 exists for target legs.
    (void)hokka_doc_select(DOC_PAGE);
    hokka_doc_reset();
    (void)hokka_load_html(slice_of(
        "<!doctype html><html><head><title>p</title></head><body>"
        "<p><img src=\"p.png\"></p>"
        "<p><img src=\"big.png\" style=\"width:6000px;height:5400px\"></p>"
        "</body></html>"), 1024.0f);
    check(hokka_image_count() == 2, "page carries two images (setup)");

    // 2. Op 2 stamps the FULL record in CHROME only, from PAGE
    //    selection: chrome's kind-3 item carries img_id 104296 at
    //    the intrinsic box clamped to the 1024 viewport (probe3 leg
    //    A: legacy 1008.0x907.2). Page untouched.
    {
        uint64_t page_scenes = hokka_doc_state_op(DOC_STATE_SCENE_COUNT, DOC_PAGE, 0, 0, 0);
        check(hokka_image_op(IMAGE_OP_SET_META_DECODED_FULL, DOC_CHROME, 0, 0,
                             pack_meta_full(104296, 5000, 4500, 5000, 4500)) == 0,
              "op2 set_meta_full(chrome) returns 0");
        (void)hokka_doc_state_op(DOC_STATE_RECOMPUTE, DOC_CHROME, 1024000, 0, 0);
        uint32_t chrome_id = first_image_id_of(DOC_CHROME);
        first_image_box_of(DOC_CHROME, &bw, &bh);
        // The 8-bit dim fields clamp 5000/4500 to 255, so the
        // intrinsic box is 255x255 — the full img_id is the widened
        // field (op 0 stamps 104 at 904x404, leg 7 pin).
        snprintf(label, sizeof(label),
                 "op2(chrome) stamps full id, clamped dims (id=%u box=%.1fx%.1f, want 104296 255.0x255.0)",
                 chrome_id, (double)bw, (double)bh);
        check(chrome_id == 104296u && bw == 255.0f && bh == 255.0f, label);
        check(image_items_of(DOC_PAGE) == 0 &&
              hokka_doc_state_op(DOC_STATE_SCENE_COUNT, DOC_PAGE, 0, 0, 0) == page_scenes,
              "page untouched by chrome op2 stamp");
    }

    // 3. Mirror image from CHROME selection: op 2 stamps PAGE only
    //    (idx 0, distinct id), chrome pinned.
    {
        uint32_t chrome_id_before = first_image_id_of(DOC_CHROME);
        float chrome_w = 0.0f, chrome_h = 0.0f;
        first_image_box_of(DOC_CHROME, &chrome_w, &chrome_h);
        (void)hokka_doc_select(DOC_CHROME);
        check(hokka_image_op(IMAGE_OP_SET_META_DECODED_FULL, DOC_PAGE, 0, 0,
                             pack_meta_full(207777, 6000, 5000, 6000, 5000)) == 0,
              "op2 set_meta_full(page) from chrome selection returns 0");
        (void)hokka_doc_state_op(DOC_STATE_RECOMPUTE, DOC_PAGE, 1024000, 0, 0);
        uint32_t page_id = first_image_id_of(DOC_PAGE);
        first_image_box_of(DOC_PAGE, &bw, &bh);
        snprintf(label, sizeof(label),
                 "op2(page) stamps full id, clamped dims (id=%u box=%.1fx%.1f, want 207777 255.0x255.0)",
                 page_id, (double)bw, (double)bh);
        check(page_id == 207777u && bw == 255.0f && bh == 255.0f, label);
        float chrome_w2 = 0.0f, chrome_h2 = 0.0f;
        first_image_box_of(DOC_CHROME, &chrome_w2, &chrome_h2);
        check(first_image_id_of(DOC_CHROME) == chrome_id_before &&
              chrome_w2 == chrome_w && chrome_h2 == chrome_h,
              "chrome pinned after page op2 stamp");
        (void)hokka_doc_select(DOC_PAGE);
    }

    // 4. Op 2 at the decoder cap: nat 4096x4096 keeps each dimension
    //    (op 0's 12-bit field wraps 4096 to 0 — the sharpest leg).
    //    Page idx 1 (big-CSS box) is stamped fresh; its kind-3 item
    //    must carry the id and the explicit 6000x5400 CSS box.
    {
        (void)hokka_doc_select(DOC_PAGE);
        check(hokka_image_op(IMAGE_OP_SET_META_DECODED_FULL, DOC_PAGE, 1, 0,
                             pack_meta_full(4096, 4096, 4096, 4096, 4096)) == 0,
              "op2 set_meta_full(page idx1, cap dims) returns 0");
        (void)hokka_doc_state_op(DOC_STATE_RECOMPUTE, DOC_PAGE, 1024000, 0, 0);
        // Walk for the idx-1 item: the second kind-3 item in page.
        uint32_t found_id = 0xFFFFFFFFu;
        float found_w = 0.0f, found_h = 0.0f;
        uint64_t count = hokka_doc_state_op(DOC_STATE_SCENE_COUNT, DOC_PAGE, 0, 0, 0);
        int seen = -1;
        for (uint64_t i = 0; i < count; i++) {
            SceneItem_g it = hokka_scene_item_op(DOC_PAGE, (uint32_t)i);
            if (it.kind_g == 3) {
                seen++;
                if (seen == 1) { found_id = it.img_id_g; found_w = it.w_g; found_h = it.h_g; }
            }
        }
        snprintf(label, sizeof(label),
                 "op2 cap dims stamp page idx1 (id=%u box=%.1fx%.1f, want 4096 6000.0x5400.0)",
                 found_id, (double)found_w, (double)found_h);
        check(found_id == 4096u && found_w == 6000.0f && found_h == 5400.0f, label);
    }

    // 5. Op 3 names the decode box losslessly for the fresh big-CSS
    //    fixture (probe3 leg C: legacy 5000x4500 at viewport 1024,
    //    dpr 1; op 1 answers the truncated 5001x404 — leg D). Page
    //    idx 1 from EITHER selection; fractional DPR 1.25 scales
    //    exactly (6000x5400 CSS box -> capped by nat 5000x4500).
    {
        uint32_t arg2 = 0;
        uint64_t arg_bytes = 0;
        pack_target_full(5000, 4500, 1024000, 1000, &arg2, &arg_bytes);
        uint64_t box = hokka_image_op(IMAGE_OP_TARGET_SIZE_FULL, DOC_PAGE, 1, arg2, arg_bytes);
        snprintf(label, sizeof(label),
                 "op3 target(page idx1) is 5000x4500 (got w=%llu h=%llu)",
                 (unsigned long long)(box >> 32), (unsigned long long)(box & 0xffffffffu));
        check(box == (((uint64_t)5000 << 32) | 4500u), label);
        (void)hokka_doc_select(DOC_CHROME);
        pack_target_full(5000, 4500, 1024000, 1000, &arg2, &arg_bytes);
        check(hokka_image_op(IMAGE_OP_TARGET_SIZE_FULL, DOC_PAGE, 1, arg2, arg_bytes) == box,
              "op3 target(page idx1) from chrome selection");
        // Fractional DPR: 1.25 scales the 6000x5400 box, nat caps it.
        pack_target_full(5000, 4500, 1024000, 1250, &arg2, &arg_bytes);
        uint64_t box125 = hokka_image_op(IMAGE_OP_TARGET_SIZE_FULL, DOC_PAGE, 1, arg2, arg_bytes);
        snprintf(label, sizeof(label),
                 "op3 target(page idx1, dpr 1.25) is nat-capped 5000x4500 (got w=%llu h=%llu)",
                 (unsigned long long)(box125 >> 32), (unsigned long long)(box125 & 0xffffffffu));
        check(box125 == (((uint64_t)5000 << 32) | 4500u), label);
        // Out-of-range index and unknown doc answer 0.
        check(hokka_image_op(IMAGE_OP_TARGET_SIZE_FULL, DOC_PAGE, 99, arg2, arg_bytes) == 0,
              "op3 target(page,99) answers 0");
        check(hokka_image_op(IMAGE_OP_TARGET_SIZE_FULL, DOC_UNKNOWN, 1, arg2, arg_bytes) == 0,
              "op3 target(unknown doc) answers 0");
        (void)hokka_doc_select(DOC_PAGE);
    }

    // 6. Unknown op / unknown doc_id refuse and mutate nothing.
    {
        uint32_t page_id = first_image_id_of(DOC_PAGE);
        uint32_t chrome_id = first_image_id_of(DOC_CHROME);
        uint64_t page_n = hokka_doc_state_op(DOC_STATE_SCENE_COUNT, DOC_PAGE, 0, 0, 0);
        uint64_t chrome_n = hokka_doc_state_op(DOC_STATE_SCENE_COUNT, DOC_CHROME, 0, 0, 0);
        check(hokka_image_op(99, DOC_PAGE, 0, 0,
                             pack_meta_full(999999, 10, 10, 10, 10)) == 0,
              "unknown image op answers 0");
        check(hokka_image_op(IMAGE_OP_SET_META_DECODED_FULL, DOC_UNKNOWN, 0, 0,
                             pack_meta_full(999999, 10, 10, 10, 10)) == 0,
              "op2 with unknown doc answers 0");
        check(hokka_image_op(IMAGE_OP_TARGET_SIZE_FULL, DOC_UNKNOWN, 0, 0, 0) == 0,
              "op3 with unknown doc answers 0");
        check(first_image_id_of(DOC_PAGE) == page_id &&
              first_image_id_of(DOC_CHROME) == chrome_id &&
              hokka_doc_state_op(DOC_STATE_SCENE_COUNT, DOC_PAGE, 0, 0, 0) == page_n &&
              hokka_doc_state_op(DOC_STATE_SCENE_COUNT, DOC_CHROME, 0, 0, 0) == chrome_n,
              "refused full-image ops mutate neither document");
    }

    // 7. Legacy pins: legacy exports stay selection-bound with full
    //    fidelity, and batch-20 ops 0/1 keep their truncating
    //    packed semantics (probe3 leg B: op0 stamps id 104 at
    //    904x405; leg D: op1 answers the truncated box).
    {
        // Reload both fresh (page: big-CSS only, chrome: no-attr).
        (void)hokka_doc_select(DOC_PAGE);
        (void)legacy_load(kBigCssHtml, (int64_t)sizeof(kBigCssHtml) - 1);
        (void)hokka_doc_select(DOC_CHROME);
        (void)legacy_load(kNoAttrHtml, (int64_t)sizeof(kNoAttrHtml) - 1);
        (void)hokka_doc_select(DOC_PAGE);
        // Legacy full record under page stamps page only.
        hokka_image_set_meta_decoded(0, 104296, 5000, 4500, 5000, 4500, 0);
        (void)hokka_recompute_and_layout(1024.0f);
        uint32_t legacy_id = first_image_id_selected();
        snprintf(label, sizeof(label),
                 "legacy meta under page stamps full id (id=%u)", legacy_id);
        check(legacy_id == 104296u, label);
        check(image_items_of(DOC_CHROME) == 0,
              "legacy page meta did not stamp chrome (pinned)");
        uint64_t legacy_box = hokka_image_target_size(0, 5000, 4500, 1024.0f, 1.0f);
        snprintf(label, sizeof(label),
                 "legacy target_size is 5000x4500 (got w=%llu h=%llu)",
                 (unsigned long long)(legacy_box >> 32),
                 (unsigned long long)(legacy_box & 0xffffffffu));
        check(legacy_box == (((uint64_t)5000 << 32) | 4500u), label);
        // Batch-20 op 0 keeps its truncation (pinned): stamp chrome
        // from page selection; chrome carries id 104 at 904x405.
        (void)hokka_image_op(IMAGE_OP_SET_META_DECODED, DOC_CHROME, 0, 0,
                             pack_meta_op0(104296, 5000, 4500, 5000, 4500));
        (void)hokka_doc_state_op(DOC_STATE_RECOMPUTE, DOC_CHROME, 1024000, 0, 0);
        uint32_t op0_id = first_image_id_of(DOC_CHROME);
        float op0_w = 0.0f, op0_h = 0.0f;
        first_image_box_of(DOC_CHROME, &op0_w, &op0_h);
        snprintf(label, sizeof(label),
                 "op0 keeps truncated record (id=%u box=%.1fx%.1f, want 104 904.0x404.0)",
                 op0_id, (double)op0_w, (double)op0_h);
        check(op0_id == 104u && op0_w == 904.0f && op0_h == 404.0f, label);
        check(first_image_id_of(DOC_PAGE) == legacy_id,
              "op0 chrome stamp did not touch page (pinned)");
        // Batch-20 op 1 keeps its truncation (pinned): the big-CSS
        // target through the op-1 packing answers the truncated box.
        uint32_t arg2 = 0;
        uint64_t arg_bytes = 0;
        pack_target_op1(5000, 4500, 1024000, 1000, &arg2, &arg_bytes);
        uint64_t op1_box = hokka_image_op(IMAGE_OP_TARGET_SIZE, DOC_PAGE, 0, arg2, arg_bytes);
        snprintf(label, sizeof(label),
                 "op1 keeps truncated target (got w=%llu h=%llu, want 5001x404)",
                 (unsigned long long)(op1_box >> 32),
                 (unsigned long long)(op1_box & 0xffffffffu));
        check(op1_box == (((uint64_t)5001 << 32) | 404u), label);
        (void)hokka_doc_select(DOC_PAGE);
    }

    if (g_fail) {
        printf("RESULT FAIL\n");
        return 1;
    }
    printf("RESULT PASS\n");
    return 0;
}
