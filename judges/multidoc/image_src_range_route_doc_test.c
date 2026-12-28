// ============================================================================
// judges/multidoc/image_src_range_route_doc_test.c — the image
//                              records' src ranges resolve in
//                              the named document (batch 64)
// ============================================================================
//
// WHY
//   #206 stage 1: every earlier batch routed a named-document READ
//   of some per-document state, but two `ImageMeta` fields still
//   have NO direct read: `src_off` / `src_len`, the `text_buf`
//   slice the record's URL lives in (core/types.goose). Batch 55
//   routed the other seven stamp fields (ops 112-118: img_id /
//   nat / dec / failed / dom_dense) and deliberately left the src
//   offset pair behind, and the batch-16 text multiplex answers
//   only the BYTES (op 6), never where they stand: batch 48 op 48
//   answers the arena's total length, so a trusted host composing
//   page+chrome under one selection can read either document's
//   image URLs yet never learn the live off/len pair layout and
//   the CSS background match adjudicate by (`css.goose` dedupes
//   background records by the pair, `layout.goose` matches a
//   style's bg_img slice against it byte for byte). The pair
//   rides the batch-16 numeric document-state multiplex as two
//   new ops (no new export, no widening of any pinned op, no
//   signature change), keyed by the record index in arg1 (the
//   batch-16 op-28 / batch-53..63 precedent; record-keyed, never
//   handle-keyed):
//       op 172 -> `images[arg1].src_off` (the `text_buf` offset
//                 the src slice starts at)
//       op 173 -> `images[arg1].src_len` (the src slice length;
//                 for a parse-time <img> record this is the src
//                 attribute's val_len truncated at the first
//                 space/comma — the URL `collect_html_resources`
//                 registers, core/html.goose)
//   Ops 172/173 are the next free slots after op 171 (batch 63);
//   ops 0-171 keep their exact semantics (pinned by the
//   batch-14/16-63 judges and re-pinned here for ops 0/5/48 and
//   batch-55 ops 112/118). Record 0 of each document is read back
//   from either selection; the pair is parse-stamped, so a
//   batch-28 decode stamp (which writes only img_id/dims/failed)
//   must leave it untouched, and a destroyed owner keeps both its
//   stamp fields and its src pair (the batch-52/55 raw-residue
//   idiom). An out-of-range index answers 0 for both fields; an
//   unknown doc_id answers 0; an unknown op answers 0; none of
//   the three mutates either engine (reading a record writes
//   nothing — in particular the reads never set `scene_dirty`).
//   The trusted host API only: no `__hk_*` prim exposes
//   `hokka_doc_state_op` (#19, grep-verified in host/js_prims.c).
//
//   Lifecycle discipline (probe-verified): `collect_html_results`
//   (`collect_html_resources`, core/html.goose) stamps one record
//   per <img> whose src attribute is non-empty, with `src_off`
//   the attribute's val_off and `src_len` truncated at the first
//   space or comma. `css_compute_styles` (core/css.goose) then
//   registers one record per distinct (src_off, src_len) pair a
//   style's bg_img_* carries: each inline-style occurrence appends
//   its own url() bytes to `text_buf`, so two elements naming the
//   same background URL register TWO records at different offsets
//   (dedupe is by pair, not by bytes), both with dom_dense =
//   NONE_U32. `dom_reset` clears `eng.images` and `eng.text_buf`,
//   so a closed document answers 0 for both fields at every index
//   and reloads re-stamp fresh ranges in that document only. The
//   exact offsets pinned below are probe-verified against these
//   fixed fixtures (title ends, attribute appends and the first
//   style recompute are deterministic).
//
// WHAT
//   Loads disjoint documents side by side (page: #pageimg1 +
//   #pageimg2 <img>s plus two inline background-image elements
//   naming the same URL; chrome: the mirror shapes under distinct
//   ids with one background element), then requires, from EITHER
//   selection:
//   - ops 172/173 name each document's src ranges: page records
//     0/1 are the <img> owners (off 26/9 and 48/9, dom_dense the
//     owner slot word via op 118), records 2/3 are the two CSS
//     background registrations (off 152/10 and 162/10 — same URL
//     bytes, distinct pair, dom_dense NONE_U32); chrome records
//     answer 30/11, 56/11 (owners) and 119/12 (background);
//   - cross-binding: src_len equals the text-op-6 slice length
//     for every record, op 172 + op 173 never exceed the named
//     document's `text_buf` length (op 48), and the slice bytes
//     still read back through op 6;
//   - selection-independent: the pairs read identically from the
//     other document's selection;
//   - a batch-28 full-dims stamp lands in the NAMED document
//     only (batch-55 fields read back) and leaves both src pairs
//     and the other document's records untouched;
//   - a destroyed owner keeps its src pair, stamp fields and raw
//     dom_dense word;
//   - pure-read control: repeated reads move no pair, count,
//     text_buf length, or accounted bytes in either engine;
//   - `dom_reset` (routed LIFE_RESET) clears the records in the
//     NAMED document only: op 5 and op 48 answer 0 there and
//     ops 172/173 answer 0 at every probed index, while the
//     other document's ranges pin exactly; reloads re-stamp the
//     fresh ranges in that document only;
//   - unknown doc_id / unknown op / out-of-range index answer 0
//     (ops 172/173 + op 999) and mutate nothing;
//   - legacy pin: ops 0/5/48 and batch-55 ops 112/118 stand
//     untouched; no `__hk_*` prim exposes `hokka_doc_state_op`
//     (#19, grep-verified in host/js_prims.c).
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

#define NONE_U32    4294967295u

// Batch-18 routed lifecycle op used here: reset (numeric).
#define LIFE_RESET 0u

// Batch-28 full-dims image stamp op on `hokka_image_op` (setup stamps).
#define IMAGE_OP_SET_META_DECODED_DIMS 4u

// Batch-16/48/55 pinned reads re-pinned here (legacy pin leg):
// 0 nodes, 5 images, 48 text_buf length, 112 img_id, 118 dom_dense.
#define DOC_NODE_COUNT    0u
#define DOC_STATE_IMAGES  5u
#define DOC_TEXT_BUF_LEN  48u
#define DOC_IMG_ID        112u
#define DOC_IMG_DOM_DENSE 118u

// Batch-64 image src range (arg1 = record index):
// 172 src_off, 173 src_len.
#define DOC_IMG_SRC_OFF 172u
#define DOC_IMG_SRC_LEN 173u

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
// its slot (alive slots dense == slot — the batch-52/55 idiom).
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

// Packs the batch-28 full-dims stamp args (the batch-55 idiom).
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

// One image record's src range read through ops 172/173.
typedef struct {
    uint64_t src_off;
    uint64_t src_len;
} SrcRange;

// Reads record `idx` of `doc_id` through ops 172/173.
static SrcRange src_range(uint32_t doc_id, uint32_t idx) {
    SrcRange range;
    range.src_off = hokka_doc_state_op(DOC_IMG_SRC_OFF, doc_id, idx, 0, 0);
    range.src_len = hokka_doc_state_op(DOC_IMG_SRC_LEN, doc_id, idx, 0, 0);
    return range;
}

// True when the src range of record `idx` in `doc_id` reads exactly
// (off, len), lies inside that document's text_buf (op 48), and its
// length matches the text-op-6 slice for `want_src`.
static int src_range_is(uint32_t doc_id, uint32_t idx, uint64_t off,
                        uint64_t len, const char *want_src) {
    SrcRange range = src_range(doc_id, idx);
    if (range.src_off != off || range.src_len != len) { return 0; }
    if (len != (uint64_t)strlen(want_src)) { return 0; }
    if (off + len >
        hokka_doc_state_op(DOC_TEXT_BUF_LEN, doc_id, 0, 0, 0)) { return 0; }
    return src_is(doc_id, idx, want_src);
}

// Probe-verified fresh-parse ranges for the fixtures below (parse
// appends title/ids/attributes deterministically; the first style
// recompute then registers the background records in order).
#define PAGE_IMG1_OFF  26u
#define PAGE_IMG1_LEN  9u
#define PAGE_IMG2_OFF  48u
#define PAGE_IMG2_LEN  9u
#define PAGE_BG1_OFF   152u
#define PAGE_BG1_LEN   10u
#define PAGE_BG2_OFF   162u
#define PAGE_BG2_LEN   10u
#define PAGE_RECORDS   4u
#define PAGE_TEXT_LEN  173u

#define CHROME_IMG1_OFF 30u
#define CHROME_IMG1_LEN 11u
#define CHROME_IMG2_OFF 56u
#define CHROME_IMG2_LEN 11u
#define CHROME_BG_OFF   119u
#define CHROME_BG_LEN   12u
#define CHROME_RECORDS  3u
#define CHROME_TEXT_LEN 131u

// Disjoint fixtures: page carries #pageimg1 + #pageimg2 <img>s and
// two elements whose inline styles name the same background URL;
// chrome the mirror shapes under distinct ids (one background).
static const char kPageHtml[] =
    "<!doctype html><html><head><title>page-img-src</title></head><body>"
    "<img id=pageimg1 src=page1.png><img id=pageimg2 src=page2.png>"
    "<div id=pagebg style=\"background-image:url(pagebg.png)\"></div>"
    "<p id=pagebg2 style=\"background-image:url(pagebg.png)\">x</p>"
    "</body></html>";
static const char kChromeHtml[] =
    "<!doctype html><html><head><title>chrome-img-src</title></head><body>"
    "<img id=chromeimg1 src=chrome1.png><img id=chromeimg2 src=chrome2.png>"
    "<div id=chromebg style=\"background-image:url(chromebg.png)\"></div>"
    "</body></html>";

int main(int argc, char **argv) {
    goose_init(argc, argv);
    const char *page_path = (argc > 1) ? argv[1] : "fixtures/welcome.html";
    (void)page_path;

    uint64_t page_img1 = 0, page_img2 = 0, chrome_img1 = 0, chrome_img2 = 0;

    // 1. Page and chrome side by side (legacy loads under each
    //    selection — fixture setup). Fresh records carry the
    //    probe-verified src ranges; the two page background
    //    occurrences register distinct pairs for one URL.
    {
        (void)hokka_doc_select(DOC_PAGE);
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
        check(hokka_doc_state_op(DOC_STATE_IMAGES, DOC_PAGE, 0, 0, 0) == PAGE_RECORDS &&
              hokka_doc_state_op(DOC_STATE_IMAGES, DOC_CHROME, 0, 0, 0) == CHROME_RECORDS &&
              hokka_doc_state_op(DOC_TEXT_BUF_LEN, DOC_PAGE, 0, 0, 0) == PAGE_TEXT_LEN &&
              hokka_doc_state_op(DOC_TEXT_BUF_LEN, DOC_CHROME, 0, 0, 0) == CHROME_TEXT_LEN,
              "record/text_buf counts per document (setup pin)");
        check(src_range_is(DOC_PAGE, 0, PAGE_IMG1_OFF, PAGE_IMG1_LEN, "page1.png") &&
              src_range_is(DOC_PAGE, 1, PAGE_IMG2_OFF, PAGE_IMG2_LEN, "page2.png") &&
              hokka_doc_state_op(DOC_IMG_DOM_DENSE, DOC_PAGE, 0, 0, 0) == handle_slot(page_img1) &&
              hokka_doc_state_op(DOC_IMG_DOM_DENSE, DOC_PAGE, 1, 0, 0) == handle_slot(page_img2),
              "page <img> records carry their src ranges and owner dense");
        check(src_range_is(DOC_PAGE, 2, PAGE_BG1_OFF, PAGE_BG1_LEN, "pagebg.png") &&
              src_range_is(DOC_PAGE, 3, PAGE_BG2_OFF, PAGE_BG2_LEN, "pagebg.png") &&
              hokka_doc_state_op(DOC_IMG_DOM_DENSE, DOC_PAGE, 2, 0, 0) == NONE_U32 &&
              hokka_doc_state_op(DOC_IMG_DOM_DENSE, DOC_PAGE, 3, 0, 0) == NONE_U32,
              "page background records: same URL bytes, distinct pairs, NONE dense");
        check(src_range_is(DOC_CHROME, 0, CHROME_IMG1_OFF, CHROME_IMG1_LEN, "chrome1.png") &&
              src_range_is(DOC_CHROME, 1, CHROME_IMG2_OFF, CHROME_IMG2_LEN, "chrome2.png") &&
              src_range_is(DOC_CHROME, 2, CHROME_BG_OFF, CHROME_BG_LEN, "chromebg.png") &&
              hokka_doc_state_op(DOC_IMG_DOM_DENSE, DOC_CHROME, 0, 0, 0) == handle_slot(chrome_img1) &&
              hokka_doc_state_op(DOC_IMG_DOM_DENSE, DOC_CHROME, 1, 0, 0) == handle_slot(chrome_img2) &&
              hokka_doc_state_op(DOC_IMG_DOM_DENSE, DOC_CHROME, 2, 0, 0) == NONE_U32,
              "chrome records carry their src ranges (owners + background)");
    }

    // 2. Selection-independent pure read: the pairs read identically
    //    from the other document's selection and move nothing.
    {
        SrcRange page0 = src_range(DOC_PAGE, 0);
        SrcRange chrome2 = src_range(DOC_CHROME, 2);
        (void)hokka_doc_select(DOC_CHROME);
        SrcRange page0_b = src_range(DOC_PAGE, 0);
        SrcRange chrome2_b = src_range(DOC_CHROME, 2);
        check(page0_b.src_off == page0.src_off &&
              page0_b.src_len == page0.src_len &&
              chrome2_b.src_off == chrome2.src_off &&
              chrome2_b.src_len == chrome2.src_len,
              "src ranges identical from either selection");
        (void)hokka_doc_select(DOC_PAGE);
    }

    // 3. A batch-28 full-dims stamp lands in the NAMED document
    //    only (batch-55 fields read back via op 112) and leaves
    //    every src pair — stamped record included — untouched.
    {
        stamp_full(DOC_PAGE, 0, 104296, 5000, 4500, 2500, 2250, 0);
        check(hokka_doc_state_op(DOC_IMG_ID, DOC_PAGE, 0, 0, 0) == 104296 &&
              src_range_is(DOC_PAGE, 0, PAGE_IMG1_OFF, PAGE_IMG1_LEN, "page1.png"),
              "page decode stamp lands (op 112) and leaves src range untouched");
        check(hokka_doc_state_op(DOC_IMG_ID, DOC_CHROME, 0, 0, 0) == 0 &&
              src_range_is(DOC_CHROME, 0, CHROME_IMG1_OFF, CHROME_IMG1_LEN, "chrome1.png") &&
              src_range_is(DOC_PAGE, 1, PAGE_IMG2_OFF, PAGE_IMG2_LEN, "page2.png"),
              "page stamp leaves chrome record 0 and page record 1 pinned");

        stamp_full(DOC_CHROME, 2, 777, 640, 480, 320, 240, 1);
        check(hokka_doc_state_op(DOC_IMG_ID, DOC_CHROME, 2, 0, 0) == 777 &&
              src_range_is(DOC_CHROME, 2, CHROME_BG_OFF, CHROME_BG_LEN, "chromebg.png") &&
              hokka_doc_state_op(DOC_IMG_DOM_DENSE, DOC_CHROME, 2, 0, 0) == NONE_U32,
              "chrome background stamp lands and leaves its src range untouched");
        check(src_range_is(DOC_PAGE, 2, PAGE_BG1_OFF, PAGE_BG1_LEN, "pagebg.png") &&
              src_range_is(DOC_PAGE, 0, PAGE_IMG1_OFF, PAGE_IMG1_LEN, "page1.png"),
              "chrome stamp leaves page ranges pinned");
    }

    // 4. A destroyed owner keeps its src pair, stamp fields and
    //    raw dom_dense word (the batch-52/55 raw-residue idiom):
    //    destroy #pageimg1 under page selection, read back from
    //    chrome selection too.
    {
        uint64_t page_img1_slot = handle_slot(page_img1);
        check(hokka_dom_destroy(page_img1) == 1,
              "trusted destroy of #pageimg1 returns 1 (setup)");
        check(hokka_doc_state_op(DOC_IMG_ID, DOC_PAGE, 0, 0, 0) == 104296 &&
              hokka_doc_state_op(DOC_IMG_DOM_DENSE, DOC_PAGE, 0, 0, 0) == page_img1_slot &&
              src_range_is(DOC_PAGE, 0, PAGE_IMG1_OFF, PAGE_IMG1_LEN, "page1.png"),
              "destroyed owner: page record 0 keeps stamp, raw dom_dense and src range");
        (void)hokka_doc_select(DOC_CHROME);
        check(src_range_is(DOC_PAGE, 0, PAGE_IMG1_OFF, PAGE_IMG1_LEN, "page1.png") &&
              src_range_is(DOC_CHROME, 0, CHROME_IMG1_OFF, CHROME_IMG1_LEN, "chrome1.png"),
              "destroyed-owner range reads identically from chrome selection");
        (void)hokka_doc_select(DOC_PAGE);
    }

    // 5. Pure-read control: repeated reads move no range, node
    //    count, image count, text_buf length or accounted bytes.
    {
        uint64_t page_nodes0 = hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0);
        uint64_t chrome_nodes0 = hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0);
        uint64_t page_bytes0 = hokka_ledger_doc_bytes(DOC_PAGE);
        uint64_t chrome_bytes0 = hokka_ledger_doc_bytes(DOC_CHROME);
        (void)src_range(DOC_PAGE, 0);
        (void)src_range(DOC_PAGE, 3);
        (void)src_range(DOC_CHROME, 2);
        check(src_range_is(DOC_PAGE, 0, PAGE_IMG1_OFF, PAGE_IMG1_LEN, "page1.png") &&
              src_range_is(DOC_PAGE, 3, PAGE_BG2_OFF, PAGE_BG2_LEN, "pagebg.png") &&
              src_range_is(DOC_CHROME, 2, CHROME_BG_OFF, CHROME_BG_LEN, "chromebg.png") &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) == page_nodes0 &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) == chrome_nodes0 &&
              hokka_doc_state_op(DOC_STATE_IMAGES, DOC_PAGE, 0, 0, 0) == PAGE_RECORDS &&
              hokka_doc_state_op(DOC_STATE_IMAGES, DOC_CHROME, 0, 0, 0) == CHROME_RECORDS &&
              hokka_doc_state_op(DOC_TEXT_BUF_LEN, DOC_PAGE, 0, 0, 0) == PAGE_TEXT_LEN &&
              hokka_doc_state_op(DOC_TEXT_BUF_LEN, DOC_CHROME, 0, 0, 0) == CHROME_TEXT_LEN &&
              hokka_ledger_doc_bytes(DOC_PAGE) == page_bytes0 &&
              hokka_ledger_doc_bytes(DOC_CHROME) == chrome_bytes0,
              "repeated range reads never mutate ranges, counts or bytes");
    }

    // 6. `dom_reset` (routed LIFE_RESET) clears the records in
    //    the NAMED document only: op 5/op 48 answer 0 there and
    //    ops 172/173 answer 0 at every probed index, while the
    //    other document's ranges pin exactly; reloads re-stamp
    //    the fresh ranges in that document only.
    {
        (void)hokka_doc_select(DOC_PAGE);
        uint64_t w = hokka_doc_lifecycle_op(LIFE_RESET, DOC_PAGE, 0, 0, 0);
        check(w == 1, "routed page RESET return stays 1 (pinned)");
        check(hokka_doc_state_op(DOC_STATE_IMAGES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_TEXT_BUF_LEN, DOC_PAGE, 0, 0, 0) == 0 &&
              src_range(DOC_PAGE, 0).src_off == 0 && src_range(DOC_PAGE, 0).src_len == 0 &&
              src_range(DOC_PAGE, 3).src_off == 0 && src_range(DOC_PAGE, 3).src_len == 0,
              "page reset: no records (ops 172/173 answer 0)");
        check(src_range_is(DOC_CHROME, 0, CHROME_IMG1_OFF, CHROME_IMG1_LEN, "chrome1.png") &&
              src_range_is(DOC_CHROME, 2, CHROME_BG_OFF, CHROME_BG_LEN, "chromebg.png") &&
              hokka_doc_state_op(DOC_TEXT_BUF_LEN, DOC_CHROME, 0, 0, 0) == CHROME_TEXT_LEN,
              "page reset leaves chrome ranges and arena pinned");
        (void)legacy_load(kPageHtml);
        page_img1 = hokka_dom_doc_query(1, DOC_PAGE, slice_of("#pageimg1"), 0);
        page_img2 = hokka_dom_doc_query(1, DOC_PAGE, slice_of("#pageimg2"), 0);
        check(page_img1 != 0 && page_img2 != 0 &&
              src_range_is(DOC_PAGE, 0, PAGE_IMG1_OFF, PAGE_IMG1_LEN, "page1.png") &&
              src_range_is(DOC_PAGE, 1, PAGE_IMG2_OFF, PAGE_IMG2_LEN, "page2.png") &&
              src_range_is(DOC_PAGE, 2, PAGE_BG1_OFF, PAGE_BG1_LEN, "pagebg.png") &&
              src_range_is(DOC_PAGE, 3, PAGE_BG2_OFF, PAGE_BG2_LEN, "pagebg.png") &&
              hokka_doc_state_op(DOC_IMG_DOM_DENSE, DOC_PAGE, 0, 0, 0) == handle_slot(page_img1),
              "reloaded page re-stamps fresh src ranges with owner dense");
        check(hokka_doc_state_op(DOC_IMG_ID, DOC_PAGE, 0, 0, 0) == 0 &&
              src_range_is(DOC_CHROME, 0, CHROME_IMG1_OFF, CHROME_IMG1_LEN, "chrome1.png"),
              "page reload leaves chrome record 0 range pinned, page stamps fresh");

        (void)hokka_doc_select(DOC_CHROME);
        w = hokka_doc_lifecycle_op(LIFE_RESET, DOC_CHROME, 0, 0, 0);
        check(w == 1, "routed chrome RESET return stays 1 (pinned)");
        check(hokka_doc_state_op(DOC_STATE_IMAGES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_TEXT_BUF_LEN, DOC_CHROME, 0, 0, 0) == 0 &&
              src_range(DOC_CHROME, 0).src_off == 0 && src_range(DOC_CHROME, 0).src_len == 0 &&
              src_range(DOC_CHROME, 2).src_off == 0 && src_range(DOC_CHROME, 2).src_len == 0,
              "chrome reset: no records (ops 172/173 answer 0)");
        check(src_range_is(DOC_PAGE, 0, PAGE_IMG1_OFF, PAGE_IMG1_LEN, "page1.png") &&
              src_range_is(DOC_PAGE, 3, PAGE_BG2_OFF, PAGE_BG2_LEN, "pagebg.png") &&
              hokka_doc_state_op(DOC_TEXT_BUF_LEN, DOC_PAGE, 0, 0, 0) == PAGE_TEXT_LEN,
              "chrome reset leaves page ranges and arena pinned");
        (void)legacy_load(kChromeHtml);
        chrome_img1 = hokka_dom_doc_query(1, DOC_CHROME, slice_of("#chromeimg1"), 0);
        chrome_img2 = hokka_dom_doc_query(1, DOC_CHROME, slice_of("#chromeimg2"), 0);
        check(chrome_img1 != 0 && chrome_img2 != 0 &&
              src_range_is(DOC_CHROME, 0, CHROME_IMG1_OFF, CHROME_IMG1_LEN, "chrome1.png") &&
              src_range_is(DOC_CHROME, 1, CHROME_IMG2_OFF, CHROME_IMG2_LEN, "chrome2.png") &&
              src_range_is(DOC_CHROME, 2, CHROME_BG_OFF, CHROME_BG_LEN, "chromebg.png") &&
              hokka_doc_state_op(DOC_IMG_DOM_DENSE, DOC_CHROME, 0, 0, 0) == handle_slot(chrome_img1),
              "reloaded chrome re-stamps fresh src ranges with owner dense");
        check(src_range_is(DOC_PAGE, 1, PAGE_IMG2_OFF, PAGE_IMG2_LEN, "page2.png"),
              "chrome reload leaves page ranges pinned");
        (void)hokka_doc_select(DOC_PAGE);
    }

    // 7. Legacy pin: ops 0/5/48 and batch-55 ops 112/118 stand
    //    untouched. Unknown doc_id answers 0 for both fields, an
    //    unknown op answers 0 from either document, and an
    //    out-of-range record index (at-length included) answers
    //    0 for both fields; none of the three mutates anything.
    {
        check(hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) > 0 &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) > 0 &&
              hokka_doc_state_op(DOC_STATE_IMAGES, DOC_PAGE, 0, 0, 0) == PAGE_RECORDS &&
              hokka_doc_state_op(DOC_STATE_IMAGES, DOC_CHROME, 0, 0, 0) == CHROME_RECORDS &&
              hokka_doc_state_op(DOC_TEXT_BUF_LEN, DOC_PAGE, 0, 0, 0) == PAGE_TEXT_LEN &&
              hokka_doc_state_op(DOC_TEXT_BUF_LEN, DOC_CHROME, 0, 0, 0) == CHROME_TEXT_LEN,
              "batch-16/48 pinned reads stand (node/image/text_buf counts)");

        uint64_t page_bytes = hokka_ledger_doc_bytes(DOC_PAGE);
        uint64_t chrome_bytes = hokka_ledger_doc_bytes(DOC_CHROME);
        check(hokka_doc_state_op(DOC_IMG_SRC_OFF, DOC_UNKNOWN, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMG_SRC_LEN, DOC_UNKNOWN, 0, 0, 0) == 0,
              "ops 172/173 with unknown doc_id answer 0");
        check(hokka_doc_state_op(999, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(999, DOC_CHROME, 0, 0, 0) == 0,
              "doc_state_op with unknown op answers 0");
        check(src_range(DOC_PAGE, 999).src_off == 0 &&
              src_range(DOC_PAGE, 999).src_len == 0 &&
              src_range(DOC_CHROME, 999).src_off == 0 &&
              src_range(DOC_CHROME, 999).src_len == 0 &&
              src_range(DOC_PAGE, PAGE_RECORDS).src_off == 0 &&
              src_range(DOC_PAGE, PAGE_RECORDS).src_len == 0 &&
              src_range(DOC_CHROME, CHROME_RECORDS).src_off == 0 &&
              src_range(DOC_CHROME, CHROME_RECORDS).src_len == 0,
              "out-of-range indices (at-length included) answer 0 for ops 172/173");
        check(src_range_is(DOC_PAGE, 0, PAGE_IMG1_OFF, PAGE_IMG1_LEN, "page1.png") &&
              src_range_is(DOC_CHROME, 2, CHROME_BG_OFF, CHROME_BG_LEN, "chromebg.png") &&
              hokka_doc_state_op(DOC_STATE_IMAGES, DOC_PAGE, 0, 0, 0) == PAGE_RECORDS &&
              hokka_doc_state_op(DOC_STATE_IMAGES, DOC_CHROME, 0, 0, 0) == CHROME_RECORDS &&
              hokka_ledger_doc_bytes(DOC_PAGE) == page_bytes &&
              hokka_ledger_doc_bytes(DOC_CHROME) == chrome_bytes,
              "unknown-doc/op/index reads mutate no ranges, counts or bytes");
    }

    (void)chrome_img1;
    (void)chrome_img2;
    (void)page_img2;
    if (g_fail) {
        printf("RESULT FAIL\n");
        return 1;
    }
    printf("RESULT PASS\n");
    return 0;
}
