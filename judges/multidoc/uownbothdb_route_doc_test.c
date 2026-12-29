// ============================================================================
// uownbothdb_route_doc_test.c — the per-document UNFAILED owned-image
//            BOTH-GATED DECODED BYTES resolve in the named document (batch 198)
// ============================================================================
//
// WHY
//   #206 stage 1: op 311 (batch 189) weighs the owned records
//   at BOTH dims by decoded bytes without the failed split,
//   op 317 (batch 195) weighs the FAILED owned records at
//   BOTH dims by decoded bytes, op 263 weighs the unfailed
//   records at BOTH dims by decoded bytes without the owner
//   split, and op 319 (batch 197) weighs the UNFAILED owned
//   records at BOTH dims by natural bytes, but no aggregate
//   weighs the UNFAILED owned records at BOTH dims by decoded
//   bytes. A host auditing live element resources could not
//   weigh how many DECODED BYTES of them stand fully sized
//   and unfailed without per-record op-117/118 scans. This
//   sum resolves op 320 + op 317 == op 311 and op 320 +
//   unfailedBgBothDec == op 263 on EVERY stamp (pinned
//   160+84==244 / 160+0==160 at the owned-failed stamp,
//   160+24==184 at the background-adopted stamp, 0+48==48 /
//   0+8==8 in chrome, and falls at the owned idx0 dec_w 0 /
//   dec_h 0 / nat_w 0 / nat_h 0 restamps beside op 297/op 303
//   — the gates below). Pure, keyed by nothing.
//
// WHAT
//   The figure rides the batch-16 numeric document-state
//   multiplex as one new op (no new export, no widening of any
//   pinned op, no signature change), keyed by nothing
//   (arg1/arg2/arg_bytes unused — the op-92/op-190 precedent):
//       numeric op 320 -> the UNFAILED OWNED both-gated
//                         DECODED BYTES of the document
//                         `doc_id` names (records with
//                         failed == 0 AND dom_dense !=
//                         NONE_U32 AND nat_w/nat_h AND
//                         dec_w/dec_h all nonzero, each
//                         charging dec_w*dec_h*4 — NO
//                         img_id term — the decoded-bytes
//                         twin of `unfailed_owned_both_natural_image_bytes`
//                         op 319 on the charge, exactly as
//                         `failed_owned_both_decoded_image_bytes`
//                         op 317 twins `failed_owned_both_natural_image_bytes`
//                         op 316 on the charge and this sum
//                         twins op 317 on the failed word —
//                         the unfailed-owned twin of op 311;
//                         this sum partitions op 311 with
//                         op 317 and op 263 with the
//                         unfailed-ownerless scan)
//   Numeric op 320 is the next free slot after numeric op 319
//   (unfailed owned both-gated natural bytes, batch 197); numeric ops
//   0-319 keep their exact semantics.
//   Loads disjoint fixtures side by side (page: <style> bg +
//   two <img> — three records, the last ownerless; chrome:
//   <style> bg + one <img> — two records, the last ownerless),
//   then requires, from EITHER selection, on every stamp:
//   op 310 page/chrome figures, op 253 read as the partition
//   parent, op 254/op 255 read as the both-gated charge twins,
//   per-record op 118 pinning the ownerless word on the
//   background record only, companion aggregates pinned (op 288
//   ownerless count, op 289 ownerless natural bytes, op 290
//   ownerless decoded bytes, op 291 owned count, op 292 owned
//   natural bytes, op 293 owned decoded bytes, op 294 ownerless
//   decoded-gated count, op 295 ownerless decoded-gated natural
//   bytes, op 296 ownerless decoded-gated decoded bytes, op 297
//   owned decoded-gated count, op 298 owned decoded-gated
//   natural bytes, op 299 owned decoded-gated decoded bytes,
//   op 251 decoded-gated count, op 280 decoded-gated natural
//   bytes, op 281 decoded-gated decoded bytes, op 309 owned both-gated count, op 310 owned both-gated natural bytes, op 306 background both-gated count, op 307 background both-gated natural bytes, op 312 failed background both-gated count, op 313 failed background both-gated natural bytes, op 311 owned both-gated decoded bytes, op 314 failed background both-gated decoded bytes, op 316 failed owned both-gated natural bytes, op 315 failed owned both-gated count, op 317 failed owned both-gated decoded bytes, op 318 unfailed owned both-gated count, op 319 unfailed owned both-gated natural bytes, op 263 unfailed both-gated decoded bytes, op 233 failed both-gated
//   natural bytes, op 234 failed both-gated decoded bytes, op 232 failed both-gated count, op 211
//   failed count, op 256 unfailed count), far-args identity,
//   unknown-doc 0, reset/reload lifecycle.
//
// WHERE
//   `make multidoc-test` ──builds/runs──▶ this test ──▶ core exports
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
#define DOC_IMAGE_UNFAILED_N 256u
#define DOC_IMAGE_DECGATED_NAT_BYTES 280u
#define DOC_IMAGE_DECGATED_DEC_BYTES 281u
#define DOC_IMAGE_TOTAL_DEC_COUNT 251u
#define DOC_IMAGE_TOTAL_NAT_COUNT 252u
#define DOC_IMAGE_TOTAL_BOTH_COUNT 253u
#define DOC_IMAGE_TOTAL_BOTH_NAT_BYTES 254u
#define DOC_IMAGE_TOTAL_BOTH_DEC_BYTES 255u
#define DOC_IMAGE_FAILED_BOTH_COUNT 232u
#define DOC_IMAGE_FAILED_BOTH_NAT_BYTES 233u
#define DOC_IMAGE_FAILED_BOTH_DEC_BYTES 234u
#define DOC_IMAGE_UNFAILED_BOTH_DEC_BYTES 263u
#define DOC_IMAGE_BG_COUNT 288u
#define DOC_IMAGE_BG_NAT_BYTES 289u
#define DOC_IMAGE_BG_DEC_BYTES 290u
#define DOC_IMAGE_OWNED_COUNT 291u
#define DOC_IMAGE_OWNED_NAT_BYTES 292u
#define DOC_IMAGE_OWNED_DEC_BYTES 293u
#define DOC_IMAGE_BG_DEC_COUNT 294u
#define DOC_IMAGE_BG_DEC_NAT_BYTES 295u
#define DOC_IMAGE_BG_DEC_DEC_BYTES 296u
#define DOC_IMAGE_OWNED_DEC_COUNT 297u
#define DOC_IMAGE_OWNED_DEC_NAT_BYTES 298u
#define DOC_IMAGE_OWNED_DEC_DEC_BYTES 299u

// Batch-178 background natural-gated count / batch-181/182/183
// owned natural-gated family (ops 303/304/305 on the nat gate).
#define DOC_IMAGE_BG_NAT_COUNT 300u
#define DOC_IMAGE_BG_NAT_NAT_BYTES 301u
#define DOC_IMAGE_BG_NAT_DEC_BYTES 302u
#define DOC_IMAGE_OWNED_NAT_COUNT 303u
#define DOC_IMAGE_OWNED_NAT_NAT_BYTES 304u
#define DOC_IMAGE_OWNED_NAT_DEC_BYTES 305u

// Batch-184 background both-gated count (op 306).
#define DOC_IMAGE_BG_BOTH_COUNT 306u

// Batch-187 owned both-gated count (op 309, partition parent).
#define DOC_IMAGE_OWNED_BOTH_COUNT 309u

// Batch-188 owned both-gated natural bytes (op 310).
#define DOC_IMAGE_OWNED_BOTH_NAT_BYTES 310u
// Batch-189 owned both-gated decoded bytes (op 311, partition parent).
#define DOC_IMAGE_OWNED_BOTH_DEC_BYTES 311u

// Batch-190 failed background both-gated count (op 312, owner twin).
#define DOC_IMAGE_FAILED_BG_BOTH_COUNT 312u
// Batch-191 failed background both-gated natural bytes (op 313, owner twin).
#define DOC_IMAGE_FAILED_BG_BOTH_NAT_BYTES 313u
// Batch-192 failed background both-gated decoded bytes (op 314, owner twin).
#define DOC_IMAGE_FAILED_BG_BOTH_DEC_BYTES 314u

// Batch-193 failed owned both-gated count (op 315, charge twin).
#define DOC_IMAGE_FAILED_OWNED_BOTH_COUNT 315u

// Batch-194 failed owned both-gated natural bytes (op 316, charge twin).
#define DOC_IMAGE_FAILED_OWNED_BOTH_NAT_BYTES 316u

// Batch-195 failed owned both-gated decoded bytes (op 317, partition twin).
#define DOC_IMAGE_FAILED_OWNED_BOTH_DEC_BYTES 317u

// Batch-197 unfailed owned both-gated natural bytes (op 319, charge twin).
#define DOC_IMAGE_UNFAILED_OWNED_BOTH_NAT_BYTES 319u

// Batch-198 unfailed owned both-gated decoded bytes.
#define DOC_IMAGE_UNFAILED_OWNED_BOTH_DEC_BYTES 320u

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

// Probe-verified fixtures (raw/probe-batch198.c): page bg idx2,
// chrome bg idx1; fresh cores page 1589 / chrome 1494.
static const char kPageHtml[] =
    "<!doctype html><html><head><title>page-bg320</title>"
    "<style>body{background-image:url(bg320.png)}</style></head><body>"
    "<p id=pageone>hi</p><img src=page320.png><img src=page2-320.png>"
    "</body></html>";
static const char kChromeHtml[] =
    "<!doctype html><html><head><title>chrome-bg320</title>"
    "<style>body{background-image:url(cbg320.png)}</style></head><body>"
    "<p id=chromex>z</p><img src=chrome320.png>"
    "</body></html>";

static const char kPageTitle[] = "page-bg320";
static const char kChromeTitle[] = "chrome-bg320";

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

static uint64_t dec_bytes_of(uint32_t doc_id, uint32_t i) {
    return hokka_doc_state_op(DOC_IMAGE_DEC_W, doc_id, i, 0, 0) *
           hokka_doc_state_op(DOC_IMAGE_DEC_H, doc_id, i, 0, 0) * 4ULL;
}

// Unfailed owned both-gated decoded bytes by per-record scan — cross-check of op 320.
static uint64_t unfailed_owned_both_dec_scan(uint32_t doc_id) {
    uint64_t n = hokka_doc_state_op(DOC_IMAGE_COUNT, doc_id, 0, 0, 0);
    uint64_t sum = 0;
    for (uint64_t i = 0; i < n; i++) {
        if (hokka_doc_state_op(DOC_IMAGE_FAILED, doc_id, (uint32_t)i, 0, 0) == 0 &&
            hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, doc_id, (uint32_t)i, 0, 0)
                != NONE_U32_WORD &&
            hokka_doc_state_op(DOC_IMAGE_NAT_W, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_NAT_H, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_DEC_W, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_DEC_H, doc_id, (uint32_t)i, 0, 0) != 0) {
            sum += dec_bytes_of(doc_id, (uint32_t)i);
        }
    }
    return sum;
}

// Failed owned both-gated decoded bytes by per-record scan — partition twin
// vs op 311 (op 320 + this scan == op 311).
static uint64_t failed_owned_both_dec_scan(uint32_t doc_id) {
    uint64_t n = hokka_doc_state_op(DOC_IMAGE_COUNT, doc_id, 0, 0, 0);
    uint64_t sum = 0;
    for (uint64_t i = 0; i < n; i++) {
        if (hokka_doc_state_op(DOC_IMAGE_FAILED, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, doc_id, (uint32_t)i, 0, 0)
                != NONE_U32_WORD &&
            hokka_doc_state_op(DOC_IMAGE_NAT_W, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_NAT_H, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_DEC_W, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_DEC_H, doc_id, (uint32_t)i, 0, 0) != 0) {
            sum += dec_bytes_of(doc_id, (uint32_t)i);
        }
    }
    return sum;
}

// Unfailed background both-gated decoded bytes by per-record scan — partition twin
// vs op 263 (op 320 + this scan == op 263).
static uint64_t unfailed_bg_both_dec_scan(uint32_t doc_id) {
    uint64_t n = hokka_doc_state_op(DOC_IMAGE_COUNT, doc_id, 0, 0, 0);
    uint64_t sum = 0;
    for (uint64_t i = 0; i < n; i++) {
        if (hokka_doc_state_op(DOC_IMAGE_FAILED, doc_id, (uint32_t)i, 0, 0) == 0 &&
            hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, doc_id, (uint32_t)i, 0, 0)
                == NONE_U32_WORD &&
            hokka_doc_state_op(DOC_IMAGE_NAT_W, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_NAT_H, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_DEC_W, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_DEC_H, doc_id, (uint32_t)i, 0, 0) != 0) {
            sum += dec_bytes_of(doc_id, (uint32_t)i);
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

    // 1. Fresh loads: op 320 0/0 (no record at both dims), op 253 0/0,
    //    op 288 1/1, op 291 2/1, op 118 NONE on bg only, fused cores 3083/1494.
    {
        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) +
                  failed_owned_both_dec_scan(DOC_PAGE) ==
                  hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  unfailed_owned_both_dec_scan(DOC_PAGE),
              "fresh loads: op 311 page 0 / chrome 0 (no both dims yet), op 253 pinned 0/0, partition 0+0==0");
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
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "op 320 identical from chrome selection (fresh figures)");
        (void)hokka_doc_select(DOC_PAGE);
        check(slice_equals_str(DOC_TEXT_TITLE, DOC_PAGE, kPageTitle) &&
              slice_equals_str(DOC_TEXT_TITLE, DOC_CHROME, kChromeTitle) &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "op 320 identical from page selection (selection-independent)");
    }

    // 3. Owned adopted stamp: op 320 climbs to 160, op 253 climbs to 1.
    {
        stamp_image(DOC_PAGE, 0, 0, 7, 20, 10, 5, 8);
        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) +
                  failed_owned_both_dec_scan(DOC_PAGE) ==
                  hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  unfailed_owned_both_dec_scan(DOC_PAGE),
              "page idx0 owned adopted img7 nat20x10 dec5x8: op 320 page 160 (unfailed owned record weighs here), op 253 pinned 1, partition 160+0==160");
    }

    // 4. Owned failed stamp: op 320 holds at 160, op 253 climbs to 2 (NO failed term on parent).
    {
        stamp_image(DOC_PAGE, 1, 1, 9, 5, 5, 3, 7);
        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) +
                  unfailed_bg_both_dec_scan(DOC_PAGE) ==
                  hokka_doc_state_op(DOC_IMAGE_UNFAILED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  unfailed_owned_both_dec_scan(DOC_PAGE),
              "page idx1 owned failed img9 nat5x5 dec3x7: op 320 page 160 still (failed owned record never weighs here; op 311 holds at 244, op 317 weighs 84), op 253 pinned 2, op 211 pinned 1, partitions 160+84==244 / 160+0==160");
    }

    // 5. Background stamp (failed, img 0): op 320 holds at 160 (ownerless record
    //    never weighs here), op 253 to 3, op 289/290/294/295/296/300 climb beside it.
    {
        stamp_image(DOC_PAGE, 2, 1, 0, 9, 1, 2, 3);
        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 3 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 936 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 268 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 136 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 108 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BG_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 24 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BG_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) +
                  unfailed_bg_both_dec_scan(DOC_PAGE) ==
                  hokka_doc_state_op(DOC_IMAGE_UNFAILED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) +
                  failed_owned_both_dec_scan(DOC_PAGE) ==
                  hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) &&
              hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, DOC_PAGE, 2, 0, 0) == NONE_U32_WORD,
              "page idx2 bg failed img0 nat9x1 dec2x3: op 320 page 160 still (ownerless record never weighs here), op 253 pinned 3, partitions 160+84==244 / 160+0==160");
    }

    // 6. Pinning restamps: owned img0 (holds at 160), bg adopted img77 (holds
    //    at 160), bg dec_w 0 / dec_h 0 / nat_w 0 / nat_h 0 (hold at 160 — the
    //    ownerless gate), bg restored (holds), owned idx0 dec_w 0 failed
    //    (falls to 0, the dec gate drops the re-stamp; op 297 falls to 1),
    //    owned dec_h 0 adopted (holds at 0), owned restored, owned nat_w 0
    //    failed (falls to 0, the nat gate drops the re-stamp), owned nat_h 0
    //    adopted (holds at 0), owned restored, then the failed-owned idx1
    //    dec/nat zero restamps (hold at 160 — the gates drop the failed
    //    record itself, which never weighed here) + restores.
    {
        stamp_image(DOC_PAGE, 1, 1, 0, 5, 5, 3, 7);
        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 3 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) +
                  failed_owned_both_dec_scan(DOC_PAGE) ==
                  hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0),
              "page idx1 restamped img0: op 320 page 160 still (img_id stamps move nothing here), partition 160+84==244");
        stamp_image(DOC_PAGE, 2, 0, 77, 9, 1, 2, 3);
        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 3 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BG_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BG_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) +
                  unfailed_bg_both_dec_scan(DOC_PAGE) ==
                  hokka_doc_state_op(DOC_IMAGE_UNFAILED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) +
                  failed_owned_both_dec_scan(DOC_PAGE) ==
                  hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0),
              "page idx2 bg adopted img77 not-failed: op 320 page 160 still (bg stamp moves nothing here; op 311 holds at 244), partitions 160+84==244 / 160+24==184");
        stamp_image(DOC_PAGE, 2, 1, 0, 9, 1, 0, 3);
        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) +
                  failed_owned_both_dec_scan(DOC_PAGE) ==
                  hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0),
              "page idx2 bg failed img0 nat9x1 dec0x3: op 320 page 160 still (ownerless record never weighs here; op 300 holds at 1 beside it, op 294 falls), partition 160+84==244");
        stamp_image(DOC_PAGE, 2, 1, 0, 9, 1, 2, 0);
        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  unfailed_owned_both_dec_scan(DOC_PAGE),
              "page idx2 bg failed img0 nat9x1 dec2x0: op 320 page 160 still (ownerless record never weighs here; op 300 holds at 1)");
        stamp_image(DOC_PAGE, 2, 1, 0, 0, 1, 2, 3);
        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) +
                  failed_owned_both_dec_scan(DOC_PAGE) ==
                  hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0),
              "page idx2 bg failed img0 nat0x1 dec2x3: op 320 page 160 still (ownerless record never weighs here; op 288 holds at 1, op 294 holds at 1), partition 160+84==244");
        stamp_image(DOC_PAGE, 2, 1, 0, 9, 0, 2, 3);
        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  unfailed_owned_both_dec_scan(DOC_PAGE),
              "page idx2 bg failed img0 nat9x0 dec2x3: op 320 page 160 still (ownerless record never weighs here)");
        stamp_image(DOC_PAGE, 2, 1, 0, 9, 1, 2, 3);
        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 3 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 936 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) +
                  failed_owned_both_dec_scan(DOC_PAGE) ==
                  hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0),
              "page idx2 bg restored nat9x1 dec2x3: op 320 page 160 still, op 289 pinned 36");
        stamp_image(DOC_PAGE, 0, 1, 7, 20, 10, 0, 8);
        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 136 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 108 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) +
                  failed_owned_both_dec_scan(DOC_PAGE) ==
                  hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0),
              "page idx0 owned img7 nat20x10 dec0x8: op 320 page 0 (dec gate drops the failed re-stamp here; op 311 falls to 84 beside it), partitions 0+84==84 / 0+0==0");
        stamp_image(DOC_PAGE, 0, 0, 7, 20, 10, 5, 0);
        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  unfailed_owned_both_dec_scan(DOC_PAGE),
              "page idx0 owned img7 nat20x10 dec5x0: op 320 page 0 still (adopted re-stamp drops the owned record here; op 311 holds at 84)");
        stamp_image(DOC_PAGE, 0, 0, 7, 20, 10, 5, 8);
        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 3 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_COUNT, DOC_PAGE, 0, 0, 0) == 2,
              "page idx0 owned restored nat20x10 dec5x8: op 320 page 160 restored (unfailed owned record weighs here)");
        stamp_image(DOC_PAGE, 0, 1, 7, 0, 10, 5, 8);
        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) +
                  failed_owned_both_dec_scan(DOC_PAGE) ==
                  hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0),
              "page idx0 owned img7 nat0x10 dec5x8: op 320 page 0 (nat gate drops the failed re-stamp here; op 311 falls to 84 beside it)");
        stamp_image(DOC_PAGE, 0, 0, 7, 20, 0, 5, 8);
        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  unfailed_owned_both_dec_scan(DOC_PAGE),
              "page idx0 owned img7 nat20x0 dec5x8: op 320 page 0 still (adopted re-stamp drops the owned record here; op 311 holds at 84)");
        stamp_image(DOC_PAGE, 0, 0, 7, 20, 10, 5, 8);
        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 3 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900,
              "page idx0 owned restored2 nat20x10 dec5x8: op 320 page 160 restored, op 253 pinned 3");
        stamp_image(DOC_PAGE, 1, 1, 9, 5, 5, 0, 7);
        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 24 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 836 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 184 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) +
                  failed_owned_both_dec_scan(DOC_PAGE) ==
                  hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0),
              "page idx1 owned failed img9 nat5x5 dec0x7: op 320 page 160 still (dec gate drops the failed record itself, which never weighed here; op 304 holds at 900 beside it), partitions 160+0==160 / 160+0==160");
        stamp_image(DOC_PAGE, 1, 1, 9, 5, 5, 3, 0);
        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  unfailed_owned_both_dec_scan(DOC_PAGE),
              "page idx1 owned failed img9 nat5x5 dec3x0: op 320 page 160 still (dec_h gate drops the failed record itself, which never weighed here; op 304 holds at 900)");
        stamp_image(DOC_PAGE, 1, 1, 9, 5, 5, 3, 7);
        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 3 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) +
                  failed_owned_both_dec_scan(DOC_PAGE) ==
                  hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0),
              "page idx1 owned failed restored nat5x5 dec3x7: op 320 page 160 still, partition 160+84==244");
        stamp_image(DOC_PAGE, 1, 1, 9, 0, 5, 3, 7);
        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 24 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) +
                  failed_owned_both_dec_scan(DOC_PAGE) ==
                  hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0),
              "page idx1 owned failed img9 nat0x5 dec3x7: op 320 page 160 still (nat gate drops the failed record itself, which never weighed here), partitions 160+0==160 / 160+0==160");
        stamp_image(DOC_PAGE, 1, 1, 9, 5, 0, 3, 7);
        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  unfailed_owned_both_dec_scan(DOC_PAGE),
              "page idx1 owned failed img9 nat5x0 dec3x7: op 320 page 160 still (nat_h gate drops the failed record itself, which never weighed here)");
        stamp_image(DOC_PAGE, 1, 1, 9, 5, 5, 3, 7);
        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 3 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) +
                  unfailed_bg_both_dec_scan(DOC_PAGE) ==
                  hokka_doc_state_op(DOC_IMAGE_UNFAILED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0),
              "page idx1 owned failed restored2 nat5x5 dec3x7: op 320 page 160 still, partitions 160+84==244 / 160+0==160");
    }

    // 7. Chrome stamps: owned failed + bg not-failed.
    {
        stamp_image(DOC_CHROME, 0, 1, 11, 4, 4, 2, 6);
        stamp_image(DOC_CHROME, 1, 0, 0, 6, 3, 2, 1);
        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BG_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BG_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) +
                  unfailed_bg_both_dec_scan(DOC_CHROME) ==
                  hokka_doc_state_op(DOC_IMAGE_UNFAILED_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 136 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 56 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 72 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 8 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) +
                  failed_owned_both_dec_scan(DOC_CHROME) ==
                  hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) +
                  failed_owned_both_dec_scan(DOC_PAGE) ==
                  hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0),
              "chrome idx0 failed img11 nat4x4 dec2x6 + idx1 bg not-failed img0 nat6x3 dec2x1: op 320 chrome 0 (failed owned record never weighs here; op 311 holds at 48, op 317 weighs 48) / page 160 still, partitions 0+48==48 / 0+8==8 chrome");
        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, DOC_CHROME, 1, 0, 0) == NONE_U32_WORD &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) ==
                  unfailed_owned_both_dec_scan(DOC_CHROME),
              "chrome stamps: op 253 pinned 2, op 118 NONE_U32 on chrome idx1 still");
    }

    // 8. Out-of-range stamp moves nothing; far args ignored.
    {
        stamp_image(DOC_PAGE, 99, 1, 3, 8, 8, 8, 8);
        const uint64_t page_bg_both = hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0);
        const uint64_t chrome_bg_both = hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0);
        check(page_bg_both == 160 && chrome_bg_both == 0 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 4242u, 7u, 99ULL) == page_bg_both &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_BOTH_DEC_BYTES, DOC_CHROME, 4242u, 7u, 99ULL) == chrome_bg_both &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_BOTH_DEC_BYTES, DOC_UNKNOWN, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 4242u, 7u, 99ULL) == 3,
              "out-of-range stamp moves nothing; op 320 ignores arg1/arg2/arg_bytes (160/0); unknown doc answers 0");
    }

    // 9. Lifecycle: routed reset clears page only; reload restamps fresh.
    {
        check(hokka_doc_lifecycle_op(LIFE_RESET, DOC_PAGE, 0, 0, 0) == 1,
              "routed reset of page document returns 1 (setup)");
        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_CHROME, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, DOC_CHROME, 1, 0, 0) == NONE_U32_WORD,
              "page reset: op 320 page 0 (records cleared outright), chrome 0 still (failed owned record never weighed here); closed-document op 118 answers 0 not NONE_U32");
        (void)hokka_doc_select(DOC_PAGE);
        (void)legacy_load(kPageHtml, 800.0f);
        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE, 0, 0, 0) == 3 &&
              hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, DOC_PAGE, 2, 0, 0) == NONE_U32_WORD &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) +
                  failed_owned_both_dec_scan(DOC_PAGE) ==
                  hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0),
              "page reload: op 320 page 0 restored (records re-registered unstamped at load), partitions 0+0==0 / 0+0==0");
    }

    // 10. Pure-read control.
    {
        const uint64_t page_now = hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0);
        const uint64_t chrome_now = hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0);
        (void)hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0);
        (void)hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0);
        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == page_now &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == chrome_now &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) != 0 &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) != 0 &&
              page_nodes0 != 0 && chrome_nodes0 != 0,
              "pure-read control: repeated op 320 reads move nothing");
    }

    printf("RESULT %s\n", g_fail ? "FAIL" : "PASS");
    return g_fail ? 1 : 0;
}
