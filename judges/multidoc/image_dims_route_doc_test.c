// ============================================================================
// judges/multidoc/image_dims_route_doc_test.c — decoded-image dimensions
//                                                resolve losslessly in
//                                                the named document
//                                                (batch 28)
// ============================================================================
//
// WHY
//   #206 stage 1: batch 26 widened the routed decoded-image stamp
//   (`hokka_image_op` op 2) only where the u64 multiplex had room:
//   the img_id took the full high half, but the four dimensions
//   (nat_w, nat_h, dec_w, dec_h) were clamped to 8-bit fields each
//   (0..255). Every real decode exceeds 255 px on at least one axis
//   (the host decoder admits up to HOKKA_MAX_IMG_DIM = 4096 per
//   axis, core/image.c), so a named-document stamp through op 2
//   silently records a 255x255 image: the intrinsic box collapses
//   (probe-batch28 leg B: legacy 5000x4500 stamps a 1008x907.2 box,
//   op 2 stamps 255x255) and a CSS background's source rect fills
//   the whole box instead of the decoded variant's slice (leg F:
//   legacy dec 1000x900 gives src 40x20 in a 200x100 box, op 2's
//   clamped dec gives 200x100). Batch 26 pinned that clamp as the
//   widened field being "the img_id" — the dimensions were left
//   lossy by construction, and no routed shape since has carried
//   them: op 0 truncates dims to 12 bits and the id to 8, op 2
//   clamps dims to 8 bits, op 3 (target size) is a read. The
//   legacy `hokka_image_set_meta_decoded(idx, img_id, nat_w,
//   nat_h, dec_w, dec_h, failed)` is the only lossless stamp, and
//   it is selection-bound. A trusted host decoding a chrome <img>
//   under page selection still cannot stamp its true dimensions
//   in the chrome document: layout sizes the picture from the
//   clamped record — wrong box, wrong background slice, wrong
//   pixels.
//   One new op on the existing multiplex (no new export, no
//   signature change; ops 0-3 keep their exact semantics, pinned
//   by the judges, mirroring batches 22-27):
//   - op 4 SET_META_DECODED_FULL_DIMS: arg1 = image index in bits
//     0..30 with the failed flag in bit 31 (the house bit-packing
//     idiom — DOC_CHROME_TAG packs the document into handle bit 31
//     the same way; an index >= 2^31 is out of range in every
//     engine, so the flag bit can never alias a live image), arg2
//     = nat_w in bits 16..31 and nat_h in bits 0..15 (16-bit
//     fields, the batch-26 op-3 convention: above the 4096 decoder
//     cap and the 16384 layout copy cap), arg_bytes = the full
//     u32 img_id in bits 32..63 (the batch-26 op-2 convention)
//     with dec_w in bits 16..31 and dec_h in bits 0..15 (16-bit).
//     Dimensions past 65535 truncate in their fields (documented;
//     both production bounds sit far below). Delegates to the
//     existing hokka_image_set_meta_decoded__doc body unchanged
//     in the document doc_id names; returns 0. The failed flag is
//     stored exactly as the legacy body stores it (layout reads
//     img_id == 0, not the flag — leg 6 pins that the flag bit
//     does not corrupt the index).
//   Script boundary unchanged: no `__hk_*` prim exposes
//   `hokka_image_op` (grep-verified in host/js_prims.c: 0 image
//   prims, #19).
//
// WHAT
//   Loads page and chrome side by side with disjoint fixtures
//   (no-attr <img> for the intrinsic box, a background <img> for
//   the decoded-variant source rect; probe-batch28 discriminators
//   on base d343828), then requires, from EITHER selection:
//   - op 4 stamps full dims in the NAMED document only: from page
//     selection, op4(chrome, id 104296, nat/dec 5000x4500) +
//     routed recompute(chrome) emits chrome's kind-3 item at the
//     legacy intrinsic box 1008x907.2 (viewport-capped), while
//     page keeps no kind-3 item; mirror image from chrome
//     selection stamps page only (id 207777, 6000x5000 ->
//     1008x840), chrome pinned;
//   - op 4 dims past every narrower field stay exact: nat
//     10000x5000 (past 13 bits and past the 15-bit... 10000 fits
//     14 bits; the ratio-2.0 box 1008x504 separates the true
//     record from any <=13-bit truncation) and 40000x20000 (past
//     15 bits, inside the 16-bit fields) both stamp losslessly;
//   - op 4 carries the DECODED variant: on the background
//     fixture (200x100 box, nat 5000x4500) dec 1000x900 gives the
//     legacy src rect 40x20 in the named document only, from
//     either selection (op 2's clamp gives 200x100 — leg F);
//   - op 4 at the decoder cap (4096x4096, id 4096) stamps page
//     idx 1's big-CSS item with its id and explicit 6000x5400 box;
//   - op 4's failed bit (arg1 bit 31) does not alias the index:
//     a failed=1 stamp at idx 0 still lands (kind-3 item with
//     the stamped id), proving bits 0..30 carry the index;
//   - unknown ops (99), unknown doc_ids and out-of-range indices
//     answer 0 and mutate neither document (scene counts and
//     image ids pinned across the refusals);
//   - legacy pins: the legacy exports stay selection-bound, and
//     batch-26 op 2 keeps its 8-bit dim clamp (255x255 box) and
//     batch-20 op 0 keeps its truncation (id 104 at 904x404) —
//     both pinned so the widened route cannot silently change
//     the old ones.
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

// Batch-28 full-dims image op + the ops it sits beside (pinned).
#define IMAGE_OP_SET_META_DECODED       0u
#define IMAGE_OP_SET_META_DECODED_FULL  2u
#define IMAGE_OP_SET_META_DECODED_DIMS  4u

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

// arg1 for op 4: image index in bits 0..30, failed flag in bit 31
// (the batch-28 packing documented in the header).
static uint32_t dims_arg1(uint32_t idx, uint32_t failed) {
    return (failed ? 0x80000000u : 0u) | (idx & 0x7FFFFFFFu);
}

// Packs the batch-28 full-dims stamp args: arg2 = nat_w << 16 |
// nat_h (16-bit fields); arg_bytes = img_id << 32 | dec_w << 16 |
// dec_h. Fields mask to their widths, as the batch-26 packers do.
static void pack_dims(uint32_t img_id, uint32_t nat_w, uint32_t nat_h,
                      uint32_t dec_w, uint32_t dec_h,
                      uint32_t *arg2_out, uint64_t *arg_bytes_out) {
    *arg2_out = ((nat_w & 65535u) << 16) | (nat_h & 65535u);
    *arg_bytes_out = ((uint64_t)img_id << 32) |
                     ((uint64_t)(dec_w & 65535u) << 16) |
                     (uint64_t)(dec_h & 65535u);
}

// Packs the batch-26 op-2 record (the clamped shape, pinned):
// img_id in bits 32..63, dims clamped to 8 bits each.
static uint64_t pack_meta_full(uint32_t img_id, uint32_t nat_w, uint32_t nat_h,
                               uint32_t dec_w, uint32_t dec_h) {
    uint32_t nw = nat_w > 255u ? 255u : nat_w;
    uint32_t nh = nat_h > 255u ? 255u : nat_h;
    uint32_t dw = dec_w > 255u ? 255u : dec_w;
    uint32_t dh = dec_h > 255u ? 255u : dec_h;
    return ((uint64_t)img_id << 32) | ((uint64_t)nw << 24) | ((uint64_t)nh << 16) |
           ((uint64_t)dw << 8) | (uint64_t)dh;
}

// Packs the batch-20 op-0 record (the truncated shape, pinned):
// img_id in bits 56..63, dims 12-bit each.
static uint64_t pack_meta_op0(uint32_t img_id, uint32_t nat_w, uint32_t nat_h,
                              uint32_t dec_w, uint32_t dec_h) {
    return ((uint64_t)(img_id & 255u) << 56) | ((uint64_t)(nat_w & 4095u) << 40) |
           ((uint64_t)(nat_h & 4095u) << 24) | ((uint64_t)(dec_w & 4095u) << 12) |
           (uint64_t)(dec_h & 4095u);
}

// True when two floats agree within a tenth of a pixel.
static int near_f(float a, float b) {
    float d = a - b;
    if (d < 0.0f) d = -d;
    return d < 0.1f;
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

// First kind-3 item's box + source rect in the document `doc_id` names.
static void first_image_geom_of(uint32_t doc_id, float *w_out, float *h_out,
                                float *sw_out, float *sh_out) {
    uint64_t count = hokka_doc_state_op(DOC_STATE_SCENE_COUNT, doc_id, 0, 0, 0);
    *w_out = 0.0f; *h_out = 0.0f; *sw_out = 0.0f; *sh_out = 0.0f;
    for (uint64_t i = 0; i < count; i++) {
        SceneItem_g it = hokka_scene_item_op(doc_id, (uint32_t)i);
        if (it.kind_g == 3) {
            *w_out = it.w_g; *h_out = it.h_g;
            *sw_out = it.src_w_g; *sh_out = it.src_h_g;
            return;
        }
    }
}

static const char kNoAttrHtml[] =
    "<!doctype html><html><head><title>p</title></head><body>"
    "<p><img src=\"p.png\"></p>"
    "</body></html>";

static const char kBgHtml[] =
    "<!doctype html><html><head><style>"
    "div{width:200px;height:100px;background:url(bg.png) no-repeat}"
    "</style></head><body><div></div></body></html>";

int main(int argc, char **argv) {
    goose_init(argc, argv);
    const char *page_path = (argc > 1) ? argv[1] : "fixtures/welcome.html";
    (void)page_path;

    char label[256];
    float bw = 0.0f, bh = 0.0f, bsw = 0.0f, bsh = 0.0f;
    uint32_t arg2 = 0;
    uint64_t arg_bytes = 0;

    // 1. Page and chrome side by side, each carrying the no-attr
    //    img at idx 0 and no meta yet (probe-batch28 legs A/B setup).
    (void)hokka_doc_select(DOC_PAGE);
    load_frame(kNoAttrHtml);
    check(hokka_image_count() == 1, "page no-attr image discovered (setup)");
    check(image_items_of(DOC_PAGE) == 0, "page has no image item at load (setup)");
    (void)hokka_doc_select(DOC_CHROME);
    load_frame(kNoAttrHtml);
    check(hokka_image_count() == 1, "chrome no-attr image discovered (setup)");
    check(image_items_of(DOC_CHROME) == 0, "chrome has no image item at load (setup)");

    // 2. Op 4 stamps FULL dims in CHROME only, from PAGE selection:
    //    id 104296, nat/dec 5000x4500 -> chrome kind-3 at the legacy
    //    intrinsic box 1008x907.2 (probe leg A; viewport-capped,
    //    ratio 0.9). Page untouched (no kind-3, scene count pinned).
    {
        uint64_t page_scenes = hokka_doc_state_op(DOC_STATE_SCENE_COUNT, DOC_PAGE, 0, 0, 0);
        pack_dims(104296, 5000, 4500, 5000, 4500, &arg2, &arg_bytes);
        check(hokka_image_op(IMAGE_OP_SET_META_DECODED_DIMS, DOC_CHROME,
                             dims_arg1(0, 0), arg2, arg_bytes) == 0,
              "op4 set_meta_dims(chrome) returns 0");
        (void)hokka_doc_state_op(DOC_STATE_RECOMPUTE, DOC_CHROME, 1024000, 0, 0);
        uint32_t chrome_id = first_image_id_of(DOC_CHROME);
        first_image_geom_of(DOC_CHROME, &bw, &bh, &bsw, &bsh);
        snprintf(label, sizeof(label),
                 "op4(chrome) stamps full record (id=%u box=%.1fx%.1f, want 104296 1008.0x907.2)",
                 chrome_id, (double)bw, (double)bh);
        check(chrome_id == 104296u && near_f(bw, 1008.0f) && near_f(bh, 907.2f), label);
        check(image_items_of(DOC_PAGE) == 0 &&
              hokka_doc_state_op(DOC_STATE_SCENE_COUNT, DOC_PAGE, 0, 0, 0) == page_scenes,
              "page untouched by chrome op4 stamp");
    }

    // 3. Mirror image from CHROME selection: op 4 stamps PAGE only
    //    (id 207777, nat/dec 6000x5000 -> 1008x840, ratio 1.2),
    //    chrome pinned at its leg-2 record.
    {
        uint32_t chrome_id_before = first_image_id_of(DOC_CHROME);
        float chrome_w = 0.0f, chrome_h = 0.0f, csw = 0.0f, csh = 0.0f;
        first_image_geom_of(DOC_CHROME, &chrome_w, &chrome_h, &csw, &csh);
        (void)hokka_doc_select(DOC_CHROME);
        pack_dims(207777, 6000, 5000, 6000, 5000, &arg2, &arg_bytes);
        check(hokka_image_op(IMAGE_OP_SET_META_DECODED_DIMS, DOC_PAGE,
                             dims_arg1(0, 0), arg2, arg_bytes) == 0,
              "op4 set_meta_dims(page) from chrome selection returns 0");
        (void)hokka_doc_state_op(DOC_STATE_RECOMPUTE, DOC_PAGE, 1024000, 0, 0);
        uint32_t page_id = first_image_id_of(DOC_PAGE);
        first_image_geom_of(DOC_PAGE, &bw, &bh, &bsw, &bsh);
        snprintf(label, sizeof(label),
                 "op4(page) stamps full record (id=%u box=%.1fx%.1f, want 207777 1008.0x840.0)",
                 page_id, (double)bw, (double)bh);
        check(page_id == 207777u && near_f(bw, 1008.0f) && near_f(bh, 840.0f), label);
        float chrome_w2 = 0.0f, chrome_h2 = 0.0f, csw2 = 0.0f, csh2 = 0.0f;
        first_image_geom_of(DOC_CHROME, &chrome_w2, &chrome_h2, &csw2, &csh2);
        check(first_image_id_of(DOC_CHROME) == chrome_id_before &&
              near_f(chrome_w2, chrome_w) && near_f(chrome_h2, chrome_h),
              "chrome pinned after page op4 stamp");
        (void)hokka_doc_select(DOC_PAGE);
    }

    // 4. Dims past every narrower field stay exact in the named
    //    document: nat 10000x5000 (ratio 2.0 -> box 1008x504; any
    //    <=13-bit truncation changes the ratio) and 40000x20000
    //    (past 15 bits, inside the 16-bit fields; same ratio box).
    //    Chrome idx 0 re-stamped from page selection.
    {
        pack_dims(310001, 10000, 5000, 10000, 5000, &arg2, &arg_bytes);
        check(hokka_image_op(IMAGE_OP_SET_META_DECODED_DIMS, DOC_CHROME,
                             dims_arg1(0, 0), arg2, arg_bytes) == 0,
              "op4 set_meta_dims(chrome, 10000x5000) returns 0");
        (void)hokka_doc_state_op(DOC_STATE_RECOMPUTE, DOC_CHROME, 1024000, 0, 0);
        uint32_t id1 = first_image_id_of(DOC_CHROME);
        first_image_geom_of(DOC_CHROME, &bw, &bh, &bsw, &bsh);
        snprintf(label, sizeof(label),
                 "op4 dims 10000x5000 exact (id=%u box=%.1fx%.1f, want 310001 1008.0x504.0)",
                 id1, (double)bw, (double)bh);
        check(id1 == 310001u && near_f(bw, 1008.0f) && near_f(bh, 504.0f), label);
        pack_dims(310002, 40000, 20000, 40000, 20000, &arg2, &arg_bytes);
        check(hokka_image_op(IMAGE_OP_SET_META_DECODED_DIMS, DOC_CHROME,
                             dims_arg1(0, 0), arg2, arg_bytes) == 0,
              "op4 set_meta_dims(chrome, 40000x20000) returns 0");
        (void)hokka_doc_state_op(DOC_STATE_RECOMPUTE, DOC_CHROME, 1024000, 0, 0);
        uint32_t id2 = first_image_id_of(DOC_CHROME);
        first_image_geom_of(DOC_CHROME, &bw, &bh, &bsw, &bsh);
        snprintf(label, sizeof(label),
                 "op4 dims 40000x20000 exact (id=%u box=%.1fx%.1f, want 310002 1008.0x504.0)",
                 id2, (double)bw, (double)bh);
        check(id2 == 310002u && near_f(bw, 1008.0f) && near_f(bh, 504.0f), label);
    }

    // 5. Op 4 carries the DECODED variant: background fixture
    //    (200x100 box, nat 5000x4500, dec 1000x900) -> legacy src
    //    rect 40x20 (probe leg E) in the NAMED document only, from
    //    either selection. Page leg from chrome selection; mirror
    //    chrome leg from page selection re-pins page.
    {
        (void)hokka_doc_select(DOC_PAGE);
        load_frame(kBgHtml);
        check(hokka_image_count() == 1, "page bg image discovered (setup)");
        (void)hokka_doc_select(DOC_CHROME);
        load_frame(kBgHtml);
        check(hokka_image_count() == 1, "chrome bg image discovered (setup)");
        (void)hokka_doc_select(DOC_CHROME);
        pack_dims(777, 5000, 4500, 1000, 900, &arg2, &arg_bytes);
        check(hokka_image_op(IMAGE_OP_SET_META_DECODED_DIMS, DOC_PAGE,
                             dims_arg1(0, 0), arg2, arg_bytes) == 0,
              "op4 set_meta_dims(page bg) from chrome selection returns 0");
        (void)hokka_doc_state_op(DOC_STATE_RECOMPUTE, DOC_PAGE, 1024000, 0, 0);
        uint32_t page_id = first_image_id_of(DOC_PAGE);
        first_image_geom_of(DOC_PAGE, &bw, &bh, &bsw, &bsh);
        snprintf(label, sizeof(label),
                 "op4 page bg dec src (id=%u box=%.1fx%.1f src=%.1fx%.1f, want 777 200.0x100.0 src 40.0x20.0)",
                 page_id, (double)bw, (double)bh, (double)bsw, (double)bsh);
        check(page_id == 777u && near_f(bw, 200.0f) && near_f(bh, 100.0f) &&
              near_f(bsw, 40.0f) && near_f(bsh, 20.0f), label);
        check(image_items_of(DOC_CHROME) == 0,
              "chrome bg untouched by page op4 stamp");
        // Mirror: chrome bg from page selection, distinct id/dec.
        (void)hokka_doc_select(DOC_PAGE);
        pack_dims(778, 5000, 4500, 1000, 900, &arg2, &arg_bytes);
        check(hokka_image_op(IMAGE_OP_SET_META_DECODED_DIMS, DOC_CHROME,
                             dims_arg1(0, 0), arg2, arg_bytes) == 0,
              "op4 set_meta_dims(chrome bg) from page selection returns 0");
        (void)hokka_doc_state_op(DOC_STATE_RECOMPUTE, DOC_CHROME, 1024000, 0, 0);
        uint32_t chrome_id = first_image_id_of(DOC_CHROME);
        first_image_geom_of(DOC_CHROME, &bw, &bh, &bsw, &bsh);
        snprintf(label, sizeof(label),
                 "op4 chrome bg dec src (id=%u src=%.1fx%.1f, want 778 src 40.0x20.0)",
                 chrome_id, (double)bsw, (double)bsh);
        check(chrome_id == 778u && near_f(bsw, 40.0f) && near_f(bsh, 20.0f), label);
        check(first_image_id_of(DOC_PAGE) == 777u,
              "page bg pinned after chrome op4 stamp");
    }

    // 6. Decoder-cap + failed-bit legs: page idx 1 (big-CSS box)
    //    stamped at nat/dec 4096x4096 id 4096 carries its id and
    //    explicit CSS box; a failed=1 stamp (arg1 bit 31) at idx 0
    //    still lands, proving the flag bit does not alias idx.
    {
        (void)hokka_doc_select(DOC_PAGE);
        hokka_doc_reset();
        (void)hokka_load_html(slice_of(
            "<!doctype html><html><head><title>p</title></head><body>"
            "<p><img src=\"p.png\"></p>"
            "<p><img src=\"big.png\" style=\"width:6000px;height:5400px\"></p>"
            "</body></html>"), 1024.0f);
        check(hokka_image_count() == 2, "page carries two images (cap setup)");
        pack_dims(4096, 4096, 4096, 4096, 4096, &arg2, &arg_bytes);
        check(hokka_image_op(IMAGE_OP_SET_META_DECODED_DIMS, DOC_PAGE,
                             dims_arg1(1, 0), arg2, arg_bytes) == 0,
              "op4 set_meta_dims(page idx1, cap dims) returns 0");
        (void)hokka_doc_state_op(DOC_STATE_RECOMPUTE, DOC_PAGE, 1024000, 0, 0);
        uint32_t found_id = 0xFFFFFFFFu;
        float found_w = 0.0f, found_h = 0.0f;
        uint64_t count = hokka_doc_state_op(DOC_STATE_SCENE_COUNT, DOC_PAGE, 0, 0, 0);
        int seen = -1;
        for (uint64_t i = 0; i < count; i++) {
            SceneItem_g it = hokka_scene_item_op(DOC_PAGE, (uint32_t)i);
            if (it.kind_g == 3) {
                seen++;
                // idx 0 is unstamped in this fresh fixture, so the
                // idx-1 item is the FIRST kind-3 item (seen == 0;
                // probe-batch28b) — batch 26's walker counted a
                // stamped idx 0 beside it.
                if (seen == 0) { found_id = it.img_id_g; found_w = it.w_g; found_h = it.h_g; }
            }
        }
        snprintf(label, sizeof(label),
                 "op4 cap dims stamp page idx1 (id=%u box=%.1fx%.1f, want 4096 6000.0x5400.0)",
                 found_id, (double)found_w, (double)found_h);
        check(found_id == 4096u && near_f(found_w, 6000.0f) && near_f(found_h, 5400.0f), label);
        // Failed-bit leg on a fresh page fixture (no-attr idx 0).
        (void)hokka_doc_select(DOC_PAGE);
        load_frame(kNoAttrHtml);
        pack_dims(555001, 5000, 4500, 5000, 4500, &arg2, &arg_bytes);
        check(hokka_image_op(IMAGE_OP_SET_META_DECODED_DIMS, DOC_PAGE,
                             dims_arg1(0, 1), arg2, arg_bytes) == 0,
              "op4 set_meta_dims(page, failed=1) returns 0");
        (void)hokka_doc_state_op(DOC_STATE_RECOMPUTE, DOC_PAGE, 1024000, 0, 0);
        uint32_t failed_id = first_image_id_of(DOC_PAGE);
        snprintf(label, sizeof(label),
                 "op4 failed bit does not alias idx (id=%u, want 555001)",
                 failed_id);
        check(failed_id == 555001u, label);
    }

    // 7. Unknown op / unknown doc / out-of-range idx refuse and
    //    mutate nothing (pins across the refusals).
    {
        uint32_t page_id = first_image_id_of(DOC_PAGE);
        uint32_t chrome_id = first_image_id_of(DOC_CHROME);
        uint64_t page_n = hokka_doc_state_op(DOC_STATE_SCENE_COUNT, DOC_PAGE, 0, 0, 0);
        uint64_t chrome_n = hokka_doc_state_op(DOC_STATE_SCENE_COUNT, DOC_CHROME, 0, 0, 0);
        pack_dims(999999, 10, 10, 10, 10, &arg2, &arg_bytes);
        check(hokka_image_op(99, DOC_PAGE, dims_arg1(0, 0), arg2, arg_bytes) == 0,
              "unknown image op answers 0");
        check(hokka_image_op(IMAGE_OP_SET_META_DECODED_DIMS, DOC_UNKNOWN,
                             dims_arg1(0, 0), arg2, arg_bytes) == 0,
              "op4 with unknown doc answers 0");
        check(hokka_image_op(IMAGE_OP_SET_META_DECODED_DIMS, DOC_PAGE,
                             dims_arg1(99, 0), arg2, arg_bytes) == 0,
              "op4 with out-of-range idx answers 0");
        check(first_image_id_of(DOC_PAGE) == page_id &&
              first_image_id_of(DOC_CHROME) == chrome_id &&
              hokka_doc_state_op(DOC_STATE_SCENE_COUNT, DOC_PAGE, 0, 0, 0) == page_n &&
              hokka_doc_state_op(DOC_STATE_SCENE_COUNT, DOC_CHROME, 0, 0, 0) == chrome_n,
              "refused full-dims ops mutate neither document");
    }

    // 8. Legacy pins: batch-26 op 2 keeps its 8-bit dim clamp
    //    (255x255 intrinsic box) and batch-20 op 0 keeps its
    //    truncation (id 104 at 904x404); the legacy export stays
    //    selection-bound. Fresh fixtures so the pins read clean.
    {
        (void)hokka_doc_select(DOC_PAGE);
        load_frame(kNoAttrHtml);
        (void)hokka_doc_select(DOC_CHROME);
        load_frame(kNoAttrHtml);
        (void)hokka_image_op(IMAGE_OP_SET_META_DECODED_FULL, DOC_CHROME, 0, 0,
                             pack_meta_full(104296, 5000, 4500, 5000, 4500));
        (void)hokka_doc_state_op(DOC_STATE_RECOMPUTE, DOC_CHROME, 1024000, 0, 0);
        uint32_t op2_id = first_image_id_of(DOC_CHROME);
        first_image_geom_of(DOC_CHROME, &bw, &bh, &bsw, &bsh);
        snprintf(label, sizeof(label),
                 "op2 keeps clamped dims (id=%u box=%.1fx%.1f, want 104296 255.0x255.0)",
                 op2_id, (double)bw, (double)bh);
        check(op2_id == 104296u && near_f(bw, 255.0f) && near_f(bh, 255.0f), label);
        check(image_items_of(DOC_PAGE) == 0,
              "op2 chrome stamp did not touch page (pinned)");
        (void)hokka_image_op(IMAGE_OP_SET_META_DECODED, DOC_CHROME, 0, 0,
                             pack_meta_op0(104296, 5000, 4500, 5000, 4500));
        (void)hokka_doc_state_op(DOC_STATE_RECOMPUTE, DOC_CHROME, 1024000, 0, 0);
        uint32_t op0_id = first_image_id_of(DOC_CHROME);
        first_image_geom_of(DOC_CHROME, &bw, &bh, &bsw, &bsh);
        snprintf(label, sizeof(label),
                 "op0 keeps truncated record (id=%u box=%.1fx%.1f, want 104 904.0x404.0)",
                 op0_id, (double)bw, (double)bh);
        check(op0_id == 104u && near_f(bw, 904.0f) && near_f(bh, 404.0f), label);
        // Legacy stamp under page selection stamps page only.
        (void)hokka_doc_select(DOC_PAGE);
        hokka_image_set_meta_decoded(0, 104296, 5000, 4500, 5000, 4500, 0);
        (void)hokka_recompute_and_layout(1024.0f);
        check(first_image_id_of(DOC_PAGE) == 104296u,
              "legacy meta under page stamps page (pinned)");
        check(first_image_id_of(DOC_CHROME) == 104u,
              "legacy page meta did not stamp chrome (pinned)");
        (void)hokka_doc_select(DOC_PAGE);
    }

    if (g_fail) {
        printf("RESULT FAIL\n");
        return 1;
    }
    printf("RESULT PASS\n");
    return 0;
}
