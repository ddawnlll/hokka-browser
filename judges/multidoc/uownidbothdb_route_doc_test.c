// ============================================================================
// uownidbothdb_route_doc_test.c - the per-document UNFAILED
//            owned image IMG_ID+BOTH-GATED DECODED BYTES
//            resolves in the named document (batch 207)
// ============================================================================
//
// WHY
//   Op 328 (batch 206) weighs the unfailed owned records at
//   BOTH dims that ALSO carry a nonzero img_id by natural
//   bytes, op 320 weighs the unfailed owned records at BOTH
//   dims by decoded bytes without the img_id split, op 276
//   weighs the unfailed adopted records at BOTH dims by
//   decoded bytes without the owner split, op 326 weighs the
//   unfailed background records at BOTH dims that ALSO carry
//   a nonzero img_id by decoded bytes, op 255 weighs every
//   record at BOTH dims by decoded bytes, and op 253 counts
//   every record at BOTH dims, but no aggregate weighs the
//   UNFAILED owned records at BOTH dims that ALSO carry a
//   nonzero img_id by decoded bytes - the decoded-bytes twin
//   of `unfailed_owned_id_both_natural_image_bytes`
//   op 328 on the charge, exactly as
//   `unfailed_background_id_both_decoded_image_bytes`
//   op 326 (batch 204) twins
//   `unfailed_background_id_both_natural_image_bytes`
//   op 325 (batch 203) on the charge and this sum twins
//   op 328 on the charge, completing the unfailed owned
//   img_id+both family on the both gate (count op 327 /
//   natural op 328 / decoded op 329, the owned mirror of the
//   unfailed background family 324/325/326). A host auditing
//   live owned resources could not weigh how many decoded
//   bytes such records stand at without per-record
//   op-112/113/114/115/116/117/118 scans. This sum resolves
//   op 329 + (unfailed background img_id+both-gated decoded
//   scan == op 326) == op 276 on EVERY stamp (pinned 0+0==0
//   fresh, 160+0==160 at the owned stamps, 160+24==184 with
//   the background record adopted at img_id 77, 160+0==160
//   with the background record adopted at img_id 0 - the
//   img_id gate drops the background record from op 326
//   while op 323 still weighs it at 24 and op 329 holds at
//   160 - 0+8==8 in chrome with the background record adopted
//   at img_id 5 and no owned record at both dims). Op 329
//   also sits inside op 320 (every weighed record is an
//   unfailed owned both-gated record): pinned 160<=160 at the
//   owned stamps, 0<=0 in chrome. Pure, keyed by nothing.
//
// WHAT
//   The figure rides the batch-16 numeric document-state
//   multiplex as one new op (no new export, no widening of any
//   pinned op, no signature change), keyed by nothing
//   (arg1/arg2/arg_bytes unused - the op-92/op-190 precedent):
//       numeric op 329 -> the UNFAILED owned img_id+both-gated
//                         DECODED BYTES of the document `doc_id`
//                         names (dec_w*dec_h*4 over records with
//                         failed == 0 AND dom_dense != NONE_U32
//                         AND img_id != 0 AND nat_w/nat_h AND
//                         dec_w/dec_h all nonzero - the
//                         decoded-bytes twin of
//                         `unfailed_owned_id_both_natural_
//                         image_bytes`
//                         op 328 (batch 206) on the charge,
//                         exactly as
//                         `unfailed_background_id_both_decoded_
//                         image_bytes` op 326 (batch 204) twins
//                         `unfailed_background_id_both_natural_
//                         image_bytes` op 325 (batch 203) on the
//                         charge and this sum twins op 328 on
//                         the charge; this sum twins
//                         `unfailed_owned_both_decoded_image_
//                         bytes` op 320 (batch 198) on the
//                         img_id term and
//                         `unfailed_id_nat_dec_decoded_image_
//                         bytes` op 276 (batch 154) on the owner
//                         gate; this sum twins op 326 on the
//                         owner gate; this sum partitions
//                         op 276 with the unfailed background
//                         img_id+both-gated decoded scan (op 326))
//   Numeric op 329 is the next free slot after numeric op 328
//   (unfailed owned img_id+both-gated natural bytes, batch 206);
//   numeric ops 0-328 keep their exact semantics.
//   Loads disjoint fixtures side by side (page: <style> bg +
//   two <img> - three records, the last ownerless; chrome:
//   <style> bg + one <img> - two records, the last ownerless),
//   then requires, from EITHER selection, on every stamp:
//   op 309/op 315/op 320 read as the owned both-gated
//   parents, op 276 read as the partition parent, per-record
//   op 112 pinning the img_id word on the owned record,
//   per-record op 118 pinning the ownerless word on the
//   background record only, companion aggregates pinned (op 253
//   total both-gated count, op 254/op 255 total both-gated
//   charge twins, op 261 unfailed both-gated count, op 275/op 276
//   unfailed img_id+both-gated charge twins, op 263 unfailed
//   both-gated decoded bytes, op 319/320 unfailed owned
//   both-gated charge twins, op 327 unfailed owned
//   img_id+both-gated count, op 328 unfailed owned
//   img_id+both-gated natural bytes, op 321/322/323 unfailed
//   background both-gated trio, op 324/325/326 unfailed
//   background img_id+both-gated trio, op 227 failed
//   img_id+both-gated count, op 229 failed img_id+both-gated
//   decoded bytes, op 231 adopted both-gated decoded bytes,
//   op 288 ownerless count, op 289 ownerless natural bytes,
//   op 290 ownerless decoded bytes, op 291 owned count,
//   op 232/233/234 failed both-gated trio, op 211 failed
//   count), far-args identity, unknown-doc 0, reset/reload
//   lifecycle.
//
// WHERE
//   `make multidoc-test` --builds/runs--> this test --> core exports
//
// INVARIANTS
//   - Judge and implementation change in separate commits [M:I10].
//   - Exit 0 = PASS; every failed check prints one line and exits 1.
//
// MONOGRAPH   [M:I10] [M:I9] [M:I1] [M:Y8] [M:HOKKA_LEDGER] [M:M1c]
// ============================================================================
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "hokka_core.h"

#define DOC_PAGE    0u
#define DOC_CHROME  1u
#define DOC_UNKNOWN 9u

#define LIFE_RESET 0u

#define DOC_NODE_COUNT     0u
#define DOC_IMAGE_COUNT    5u
#define DOC_LEDGER_TOTAL   19u
#define DOC_LEDGER_CORE    208u
#define DOC_IMAGE_FAILED_N 211u
#define DOC_IMAGE_FAILED_BOTH_COUNT 232u
#define DOC_IMAGE_FAILED_BOTH_NAT_BYTES 233u
#define DOC_IMAGE_FAILED_BOTH_DEC_BYTES 234u
#define DOC_IMAGE_TOTAL_BOTH_COUNT 253u
#define DOC_IMAGE_TOTAL_BOTH_NAT_BYTES 254u
#define DOC_IMAGE_TOTAL_BOTH_DEC_BYTES 255u
#define DOC_IMAGE_UNFAILED_BOTH_COUNT 261u
#define DOC_IMAGE_UNFAILED_BOTH_DEC_BYTES 263u
#define DOC_IMAGE_BG_COUNT 288u
#define DOC_IMAGE_BG_NAT_BYTES 289u
#define DOC_IMAGE_BG_DEC_BYTES 290u
#define DOC_IMAGE_OWNED_COUNT 291u

// Batch-185 background both-gated count (op 306, parent).
#define DOC_IMAGE_BG_BOTH_COUNT 306u
// Batch-190 failed background both-gated count (op 312, owner twin).
#define DOC_IMAGE_FAILED_BG_BOTH_COUNT 312u
// Batch-191 failed background both-gated natural bytes (op 313).
#define DOC_IMAGE_FAILED_BG_BOTH_NAT_BYTES 313u
// Batch-192 failed background both-gated decoded bytes (op 314).
#define DOC_IMAGE_FAILED_BG_BOTH_DEC_BYTES 314u
// Batch-199 unfailed background both-gated count (op 321, parent).
#define DOC_IMAGE_UNFAILED_BG_BOTH_COUNT 321u
// Batch-198 unfailed owned both-gated decoded bytes (op 320, inside parent).
#define DOC_IMAGE_UNFAILED_OWNED_BOTH_DEC_BYTES 320u
// Batch-200 unfailed background both-gated natural bytes (op 322, partition twin).
#define DOC_IMAGE_UNFAILED_BG_BOTH_NAT_BYTES 322u
// Batch-202 unfailed background img_id+both-gated count (op 324, count twin).
#define DOC_IMAGE_UNFAILED_BG_ID_BOTH_COUNT 324u

// Batch-106 failed img_id+both-dims count (op 227).
#define DOC_IMAGE_FAILED_ID_BOTH_COUNT 227u
// Batch-107 failed img_id+both-dims decoded bytes (op 229).
#define DOC_IMAGE_FAILED_ID_BOTH_DEC_BYTES 229u
// Batch-109 adopted both-gated decoded bytes (op 231).
#define DOC_IMAGE_ADOPTED_BOTH_DEC_BYTES 231u
// Batch-153 unfailed img_id+both-dims natural bytes (op 275).
#define DOC_IMAGE_UNFAILED_ID_BOTH_NAT_BYTES 275u
// Batch-155 unfailed img_id+both-dims count (op 277, partition parent's count twin).
#define DOC_IMAGE_UNFAILED_ID_BOTH_COUNT 277u
// Batch-154 unfailed img_id+both-dims decoded bytes (op 276).
#define DOC_IMAGE_UNFAILED_ID_BOTH_DEC_BYTES 276u

// Batch-201 unfailed background both-gated decoded bytes (op 323, partition twin).
#define DOC_IMAGE_UNFAILED_BG_BOTH_DEC_BYTES 323u
// Batch-203 unfailed background img_id+both-gated natural bytes (op 325, partition twin).
#define DOC_IMAGE_UNFAILED_BG_ID_BOTH_NAT_BYTES 325u
// Batch-204 unfailed background img_id+both-gated decoded bytes (op 326, partition twin).
#define DOC_IMAGE_UNFAILED_BG_ID_BOTH_DEC_BYTES 326u
// Batch-205 unfailed owned img_id+both-gated count (op 327, charge twin).
#define DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_COUNT 327u
// Batch-206 unfailed owned img_id+both-gated natural bytes (op 328, charge twin).
#define DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_NAT_BYTES 328u

// Batch-207 unfailed owned img_id+both-gated decoded bytes.
#define DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_DEC_BYTES 329u

#define DOC_IMAGE_IMG_ID   112u
#define DOC_IMAGE_NAT_W 113u
#define DOC_IMAGE_NAT_H 114u
#define DOC_IMAGE_DEC_W 115u
#define DOC_IMAGE_DEC_H 116u
#define DOC_IMAGE_FAILED 117u
#define DOC_IMAGE_DOM_DENSE 118u

#define IMAGE_OP_SET_META_DECODED_DIMS 4u

#define DOC_TEXT_TITLE   0u

static int g_fail = 0;

static void check(int ok, const char *what) {
    if (!ok) { printf("FAIL %s\n", what); g_fail = 1; }
}

static sl_u8 slice_of(const char *text) {
    sl_u8 slice = {(uint8_t *)text, (int64_t)strlen(text)};
    return slice;
}

static uint32_t legacy_load(const char *html, float width) {
    hokka_doc_reset();
    return hokka_load_html(slice_of(html), width);
}

static int slice_equals_str(uint32_t op, uint32_t doc_id, const char *want) {
    int64_t len = -1;
    const uint8_t *slice =
        hokka_doc_state_op_text(op, doc_id, 0, slice_of(""), &len);
    size_t want_len = strlen(want);
    if (len < 0 || (size_t)len != want_len) { return 0; }
    if (want_len == 0) { return 1; }
    return slice && memcmp(slice, want, want_len) == 0;
}

// Probe-verified fixtures (raw/probe-batch207.c): page bg idx2,
// chrome bg idx1; fresh cores page 1589 / chrome 1494.
static const char kPageHtml[] =
    "<!doctype html><html><head><title>page-bg329</title>"
    "<style>body{background-image:url(bg329.png)}</style></head><body>"
    "<p id=pageone>hi</p><img src=page329.png><img src=page2-329.png>"
    "</body></html>";
static const char kChromeHtml[] =
    "<!doctype html><html><head><title>chrome-bg329</title>"
    "<style>body{background-image:url(cbg329.png)}</style></head><body>"
    "<p id=chromex>z</p><img src=chrome329.png>"
    "</body></html>";

static const char kPageTitle[] = "page-bg329";
static const char kChromeTitle[] = "chrome-bg329";

#define PAGE_CORE_FRESH    1589ULL
#define CHROME_CORE_FRESH  1494ULL

#define NONE_U32_WORD 4294967295ULL

static uint32_t dims_arg1(uint32_t idx, uint32_t failed) {
    return (failed ? 0x80000000u : 0u) | (idx & 0x7FFFFFFFu);
}

static void stamp_image(uint32_t doc_id, uint32_t idx, uint32_t failed,
                        uint32_t img_id, uint32_t nat_w, uint32_t nat_h,
                        uint32_t dec_w, uint32_t dec_h) {
    uint32_t arg2 = (nat_w << 16) | nat_h;
    uint64_t arg_bytes = ((uint64_t)img_id << 32) |
                         ((uint64_t)dec_w << 16) | dec_h;
    (void)hokka_image_op(IMAGE_OP_SET_META_DECODED_DIMS, doc_id,
                         dims_arg1(idx, failed), arg2, arg_bytes);
}

// Unfailed owned img_id+both-gated decoded bytes by per-record
// scan - cross-check of op 329. (partition twin vs op 276:
// op 329 + unfailed_bg_id_both_dec_scan == op 276).
static uint64_t unfailed_owned_id_both_dec_scan(uint32_t doc_id) {
    uint64_t n = hokka_doc_state_op(DOC_IMAGE_COUNT, doc_id, 0, 0, 0);
    uint64_t sum = 0;
    for (uint64_t i = 0; i < n; i++) {
        if (hokka_doc_state_op(DOC_IMAGE_FAILED, doc_id, (uint32_t)i, 0, 0) == 0 &&
            hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, doc_id, (uint32_t)i, 0, 0)
                != NONE_U32_WORD &&
            hokka_doc_state_op(DOC_IMAGE_IMG_ID, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_NAT_W, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_NAT_H, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_DEC_W, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_DEC_H, doc_id, (uint32_t)i, 0, 0) != 0) {
            sum += hokka_doc_state_op(DOC_IMAGE_DEC_W, doc_id, (uint32_t)i, 0, 0) *
                     hokka_doc_state_op(DOC_IMAGE_DEC_H, doc_id, (uint32_t)i, 0, 0) * 4ULL;
        }
    }
    return sum;
}

// Unfailed background img_id+both-gated decoded bytes by
// per-record scan - partition twin vs op 276
// (op 329 + this scan == op 276; == op 326).
static uint64_t unfailed_bg_id_both_dec_scan(uint32_t doc_id) {
    uint64_t n = hokka_doc_state_op(DOC_IMAGE_COUNT, doc_id, 0, 0, 0);
    uint64_t sum = 0;
    for (uint64_t i = 0; i < n; i++) {
        if (hokka_doc_state_op(DOC_IMAGE_FAILED, doc_id, (uint32_t)i, 0, 0) == 0 &&
            hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, doc_id, (uint32_t)i, 0, 0)
                == NONE_U32_WORD &&
            hokka_doc_state_op(DOC_IMAGE_IMG_ID, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_NAT_W, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_NAT_H, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_DEC_W, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_DEC_H, doc_id, (uint32_t)i, 0, 0) != 0) {
            sum += hokka_doc_state_op(DOC_IMAGE_DEC_W, doc_id, (uint32_t)i, 0, 0) *
                     hokka_doc_state_op(DOC_IMAGE_DEC_H, doc_id, (uint32_t)i, 0, 0) * 4ULL;
        }
    }
    return sum;
}

int main(int argc, char **argv) {
    goose_init(argc, argv);

    (void)hokka_doc_select(DOC_PAGE);
    (void)legacy_load(kPageHtml, 800.0f);
    (void)hokka_doc_select(DOC_CHROME);
    (void)legacy_load(kChromeHtml, 1024.0f);
    (void)hokka_doc_select(DOC_PAGE);

    const uint64_t page_nodes0 = hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0);
    const uint64_t chrome_nodes0 = hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0);

    // 1. Fresh loads: op 329 0/0 (no record at both dims), op 276 0/0,
    //    op 321 0/0, op 253 0/0, op 288 1/1, op 291 2/1, op 118 NONE on
    //    bg only, fused cores 3083/1494.
    {
        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_ID_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_BG_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) +
                  unfailed_bg_id_both_dec_scan(DOC_PAGE) ==
                  hokka_doc_state_op(DOC_IMAGE_UNFAILED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  unfailed_owned_id_both_dec_scan(DOC_PAGE),
              "fresh loads: op 329 page 0 / chrome 0 (no both dims yet), op 276 pinned 0/0, op 321 pinned 0/0, partition 0+0==0");
        check(hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, DOC_PAGE, 2, 0, 0) == NONE_U32_WORD &&
              hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, DOC_CHROME, 1, 0, 0) == NONE_U32_WORD &&
              hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, DOC_PAGE, 0, 0, 0) != NONE_U32_WORD &&
              hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, DOC_PAGE, 1, 0, 0) != NONE_U32_WORD &&
              hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, DOC_CHROME, 0, 0, 0) != NONE_U32_WORD &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 0,
              "fresh loads: op 118 NONE_U32 on background records only (page idx2, chrome idx1); op 211 0");
        check(hokka_doc_state_op(DOC_LEDGER_CORE, DOC_PAGE, 0, 0, 0) == PAGE_CORE_FRESH &&
              hokka_doc_state_op(DOC_LEDGER_CORE, DOC_CHROME, 0, 0, 0) == CHROME_CORE_FRESH &&
              hokka_doc_state_op(DOC_LEDGER_TOTAL, DOC_PAGE, 0, 0, 0) ==
                  PAGE_CORE_FRESH + CHROME_CORE_FRESH &&
              hokka_doc_state_op(DOC_LEDGER_TOTAL, DOC_CHROME, 0, 0, 0) == CHROME_CORE_FRESH,
              "fresh loads: op 19 fuses the probe cores exactly (3083/1494)");
    }

    // 2. Selection independence.
    {
        (void)hokka_doc_select(DOC_CHROME);
        check(slice_equals_str(DOC_TEXT_TITLE, DOC_CHROME, kChromeTitle) &&
              slice_equals_str(DOC_TEXT_TITLE, DOC_PAGE, kPageTitle) &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "op 329 identical from chrome selection (fresh figures)");
        (void)hokka_doc_select(DOC_PAGE);
        check(slice_equals_str(DOC_TEXT_TITLE, DOC_PAGE, kPageTitle) &&
              slice_equals_str(DOC_TEXT_TITLE, DOC_CHROME, kChromeTitle) &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "op 329 identical from page selection (selection-independent)");
    }

    // 3. Owned adopted stamp: op 329 climbs to 160 (owned idx0
    //    weighs here by decoded bytes), op 253 to 1, op 276 to
    //    160 (owned idx0 carries the img_id+both decoded bytes).
    {
        stamp_image(DOC_PAGE, 0, 0, 7, 20, 10, 5, 8);
        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_BG_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) +
                  unfailed_bg_id_both_dec_scan(DOC_PAGE) ==
                  hokka_doc_state_op(DOC_IMAGE_UNFAILED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  unfailed_owned_id_both_dec_scan(DOC_PAGE),
              "page idx0 owned adopted img7 nat20x10 dec5x8: op 329 page 160 (owned record with img_id weighs here by decoded bytes; op 326 holds at 0), op 253 pinned 1, partition 160+0==160");
    }

    // 4. Owned failed stamp: op 329 holds at 160, op 253 climbs to 2,
    //    op 227 counts the failed twin at 1.
    {
        stamp_image(DOC_PAGE, 1, 1, 9, 5, 5, 3, 7);
        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84 &&
              hokka_doc_state_op(DOC_IMAGE_ADOPTED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 244 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  unfailed_owned_id_both_dec_scan(DOC_PAGE),
              "page idx1 owned failed img9 nat5x5 dec3x7: op 329 page 160 still (failed owned record never weighs here; op 276 holds at 160, op 275 holds at 800, op 227 counts 1), op 253 pinned 2, op 211 pinned 1, partition 160+0==160");
    }

    // 5. Background stamp (failed, img 0): op 329 holds at 160 (failed
    //    word AND img_id word both drop it here), op 253 to 3,
    //    op 312 counts the failed background twin at 1.
    {
        stamp_image(DOC_PAGE, 2, 1, 0, 9, 1, 2, 3);
        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BG_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_BG_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 3 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 936 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 268 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 136 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 108 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BG_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 24 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BG_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) +
                  unfailed_bg_id_both_dec_scan(DOC_PAGE) ==
                  hokka_doc_state_op(DOC_IMAGE_UNFAILED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) &&
              hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, DOC_PAGE, 2, 0, 0) == NONE_U32_WORD &&
              hokka_doc_state_op(DOC_IMAGE_IMG_ID, DOC_PAGE, 2, 0, 0) == 0,
              "page idx2 bg failed img0 nat9x1 dec2x3: op 329 page 160 still (owner gate drops the bg record here; op 312 counts 1), op 253 pinned 3, partition 160+0==160");
    }

    // 6. Pinning restamps: bg adopted img77 (op 329 holds at 160 —
    //    the owner gate holds the bg record out here; op 312 falls
    //    to 0, op 326 climbs to 24), bg adopted img0 (op 329 holds
    //    at 160 while op 326 falls to 0 and op 323 still weighs the
    //    bg record at 24), bg adopted img77 again (holds at 160),
    //    bg failed img77 (holds at 160 — the failed gate drops the
    //    bg record from op 326), bg dec_w 0 / dec_h 0 / nat_w 0 /
    //    nat_h 0 failed restamps (hold at 160), bg restored-failed
    //    (holds at 160), owned idx0 dec/nat zero restamps (fall to
    //    0) + restores (back to 160), owned idx1 dec/nat zero
    //    restamps (hold at 160 — idx0 holds).
    {
        stamp_image(DOC_PAGE, 2, 0, 77, 9, 1, 2, 3);
        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_IMG_ID, DOC_PAGE, 2, 0, 0) == 77 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_BG_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BG_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 184 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 836 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 184 &&
              hokka_doc_state_op(DOC_IMAGE_ADOPTED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 268 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 3 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) +
                  unfailed_bg_id_both_dec_scan(DOC_PAGE) ==
                  hokka_doc_state_op(DOC_IMAGE_UNFAILED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  unfailed_owned_id_both_dec_scan(DOC_PAGE),
              "page idx2 bg adopted img77 not-failed: op 329 page 160 still (owner gate holds the bg record out here; op 312 falls to 0, op 326 weighs 24), partition 160+24==184");
        stamp_image(DOC_PAGE, 2, 0, 0, 9, 1, 2, 3);
        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_IMG_ID, DOC_PAGE, 2, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_BG_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 184 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 3 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) +
                  unfailed_bg_id_both_dec_scan(DOC_PAGE) ==
                  hokka_doc_state_op(DOC_IMAGE_UNFAILED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  unfailed_owned_id_both_dec_scan(DOC_PAGE),
              "page idx2 bg adopted img0 not-failed: op 329 page 160 still (owner gate holds the bg record out here while op 321 still counts 1 and op 326 falls to 0 at the img_id gate; op 276 falls to 160), partition 160+0==160");
        stamp_image(DOC_PAGE, 2, 0, 77, 9, 1, 2, 3);
        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) <=
                  hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_BG_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&
                  hokka_doc_state_op(DOC_IMAGE_UNFAILED_BG_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_BG_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_BG_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_BG_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 3 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  unfailed_owned_id_both_dec_scan(DOC_PAGE),
              "page idx2 bg adopted img77 again: op 329 page 160 still (bg img_id restored weighs in op 326, not here; op 323 24, op 325 36, op 324 1), partition 160+24==184");
        stamp_image(DOC_PAGE, 2, 1, 77, 9, 1, 2, 3);
        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 108 &&
              hokka_doc_state_op(DOC_IMAGE_ADOPTED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 268 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BG_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_BG_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 3 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) +
                  unfailed_bg_id_both_dec_scan(DOC_PAGE) ==
                  hokka_doc_state_op(DOC_IMAGE_UNFAILED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0),
              "page idx2 bg failed img77: op 329 page 160 still (owner gate holds the bg record out here; op 312 counts 1, op 227 counts 2), partition 160+0==160");
        stamp_image(DOC_PAGE, 2, 1, 0, 9, 1, 0, 3);
        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BG_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  unfailed_owned_id_both_dec_scan(DOC_PAGE),
              "page idx2 bg failed img0 nat9x1 dec0x3: op 329 page 160 still (bg zero-dec stamp moves nothing here; op 306 falls to 0)");
        stamp_image(DOC_PAGE, 2, 1, 0, 9, 1, 2, 0);
        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  unfailed_owned_id_both_dec_scan(DOC_PAGE),
              "page idx2 bg failed img0 nat9x1 dec2x0: op 329 page 160 still (bg dec_h zero stamp moves nothing here)");
        stamp_image(DOC_PAGE, 2, 1, 0, 0, 1, 2, 3);
        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  unfailed_owned_id_both_dec_scan(DOC_PAGE),
              "page idx2 bg failed img0 nat0x1 dec2x3: op 329 page 160 still (bg nat zero stamp moves nothing here)");
        stamp_image(DOC_PAGE, 2, 1, 0, 9, 0, 2, 3);
        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  unfailed_owned_id_both_dec_scan(DOC_PAGE),
              "page idx2 bg failed img0 nat9x0 dec2x3: op 329 page 160 still (bg nat_h zero stamp moves nothing here)");
        stamp_image(DOC_PAGE, 2, 1, 0, 9, 1, 2, 3);
        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 3 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BG_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 936 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) +
                  unfailed_bg_id_both_dec_scan(DOC_PAGE) ==
                  hokka_doc_state_op(DOC_IMAGE_UNFAILED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0),
              "page idx2 bg restored-failed nat9x1 dec2x3: op 329 page 160 still (bg restored-failed moves nothing here; op 312 back to 1, op 289 pinned 36), partition 160+0==160");
        stamp_image(DOC_PAGE, 0, 1, 7, 20, 10, 0, 8);
        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  unfailed_owned_id_both_dec_scan(DOC_PAGE),
              "page idx0 owned img7 nat20x10 dec0x8: op 329 page 0 (owned record at dec_w 0 drops here; op 276 falls to 0 beside it)");
        stamp_image(DOC_PAGE, 0, 0, 7, 20, 10, 5, 0);
        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  unfailed_owned_id_both_dec_scan(DOC_PAGE),
              "page idx0 owned img7 nat20x10 dec5x0: op 329 page 0 still (owned record at dec_h 0 drops here)");
        stamp_image(DOC_PAGE, 0, 0, 7, 20, 10, 5, 8);
        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 3 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_COUNT, DOC_PAGE, 0, 0, 0) == 2,
              "page idx0 owned restored nat20x10 dec5x8: op 329 page 160 (owned restored weighs here again), op 253 pinned 3");
        stamp_image(DOC_PAGE, 0, 1, 7, 0, 10, 5, 8);
        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  unfailed_owned_id_both_dec_scan(DOC_PAGE),
              "page idx0 owned img7 nat0x10 dec5x8: op 329 page 0 (owned record at nat_w 0 drops here)");
        stamp_image(DOC_PAGE, 0, 0, 7, 20, 0, 5, 8);
        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  unfailed_owned_id_both_dec_scan(DOC_PAGE),
              "page idx0 owned img7 nat20x0 dec5x8: op 329 page 0 still (owned record at nat_h 0 drops here)");
        stamp_image(DOC_PAGE, 0, 0, 7, 20, 10, 5, 8);
        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 3 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800,
              "page idx0 owned restored2 nat20x10 dec5x8: op 329 page 160 (owned restored weighs here again), op 253 pinned 3");
        stamp_image(DOC_PAGE, 1, 1, 9, 5, 5, 0, 7);
        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  unfailed_owned_id_both_dec_scan(DOC_PAGE),
              "page idx1 owned failed img9 nat5x5 dec0x7: op 329 page 160 still (owned idx0 holds; op 227 falls to 0 beside it)");
        stamp_image(DOC_PAGE, 1, 1, 9, 5, 5, 3, 7);
        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 3 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) +
                  unfailed_bg_id_both_dec_scan(DOC_PAGE) ==
                  hokka_doc_state_op(DOC_IMAGE_UNFAILED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0),
              "page idx1 owned failed restored nat5x5 dec3x7: op 329 page 160 still, partition 160+0==160");
        stamp_image(DOC_PAGE, 1, 1, 9, 0, 5, 3, 7);
        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  unfailed_owned_id_both_dec_scan(DOC_PAGE),
              "page idx1 owned failed img9 nat0x5 dec3x7: op 329 page 160 still (owned idx0 holds; op 227 falls to 0 beside it)");
        stamp_image(DOC_PAGE, 1, 1, 9, 5, 5, 3, 7);
        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 3 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) +
                  unfailed_bg_id_both_dec_scan(DOC_PAGE) ==
                  hokka_doc_state_op(DOC_IMAGE_UNFAILED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0),
              "page idx1 owned failed restored2 nat5x5 dec3x7: op 329 page 160 still, partition 160+0==160");
    }

    // 7. Chrome stamps: owned failed + bg adopted with img_id
    //    (op 329 chrome 0 — the owner gate; op 326 chrome 8).
    {
        stamp_image(DOC_CHROME, 0, 1, 11, 4, 4, 2, 6);
        stamp_image(DOC_CHROME, 1, 0, 5, 6, 3, 2, 1);
        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_IMG_ID, DOC_CHROME, 1, 0, 0) == 5 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_BG_ID_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 72 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_BG_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 8 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BG_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BG_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BG_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_ID_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 72 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_BG_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_ID_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 8 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_ID_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 72 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 136 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 56 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 72 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 8 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) +
                  unfailed_bg_id_both_dec_scan(DOC_CHROME) ==
                  hokka_doc_state_op(DOC_IMAGE_UNFAILED_ID_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) +
                  unfailed_bg_id_both_dec_scan(DOC_PAGE) ==
                  hokka_doc_state_op(DOC_IMAGE_UNFAILED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0),
              "chrome idx0 failed img11 nat4x4 dec2x6 + idx1 bg not-failed img5 nat6x3 dec2x1: op 329 chrome 0 (owner gate holds the bg record out here; op 276 chrome 8 owned-side 0, op 326 chrome 8), op 329 page 160 still, partition 0+8==8 chrome");
        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, DOC_CHROME, 1, 0, 0) == NONE_U32_WORD &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) ==
                  unfailed_owned_id_both_dec_scan(DOC_CHROME),
              "chrome stamps: op 253 pinned 2, op 118 NONE_U32 on chrome idx1 still");
    }

    // 8. Out-of-range stamp moves nothing; far args ignored
    //    (op 329 page 160 / chrome 0).
    {
        stamp_image(DOC_PAGE, 99, 1, 3, 8, 8, 8, 8);
        const uint64_t page_own_id_both = hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0);
        const uint64_t chrome_own_id_both = hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0);
        check(page_own_id_both == 160 && chrome_own_id_both == 0 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_PAGE, 4242u, 7u, 99ULL) == page_own_id_both &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_CHROME, 4242u, 7u, 99ULL) == chrome_own_id_both &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_UNKNOWN, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 4242u, 7u, 99ULL) == 3,
              "out-of-range stamp moves nothing; op 329 ignores arg1/arg2/arg_bytes (160/0); unknown doc answers 0");
    }

    // 9. Lifecycle: routed reset clears page only; reload restamps
    //    fresh (op 329 page 160 -> 0 -> 0).
    {
        check(hokka_doc_lifecycle_op(LIFE_RESET, DOC_PAGE, 0, 0, 0) == 1,
              "routed reset of page document returns 1 (setup)");
        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_CHROME, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, DOC_CHROME, 1, 0, 0) == NONE_U32_WORD,
              "page reset: op 329 page 0 (records cleared outright), chrome 0 still; closed-document op 118 answers 0 not NONE_U32");
        (void)hokka_doc_select(DOC_PAGE);
        (void)legacy_load(kPageHtml, 800.0f);
        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE, 0, 0, 0) == 3 &&
              hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, DOC_PAGE, 2, 0, 0) == NONE_U32_WORD &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) +
                  unfailed_bg_id_both_dec_scan(DOC_PAGE) ==
                  hokka_doc_state_op(DOC_IMAGE_UNFAILED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0),
              "page reload: op 329 page 0 restored (records re-registered unstamped at load), partition 0+0==0");
    }

    // 10. Pure-read control (op 329 reads move nothing).
    {
        const uint64_t page_now = hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0);
        const uint64_t chrome_now = hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0);
        (void)hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0);
        (void)hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0);
        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == page_now &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == chrome_now &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) != 0 &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) != 0 &&
              page_nodes0 != 0 && chrome_nodes0 != 0,
              "pure-read control: repeated op 329 reads move nothing");
    }

    printf("RESULT %s\n", g_fail ? "FAIL" : "PASS");
    return g_fail ? 1 : 0;
}
