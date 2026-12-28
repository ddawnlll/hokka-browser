// ============================================================================
// judges/multidoc/image_record_route_doc_test.c — the decoded-image
//                              records resolve in the named
//                              document (batch 55)
// ============================================================================
//
// WHY
//   #206 stage 1: every earlier batch routed a named-document READ
//   of some per-document state, but the `ImageMeta` records
//   themselves (core/types.goose: dom_dense, src_off/src_len, img_id,
//   nat_w, nat_h, dec_w, dec_h, failed) still have NO direct read.
//   The `src` slice rides the batch-16 text multiplex (op 6) and
//   batch 48 routed the image COUNT (op 5), but the decode stamp a
//   host writes through the batch-26/28 lossless routes
//   (`hokka_image_op` ops 2/4) or the legacy
//   `hokka_image_set_meta_decoded` is observable only AFTER a
//   mutating `recompute_and_layout`: the emitted kind-3 SceneItem
//   carries `img_id` but at most the laid-out box of the natural /
//   decoded dimensions (clamped to the element's CSS box and the
//   viewport), and `failed` / `dom_dense` surface nowhere at all.
//   A trusted host composing page+chrome under one selection
//   therefore cannot audit either document's decode state — which
//   host image id a record points at, whether the decode failed,
//   or which DOM node owns the record — without switching
//   selection and forcing a relayout that itself restamps scene
//   state. The seven stamp fields ride the batch-16 numeric
//   document-state multiplex as seven new ops (no new export, no
//   widening of any pinned op, no signature change), keyed by the
//   record index in arg1 (the batch-16 op-28 / batch-53 precedent):
//       op 112 -> `images[arg1].img_id` (the host decoder id a
//                 stamp recorded; the full u32 the batch-28 route
//                 carries losslessly)
//       op 113 -> `images[arg1].nat_w` (natural width)
//       op 114 -> `images[arg1].nat_h` (natural height)
//       op 115 -> `images[arg1].dec_w` (decoded width)
//       op 116 -> `images[arg1].dec_h` (decoded height)
//       op 117 -> `images[arg1].failed` (0/1 decode-failure stamp)
//       op 118 -> `images[arg1].dom_dense` (the RAW dense index of
//                 the owning <img> node, stamped at parse; the
//                 batch-52 raw-residue idiom — a CSS
//                 background-image record reads NONE_U32 here, and
//                 a destroyed owner's record keeps its word)
//   Ops 112-118 are the next free slots after op 111 CANCELED
//   (batch 54); ops 0-111 keep their exact semantics (pinned by
//   the batch-14/16-54 judges and re-pinned here for ops 0/5).
//   Record 0 of each document is stamped and read back through the
//   batch-28 full-dims route from the opposite selection. An
//   out-of-range index answers 0 for every field op — including
//   op 118, so a closed document answers 0 seven times over rather
//   than NONE_U32 seven times over; an unknown doc_id answers 0;
//   an unknown op answers 0; none of the three mutates either
//   engine (reading a record writes nothing — in particular the
//   reads never set `scene_dirty`). The trusted host API only: no
//   `__hk_*` prim exposes `hokka_doc_state_op` (#19, grep-verified
//   in host/js_prims.c).
//
// WHAT
//   Loads disjoint documents side by side (page: #pageimg1 +
//   #pageimg2; chrome: the mirror shapes under distinct ids), then
//   requires, from EITHER selection:
//   - ops 112-118 name each document's records with indices bound
//     to the src slice (text op 6) and the owner handle: a fresh
//     record reads img_id/nat/dec/failed 0 with dom_dense the
//     owner's dense index (== its slot word below the first
//     destroy, the batch-52 idiom);
//   - a batch-28 full-dims stamp (op 4) lands losslessly in the
//     NAMED document only, read back from either selection: an
//     img_id and dimensions past every narrower field width
//     (104296; 5000x4500) survive intact, and the other document
//     record field-pins;
//   - the failed stamp reads back (a failed chrome record answers
//     op 117 = 1 while its dimensions stand);
//   - the legacy back-compat wrapper (`hokka_image_set_meta`,
//     decoded := natural) restamps the named document from its own
//     selection only, and the new reads track it exactly;
//   - a destroyed owner keeps its raw dom_dense word and stamp
//     fields (the batch-53/52 raw-residue idiom);
//   - selection-independent: the seven fields read identically
//     from the other document's selection;
//   - `dom_reset` (routed LIFE_RESET) clears the records in the
//     NAMED document only: op 5 answers 0 there and every field
//     op answers 0 (no record 0 — op 118 answers 0, not NONE_U32),
//     while the other document's records pin exactly; reloads
//     re-register fresh zero-stamp records in that document only;
//   - pure-read control: repeated reads move no field, node
//     count, image count, or accounted bytes in either engine;
//   - unknown doc_id / unknown op / out-of-range index answer 0
//     (ops 112-118 + op 999) and mutate nothing;
//   - legacy pin: ops 0/5 stand untouched; no `__hk_*` prim
//     exposes `hokka_doc_state_op` (#19, grep-verified in
//     host/js_prims.c).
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

#define CHROME_TAG  2147483648u
#define NONE_U32    4294967295u

// Batch-18 routed lifecycle op used here: reset (numeric).
#define LIFE_RESET 0u

// Batch-28 full-dims image stamp op on `hokka_image_op` (setup stamps).
#define IMAGE_OP_SET_META_DECODED_DIMS 4u

// Batch-16/48 pinned reads re-pinned here (legacy pin leg).
#define DOC_NODE_COUNT  0u
#define DOC_STATE_IMAGES 5u

// Batch-55 image record fields: 112 img_id, 113 nat_w, 114 nat_h,
// 115 dec_w, 116 dec_h, 117 failed, 118 dom_dense (arg1 = index).
#define DOC_IMG_ID       112u
#define DOC_IMG_NAT_W    113u
#define DOC_IMG_NAT_H    114u
#define DOC_IMG_DEC_W    115u
#define DOC_IMG_DEC_H    116u
#define DOC_IMG_FAILED   117u
#define DOC_IMG_DOM_DENSE 118u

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

// Legacy load of `html` into the selected document (fixture setup only).
static uint32_t legacy_load(const char *html) {
    hokka_doc_reset();
    return hokka_load_html(slice_of(html), 800.0f);
}

// The slot id (low word) of a generational handle. Below the first
// destroy the dense index behind a node-info-confirmed handle equals
// its slot (alive slots dense == slot — the batch-52 idiom).
static uint32_t handle_slot(uint64_t handle) {
    return (uint32_t)(handle & 4294967295ull);
}

// True when the src slice (text op 6) of record `idx` in `doc_id`
// byte-equals `want`.
static int src_is(uint32_t doc_id, uint32_t idx, const char *want) {
    int64_t len = -1;
    const uint8_t *src =
        hokka_doc_state_op_text(6, doc_id, idx, slice_of(""), &len);
    size_t want_len = strlen(want);
    if (len < 0 || (size_t)len != want_len) { return 0; }
    return src && memcmp(src, want, want_len) == 0;
}

// arg1 for image op 4: image index in bits 0..30, failed flag in
// bit 31 (the batch-28 packing).
static uint32_t dims_arg1(uint32_t idx, uint32_t failed) {
    return (failed ? 0x80000000u : 0u) | (idx & 0x7FFFFFFFu);
}

// Packs the batch-28 full-dims stamp args: arg2 = nat_w << 16 |
// nat_h (16-bit fields); arg_bytes = img_id << 32 | dec_w << 16 |
// dec_h. Fields mask to their widths, as the batch-28 judge does.
static void pack_dims(uint32_t img_id, uint32_t nat_w, uint32_t nat_h,
                      uint32_t dec_w, uint32_t dec_h,
                      uint32_t *arg2_out, uint64_t *arg_bytes_out) {
    *arg2_out = ((nat_w & 65535u) << 16) | (nat_h & 65535u);
    *arg_bytes_out = ((uint64_t)img_id << 32) |
                     ((uint64_t)(dec_w & 65535u) << 16) |
                     (uint64_t)(dec_h & 65535u);
}

// Stamps record `idx` of `doc_id` through the batch-28 route.
static void stamp_full(uint32_t doc_id, uint32_t idx, uint32_t img_id,
                       uint32_t nat_w, uint32_t nat_h, uint32_t dec_w,
                       uint32_t dec_h, uint32_t failed) {
    uint32_t arg2 = 0;
    uint64_t arg_bytes = 0;
    pack_dims(img_id, nat_w, nat_h, dec_w, dec_h, &arg2, &arg_bytes);
    (void)hokka_image_op(IMAGE_OP_SET_META_DECODED_DIMS, doc_id,
                         dims_arg1(idx, failed), arg2, arg_bytes);
}

// One decoded-image record read through ops 112-118.
typedef struct {
    uint64_t img_id;
    uint64_t nat_w;
    uint64_t nat_h;
    uint64_t dec_w;
    uint64_t dec_h;
    uint64_t failed;
    uint64_t dom_dense;
} ImageRecord;

// Reads record `idx` of `doc_id` through ops 112-118.
static ImageRecord img_record(uint32_t doc_id, uint32_t idx) {
    ImageRecord record;
    record.img_id = hokka_doc_state_op(DOC_IMG_ID, doc_id, idx, 0, 0);
    record.nat_w = hokka_doc_state_op(DOC_IMG_NAT_W, doc_id, idx, 0, 0);
    record.nat_h = hokka_doc_state_op(DOC_IMG_NAT_H, doc_id, idx, 0, 0);
    record.dec_w = hokka_doc_state_op(DOC_IMG_DEC_W, doc_id, idx, 0, 0);
    record.dec_h = hokka_doc_state_op(DOC_IMG_DEC_H, doc_id, idx, 0, 0);
    record.failed = hokka_doc_state_op(DOC_IMG_FAILED, doc_id, idx, 0, 0);
    record.dom_dense = hokka_doc_state_op(DOC_IMG_DOM_DENSE, doc_id, idx, 0, 0);
    return record;
}

// True when two image records are field-equal.
static int img_eq(ImageRecord a, ImageRecord b) {
    return a.img_id == b.img_id && a.nat_w == b.nat_w && a.nat_h == b.nat_h &&
           a.dec_w == b.dec_w && a.dec_h == b.dec_h && a.failed == b.failed &&
           a.dom_dense == b.dom_dense;
}

// True when record `idx` of `doc_id` equals the seven expected fields.
static int img_is(uint32_t doc_id, uint32_t idx, uint64_t img_id,
                  uint64_t nat_w, uint64_t nat_h, uint64_t dec_w,
                  uint64_t dec_h, uint64_t failed, uint64_t dom_dense) {
    ImageRecord record = img_record(doc_id, idx);
    return record.img_id == img_id && record.nat_w == nat_w &&
           record.nat_h == nat_h && record.dec_w == dec_w &&
           record.dec_h == dec_h && record.failed == failed &&
           record.dom_dense == dom_dense;
}

// Disjoint fixtures: page carries #pageimg1 + #pageimg2; chrome the
// mirror shapes under distinct ids (the batch-54 idiom).
static const char kPageHtml[] =
    "<!doctype html><html><head><title>page-img</title></head><body>"
    "<img id=pageimg1 src=page1.png><img id=pageimg2 src=page2.png>"
    "</body></html>";
static const char kChromeHtml[] =
    "<!doctype html><html><head><title>chrome-img</title></head><body>"
    "<img id=chromeimg1 src=chrome1.png><img id=chromeimg2 src=chrome2.png>"
    "</body></html>";

int main(int argc, char **argv) {
    goose_init(argc, argv);
    const char *page_path = (argc > 1) ? argv[1] : "fixtures/welcome.html";
    (void)page_path;

    uint64_t page_img1 = 0, page_img2 = 0, chrome_img1 = 0, chrome_img2 = 0;

    // 1. Page and chrome side by side (legacy loads under each
    //    selection — fixture setup). Fresh records read zero stamp
    //    fields with dom_dense the owner's dense slot word; the
    //    src slice (text op 6) binds index <-> owner per record.
    {
        (void)hokka_doc_select(DOC_PAGE);
        // Image-only fixtures emit zero scene items (undecoded <img>,
        // no text runs), so the load return is not a liveness signal
        // here; the target-resolve and count checks below are.
        (void)legacy_load(kPageHtml);
        page_img1 = hokka_dom_doc_query(1, DOC_PAGE, slice_of("#pageimg1"), 0);
        page_img2 = hokka_dom_doc_query(1, DOC_PAGE, slice_of("#pageimg2"), 0);
        check(page_img1 != 0 && page_img2 != 0, "page targets resolve (setup)");

        (void)hokka_doc_select(DOC_CHROME);
        (void)legacy_load(kChromeHtml);
        chrome_img1 = hokka_dom_doc_query(1, DOC_CHROME, slice_of("#chromeimg1"), 0);
        chrome_img2 = hokka_dom_doc_query(1, DOC_CHROME, slice_of("#chromeimg2"), 0);
        check(chrome_img1 != 0 && chrome_img2 != 0, "chrome targets resolve (setup)");

        (void)hokka_doc_select(DOC_PAGE);
        check(hokka_doc_state_op(DOC_STATE_IMAGES, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_STATE_IMAGES, DOC_CHROME, 0, 0, 0) == 2,
              "op 5 counts two image records in each document (setup pin)");
        check(img_is(DOC_PAGE, 0, 0, 0, 0, 0, 0, 0, handle_slot(page_img1)) &&
              img_is(DOC_PAGE, 1, 0, 0, 0, 0, 0, 0, handle_slot(page_img2)) &&
              src_is(DOC_PAGE, 0, "page1.png") && src_is(DOC_PAGE, 1, "page2.png"),
              "page records fresh: zero stamp, dom_dense = owner slot, src binds index");
        check(img_is(DOC_CHROME, 0, 0, 0, 0, 0, 0, 0, handle_slot(chrome_img1)) &&
              img_is(DOC_CHROME, 1, 0, 0, 0, 0, 0, 0, handle_slot(chrome_img2)) &&
              src_is(DOC_CHROME, 0, "chrome1.png") && src_is(DOC_CHROME, 1, "chrome2.png"),
              "chrome records fresh: zero stamp, dom_dense = owner slot, src binds index");
    }

    // 2. A batch-28 full-dims stamp reads back losslessly in the
    //    NAMED document only: page record 0 (img_id 104296 and
    //    5000x4500 — past the 8-bit op-2 and 12-bit op-0 fields)
    //    and chrome record 0 (777; 640x480), each stamped by
    //    doc_id from page selection; the other records pin.
    {
        stamp_full(DOC_PAGE, 0, 104296, 5000, 4500, 2500, 2250, 0);
        check(img_is(DOC_PAGE, 0, 104296, 5000, 4500, 2500, 2250, 0,
                     handle_slot(page_img1)),
              "page record 0 reads the full-dims stamp losslessly (ops 112-118)");
        check(img_is(DOC_CHROME, 0, 0, 0, 0, 0, 0, 0, handle_slot(chrome_img1)) &&
              img_is(DOC_PAGE, 1, 0, 0, 0, 0, 0, 0, handle_slot(page_img2)),
              "page stamp leaves chrome record 0 and page record 1 pinned");

        stamp_full(DOC_CHROME, 0, 777, 640, 480, 320, 240, 0);
        check(img_is(DOC_CHROME, 0, 777, 640, 480, 320, 240, 0,
                     handle_slot(chrome_img1)),
              "chrome record 0 reads its stamp from page selection");
        check(img_is(DOC_PAGE, 0, 104296, 5000, 4500, 2500, 2250, 0,
                     handle_slot(page_img1)) &&
              img_is(DOC_CHROME, 1, 0, 0, 0, 0, 0, 0, handle_slot(chrome_img2)),
              "chrome stamp leaves page record 0 and chrome record 1 pinned");
    }

    // 3. Selection-independent: the same records read identically
    //    from either selection.
    {
        ImageRecord page0 = img_record(DOC_PAGE, 0);
        ImageRecord chrome0 = img_record(DOC_CHROME, 0);
        (void)hokka_doc_select(DOC_CHROME);
        check(img_eq(img_record(DOC_PAGE, 0), page0) &&
              img_eq(img_record(DOC_CHROME, 0), chrome0),
              "records identical from chrome selection (selection-independent)");
        (void)hokka_doc_select(DOC_PAGE);
        check(img_eq(img_record(DOC_PAGE, 0), page0) &&
              img_eq(img_record(DOC_CHROME, 0), chrome0),
              "records identical from page selection (selection-independent)");
    }

    // 4. The failed stamp and the legacy back-compat wrapper:
    //    chrome record 1 stamps failed=1 through the batch-28
    //    route; page record 1 stamps (111; 800x600; 400x300) then
    //    restamps through `hokka_image_set_meta` under page
    //    selection (222; 801x601; decoded := natural; failed=1) —
    //    the new reads track both exactly, cross-document pinned.
    {
        stamp_full(DOC_CHROME, 1, 888, 1024, 768, 512, 384, 1);
        check(img_is(DOC_CHROME, 1, 888, 1024, 768, 512, 384, 1,
                     handle_slot(chrome_img2)),
              "chrome record 1 reads the failed stamp (op 117 = 1)");
        check(img_is(DOC_PAGE, 1, 0, 0, 0, 0, 0, 0, handle_slot(page_img2)),
              "chrome failed stamp leaves page record 1 pinned");

        stamp_full(DOC_PAGE, 1, 111, 800, 600, 400, 300, 0);
        check(img_is(DOC_PAGE, 1, 111, 800, 600, 400, 300, 0,
                     handle_slot(page_img2)),
              "page record 1 reads its stamp before the legacy restamp");
        hokka_image_set_meta(1, 222, 801, 601, 1);
        check(img_is(DOC_PAGE, 1, 222, 801, 601, 801, 601, 1,
                     handle_slot(page_img2)),
              "legacy set_meta restamps page record 1 (decoded := natural, failed)");
        check(img_is(DOC_CHROME, 1, 888, 1024, 768, 512, 384, 1,
                     handle_slot(chrome_img2)) &&
              img_is(DOC_CHROME, 0, 777, 640, 480, 320, 240, 0,
                     handle_slot(chrome_img1)),
              "legacy restamp leaves both chrome records pinned");
    }

    // 5. A destroyed owner keeps its raw stamp fields and its
    //    dom_dense word (the batch-53/52 raw-residue idiom):
    //    destroy #pageimg1 under page selection, then read from
    //    chrome selection too.
    {
        uint64_t page_img1_slot = handle_slot(page_img1);
        check(hokka_dom_destroy(page_img1) == 1,
              "trusted destroy of #pageimg1 returns 1 (setup)");
        check(img_is(DOC_PAGE, 0, 104296, 5000, 4500, 2500, 2250, 0, page_img1_slot),
              "destroyed owner: page record 0 keeps stamp fields and raw dom_dense");
        (void)hokka_doc_select(DOC_CHROME);
        check(img_is(DOC_PAGE, 0, 104296, 5000, 4500, 2500, 2250, 0, page_img1_slot) &&
              img_is(DOC_CHROME, 0, 777, 640, 480, 320, 240, 0,
                     handle_slot(chrome_img1)),
              "destroyed-owner record reads identically from chrome selection");
        (void)hokka_doc_select(DOC_PAGE);
    }

    // 6. Pure-read control: repeated reads move no field, node
    //    count, image count, or accounted bytes in either engine.
    {
        ImageRecord page0 = img_record(DOC_PAGE, 0);
        ImageRecord page1 = img_record(DOC_PAGE, 1);
        ImageRecord chrome0 = img_record(DOC_CHROME, 0);
        ImageRecord chrome1 = img_record(DOC_CHROME, 1);
        uint64_t page_nodes0 = hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0);
        uint64_t chrome_nodes0 = hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0);
        uint64_t page_bytes0 = hokka_ledger_doc_bytes(DOC_PAGE);
        uint64_t chrome_bytes0 = hokka_ledger_doc_bytes(DOC_CHROME);
        (void)img_record(DOC_PAGE, 0);
        (void)img_record(DOC_CHROME, 1);
        (void)img_record(DOC_PAGE, 1);
        check(img_eq(img_record(DOC_PAGE, 0), page0) &&
              img_eq(img_record(DOC_PAGE, 1), page1) &&
              img_eq(img_record(DOC_CHROME, 0), chrome0) &&
              img_eq(img_record(DOC_CHROME, 1), chrome1) &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) == page_nodes0 &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) == chrome_nodes0 &&
              hokka_ledger_doc_bytes(DOC_PAGE) == page_bytes0 &&
              hokka_ledger_doc_bytes(DOC_CHROME) == chrome_bytes0 &&
              hokka_doc_state_op(DOC_STATE_IMAGES, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_STATE_IMAGES, DOC_CHROME, 0, 0, 0) == 2,
              "repeated record reads never mutate fields, nodes, counts or bytes");
    }

    // 7. `dom_reset` (routed LIFE_RESET) clears the records in
    //    the NAMED document only: op 5 answers 0 there and every
    //    field op answers 0 (no record 0 — op 118 answers 0, not
    //    NONE_U32), while the other document's records pin
    //    exactly; a reload re-registers fresh zero-stamp records
    //    in that document only.
    {
        (void)hokka_doc_select(DOC_PAGE);
        ImageRecord chrome0 = img_record(DOC_CHROME, 0);
        ImageRecord chrome1 = img_record(DOC_CHROME, 1);
        uint64_t w = hokka_doc_lifecycle_op(LIFE_RESET, DOC_PAGE, 0, 0, 0);
        check(w == 1, "routed page RESET return stays 1 (pinned)");
        check(hokka_doc_state_op(DOC_STATE_IMAGES, DOC_PAGE, 0, 0, 0) == 0 &&
              img_is(DOC_PAGE, 0, 0, 0, 0, 0, 0, 0, 0) &&
              img_is(DOC_PAGE, 1, 0, 0, 0, 0, 0, 0, 0),
              "page reset: no records (all field ops 0, dom_dense 0 not NONE_U32)");
        check(img_eq(img_record(DOC_CHROME, 0), chrome0) &&
              img_eq(img_record(DOC_CHROME, 1), chrome1) &&
              hokka_doc_state_op(DOC_STATE_IMAGES, DOC_CHROME, 0, 0, 0) == 2,
              "page reset leaves chrome records fully pinned");
        (void)legacy_load(kPageHtml);
        page_img1 = hokka_dom_doc_query(1, DOC_PAGE, slice_of("#pageimg1"), 0);
        page_img2 = hokka_dom_doc_query(1, DOC_PAGE, slice_of("#pageimg2"), 0);
        check(page_img1 != 0 && page_img2 != 0 &&
              img_is(DOC_PAGE, 0, 0, 0, 0, 0, 0, 0, handle_slot(page_img1)) &&
              img_is(DOC_PAGE, 1, 0, 0, 0, 0, 0, 0, handle_slot(page_img2)) &&
              src_is(DOC_PAGE, 0, "page1.png") && src_is(DOC_PAGE, 1, "page2.png"),
              "reloaded page re-registers fresh zero-stamp records with owner dense");
        stamp_full(DOC_PAGE, 0, 104296, 5000, 4500, 2500, 2250, 0);
        check(img_is(DOC_PAGE, 0, 104296, 5000, 4500, 2500, 2250, 0,
                     handle_slot(page_img1)),
              "reloaded page record 0 accepts a fresh stamp and reads it back");
        check(img_eq(img_record(DOC_CHROME, 0), chrome0) &&
              img_eq(img_record(DOC_CHROME, 1), chrome1),
              "page reload leaves chrome records pinned");

        (void)hokka_doc_select(DOC_CHROME);
        ImageRecord page0 = img_record(DOC_PAGE, 0);
        ImageRecord page1 = img_record(DOC_PAGE, 1);
        w = hokka_doc_lifecycle_op(LIFE_RESET, DOC_CHROME, 0, 0, 0);
        check(w == 1, "routed chrome RESET return stays 1 (pinned)");
        check(hokka_doc_state_op(DOC_STATE_IMAGES, DOC_CHROME, 0, 0, 0) == 0 &&
              img_is(DOC_CHROME, 0, 0, 0, 0, 0, 0, 0, 0) &&
              img_is(DOC_CHROME, 1, 0, 0, 0, 0, 0, 0, 0),
              "chrome reset: no records (all field ops 0, dom_dense 0 not NONE_U32)");
        check(img_eq(img_record(DOC_PAGE, 0), page0) &&
              img_eq(img_record(DOC_PAGE, 1), page1) &&
              hokka_doc_state_op(DOC_STATE_IMAGES, DOC_PAGE, 0, 0, 0) == 2,
              "chrome reset leaves page records fully pinned");
        (void)legacy_load(kChromeHtml);
        chrome_img1 = hokka_dom_doc_query(1, DOC_CHROME, slice_of("#chromeimg1"), 0);
        chrome_img2 = hokka_dom_doc_query(1, DOC_CHROME, slice_of("#chromeimg2"), 0);
        check(chrome_img1 != 0 && chrome_img2 != 0 &&
              img_is(DOC_CHROME, 0, 0, 0, 0, 0, 0, 0, handle_slot(chrome_img1)) &&
              img_is(DOC_CHROME, 1, 0, 0, 0, 0, 0, 0, handle_slot(chrome_img2)) &&
              src_is(DOC_CHROME, 0, "chrome1.png") && src_is(DOC_CHROME, 1, "chrome2.png"),
              "reloaded chrome re-registers fresh zero-stamp records with owner dense");
        check(img_eq(img_record(DOC_PAGE, 0), page0) &&
              img_eq(img_record(DOC_PAGE, 1), page1),
              "chrome reload leaves page records pinned");
        (void)hokka_doc_select(DOC_PAGE);
    }

    // 8. Legacy pin: ops 0/5 stand untouched. Unknown doc_id
    //    answers 0 for all seven field ops, an unknown op answers
    //    0 from either document, and an out-of-range record index
    //    answers 0 for every field; none of the three mutates
    //    anything (all records, both counts and both accounted
    //    bytes pinned).
    {
        check(hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) > 0 &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) > 0 &&
              hokka_doc_state_op(DOC_STATE_IMAGES, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_STATE_IMAGES, DOC_CHROME, 0, 0, 0) == 2,
              "batch-16/48 pinned reads stand (node counts, image counts)");

        ImageRecord page0 = img_record(DOC_PAGE, 0);
        ImageRecord chrome0 = img_record(DOC_CHROME, 0);
        uint64_t page_count = hokka_doc_state_op(DOC_STATE_IMAGES, DOC_PAGE, 0, 0, 0);
        uint64_t chrome_count = hokka_doc_state_op(DOC_STATE_IMAGES, DOC_CHROME, 0, 0, 0);
        uint64_t page_bytes = hokka_ledger_doc_bytes(DOC_PAGE);
        uint64_t chrome_bytes = hokka_ledger_doc_bytes(DOC_CHROME);
        check(hokka_doc_state_op(DOC_IMG_ID, DOC_UNKNOWN, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMG_NAT_W, DOC_UNKNOWN, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMG_NAT_H, DOC_UNKNOWN, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMG_DEC_W, DOC_UNKNOWN, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMG_DEC_H, DOC_UNKNOWN, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMG_FAILED, DOC_UNKNOWN, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMG_DOM_DENSE, DOC_UNKNOWN, 0, 0, 0) == 0,
              "ops 112-118 with unknown doc_id answer 0");
        check(hokka_doc_state_op(999, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(999, DOC_CHROME, 0, 0, 0) == 0,
              "doc_state_op with unknown op answers 0");
        check(img_is(DOC_PAGE, 999, 0, 0, 0, 0, 0, 0, 0) &&
              img_is(DOC_CHROME, 999, 0, 0, 0, 0, 0, 0, 0) &&
              img_is(DOC_PAGE, (uint32_t)page_count, 0, 0, 0, 0, 0, 0, 0),
              "out-of-range record indices answer 0 for every field op");
        check(img_eq(img_record(DOC_PAGE, 0), page0) &&
              img_eq(img_record(DOC_CHROME, 0), chrome0) &&
              hokka_doc_state_op(DOC_STATE_IMAGES, DOC_PAGE, 0, 0, 0) == page_count &&
              hokka_doc_state_op(DOC_STATE_IMAGES, DOC_CHROME, 0, 0, 0) == chrome_count &&
              hokka_ledger_doc_bytes(DOC_PAGE) == page_bytes &&
              hokka_ledger_doc_bytes(DOC_CHROME) == chrome_bytes,
              "unknown-doc/op/index reads mutate no records, counts or bytes");
    }

    (void)chrome_img1;
    (void)chrome_img2;
    (void)CHROME_TAG;
    (void)NONE_U32;
    if (g_fail) {
        printf("RESULT FAIL\n");
        return 1;
    }
    printf("RESULT PASS\n");
    return 0;
}
