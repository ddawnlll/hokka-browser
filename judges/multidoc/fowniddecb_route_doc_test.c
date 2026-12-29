// ============================================================================
// fowniddecb_route_doc_test.c - the per-document FAILED OWNED
//            image IMG_ID-GATED DECODED BYTES resolves in the named
//            document (batch 231)
// ============================================================================
//
// WHY
//   Op 344 (batch 222) charges the owned records with a
//   nonzero img_id with NO failed term and NO dims gate,
//   op 335 (batch 213) charges the failed owned records
//   at BOTH dims that ALSO carry a nonzero img_id, op 317
//   (batch 195) charges the failed owned records at BOTH
//   dims without the img_id split, op 293 charges the
//   owned records without the img_id split and NO dims
//   gate, op 229 charges the failed adopted records with
//   an img_id without the owner split, op 350 (batch 228)
//   charges the failed background records with a nonzero
//   img_id with NO dims gate (decoded charge), op 353
//   (batch 230) charges the failed owned records with a
//   nonzero img_id with NO dims gate (natural charge),
//   op 351 (batch 229) counts the failed owned records
//   with a nonzero img_id with NO dims gate, but no
//   aggregate charges the FAILED OWNED records that carry
//   a nonzero img_id with NO dims gate at their DECODED
//   bytes - the decoded-bytes twin of
//   `failed_owned_id_natural_image_bytes` op 353 (batch
//   230) on the charge, exactly as
//   `owned_id_decoded_image_bytes` op 344 (batch 222)
//   twins `owned_id_natural_image_bytes` op 343 (batch
//   221) on the charge and this charge twins op 344 on
//   the failed term - the failed owned img_id-gated
//   family decoded member completing the family
//   (count op 351, natural op 353, decoded op 353; the
//   owned mirror of failed_background family 348/349/350);
//   it partitions op 344's failed slice (with the
//   unfailed scan complement) and sits inside op 293.
//   A host auditing the decoded bytes of failed owned
//   resources could not charge how many decoded bytes
//   failed owned records stand for with an identity
//   without per-record op-112/115/116/117/118 scans. This
//   charge resolves op 344 == unfailed-owned-id decoded
//   scan + op 353 on EVERY stamp (pinned 0==0+0 fresh,
//   160==160+0 at the owned adopted stamp, 244==160+84
//   with the owned record itself stamp-failed at img 9 -
//   the failed gate drops the adopted record here while
//   op 344 holds at 244, 244==160+84 with the background
//   record failed at img 0 - the owner gate drops the
//   background record here while op 314 charges it,
//   244==160+84 with the background record adopted at
//   img 77 - the failed gate drops the background record
//   here while op 326 charges it, 244==160+84 with the
//   background record adopted at img 0 - the img_id gate
//   drops the background record here while op 323 charges
//   it, 244==160+84 with the background record failed at
//   img 77, 244==160+84 at every bg zero-dims stamp - the
//   bg stamps there all stand at img_id 0, 84==0+84 with
//   the owned idx0 record itself stamp-failed at dec_w 0
//   beside the surviving failed owned record - the dec
//   product rides the charge here, 244==0+244 with that
//   record failed at nat_w 0 - no nat term drops nothing
//   here while op 335 falls to 84, 84==0+84 with that
//   record re-stamped failed at img_id 0 while op 293
//   still charges 244, 48==0+48 in chrome with the failed
//   owned record beside the background record failed at
//   img 5, 48==0+48 in chrome with the background record
//   adopted at img 5). Op 353 also sits inside op 344
//   (every charged record carries an img_id and is an
//   owned record): pinned 84<=244 at the owned-failed
//   stamp, 244<=244 at the both-failed stamp, 0<=0
//   fresh, 48<=48 in chrome; and inside op 293 (every
//   charged record is an owned record): pinned 84<=244
//   at the owned-failed stamp, 244<=244 at the
//   both-failed stamps, 0<=0 fresh, 48<=48 in chrome.
//   Pure, keyed by nothing.
//
// WHAT
//   The figure rides the batch-16 numeric document-state
//   multiplex as one new op (no new export, no widening of any
//   pinned op, no signature change), keyed by nothing
//   (arg1/arg2/arg_bytes unused - the op-92/op-190 precedent):
//       numeric op 353 -> the FAILED OWNED img_id-gated
//                         DECODED BYTES of the document
//                         `doc_id` names (records with
//                         dom_dense != NONE_U32 AND img_id != 0
//                         AND failed != 0, each charging
//                         dec_w*dec_h*4
//                         - NO nat/dims terms -
//                         the failed twin of
//                         `owned_id_decoded_image_bytes`
//                         op 344 (batch 222) on the failed term,
//                         exactly as
//                         `failed_background_id_decoded_image_bytes`
//                         op 350 (batch 228) twins
//                         `background_id_decoded_image_bytes`
//                         op 347 (batch 225) on the failed
//                         term and this charge twins op 344
//                         on the failed term; this charge
//                         partitions op 344's failed slice
//                         with its unfailed complement)
//   Numeric op 353 is the next free slot after numeric op 353
//   (failed owned img_id-gated natural bytes, batch 230);
//   numeric ops 0-352 keep their exact semantics.
//   Loads disjoint fixtures side by side (page: <style> bg +
//   two <img> - three records, the last ownerless; chrome:
//   <style> bg + one <img> - two records, the last ownerless),
//   then requires, from EITHER selection, on every stamp:
//   op 344 read as the plain owned parent, per-record op
//   112 pinning the img_id word on the owned record,
//   per-record op 115/116 pinning the dec words, per-record
//   op 117 pinning the failed word, per-record op
//   118 pinning the owner word on the owned record only,
//   companion aggregates pinned (op
//   253 total both-gated count, op 254/op 255 total both-gated
//   charge twins, op 261 unfailed both-gated count, op 275/op
//   276 unfailed img_id+both-gated charge twins, op 263
//   unfailed both-gated decoded bytes, op 318/319/320
//   unfailed owned both-gated trio, op 321/322/323 unfailed
//   background both-gated trio, op 324/325/326 unfailed
//   background img_id+both-gated trio, op 327/328/329
//   unfailed owned img_id+both-gated trio, op 227 failed
//   img_id+both-gated count, op 228 failed img_id+both-gated
//   natural bytes, op 229 failed img_id+both-gated decoded
//   bytes, op 231 adopted both-gated decoded bytes, op 288
//   ownerless count, op 289 ownerless natural bytes, op 290
//   ownerless decoded bytes, op 291 owned count, op 292 owned
//   natural bytes, op 293 owned decoded bytes, op 232/233/234
//   failed both-gated trio, op 312/313/314 failed background
//   both-gated trio, op 315/316/317 failed owned both-gated
//   trio, op 330/331/332 failed background img_id+both-gated
//   trio, op 333 failed owned img_id+both-gated count, op 334
//   failed owned img_id+both-gated natural bytes, op 335
//   failed owned img_id+both-gated decoded bytes, op 336
//   background img_id+both-gated count, op 337 background
//   img_id+both-gated natural bytes, op 338 background
//   img_id+both-gated decoded bytes, op 339 owned
//   img_id+both-gated count, op 340 owned img_id+both-gated
//   natural bytes, op 341 owned img_id+both-gated decoded
//   bytes, op 342 owned img_id-gated count, op 343 owned
//   img_id-gated natural bytes, op 344 owned img_id-gated
//   decoded bytes, op 345 background img_id-gated count,
//   op 346 background img_id-gated natural bytes, op 347
//   background img_id-gated decoded bytes, op 348 failed
//   background img_id-gated count, op 349 failed background
//   img_id-gated natural bytes, op 350 failed background
//   img_id-gated decoded bytes, op 351 failed owned
//   img_id-gated count, op 353 failed owned img_id-gated
//   natural bytes (natural companion), op 243 with-img_id
//   count, op 245 with-img_id decoded bytes, op 211 failed
//   count),
//   far-args identity, unknown-doc 0, reset/reload lifecycle.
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
// Batch-187 owned both-gated count (op 309, inside parent).
#define DOC_IMAGE_OWNED_BOTH_COUNT 309u
// Batch-188 owned both-gated natural bytes (op 310).
#define DOC_IMAGE_OWNED_BOTH_NAT_BYTES 310u
// Batch-189 owned both-gated decoded bytes (op 311).
#define DOC_IMAGE_OWNED_BOTH_DEC_BYTES 311u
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
// Batch-107 failed img_id+both-dims natural bytes (op 228, charge twin).
#define DOC_IMAGE_FAILED_ID_BOTH_NAT_BYTES 228u
// Batch-107 failed img_id+both-dims decoded bytes (op 229, partition parent).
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
// Batch-208 failed background img_id+both-gated count (op 330, partition twin).
#define DOC_IMAGE_FAILED_BG_ID_BOTH_COUNT 330u
// Batch-209 failed background img_id+both-gated natural bytes (op 331, charge twin).
#define DOC_IMAGE_FAILED_BG_ID_BOTH_NAT_BYTES 331u
// Batch-210 failed background img_id+both-gated decoded bytes (op 332, charge twin).
#define DOC_IMAGE_FAILED_BG_ID_BOTH_DEC_BYTES 332u
// Batch-193 failed owned both-gated count (op 315, inside parent).
#define DOC_IMAGE_FAILED_OWNED_BOTH_COUNT 315u
// Batch-194 failed owned both-gated natural bytes (op 316, charge twin).
#define DOC_IMAGE_FAILED_OWNED_BOTH_NAT_BYTES 316u
// Batch-195 failed owned both-gated decoded bytes (op 317, inside parent).
#define DOC_IMAGE_FAILED_OWNED_BOTH_DEC_BYTES 317u
// Batch-211 failed owned img_id+both-gated count (op 333, charge twin).
#define DOC_IMAGE_FAILED_OWNED_ID_BOTH_COUNT 333u
// Batch-212 failed owned img_id+both-gated natural bytes (op 334, charge twin).
#define DOC_IMAGE_FAILED_OWNED_ID_BOTH_NAT_BYTES 334u
// Batch-213 failed owned img_id+both-gated decoded bytes.
#define DOC_IMAGE_FAILED_OWNED_ID_BOTH_DEC_BYTES 335u
// Batch-214 background img_id+both-gated count.
#define DOC_IMAGE_BG_ID_BOTH_COUNT 336u
// Batch-215 background img_id+both-gated natural bytes.
#define DOC_IMAGE_BG_ID_BOTH_NAT_BYTES 337u
// Batch-216 background img_id+both-gated decoded bytes.
#define DOC_IMAGE_BG_ID_BOTH_DEC_BYTES 338u
// Batch-217 owned img_id+both-gated count.
#define DOC_IMAGE_OWNED_ID_BOTH_COUNT 339u
// Batch-188 owned both-gated natural bytes (op 310, inside parent) -- companion in body.
// Batch-218 owned img_id+both-gated natural bytes.
#define DOC_IMAGE_OWNED_ID_BOTH_NAT_BYTES 340u
// Batch-219 owned img_id+both-gated decoded bytes.
#define DOC_IMAGE_OWNED_ID_BOTH_DEC_BYTES 341u
// Batch-220 owned img_id-gated count.
#define DOC_IMAGE_OWNED_ID_COUNT 342u
// Batch-221 owned img_id-gated natural bytes (plain parent).
#define DOC_IMAGE_OWNED_ID_NAT_BYTES 343u
// Batch-222 owned img_id-gated decoded bytes (partition complement).
#define DOC_IMAGE_OWNED_ID_DEC_BYTES 344u
// Batch-223 background img_id-gated count (plain parent).
#define DOC_IMAGE_BG_ID_COUNT 345u
// Batch-224 background img_id-gated natural bytes (scan complement parent).
#define DOC_IMAGE_BG_ID_NAT_BYTES 346u
// Batch-226 failed background img_id-gated count (background companion).
#define DOC_IMAGE_FAILED_BG_ID_COUNT 348u
// Batch-349 failed background img_id-gated natural bytes (companion).
#define DOC_IMAGE_FAILED_BG_ID_NAT_BYTES 349u
// Batch-350 failed background img_id-gated decoded bytes (companion).
#define DOC_IMAGE_FAILED_BG_ID_DEC_BYTES 350u
// Batch-229 failed owned img_id-gated count (count companion).
#define DOC_IMAGE_FAILED_OWNED_ID_COUNT 351u
// Batch-230 failed owned img_id-gated natural bytes (natural companion).
#define DOC_IMAGE_FAILED_OWNED_ID_NAT_BYTES 352u
// Batch-231 FAILED OWNED img_id-gated DECODED BYTES (no dims term).
#define DOC_IMAGE_FAILED_OWNED_ID_DEC_BYTES 353u
// Batch-170 owned decoded bytes (op 293, inside parent).
#define DOC_IMAGE_OWNED_DEC_BYTES 293u
// Batch-123 with-img_id decoded bytes (op 245, partition parent).
#define DOC_IMAGE_ID_DEC_BYTES 245u
// Batch-225 background img_id-gated decoded bytes (op 347, scan complement parent).
#define DOC_IMAGE_BG_ID_DEC_BYTES 347u
// Batch-170 owned natural bytes (op 292, inside parent).
#define DOC_IMAGE_OWNED_NAT_BYTES 292u
// Batch-122 with-img_id natural bytes (op 244, partition parent).
#define DOC_IMAGE_ID_NAT_BYTES 244u
// Batch-121 with-img_id count (op 243, partition parent).
#define DOC_IMAGE_ID_COUNT 243u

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

// Probe-verified fixtures (raw/probe-batch211.c): page bg idx2,
// chrome bg idx1; fresh cores page 1593 / chrome 1498 (measured).
static const char kPageHtml[] =
    "<!doctype html><html><head><title>page-bgx231</title>"
    "<style>body{background-image:url(bgx231.png)}</style></head><body>"
    "<p id=pageone>hi</p><img src=page231.png><img src=page2-231.png>"
    "</body></html>";
static const char kChromeHtml[] =
    "<!doctype html><html><head><title>chrome-bgx231</title>"
    "<style>body{background-image:url(cbgx231.png)}</style></head><body>"
    "<p id=chromex>z</p><img src=chrome231.png>"
    "</body></html>";

static const char kPageTitle[] = "page-bgx231";
static const char kChromeTitle[] = "chrome-bgx231";

#define PAGE_CORE_FRESH    1593ULL
#define CHROME_CORE_FRESH  1498ULL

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

// Failed owned img_id-gated decoded bytes by per-record
// scan - cross-check of op 353. (partition: op 344 ==
// unfailed_own_id_dec_scan + op 353).
static uint64_t failed_own_id_dec_scan(uint32_t doc_id) {
    uint64_t n = hokka_doc_state_op(DOC_IMAGE_COUNT, doc_id, 0, 0, 0);
    uint64_t sum = 0;
    for (uint64_t i = 0; i < n; i++) {
        if (hokka_doc_state_op(DOC_IMAGE_FAILED, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, doc_id, (uint32_t)i, 0, 0)
                != NONE_U32_WORD &&
            hokka_doc_state_op(DOC_IMAGE_IMG_ID, doc_id, (uint32_t)i, 0, 0) != 0) {
            sum += hokka_doc_state_op(DOC_IMAGE_DEC_W, doc_id, (uint32_t)i, 0, 0) *
                   hokka_doc_state_op(DOC_IMAGE_DEC_H, doc_id, (uint32_t)i, 0, 0) * 4ULL;
        }
    }
    return sum;
}

// Unfailed owned img_id-gated decoded bytes by
// per-record scan - partition complement (op 344 ==
// this scan + op 353).
static uint64_t unfailed_own_id_dec_scan(uint32_t doc_id) {
    uint64_t n = hokka_doc_state_op(DOC_IMAGE_COUNT, doc_id, 0, 0, 0);
    uint64_t sum = 0;
    for (uint64_t i = 0; i < n; i++) {
        if (hokka_doc_state_op(DOC_IMAGE_FAILED, doc_id, (uint32_t)i, 0, 0) == 0 &&
            hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, doc_id, (uint32_t)i, 0, 0)
                != NONE_U32_WORD &&
            hokka_doc_state_op(DOC_IMAGE_IMG_ID, doc_id, (uint32_t)i, 0, 0) != 0) {
            sum += hokka_doc_state_op(DOC_IMAGE_DEC_W, doc_id, (uint32_t)i, 0, 0) *
                   hokka_doc_state_op(DOC_IMAGE_DEC_H, doc_id, (uint32_t)i, 0, 0) * 4ULL;
        }
    }
    return sum;
}

// Owned img_id-gated decoded bytes by per-record scan -
// plain parent cross-check (op 344 == op 353 + unfailed twin).
static uint64_t own_id_dec_scan(uint32_t doc_id) {
    uint64_t n = hokka_doc_state_op(DOC_IMAGE_COUNT, doc_id, 0, 0, 0);
    uint64_t sum = 0;
    for (uint64_t i = 0; i < n; i++) {
        if (hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, doc_id, (uint32_t)i, 0, 0)
                != NONE_U32_WORD &&
            hokka_doc_state_op(DOC_IMAGE_IMG_ID, doc_id, (uint32_t)i, 0, 0) != 0) {
            sum += hokka_doc_state_op(DOC_IMAGE_DEC_W, doc_id, (uint32_t)i, 0, 0) *
                   hokka_doc_state_op(DOC_IMAGE_DEC_H, doc_id, (uint32_t)i, 0, 0) * 4ULL;
        }
    }
    return sum;
}

// Background img_id-gated decoded bytes by per-record scan -
// partition complement of op 353 inside op 245
// (op 245 == op 344 + this scan).
static uint64_t bg_id_dec_scan(uint32_t doc_id) {
    uint64_t n = hokka_doc_state_op(DOC_IMAGE_COUNT, doc_id, 0, 0, 0);
    uint64_t sum = 0;
    for (uint64_t i = 0; i < n; i++) {
        if (hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, doc_id, (uint32_t)i, 0, 0)
                == NONE_U32_WORD &&
            hokka_doc_state_op(DOC_IMAGE_IMG_ID, doc_id, (uint32_t)i, 0, 0) != 0) {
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

    // 1. Fresh loads: op 353 0/0 (no record at both dims), op 328/op 334 0/0,
    //    op 332 0/0, op 253 0/0, op 288 1/1, op 291 2/1, op 118 NONE on
    //    bg only, fused cores 3091/1498.
    {
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_ID_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_BG_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  unfailed_own_id_dec_scan(DOC_PAGE) + failed_own_id_dec_scan(DOC_PAGE) &&
                hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  failed_own_id_dec_scan(DOC_PAGE) &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  own_id_dec_scan(DOC_PAGE) &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  failed_own_id_dec_scan(DOC_PAGE),
              "fresh loads: op 353 page 0 / chrome 0 (no failed owned record with img_id yet), op 328/op 334 pinned 0/0, partition 0==0+0");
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
              "fresh loads: op 19 fuses the probe cores exactly (3091/1498)");
    }

    // 2. Selection independence.
    {
        (void)hokka_doc_select(DOC_CHROME);
        check(slice_equals_str(DOC_TEXT_TITLE, DOC_CHROME, kChromeTitle) &&
              slice_equals_str(DOC_TEXT_TITLE, DOC_PAGE, kPageTitle) &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "op 345 identical from chrome selection (fresh figures)");
        (void)hokka_doc_select(DOC_PAGE);
        check(slice_equals_str(DOC_TEXT_TITLE, DOC_PAGE, kPageTitle) &&
              slice_equals_str(DOC_TEXT_TITLE, DOC_CHROME, kChromeTitle) &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "op 345 identical from page selection (selection-independent)");
    }

    // 3. Owned adopted stamp: op 353 holds at 0 (the owned
    //    record with img_id never counts here),
    //    op 253 to 1, op 229 holds at 0 (no failed adopted
    //    record yet).
    {
        stamp_image(DOC_PAGE, 0, 0, 7, 20, 10, 5, 8);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_BG_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  unfailed_own_id_dec_scan(DOC_PAGE) + failed_own_id_dec_scan(DOC_PAGE) &&
                hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  failed_own_id_dec_scan(DOC_PAGE) &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  own_id_dec_scan(DOC_PAGE) &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  failed_own_id_dec_scan(DOC_PAGE),
              "page idx0 owned adopted img7 nat20x10 dec5x8: op 353 page 0 (owned adopted record with img_id never charged here; op 339 counts 1, op 340 weighs 800, op 341 weighs 160, op 229 holds at 0), op 253 pinned 1, partition 160==160+0");
    }

    // 4. Owned failed stamp: op 353 holds at 0 (no failed term -
    //    the failed owned record with img_id never counts here),
    //    op 253 climbs to 2, op 229 weighs 84.
    {
        stamp_image(DOC_PAGE, 1, 1, 9, 5, 5, 3, 7);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84 &&
              hokka_doc_state_op(DOC_IMAGE_ADOPTED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 244 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  own_id_dec_scan(DOC_PAGE) &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  failed_own_id_dec_scan(DOC_PAGE),
              "page idx1 owned failed img9 nat5x5 dec3x7: op 353 page 84 (failed owned record with img_id charges here by natural bytes while op 335 weighs 84, op 334 weighs 100, op 339 counts 2, op 229 weighs 84, op 275 holds at 800), op 253 pinned 2, op 211 pinned 1, partition 244==160+84");
    }

    // 5. Background stamp (failed, img 0): op 353 holds at 0
    //    (the img_id gate drops the bg record here), op 253 to 3,
    //    op 312 counts the failed background twin at 1.
    {
        stamp_image(DOC_PAGE, 2, 1, 0, 9, 1, 2, 3);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BG_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 244 &&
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
              hokka_doc_state_op(DOC_IMAGE_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  unfailed_own_id_dec_scan(DOC_PAGE) + failed_own_id_dec_scan(DOC_PAGE) &&
                hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  failed_own_id_dec_scan(DOC_PAGE) &&
              hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, DOC_PAGE, 2, 0, 0) == NONE_U32_WORD &&
              hokka_doc_state_op(DOC_IMAGE_IMG_ID, DOC_PAGE, 2, 0, 0) == 0,
              "page idx2 bg failed img0 nat9x1 dec2x3: op 353 page 84 still (img_id gate drops the bg record here while op 306 counts it and op 314 weighs 24; op 330 holds at 0), op 253 pinned 3, partition 244==160+84");
    }

    // 6. Pinning restamps: bg adopted img77 (op 353 holds at 100 -
    //    the owner gate holds the bg record out while op 324
    //    counts 1), bg adopted img0 (holds at 2), bg adopted
    //    img77 again (holds at 1; op 353 <= op 288), bg failed
    //    img77 (holds at 1; op 330 climbs to 1), bg failed img0
    //    again (falls to 0 - the img_id gate), bg dec_w 0 /
    //    dec_h 0 / nat_w 0 / nat_h 0 failed restamps at img 0
    //    (hold at 0 - no dims term), bg restored-failed at img 0
    //    (holds at 0), owned idx0 dec/nat zero restamps (hold
    //    at 0) + restores (hold at 0), owned idx1 dec/nat zero
    //    restamps (hold at 0) + restores (hold at 0), rec0
    //    failed img7 pin (holds at 0 - the owner gate), rec0
    //    failed img0 pin (holds at 0), rec0 restored adopted
    //    (holds at 0)).
    {
        stamp_image(DOC_PAGE, 2, 0, 77, 9, 1, 2, 3);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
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
              hokka_doc_state_op(DOC_IMAGE_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  unfailed_own_id_dec_scan(DOC_PAGE) + failed_own_id_dec_scan(DOC_PAGE) &&
                hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  failed_own_id_dec_scan(DOC_PAGE) &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  own_id_dec_scan(DOC_PAGE) &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  failed_own_id_dec_scan(DOC_PAGE),
              "page idx2 bg adopted img77 not-failed: op 353 page 84 (failed gate drops the adopted bg record here while op 345 counts 1, op 324 counts 1, op 314 falls to 0, op 326 weighs 24, op 330 holds at 0), partition 244==160+84");
        stamp_image(DOC_PAGE, 2, 0, 0, 9, 1, 2, 3);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84 &&
              hokka_doc_state_op(DOC_IMAGE_IMG_ID, DOC_PAGE, 2, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_BG_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 184 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 3 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  unfailed_own_id_dec_scan(DOC_PAGE) + failed_own_id_dec_scan(DOC_PAGE) &&
                hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  failed_own_id_dec_scan(DOC_PAGE) &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  own_id_dec_scan(DOC_PAGE) &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  failed_own_id_dec_scan(DOC_PAGE),
              "page idx2 bg adopted img0 not-failed: op 353 page 84 (img_id gate drops the bg record here while op 306 still counts it and op 323 weighs 24; op 324 falls to 0), partition 244==160+84");
        stamp_image(DOC_PAGE, 2, 0, 77, 9, 1, 2, 3);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) <=
                  hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_BYTES, DOC_PAGE, 0, 0, 0) &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_BG_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&
                  hokka_doc_state_op(DOC_IMAGE_UNFAILED_BG_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_BG_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_BG_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 3 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  own_id_dec_scan(DOC_PAGE) &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  failed_own_id_dec_scan(DOC_PAGE),
              "page idx2 bg adopted img77 again: op 353 page 84 still (failed gate drops the adopted bg record here; op 345 counts 1, op 326 weighs 24, op 314 falls to 0, op 330 holds at 0), partition 244==160+84");
        stamp_image(DOC_PAGE, 2, 1, 77, 9, 1, 2, 3);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 108 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 136 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 108 &&
              hokka_doc_state_op(DOC_IMAGE_ADOPTED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 268 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BG_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_BG_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 3 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  unfailed_own_id_dec_scan(DOC_PAGE) + failed_own_id_dec_scan(DOC_PAGE) &&
                hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  failed_own_id_dec_scan(DOC_PAGE),
              "page idx2 bg failed img77: op 353 page 84 still (owner gate drops the bg record here while op 345 counts 1, op 330 climbs to 1, op 324 falls to 0, op 314 weighs 24, op 229 weighs 108), partition 244==160+84");
        stamp_image(DOC_PAGE, 2, 1, 0, 9, 1, 2, 3);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 3 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BG_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_IMG_ID, DOC_PAGE, 2, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  unfailed_own_id_dec_scan(DOC_PAGE) + failed_own_id_dec_scan(DOC_PAGE) &&
                hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  failed_own_id_dec_scan(DOC_PAGE),
              "page idx2 bg failed img0 nat9x1 dec2x3 (bg img_id gate re-pin): op 353 page 84 still (img_id gate drops the failed bg record here while op 306 still counts it and op 314 still weighs 24), partition 244==160+84");
        stamp_image(DOC_PAGE, 2, 1, 0, 9, 1, 0, 3);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 244 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BG_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  own_id_dec_scan(DOC_PAGE) &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  failed_own_id_dec_scan(DOC_PAGE),
              "page idx2 bg failed img0 nat9x1 dec0x3: op 353 page 84 still (bg img_id-0 dec-zero stamp moves nothing here; op 306 falls to 0)");
        stamp_image(DOC_PAGE, 2, 1, 0, 9, 1, 2, 0);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  own_id_dec_scan(DOC_PAGE) &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  failed_own_id_dec_scan(DOC_PAGE),
              "page idx2 bg failed img0 nat9x1 dec2x0: op 353 page 84 still (bg img_id-0 dec_h zero stamp moves nothing here)");
        stamp_image(DOC_PAGE, 2, 1, 0, 0, 1, 2, 3);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  own_id_dec_scan(DOC_PAGE) &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  failed_own_id_dec_scan(DOC_PAGE),
              "page idx2 bg failed img0 nat0x1 dec2x3: op 353 page 84 still (bg img_id-0 nat zero stamp moves nothing here)");
        stamp_image(DOC_PAGE, 2, 1, 0, 9, 0, 2, 3);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  own_id_dec_scan(DOC_PAGE) &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  failed_own_id_dec_scan(DOC_PAGE),
              "page idx2 bg failed img0 nat9x0 dec2x3: op 353 page 84 still (bg img_id-0 nat_h zero stamp moves nothing here)");
        stamp_image(DOC_PAGE, 2, 1, 0, 9, 1, 2, 3);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 3 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BG_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 936 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  unfailed_own_id_dec_scan(DOC_PAGE) + failed_own_id_dec_scan(DOC_PAGE) &&
                hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  failed_own_id_dec_scan(DOC_PAGE),
              "page idx2 bg restored-failed nat9x1 dec2x3: op 353 page 84 still (img_id gate holds the bg record out here while op 330 holds at 0; op 314 back to 24, op 289 pinned 36), partition 244==160+84");
        stamp_image(DOC_PAGE, 0, 1, 7, 20, 10, 0, 8);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  own_id_dec_scan(DOC_PAGE) &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  failed_own_id_dec_scan(DOC_PAGE),
              "page idx0 owned failed img7 nat20x10 dec0x8: op 353 page 84 (dec product rides the charge here - the dec-zero failed owned record charges 0 while idx1 charges 84; no nat term drops nothing here while op 335 falls to 0), partition 84==0+84");
        stamp_image(DOC_PAGE, 0, 0, 7, 20, 10, 5, 0);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  own_id_dec_scan(DOC_PAGE) &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  failed_own_id_dec_scan(DOC_PAGE),
              "page idx0 owned adopted img7 nat20x10 dec5x0: op 353 page 84 (dec_h zero stamp on the adopted owned record charges nothing here - failed gate)");
        stamp_image(DOC_PAGE, 0, 0, 7, 20, 10, 5, 8);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 3 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_COUNT, DOC_PAGE, 0, 0, 0) == 2,
              "page idx0 owned restored nat20x10 dec5x8: op 353 page 84 still (adopted owned record restored charges nothing here), op 253 pinned 3");
        stamp_image(DOC_PAGE, 0, 1, 7, 0, 10, 5, 8);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 244 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  own_id_dec_scan(DOC_PAGE) &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  failed_own_id_dec_scan(DOC_PAGE),
              "page idx0 owned failed img7 nat0x10 dec5x8: op 353 page 244 (no nat term - the nat-zero failed owned record charges here while op 335 falls to 84), partition 244==0+244");
        stamp_image(DOC_PAGE, 0, 0, 7, 20, 0, 5, 8);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  own_id_dec_scan(DOC_PAGE) &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  failed_own_id_dec_scan(DOC_PAGE),
              "page idx0 owned adopted img7 nat20x0 dec5x8: op 353 page 84 (nat_h zero stamp on the adopted owned record charges nothing here - failed gate)");
        stamp_image(DOC_PAGE, 0, 0, 7, 20, 10, 5, 8);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 3 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800,
              "page idx0 owned restored2 nat20x10 dec5x8: op 353 page 84 still (adopted owned record restored charges nothing here), op 253 pinned 3");
        stamp_image(DOC_PAGE, 1, 1, 9, 5, 5, 0, 7);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  own_id_dec_scan(DOC_PAGE) &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  failed_own_id_dec_scan(DOC_PAGE),
              "page idx1 owned failed img9 nat5x5 dec0x7: op 353 page 0 (dec product rides the charge here - dec-zero stamp on the failed owned record falls to 0)");
        stamp_image(DOC_PAGE, 1, 1, 9, 5, 5, 3, 7);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 3 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  unfailed_own_id_dec_scan(DOC_PAGE) + failed_own_id_dec_scan(DOC_PAGE) &&
                hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  failed_own_id_dec_scan(DOC_PAGE),
              "page idx1 owned failed restored nat5x5 dec3x7: op 353 page 84 still (failed owned record with img_id charges here again), partition 244==160+84");
        stamp_image(DOC_PAGE, 1, 1, 9, 0, 5, 3, 7);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  own_id_dec_scan(DOC_PAGE) &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  failed_own_id_dec_scan(DOC_PAGE),
              "page idx1 owned failed img9 nat0x5 dec3x7: op 353 page 84 (no nat term - nat-zero stamp on the failed owned record moves nothing here)");
        stamp_image(DOC_PAGE, 1, 1, 9, 5, 5, 3, 7);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 3 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  unfailed_own_id_dec_scan(DOC_PAGE) + failed_own_id_dec_scan(DOC_PAGE) &&
                hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  failed_own_id_dec_scan(DOC_PAGE),
              "page idx1 owned failed restored2 nat5x5 dec3x7: op 353 page 84 still, partition 244==160+84");
        stamp_image(DOC_PAGE, 1, 1, 9, 5, 0, 3, 7);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) <=
                  hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_BYTES, DOC_PAGE, 0, 0, 0) &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  own_id_dec_scan(DOC_PAGE) &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  failed_own_id_dec_scan(DOC_PAGE),
              "page idx1 owned failed img9 nat5x0 dec3x7: op 353 page 84 (nat_h zero moves nothing here - no nat term; op 353 <= op 344 still)");
        stamp_image(DOC_PAGE, 1, 1, 9, 5, 5, 3, 7);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 3 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  unfailed_own_id_dec_scan(DOC_PAGE) + failed_own_id_dec_scan(DOC_PAGE) &&
                hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  failed_own_id_dec_scan(DOC_PAGE),
              "page idx1 owned failed restored3 nat5x5 dec3x7: op 353 page 84 still, op 253 pinned 3, partition 244==160+84");
        stamp_image(DOC_PAGE, 1, 1, 9, 5, 5, 3, 0);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) <=
                  hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_BYTES, DOC_PAGE, 0, 0, 0) &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  own_id_dec_scan(DOC_PAGE) &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  failed_own_id_dec_scan(DOC_PAGE),
              "page idx1 owned failed img9 nat5x5 dec3x0: op 353 page 0 (dec product rides the charge here - dec_h zero stamp on the failed owned record falls to 0)");
        stamp_image(DOC_PAGE, 1, 1, 9, 5, 5, 3, 7);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 3 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  unfailed_own_id_dec_scan(DOC_PAGE) + failed_own_id_dec_scan(DOC_PAGE) &&
                hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  failed_own_id_dec_scan(DOC_PAGE),
              "page idx1 owned failed restored4 nat5x5 dec3x7: op 353 page 84 still, op 253 pinned 3, partition 244==160+84");
        stamp_image(DOC_PAGE, 0, 1, 7, 20, 10, 5, 8);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 244 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 244 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) <=
                  hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_BYTES, DOC_PAGE, 0, 0, 0) &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 244 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 244 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 3 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 244 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  unfailed_own_id_dec_scan(DOC_PAGE) + failed_own_id_dec_scan(DOC_PAGE) &&
                hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  failed_own_id_dec_scan(DOC_PAGE) &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  own_id_dec_scan(DOC_PAGE) &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  failed_own_id_dec_scan(DOC_PAGE),
              "page idx0 owned failed img7 nat20x10 dec5x8: op 353 page 244 (both failed owned records with img_id charge here while op 335 weighs 244, op 340 weighs 900, op 339 counts 2, op 317 weighs 244, op 229 weighs 244), partition 244==0+244");
        stamp_image(DOC_PAGE, 0, 1, 0, 20, 10, 5, 8);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) <=
                  hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_BYTES, DOC_PAGE, 0, 0, 0) &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 3 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_IMG_ID, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  unfailed_own_id_dec_scan(DOC_PAGE) + failed_own_id_dec_scan(DOC_PAGE) &&
                hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  failed_own_id_dec_scan(DOC_PAGE),
              "page idx0 owned failed img0 nat20x10 dec5x8: op 353 page 84 (img_id gate drops rec0 here while op 292 still charges 900 and op 317 still weighs 244; op 229 weighs 84), partition 84==0+84");
        stamp_image(DOC_PAGE, 0, 0, 7, 20, 10, 5, 8);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 3 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  unfailed_own_id_dec_scan(DOC_PAGE) + failed_own_id_dec_scan(DOC_PAGE) &&
                hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  failed_own_id_dec_scan(DOC_PAGE),
              "page idx0 owned restored3 adopted nat20x10 dec5x8: op 353 page 84 still (adopted owned record restored charges nothing here; op 329 weighs 160, op 317 holds at 84), op 253 pinned 3, partition 244==160+84");
    }

    // 7. Chrome stamps: owned failed + bg failed with img_id
    //    (op 345 chrome 1 - the failed bg record with img_id counts here;
    //    op 332 weighs 8 beside it), then bg adopted (op 345 holds at 1).
    {
        stamp_image(DOC_CHROME, 0, 1, 11, 4, 4, 2, 6);
        stamp_image(DOC_CHROME, 1, 1, 5, 6, 3, 2, 1);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_DEC_BYTES, DOC_CHROME, 0, 0, 0) <=
                  hokka_doc_state_op(DOC_IMAGE_OWNED_ID_DEC_BYTES, DOC_CHROME, 0, 0, 0) &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84 &&
              hokka_doc_state_op(DOC_IMAGE_IMG_ID, DOC_CHROME, 1, 0, 0) == 5 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BG_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BG_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 72 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BG_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 8 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_BG_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_ID_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_ID_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_ID_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 56 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 136 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 56 &&
              hokka_doc_state_op(DOC_IMAGE_ADOPTED_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 56 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 136 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 56 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 72 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 8 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 136 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 56 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_CHROME, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_ID_DEC_BYTES, DOC_CHROME, 0, 0, 0) ==
                  unfailed_own_id_dec_scan(DOC_CHROME) + failed_own_id_dec_scan(DOC_CHROME) &&
                hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_DEC_BYTES, DOC_CHROME, 0, 0, 0) ==
                  failed_own_id_dec_scan(DOC_CHROME) &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  unfailed_own_id_dec_scan(DOC_PAGE) + failed_own_id_dec_scan(DOC_PAGE) &&
                hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  failed_own_id_dec_scan(DOC_PAGE),
              "chrome idx0 failed img11 nat4x4 dec2x6 + idx1 bg failed img5 nat6x3 dec2x1: op 353 chrome 48 (failed owned record with img_id charges here; op 345 chrome counts 1, op 336 counts 1, op 331 chrome 72 beside it, op 229 chrome 56), op 353 page 84 still, partition 48==0+48 chrome");
        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, DOC_CHROME, 1, 0, 0) == NONE_U32_WORD &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_ID_DEC_BYTES, DOC_CHROME, 0, 0, 0) ==
                  own_id_dec_scan(DOC_CHROME) &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_DEC_BYTES, DOC_CHROME, 0, 0, 0) ==
                  failed_own_id_dec_scan(DOC_CHROME),
              "chrome stamps: op 253 pinned 2, op 118 NONE_U32 on chrome idx1 still");
        stamp_image(DOC_CHROME, 1, 0, 5, 6, 3, 2, 1);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_BG_ID_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 8 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_BG_ID_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 72 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_ID_DEC_BYTES, DOC_CHROME, 0, 0, 0) ==
                  unfailed_own_id_dec_scan(DOC_CHROME) + failed_own_id_dec_scan(DOC_CHROME) &&
                hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_DEC_BYTES, DOC_CHROME, 0, 0, 0) ==
                  failed_own_id_dec_scan(DOC_CHROME) &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_ID_DEC_BYTES, DOC_CHROME, 0, 0, 0) ==
                  own_id_dec_scan(DOC_CHROME) &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_DEC_BYTES, DOC_CHROME, 0, 0, 0) ==
                  failed_own_id_dec_scan(DOC_CHROME),
              "chrome idx1 bg adopted img5 nat6x3 dec2x1: op 353 chrome 48 still (failed owned record still charges here; failed gate drops the adopted bg record here; op 345 chrome counts 1, op 324 counts 1, op 326 weighs 8, op 314 falls to 0), partition 48==0+48 chrome");
    }

    // 8. Out-of-range stamp moves nothing; far args ignored
    //    (op 353 page 84 / chrome 48).
    {
        stamp_image(DOC_PAGE, 99, 1, 3, 8, 8, 8, 8);
        const uint64_t page_bg_id_dec = hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0);
        const uint64_t chrome_bg_id_dec = hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_DEC_BYTES, DOC_CHROME, 0, 0, 0);
        check(page_bg_id_dec == 84 && chrome_bg_id_dec == 48 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_DEC_BYTES, DOC_PAGE, 4242u, 7u, 99ULL) == page_bg_id_dec &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_DEC_BYTES, DOC_CHROME, 4242u, 7u, 99ULL) == chrome_bg_id_dec &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_DEC_BYTES, DOC_UNKNOWN, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 4242u, 7u, 99ULL) == 3,
              "out-of-range stamp moves nothing; op 353 ignores arg1/arg2/arg_bytes (0/0); unknown doc answers 0");
    }

    // 9. Dims/owner separations past the probe stamps: bg record
    //    restamped img77 adopted at dec_w 0 (op353 holds at 84 - the
    //    failed gate drops the adopted record here while op345
    //    still counts 1 and op306 falls to 0; op243 counts 3 =
    //    op345 + owned scan), bg adopted restored (op353 still 84,
    //    op306 back to 1), owned idx0 adopted at dec_w 0 with img7
    //    (op353 holds at 84 - the failed+owner gates keep the owned
    //    adopted record out while op339 falls to 1; op345 counts
    //    the bg record at 1), bg img77 adopted at nat_w 0 (op348
    //    still 0 - no nat dims term needed - while op336 falls to
    //    0; op345 counts 1), bg img77 adopted at nat_h 0 (op348
    //    still 0), bg img77 adopted restored (op353 still 84,
    //    op336 back to 1), then the failed separations: bg img77
    //    failed at dec_w 0 (op353 holds at 84 here - no dims term
    //    - while op330 falls to 0 and op345 counts 1), bg img77
    //    failed at nat_w 0 (op353 holds at 84 while op345 counts
    //    1), bg img77 failed restored at both dims (op348 holds
    //    at 1, op330 back to 1), bg img77 adopted again (op348
    //    falls to 0).
    {
        stamp_image(DOC_PAGE, 2, 0, 77, 9, 1, 0, 3);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  failed_own_id_dec_scan(DOC_PAGE) &&
              hokka_doc_state_op(DOC_IMAGE_BG_ID_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_ID_COUNT, DOC_PAGE, 0, 0, 0) == 3 &&
              bg_id_dec_scan(DOC_PAGE) + own_id_dec_scan(DOC_PAGE) ==
                  hokka_doc_state_op(DOC_IMAGE_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) <=
                  hokka_doc_state_op(DOC_IMAGE_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0),
              "page idx2 bg adopted img77 dec0x3: op 353 page 84 (failed gate drops the adopted bg record here while op 345 counts 1 and op 306 falls to 0; op 344 blocks == bg nat + owned scan (op 243 counts 3))");
        stamp_image(DOC_PAGE, 2, 0, 77, 9, 1, 2, 3);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  failed_own_id_dec_scan(DOC_PAGE) &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  unfailed_own_id_dec_scan(DOC_PAGE) + failed_own_id_dec_scan(DOC_PAGE),
              "page idx2 bg adopted img77 restored dec2x3: op 353 page 84 still (op 306 back to 1; op 343 charges 900 = unfailed scan + op 353 scan)");
        stamp_image(DOC_PAGE, 0, 0, 7, 20, 10, 0, 8);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  failed_own_id_dec_scan(DOC_PAGE) &&
              hokka_doc_state_op(DOC_IMAGE_BG_ID_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  unfailed_own_id_dec_scan(DOC_PAGE) + failed_own_id_dec_scan(DOC_PAGE),
              "page idx0 owned adopted img7 dec0x8: op 353 page 84 still (failed+owner gates keep the owned adopted record out here while op 339 falls to 1; op 345 counts the bg record at 1)");
        stamp_image(DOC_PAGE, 2, 0, 77, 0, 1, 2, 3);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  failed_own_id_dec_scan(DOC_PAGE) &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  unfailed_own_id_dec_scan(DOC_PAGE) + failed_own_id_dec_scan(DOC_PAGE),
              "page idx2 bg adopted img77 nat0x1 dec2x3: op 353 page 84 still (failed gate drops the adopted bg record here while op 345 counts 1 and op 336 falls to 0), partition 244==160+84");
        stamp_image(DOC_PAGE, 2, 0, 77, 9, 0, 2, 3);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84 &&
              hokka_doc_state_op(DOC_IMAGE_BG_ID_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  failed_own_id_dec_scan(DOC_PAGE),
              "page idx2 bg adopted img77 nat9x0 dec2x3: op 353 page 84 still (nat_h zero moves nothing here while op 345 holds at 1)");
        stamp_image(DOC_PAGE, 2, 0, 77, 9, 1, 2, 3);
        stamp_image(DOC_PAGE, 0, 0, 7, 20, 10, 5, 8);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_BG_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1,
              "page idx0 owned restored dec5x8 + bg restored: op 353 page 84 still (op 339 back to 2, op 336 back to 1)");
        stamp_image(DOC_PAGE, 2, 1, 77, 9, 1, 0, 3);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_ID_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  failed_own_id_dec_scan(DOC_PAGE) &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) <=
                  hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_BYTES, DOC_PAGE, 0, 0, 0),
              "page idx2 bg failed img77 dec0x3: op 353 page 84 still (owner gate drops the bg record here while op 330 falls to 0; op 345 counts 1, op 353 <= op 344)");
        stamp_image(DOC_PAGE, 2, 1, 77, 0, 1, 2, 3);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  unfailed_own_id_dec_scan(DOC_PAGE) + failed_own_id_dec_scan(DOC_PAGE),
              "page idx2 bg failed img77 nat0x1 dec2x3: op 353 page 84 still (owner gate drops the bg record here while op 330 falls to 0), partition 244==160+84");
        stamp_image(DOC_PAGE, 2, 1, 77, 9, 1, 2, 3);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  unfailed_own_id_dec_scan(DOC_PAGE) + hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0),
              "page idx2 bg failed img77 restored: op 353 page 84 still (op 330 back to 1; op 343 blocks == unfailed scan + op 353)");
        stamp_image(DOC_PAGE, 2, 0, 77, 9, 1, 2, 3);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  unfailed_own_id_dec_scan(DOC_PAGE) + failed_own_id_dec_scan(DOC_PAGE),
              "page idx2 bg adopted img77 again: op 353 page 84 still (failed gate drops it here while op 324 counts 1), partition 244==160+84");
    }

    // 10. Lifecycle: routed reset clears page only; reload restamps
    //    fresh (op 353 page 0 -> 0 -> 0; chrome 48).
    {
        check(hokka_doc_lifecycle_op(LIFE_RESET, DOC_PAGE, 0, 0, 0) == 1,
              "routed reset of page document returns 1 (setup)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_CHROME, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, DOC_CHROME, 1, 0, 0) == NONE_U32_WORD,
              "page reset: op 353 page 0 (records cleared outright), chrome 48 still; closed-document op 118 answers 0 not NONE_U32");
        (void)hokka_doc_select(DOC_PAGE);
        (void)legacy_load(kPageHtml, 800.0f);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE, 0, 0, 0) == 3 &&
              hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, DOC_PAGE, 2, 0, 0) == NONE_U32_WORD &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  unfailed_own_id_dec_scan(DOC_PAGE) + failed_own_id_dec_scan(DOC_PAGE) &&
                hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  failed_own_id_dec_scan(DOC_PAGE),
              "page reload: op 353 page 0 restored (records re-registered unstamped at load), partition 0==0+0");
    }

    // 11. Pure-read control (op 353 reads move nothing).
    {
        const uint64_t page_now = hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0);
        const uint64_t chrome_now = hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_DEC_BYTES, DOC_CHROME, 0, 0, 0);
        (void)hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0);
        (void)hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_DEC_BYTES, DOC_CHROME, 0, 0, 0);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == page_now &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_DEC_BYTES, DOC_CHROME, 0, 0, 0) == chrome_now &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) != 0 &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) != 0 &&
              page_nodes0 != 0 && chrome_nodes0 != 0,
              "pure-read control: repeated op 353 reads move nothing");
    }

    printf("RESULT %s\n", g_fail ? "FAIL" : "PASS");
    return g_fail ? 1 : 0;
}
