// ============================================================================
// judges/multidoc/totalbothd_route_doc_test.c — the per-document
//            TOTAL both-dims DECODED image BYTES resolve in the
//            named document (batch 133)
// ============================================================================
//
// WHY
//   #206 stage 1: every earlier batch routed a named-document read of
//   some per-document state, but the TOTAL both-dims decoded image
//   BYTES (every record at nonzero natural AND decoded dims weighed
//   at decoded dims) has no aggregate read on the batch-16 numeric
//   multiplex. Batches 90-132 filled the gated image-ledger matrix:
//   the adopted gate (img_id+nat, ops 194/209/212/213/230/231), the
//   failed gate (ops 211/214/215/216/217/232/233/234/235/236/237/241),
//   the failed-with-img_id family (ops 222-229/238-240/242), the
//   failed∩adopted intersection (ops 218-221), the with-img_id
//   family (ops 243-248: img_id-only, then img_id+decoded-dims, each
//   charging count/natural/decoded), the ungated totals (ops
//   249-254: natural bytes, decoded bytes, decoded count, natural
//   count, both-dims count, both-dims natural bytes) — but a host
//   auditing image adoption can weigh the adopted both-dims
//   records at decoded dims (op 231 — an img_id-0 record falls
//   out there while standing here at 184 total — the img_id
//   separation), weigh the failed-with-img_id both-dims records
//   at decoded dims (op 229 — an adopted not-failed record weighs
//   here at once at 160 while op 229 stands at 0 — the failed
//   separation, inverted), weigh the failed both-dims records at
//   decoded dims (op 234 — the same adopted record weighs here
//   at 160 while op 234 stands at 0 — the failed separation,
//   inverted), weigh ALL records at decoded dims (op 250 — the
//   nat separation: a record at nat_w 0 still weighs there at
//   244 total while falling here to 160; the dec separation
//   rides the gate, not the product — a record at dec_w 0
//   charges a zero term under op 250 while dropping here
//   outright), weigh the records standing at both dims at
//   NATURAL dims (op 254 — the charge separation: the same idx 0
//   stamp weighs 160 here while weighing 800 there), count ALL
//   records at both dims (op 253 — the count/charge separation:
//   the same stamps count 1 there while weighing 160 here) and
//   weigh the with-img_id records at decoded dims under the
//   img_id+dec gate (op 248 — the img_id separation: the img_id-0
//   record weighing here at 184 stands at 160 there; the nat
//   separation rides the gate, not the product — a record at
//   nat_w 0 still weighs its decoded bytes there in full at 244
//   while falling here to 160) yet never how many decoded bytes
//   the records standing at BOTH dims weigh under no gate term,
//   because op 231 demands an img_id, op 229 demands the failed
//   term and an img_id, op 234 demands the failed term, op 248
//   demands an img_id and drops the nat terms, op 250 drops the
//   nat and dec terms, op 253 counts records instead of charging
//   bytes, and op 254 charges natural dims instead of decoded
//   dims. The figure rides the batch-16 numeric document-state
//   multiplex as one new op (no new export, no widening of any
//   pinned op, no signature change), keyed by nothing
//   (arg1/arg2/arg_bytes unused — the op-92/op-190 precedent):
//       numeric op 255 -> the TOTAL both-dims decoded image
//                         BYTES of the document `doc_id` names
//                         (records with nat_w, nat_h, dec_w and
//                         dec_h all nonzero, each charging
//                         dec_w*dec_h*4 — NO failed term, NO
//                         img_id term; the both-dims
//                         decoded-bytes sum of the ungated
//                         family, exactly as batch-132 op 254
//                         twins batch-127 op 249 on the charge
//                         inside the ungated family and op 255
//                         twins op 254 on the charge, and as
//                         ops 231/234 charge decoded bytes on
//                         their both-dims gates)
//   Numeric op 255 is the next free slot after numeric op 254
//   (total both-dims natural-image bytes, batch 132);
//   numeric ops 0-254 keep their exact semantics (pinned here
//   for ops
//   0/5/19/112/113/114/115/116/117/194/208/209/211/212/213/214/215/216/217/218/219/220/221/222/223/224/225/226/227/228/229/230/231/232/233/234/235/236/237/238/239/240/241/242/243/244/245/246/247/248/249/250/251/252/253/254).
//   The read is PURE (never a decode, restamp, format, or dirty
//   stamp — op 255 charges both-dims-nonzero records exactly
//   as ops 113/114/115/116 report them (the img_id/failed words
//   ops 112/117 report pin the separations); probe-verified): a
//   record at `img_id` 0 still weighs here while falling out of
//   ops 231/248 (the img_id separation pinned below), a record
//   at `nat_w` 0 falls here dropping the whole record while
//   op 250 still weighs it (the nat separation pinned below), a
//   record at `dec_w` 0 falls here dropping the whole record
//   (the dec separation rides the gate, not the product —
//   charging a zero term under op 250 likewise), and an adopted
//   not-failed record weighs here at once while ops
//   211/216/217/227/229/234 stand at 0 (the failed separation,
//   inverted, pinned below). No `failed`/`img_id` term here: an
//   adopted not-failed record weighs at once at 160 (pinned
//   below).
//   Lifecycle (probe-verified,
//   docs/evidence/issue-206/raw/probe-batch133.c/.log):
//   `hokka_image_set_meta_decoded` (routed image op 4) stamps
//   fresh records at load (img_id/nat/dec all 0, failed 0), so
//   op 255 answers 0 on a fresh load; a stamp/restamp moves it
//   in the stamped document only; `dom_reset` clears `images`
//   outright, so a closed document answers gated 0 and only an
//   explicit reload restamps fresh records in that document.
//
// WHAT
//   Loads disjoint fixtures side by side (page: p + two <img> —
//   two unadopted records; chrome: p + one <img> — one unadopted
//   record; probe-verified in raw/probe-batch133.c/.log), then
//   requires, from EITHER selection:
//   - fresh-load pin: no record stamped into yet, op 255 answers
//     0 in BOTH documents (op 211/217 words 0, failed words
//     0, image counts op 5 == 2/1), and op 19 fuses the two
//     cores exactly as pinned (page core op 208 == 1374, chrome
//     == 1276, fused 2650/1276);
//   - selection independence: each document's own title (text
//     op 0) names only itself; op 255 reads identically from
//     either selection;
//   - identity-overlap binding: routed image op 4 stamps page
//     idx 0 adopted not-failed nat 20x10 dec 5x8 (img 7) ->
//     op 255 page 160 at once (NO failed/img_id gate here; every
//     record at nonzero natural AND decoded dims weighed at
//     decoded dims) while op 231 pinned 160 (pinned overlap —
//     a gated sum repeats it here and a failed-gated sum
//     repeats op 234's 0 here; the img_id/nat separations
//     below separate them) and op 211/216/217/227/229/234
//     pinned 0/0/0/0/0/0, op 253 pinned 1 (count/charge
//     separation), op 254 pinned 800 (charge separation),
//     op 250 pinned 160 (charge overlap);
//     chrome pinned at 0;
//   - gate-separation binding: page idx 1 failed nat 5x5
//     dec 3x7 (img 9) -> op 255 page 244 with
//     op 231 pinned at 244, op 234 pinned 84; idx 1 restamped
//     failed img 0 nat 9x1 dec 2x3 -> op 255 page 184 (the
//     img_id-0 record still weighs here at 24 — NO img_id
//     term; the adopted idx 0 stands at nat 20x10 dec 5x8)
//     with op 231 pinned 160 and op 248 pinned 160 — the
//     img_id separation; idx 1 restamped failed img 4 nat
//     0x5 dec 3x7 -> op 255 page 160 (idx 1 drops here by the
//     nat terms themselves; the adopted idx 0 stands at both
//     dims) while op 250 pinned 244 — the nat separation;
//     nat 5x0 likewise; idx 1 restamped failed nat 5x5
//     dec 0x9 -> op 255 page 160 (idx 1 drops here by the dec
//     terms themselves; the adopted idx 0 stands at both
//     dims) with op 250 pinned 160 and op 253 pinned 1 — the
//     dec separation rides the gate, not the product; dec 3x0
//     likewise;
//   - restamp-failed mirror: page idx 0 restamped to failed
//     (img 7 kept, nat 20x10 dec 5x8) -> op 255 page 160
//     (the failed toggle moves nothing here — NO failed term;
//     idx 0 stands at both dims, idx 1 drops behind dec_h 0)
//     with op 211 pinned 2 and op 229/234 pinned 160/160
//     (pinned overlap);
//   - chrome mirror + out-of-range refusal + pure-read control:
//     chrome idx 0 stamped failed nat 4x4 dec 2x6 (img 11) ->
//     op 255 chrome 48, page pinned exactly at 160; an
//     out-of-range stamp (idx 99) moves nothing; from EITHER
//     selection both documents answer their standing figures
//     (page 160, chrome 48); repeated reads (and a far-arg read)
//     move no image/node count, no accounted byte (op 19 both
//     selections + op 208 both documents), and no out_buf byte
//     (text op 50);
//   - reset pin: the routed lifecycle reset closes the NAMED
//     document only — op 255 falls to 0 there (the image records
//     cleared), chrome pins exactly at 48 (op 255); a reload
//     restamps only that document (fresh unadopted records: ops
//     211 and op 237 back to 0, chrome pinned);
//   - legacy pin: numeric ops 5/19/112/113/114/115/116/117/194/
//     208/209/211/212/213/214/215/216/217/218/219/220/221/222/223/224/225/226/227/228/229/230/231/232/233/234/235/236/237/238/239/240/241/242/243/244/245/246/247/248/249/250/251/252/253/254/255
//     and text op 0 stand untouched; op 19 decomposes on the
//     final standing figures (page selection: op19 = op208(page)
//     + op208(chrome), no tabs registered in this judge; chrome
//     selection: op19 = op208(chrome)) and the selection-bound
//     `hokka_ledger_total_bytes` keeps exactly those fused
//     semantics under each selection (pinned); unknown doc_id /
//     unknown op (999) answer 0 and mutate nothing;
//     arg1/arg2/arg_bytes are IGNORED (far-out-of-range args
//     still answer the standing figures); no `__hk_*` prim
//     exposes `hokka_doc_state_op` (grep-verified in
//     host/js_prims.c, #19).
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

// Batch-18 routed lifecycle op used here: reset (numeric).
#define LIFE_RESET 0u

// Batch-16/55/87/90/91/92/93/94/95/96/97/98/99/100/101 pinned reads
// re-pinned here (legacy pin leg): 0 nodes, 5 images, 19 ledger
// total (fused), 112 img_id, 113/114 nat dims, 115/116 decoded
// dims, 117 failed word, 194 adopted (natural) image bytes, 208
// gated core total, 209 adopted-image count, 211 failed-image
// count, 212 decoded-image bytes, 213 decoded-image count, 214
// failed nat bytes, 215 failed dec bytes, 216 failed dec count,
// 217 failed nat count, 218 failed∩adopted count, 219
// failed∩adopted dec count, 220 failed∩adopted nat bytes, 221
// failed∩adopted dec bytes, 222 failed-id count, 223
// failed-id dec count.
#define DOC_NODE_COUNT     0u
#define DOC_IMAGE_COUNT    5u
#define DOC_LEDGER_TOTAL   19u
#define DOC_IMAGE_ID       112u
#define DOC_IMAGE_NAT_W    113u
#define DOC_IMAGE_NAT_H    114u
#define DOC_IMAGE_DEC_W    115u
#define DOC_IMAGE_DEC_H    116u
#define DOC_IMAGE_FAILED           117u
#define DOC_LEDGER_IMAGE           194u
#define DOC_LEDGER_CORE            208u
#define DOC_LEDGER_ADOPTED         209u
#define DOC_IMAGE_FAILED_N         211u
#define DOC_IMAGE_DECODED_BYTES    212u
#define DOC_IMAGE_DECODED_COUNT    213u
#define DOC_IMAGE_FAILED_NAT_BYTES 214u
#define DOC_IMAGE_FAILED_DEC_BYTES 215u
#define DOC_IMAGE_FAILED_DEC_COUNT 216u
#define DOC_IMAGE_FAILED_NAT_COUNT 217u
#define DOC_IMAGE_FAILED_ADOPTED_COUNT      218u
#define DOC_IMAGE_FAILED_ADOPTED_DEC_COUNT  219u
#define DOC_IMAGE_FAILED_ADOPTED_NAT_BYTES  220u
#define DOC_IMAGE_FAILED_ADOPTED_DEC_BYTES  221u

// Batch-100 failed-with-img_id image count (pinned predecessor).
#define DOC_IMAGE_FAILED_ID_COUNT 222u

// Batch-101 failed-with-img_id decoded-image count (pinned
// predecessor in this judge).
#define DOC_IMAGE_FAILED_ID_DEC_COUNT 223u

// Batch-102 failed-with-img_id decoded-image bytes (pinned
// predecessor in this judge).
#define DOC_IMAGE_FAILED_ID_DEC_BYTES 224u

// Batch-103 failed-with-img_id natural-image bytes (pinned
// predecessor in this judge).
#define DOC_IMAGE_FAILED_ID_NAT_BYTES 225u

// Batch-104 failed-with-img_id natural-image count.
#define DOC_IMAGE_FAILED_ID_NAT_COUNT 226u

// Batch-105 failed-with-img_id both-dims image count (pinned
// predecessor in this judge).
#define DOC_IMAGE_FAILED_ID_BOTH_COUNT 227u

// Batch-106 failed-with-img_id both-dims natural-image bytes.
#define DOC_IMAGE_FAILED_ID_BOTH_NAT_BYTES 228u

// Batch-107 failed-with-img_id both-dims decoded-image bytes.
#define DOC_IMAGE_FAILED_ID_BOTH_DEC_BYTES 229u

// Batch-108 adopted both-dims natural-image bytes.
#define DOC_IMAGE_ADOPTED_BOTH_NAT_BYTES 230u

// Batch-109 adopted both-dims decoded-image bytes.
#define DOC_IMAGE_ADOPTED_BOTH_DEC_BYTES 231u

// Batch-110 failed both-dims image count.
#define DOC_IMAGE_FAILED_BOTH_COUNT 232u

// Batch-111 failed both-dims natural-image bytes.
#define DOC_IMAGE_FAILED_BOTH_NAT_BYTES 233u

// Batch-112 failed both-dims decoded-image bytes.
#define DOC_IMAGE_FAILED_BOTH_DEC_BYTES 234u

// Batch-113 failed decoded-gated natural-image bytes.
#define DOC_IMAGE_FAILED_DEC_NAT_BYTES 235u

// Batch-114 failed decoded-gated decoded-image bytes (pinned
// predecessor in this judge).
#define DOC_IMAGE_FAILED_DEC_DEC_BYTES 236u

// Batch-115 failed natural-gated decoded-image bytes (pinned
// predecessor in this judge).
#define DOC_IMAGE_FAILED_NAT_DEC_BYTES 237u

// Batch-116 failed-with-img_id decoded-gated natural-image bytes
// (pinned predecessor in this judge).
#define DOC_IMAGE_FAILED_ID_DEC_NAT_BYTES 238u

// Batch-117 failed-with-img_id decoded-gated decoded-image bytes
// (pinned predecessor in this judge).
#define DOC_IMAGE_FAILED_ID_DEC_DEC_BYTES 239u

// Batch-118 failed-with-img_id natural-gated decoded-image bytes
// (pinned predecessor in this judge).
#define DOC_IMAGE_FAILED_ID_NAT_DEC_BYTES 240u

// Batch-119 failed natural-gated natural-image bytes
// (pinned predecessor in this judge).
#define DOC_IMAGE_FAILED_NAT_NAT_BYTES 241u

// Batch-120 failed-with-img_id natural-gated natural-image bytes
// (pinned predecessor in this judge).
#define DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES 242u

// Batch-121 with-img_id image record count (pinned predecessor
// in this judge).
#define DOC_IMAGE_ID_COUNT 243u

// Batch-122 with-img_id natural-image bytes (pinned predecessor
// in this judge).
#define DOC_IMAGE_ID_NAT_BYTES 244u

// Batch-124 with-img_id decoded-image count (pinned predecessor
// in this judge).
#define DOC_IMAGE_ID_DEC_COUNT 246u

// Batch-123 with-img_id decoded-image bytes (pinned predecessor
// in this judge).
#define DOC_IMAGE_ID_DEC_BYTES 245u

// Batch-125 with-img_id decoded-gated natural-image bytes.
// (pinned predecessor in this judge).
#define DOC_IMAGE_ID_DEC_NAT_BYTES 247u

// Batch-126 with-img_id decoded-gated decoded-image bytes.
// (pinned predecessor in this judge).
#define DOC_IMAGE_ID_DEC_DEC_BYTES 248u

// Batch-127 total natural-image bytes (ungated).
// (pinned predecessor in this judge).
#define DOC_IMAGE_TOTAL_NAT_BYTES 249u

// Batch-128 total decoded-image bytes (ungated).
// (pinned predecessor in this judge).
#define DOC_IMAGE_TOTAL_DEC_BYTES 250u

// Batch-129 total decoded-image count (ungated).
// (pinned predecessor in this judge).
#define DOC_IMAGE_TOTAL_DEC_COUNT 251u

// Batch-130 total natural-image count (ungated).
// (pinned predecessor in this judge).
#define DOC_IMAGE_TOTAL_NAT_COUNT 252u

// Batch-131 total both-dims image count (ungated).
// (pinned predecessor in this judge).
#define DOC_IMAGE_TOTAL_BOTH_COUNT 253u

// Batch-132 total both-dims natural-image bytes (ungated).
// (pinned predecessor in this judge).
#define DOC_IMAGE_TOTAL_BOTH_NAT_BYTES 254u

// Batch-133 total both-dims decoded-image bytes (ungated).
#define DOC_IMAGE_TOTAL_BOTH_DEC_BYTES 255u

// Batch-28 routed image stamp used as fixture setup: op 4
// SET_META_DECODED_FULL_DIMS (arg1 = index bits 0..30 | failed
// flag bit 31, arg2 = nat_w<<16 | nat_h, arg_bytes = img_id<<32 |
// dec_w<<16 | dec_h).
#define IMAGE_OP_SET_META_DECODED_DIMS 4u

// Batch-16 text ops pinned here (title binding + purity legs).
#define DOC_TEXT_TITLE   0u
#define DOC_TEXT_OUT_BUF 50u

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

// Legacy load of `html` into the selected document at `width`
// (fixture setup only).
static uint32_t legacy_load(const char *html, float width) {
    hokka_doc_reset();
    return hokka_load_html(slice_of(html), width);
}

// True when text op `op`'s slice in `doc_id` (arg1 = 0)
// byte-equals `want`.
static int slice_equals_str(uint32_t op, uint32_t doc_id, const char *want) {
    int64_t len = -1;
    const uint8_t *slice =
        hokka_doc_state_op_text(op, doc_id, 0, slice_of(""), &len);
    size_t want_len = strlen(want);
    if (len < 0 || (size_t)len != want_len) { return 0; }
    if (want_len == 0) { return 1; }
    return slice && memcmp(slice, want, want_len) == 0;
}

// Length of text op `op`'s slice in `doc_id` (arg1 as given),
// or -1 on refusal.
static int64_t slice_len(uint32_t op, uint32_t doc_id, uint32_t arg1) {
    int64_t len = -1;
    (void)hokka_doc_state_op_text(op, doc_id, arg1, slice_of(""), &len);
    return len;
}

// Disjoint fixtures (probe-verified; raw/probe-batch133.c): page
// carries two <img> records, chrome one; neither carries a style
// or script. Every record stands unadopted (img_id/nat/dec 0)
// and unfailed at load. Titles page-totalbothd / chrome-totalbothd give
// fresh cores page 1374 / chrome 1276 (probe-batch133).
static const char kPageHtml[] =
    "<!doctype html><html><head><title>page-totalbothd</title></head><body>"
    "<p id=pageone>hi</p><img src=page255.png><img src=page2-255.png>"
    "</body></html>";
static const char kChromeHtml[] =
    "<!doctype html><html><head><title>chrome-totalbothd</title></head><body>"
    "<p id=chromex>z</p><img src=chrome255.png>"
    "</body></html>";

static const char kPageTitle[] = "page-totalbothd";
static const char kChromeTitle[] = "chrome-totalbothd";

// Probe-verified standing figures on these fixtures: fresh loads
// (no stamps) — page core 1374, chrome core 1276, page fused
// op 19 under page selection 2650 = 1374+1276, chrome 1276.
#define PAGE_CORE_FRESH    1374ULL
#define CHROME_CORE_FRESH  1276ULL

// arg1 packing for routed image op 4 (batch-28 idiom, copied here
// so this judge stays independent of the batch-28 judge).
static uint32_t dims_arg1(uint32_t idx, uint32_t failed) {
    return (failed ? 0x80000000u : 0u) | (idx & 0x7FFFFFFFu);
}

// Stamps image record `idx` of `doc_id` through routed image op 4:
// full img_id, nat/dec dims (16-bit fields), failed flag.
static void stamp_image(uint32_t doc_id, uint32_t idx, uint32_t failed,
                        uint32_t img_id, uint32_t nat_w, uint32_t nat_h,
                        uint32_t dec_w, uint32_t dec_h) {
    uint32_t arg2 = (nat_w << 16) | nat_h;
    uint64_t arg_bytes = ((uint64_t)img_id << 32) |
                         ((uint64_t)dec_w << 16) | dec_h;
    (void)hokka_image_op(IMAGE_OP_SET_META_DECODED_DIMS, doc_id,
                         dims_arg1(idx, failed), arg2, arg_bytes);
}

int main(int argc, char **argv) {
    goose_init(argc, argv);

    // Setup: disjoint fixtures side by side (legacy selection-bound
    // loads are fixture setup only; every read below is routed).
    (void)hokka_doc_select(DOC_PAGE);
    (void)legacy_load(kPageHtml, 800.0f);
    (void)hokka_doc_select(DOC_CHROME);
    (void)legacy_load(kChromeHtml, 1024.0f);
    (void)hokka_doc_select(DOC_PAGE);

    const uint64_t page_nodes = hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0);
    const uint64_t chrome_nodes = hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0);

    // 1. Fresh-load pin: no record stamped — op 237 answers 0 in
    //    both documents (op 221/220/219/218/217/216/211/209 and
    //    failed words 0, image counts 2/1), op 19 fuses the two
    //    cores with no other term (page 2650 = 1374+1276, chrome
    //    1276 — probe-verified), op 208 pins the cores.
    {
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 0,
              "fresh loads: op 222 answers 0 in both documents (no failed record carries an img_id)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_PAGE, 0, 0, 0) == 0,
              "fresh loads: op 223 answers 0 in both documents (no failed record carries an img_id at decoded dims)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0,
              "fresh loads: op 224 answers 0 in both documents (no failed record carries an img_id)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0,
              "fresh loads: op 225 answers 0 in both documents (no failed record carries an img_id)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 0,
              "fresh loads: op 226 answers 0 in both documents (no failed record carries an img_id at natural dims)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 0,
              "fresh loads: op 227 answers 0 in both documents (no failed record stands at both dims)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0,
              "fresh loads: op 228 answers 0 in both documents (no failed-with-img_id both-dims natural bytes)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0,
              "fresh loads: op 229 answers 0 in both documents (no failed-with-img_id both-dims decoded bytes)");
              check(hokka_doc_state_op(DOC_IMAGE_ADOPTED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
                    hokka_doc_state_op(DOC_IMAGE_ADOPTED_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0,
                    "fresh loads: op 230 answers 0 in both documents (no adopted record at both dims)");
                    check(hokka_doc_state_op(DOC_IMAGE_ADOPTED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
                          hokka_doc_state_op(DOC_IMAGE_ADOPTED_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0,
                          "fresh loads: op 231 answers 0 in both documents (no adopted record at both dims)");
                          check(hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
                                hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 0,
                                "fresh loads: op 232 answers 0 in both documents (no failed record at both dims)");
                                check(hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
                                      hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0,
                                      "fresh loads: op 233 answers 0 in both documents (no failed record at both dims)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "fresh loads: op 235 answers 0 in both documents (no failed record at both dims)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "fresh loads: op 235 answers 0 in both documents (no failed record stands decoded)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "fresh loads: op 236 answers 0 in both documents (no failed record stands decoded)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "fresh loads: op 237 answers 0 in both documents (no failed record stands natural)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "fresh loads: op 238 answers 0 in both documents (no failed-with-img_id record stands decoded)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "fresh loads: op 239 answers 0 in both documents (no failed-with-img_id record stands decoded)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "fresh loads: op 240 answers 0 in both documents (no failed-with-img_id record stands natural)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "fresh loads: op 241 answers 0 in both documents (no failed record stands natural)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "fresh loads: op 242 answers 0 in both documents (no failed-with-img_id record stands natural)");
        check(hokka_doc_state_op(DOC_IMAGE_ID_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_COUNT, DOC_CHROME, 0, 0, 0) == 0,
              "fresh loads: op 246 answers 0 in both documents (no record carries an img_id)");
        check(hokka_doc_state_op(DOC_IMAGE_ID_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0,
              "fresh loads: op 247 answers 0 in both documents (no record carries an img_id at decoded dims)");
        check(hokka_doc_state_op(DOC_IMAGE_ID_DEC_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "fresh loads: op 248 answers 0 in both documents (no record carries an img_id at decoded dims); op 249 answers 0 (no record stands stamped); op 250 answers 0; op 251 answers 0; op 252 answers 0; op 253 answers 0; op 254 answers 0; op 255 answers 0");

        check(hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_LEDGER_ADOPTED, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED, DOC_PAGE, 1, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED, DOC_CHROME, 0, 0, 0) == 0,
              "fresh loads: records unfailed/unadopted (ops 209/211 and failed words 0)");
        check(hokka_doc_state_op(DOC_LEDGER_CORE, DOC_PAGE, 0, 0, 0) == PAGE_CORE_FRESH &&
              hokka_doc_state_op(DOC_LEDGER_CORE, DOC_CHROME, 0, 0, 0) == CHROME_CORE_FRESH &&
              hokka_doc_state_op(DOC_LEDGER_TOTAL, DOC_PAGE, 0, 0, 0) ==
                  PAGE_CORE_FRESH + CHROME_CORE_FRESH &&
              hokka_doc_state_op(DOC_LEDGER_TOTAL, DOC_CHROME, 0, 0, 0) == CHROME_CORE_FRESH,
              "fresh loads: op 19 fuses the probe cores exactly (2650/1276)");
    }

    // 2. Selection independence: each document's own title names
    //    only itself; op 237 answers identically from either
    //    selection (here both still stand at 0 — the discriminating
    //    cross-selection reads ride leg 6 on nonzero figures).
    {
        (void)hokka_doc_select(DOC_CHROME);
        check(slice_equals_str(DOC_TEXT_TITLE, DOC_CHROME, kChromeTitle) &&
              slice_equals_str(DOC_TEXT_TITLE, DOC_PAGE, kPageTitle) &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_COUNT, DOC_PAGE, 0, 0, 0) == 0,
              "op 222 identical from chrome selection (fresh figures)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_COUNT, DOC_CHROME, 0, 0, 0) == 0,
              "op 223 identical from chrome selection (fresh figures)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0,
              "op 224 identical from chrome selection (fresh figures)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0,
              "op 225 identical from chrome selection (fresh figures)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 0,
              "op 226 identical from chrome selection (fresh figures)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 0,
              "op 227 identical from chrome selection (fresh figures)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0,
              "op 228 identical from chrome selection (fresh figures)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0,
              "op 229 identical from chrome selection (fresh figures)");
              check(hokka_doc_state_op(DOC_IMAGE_ADOPTED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
                    hokka_doc_state_op(DOC_IMAGE_ADOPTED_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0,
                    "op 230 identical from chrome selection (fresh figures)");
                    check(hokka_doc_state_op(DOC_IMAGE_ADOPTED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
                          hokka_doc_state_op(DOC_IMAGE_ADOPTED_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0,
                          "op 231 identical from chrome selection (fresh figures)");
                          check(hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
                                hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 0,
                                "op 232 identical from chrome selection (fresh figures)");
                                check(hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
                                      hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0,
                                      "op 233 identical from chrome selection (fresh figures)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "op 235 identical from chrome selection (fresh figures)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "op 235 identical from chrome selection (fresh figures)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "op 237 identical from chrome selection (fresh figures)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "op 238 identical from chrome selection (fresh figures)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "op 239 identical from chrome selection (fresh figures)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "op 240 identical from chrome selection (fresh figures)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "op 241 identical from chrome selection (fresh figures)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "op 242 identical from chrome selection (fresh figures)");
        check(hokka_doc_state_op(DOC_IMAGE_ID_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_COUNT, DOC_CHROME, 0, 0, 0) == 0,
              "op 246 identical from chrome selection (fresh figures)");
        check(hokka_doc_state_op(DOC_IMAGE_ID_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "op 247 identical from chrome selection (fresh figures)");
        check(hokka_doc_state_op(DOC_IMAGE_ID_DEC_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "op 248 identical from chrome selection (fresh figures)");
        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "op 249 identical from chrome selection (fresh figures)");
        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "op 250 identical from chrome selection (fresh figures)");
        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_COUNT, DOC_CHROME, 0, 0, 0) == 0,
              "op 251 identical from chrome selection (fresh figures)");
        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_COUNT, DOC_CHROME, 0, 0, 0) == 0,
              "op 252 identical from chrome selection (fresh figures)");
        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 0,
              "op 253 identical from chrome selection (fresh figures)");
        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "op 254 identical from chrome selection (fresh figures)");
        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "op 255 identical from chrome selection (fresh figures)");

        (void)hokka_doc_select(DOC_PAGE);
        check(slice_equals_str(DOC_TEXT_TITLE, DOC_PAGE, kPageTitle) &&
              slice_equals_str(DOC_TEXT_TITLE, DOC_CHROME, kChromeTitle) &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_COUNT, DOC_PAGE, 0, 0, 0) == 0,
              "op 222 identical from page selection (selection-independent)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_COUNT, DOC_CHROME, 0, 0, 0) == 0,
              "op 223 identical from page selection (selection-independent)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "op 224 identical from page selection (selection-independent)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "op 225 identical from page selection (selection-independent)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_COUNT, DOC_CHROME, 0, 0, 0) == 0,
              "op 226 identical from page selection (selection-independent)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 0,
              "op 227 identical from page selection (selection-independent)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0,
              "op 228 identical from page selection (selection-independent)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0,
              "op 229 identical from page selection (selection-independent)");
              check(hokka_doc_state_op(DOC_IMAGE_ADOPTED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
                    hokka_doc_state_op(DOC_IMAGE_ADOPTED_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0,
                    "op 230 identical from page selection (selection-independent)");
                    check(hokka_doc_state_op(DOC_IMAGE_ADOPTED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
                          hokka_doc_state_op(DOC_IMAGE_ADOPTED_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0,
                          "op 231 identical from page selection (selection-independent)");
                          check(hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
                                hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 0,
                                "op 232 identical from page selection (selection-independent)");
                                check(hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
                                      hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0,
                                      "op 233 identical from page selection (selection-independent)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "op 235 identical from page selection (selection-independent)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "op 235 identical from page selection (selection-independent)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "op 237 identical from page selection (selection-independent)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "op 238 identical from page selection (selection-independent)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "op 239 identical from page selection (selection-independent)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "op 240 identical from page selection (selection-independent)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "op 241 identical from page selection (selection-independent)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "op 242 identical from page selection (selection-independent)");
        check(hokka_doc_state_op(DOC_IMAGE_ID_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_COUNT, DOC_CHROME, 0, 0, 0) == 0,
              "op 246 identical from page selection (selection-independent)");
        check(hokka_doc_state_op(DOC_IMAGE_ID_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "op 247 identical from page selection (selection-independent)");
        check(hokka_doc_state_op(DOC_IMAGE_ID_DEC_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "op 248 identical from page selection (selection-independent)");
        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "op 249 identical from page selection (selection-independent)");
        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "op 250 identical from page selection (selection-independent)");
        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_COUNT, DOC_CHROME, 0, 0, 0) == 0,
              "op 251 identical from page selection (selection-independent)");
        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_COUNT, DOC_CHROME, 0, 0, 0) == 0,
              "op 252 identical from page selection (selection-independent)");
        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 0,
              "op 253 identical from page selection (selection-independent)");
        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "op 254 identical from page selection (selection-independent)");
        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "op 255 identical from page selection (selection-independent)");

    }

    // 3. Adopted-control binding: page idx 0 adopted not-failed
    //    nat 20x10 dec 5x8 (img 7): op 222 stays 0 while
    //    op 194 800 / op 209 1 / op 212 160 / op 213 1 (the
    //    failed-term control — an img_id-gated or ungated count
    //    fails here), chrome pinned at 0.
    {
        stamp_image(DOC_PAGE, 0, 0, 7, 20, 10, 5, 8);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_LEDGER_IMAGE, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_LEDGER_ADOPTED, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_CHROME, 0, 0, 0) == 0,
              "page idx 0 adopted not-failed: op 222 stays 0 (failed-term control), op 209 1");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_COUNT, DOC_CHROME, 0, 0, 0) == 0,
              "page idx 0 adopted not-failed: op 223 stays 0 (failed-term control), op 213 1");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0,
              "page idx 0 adopted not-failed: op 224 stays 0 (failed-term control), op 212 160");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0,
              "page idx 0 adopted not-failed: op 225 stays 0 (failed-term control), op 214 0");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 0,
              "page idx 0 adopted not-failed: op 226 stays 0 (failed-term control), op 217 0");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 0,
              "page idx 0 adopted not-failed: op 227 stays 0 (failed-term control), op 219 0");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0,
              "page idx 0 adopted not-failed: op 228 stays 0 (failed-term control), op 220 0");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0,
              "page idx 0 adopted not-failed: op 229 stays 0 (failed-term control), op 221 0");
              check(hokka_doc_state_op(DOC_IMAGE_ADOPTED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
                    hokka_doc_state_op(DOC_IMAGE_ADOPTED_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0,
                    "page idx 0 adopted not-failed nat20x10 dec5x8 img7: op 230 page 800, op 194/212/209/213 pinned 800/160/1/1 (NO failed term)");
                    check(hokka_doc_state_op(DOC_IMAGE_ADOPTED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
                          hokka_doc_state_op(DOC_IMAGE_ADOPTED_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0,
                          "page idx 0 adopted not-failed nat20x10 dec5x8 img7: op 231 page 160, op 212/230 pinned 160/800 (NO failed term)");
                          check(hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
                                hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 0,
                                "page idx 0 adopted not-failed nat20x10 dec5x8 img7: op 232 page 0, op 211/217 pinned 0/0 (failed-term control)");
                                check(hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
                                      hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0,
                                      "page idx 0 adopted not-failed nat20x10 dec5x8 img7: op 233 page 0, op 214 pinned 0 (failed-term control), op 230 pinned 800");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "page idx 0 adopted not-failed nat20x10 dec5x8 img7: op 235 page 0, op 215 pinned 0 (failed-term control), op 231 pinned 160");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "page idx 0 adopted not-failed nat20x10 dec5x8 img7: op 235 page 0, op 214 pinned 0 (failed-term control), op 230 pinned 800");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "page idx 0 adopted not-failed nat20x10 dec5x8 img7: op 237 page 0, op 215 pinned 0 (failed-term control), op 231 pinned 160");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "page idx 0 adopted not-failed nat20x10 dec5x8 img7: op 238 page 0, op 225 pinned 0 (failed-term control), op 231 pinned 160");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "page idx 0 adopted not-failed nat20x10 dec5x8 img7: op 239 page 0, op 224 pinned 0 (failed-term control), op 231 pinned 160");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "page idx 0 adopted not-failed nat20x10 dec5x8 img7: op 240 page 0, op 224 pinned 0 (failed-term control), op 231 pinned 160");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "page idx 0 adopted not-failed nat20x10 dec5x8 img7: op 241 page 0, op 224 pinned 0 (failed-term control), op 231 pinned 160");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "page idx 0 adopted not-failed nat20x10 dec5x8 img7: op 242 page 0, op 224 pinned 0 (failed-term control), op 231 pinned 160");
        check(hokka_doc_state_op(DOC_IMAGE_ID_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 0,
              "page idx 0 adopted not-failed nat20x10 dec5x8 img7: op 246 page 1 at once (NO failed term here; dec_w/dec_h nonzero over img_id records), op 213 pinned 1 (pinned overlap), op 211/223 pinned 0/0 (failed separation, inverted)");
        check(hokka_doc_state_op(DOC_IMAGE_ID_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_ADOPTED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0,
              "page idx 0 adopted not-failed nat20x10 dec5x8 img7: op 247 page 800 at once (NO failed term here; img_id+dec gate charging nat bytes), op 230 pinned 800 (pinned overlap), op 211/238 pinned 0/0 (failed separation, inverted)");
        check(hokka_doc_state_op(DOC_IMAGE_ID_DEC_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_ADOPTED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800,
              "page idx 0 adopted not-failed nat20x10 dec5x8 img7: op 248 page 160 at once (NO failed term here; img_id+dec gate charging dec bytes), op 231 pinned 160 (pinned overlap), op 211/239 pinned 0/0 (failed separation, inverted), op 247 pinned 800 (charge separation)");
        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_LEDGER_IMAGE, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800,
              "page idx 0 adopted not-failed nat20x10 dec5x8 img7: op 249 page 800 at once (ungated; every record weighed at natural dims), op 194/244 pinned 800/800 (pinned overlap), op 211/214 pinned 0/0 (failed separation, inverted), op 247 pinned 800");
        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_ADOPTED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800,
              "page idx 0 adopted not-failed nat20x10 dec5x8 img7: op 250 page 160 at once (ungated; every record weighed at decoded dims), op 212/231/245/248 pinned 160/160/160/160 (pinned overlap), op 211/215 pinned 0/0 (failed separation, inverted), op 249 pinned 800 (charge separation)");
        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800,
              "page idx 0 adopted not-failed nat20x10 dec5x8 img7: op 251 page 1 at once (ungated; every record at nonzero decoded dims), op 213/246 pinned 1/1 (pinned overlap), op 211/216 pinned 0/0 (failed separation, inverted), op 250 pinned 160 (count/charge separation), op 249 pinned 800 (charge separation)");
        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_LEDGER_ADOPTED, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_ID_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1,
              "page idx 0 adopted not-failed nat20x10 dec5x8 img7: op 252 page 1 at once (ungated; every record at nonzero natural dims), op 209/243 pinned 1/1 (pinned overlap), op 211/217 pinned 0/0 (failed separation, inverted), op 249 pinned 800 (count/charge separation), op 251 pinned 1 (twin overlap)");
        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1,
              "page idx 0 adopted not-failed nat20x10 dec5x8 img7: op 253 page 1 at once (ungated; every record at nonzero natural AND decoded dims), op 213 pinned 1 (pinned overlap), op 211/227 pinned 0/0 (failed separation, inverted), op 252/251 pinned 1/1 (twin overlap)");
        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_ADOPTED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800,
              "page idx 0 adopted not-failed nat20x10 dec5x8 img7: op 254 page 800 at once (ungated; every both-dims record weighed at natural dims), op 230 pinned 800 (pinned overlap), op 211/233 pinned 0/0 (failed separation, inverted), op 253 pinned 1 (count/charge separation), op 249 pinned 800 (charge overlap)");
        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_ADOPTED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800,
              "page idx 0 adopted not-failed nat20x10 dec5x8 img7: op 255 page 160 at once (ungated; every both-dims record weighed at decoded dims), op 231 pinned 160 (pinned overlap), op 211/234 pinned 0/0 (failed separation, inverted), op 253 pinned 1 (count/charge separation), op 250 pinned 160 (charge overlap), op 254 pinned 800 (charge separation)");

    }

    // 4. Overlap binding: page idx 1 failed with nat 5x5 and
    //    dec 3x7 (img 9): op 222 page 1, op 221 84, op 220 100,
    //    op 219/218/217/216/211 -> 1, op 209 -> 2, op 214 100 /
    //    op 215 84, op 194 -> 900 AND op 212 -> 244 (pinned
    //    overlap). Idx 1 restamped failed with img_id 0 nat 9x1
    //    dec 2x3: op 222 falls to 0 WHILE op 211/216/217 stay
    //    pinned at 1, op 215 stays 24, op 214 falls to 36,
    //    op 194/212 fall with the record to 800/160, op 209/213 to
    //    1, op 218/219/220/221 fall to 0 with it (the `img_id`
    //    separation — probe-verified). Idx 1 restamped failed
    //    img 4 nat 0x5 dec 3x7: op 222 climbs to 1 (nat_w 0 drops
    //    the record from op 218/219/220/221/217 while op 222 stays
    //    pinned — the nat separation, NO nat term). Idx 1
    //    restamped nat 5x0: op 222 stays 1 (nat_h 0 likewise).
    //    Idx 1 restamped failed img 4 nat 5x5 dec 0x9: op 222
    //    stays 1 (dec_w 0 drops op 219/op 216 while this count
    //    stands — the dec separation, NO dec term) while op 220
    //    climbs to 100, op 221 stays 0, op 218 climbs to 1,
    //    op 216 falls to 0, op 215 to 0, op 213 to 1, op 194/209 to
    //    900/2, op 212 stays 160, op 217 climbs to 1. Idx 1
    //    restamped dec 3x0: op 222 stays 1 (dec_h 0 likewise).
    {
        stamp_image(DOC_PAGE, 1, 1, 9, 5, 5, 3, 7);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED, DOC_PAGE, 1, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84 &&
              hokka_doc_state_op(DOC_LEDGER_IMAGE, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_BYTES, DOC_PAGE, 0, 0, 0) == 244 &&
              hokka_doc_state_op(DOC_LEDGER_ADOPTED, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_CHROME, 0, 0, 0) == 0,
              "page idx 1 failed nat5x5 dec3x7 img9: op 222 page 1 (failed record carries an img_id)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_COUNT, DOC_CHROME, 0, 0, 0) == 0,
              "page idx 1 failed nat5x5 dec3x7 img9: op 223 page 1 (failed-with-img_id record stands decoded)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "page idx 1 failed nat5x5 dec3x7 img9: op 224 page 84 (failed-with-img_id decoded bytes)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "page idx 1 failed nat5x5 dec3x7 img9: op 225 page 100 (failed-with-img_id natural bytes)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_COUNT, DOC_CHROME, 0, 0, 0) == 0,
              "page idx 1 failed nat5x5 dec3x7 img9: op 226 page 1 (failed-with-img_id natural count)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 0,
              "page idx 1 failed nat5x5 dec3x7 img9: op 227 page 1 (failed-with-img_id both-dims count)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "page idx 1 failed nat5x5 dec3x7 img9: op 228 page 100 (failed-with-img_id both-dims natural bytes), op 220/227 pinned 100/1");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "page idx 1 failed nat5x5 dec3x7 img9: op 229 page 84 (failed-with-img_id both-dims decoded bytes), op 221/227 pinned 84/1");
              check(hokka_doc_state_op(DOC_IMAGE_ADOPTED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
                    hokka_doc_state_op(DOC_IMAGE_ADOPTED_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0,
                    "page idx 1 failed nat5x5 dec3x7 img9: op 230 page 900 (adopted both-dims natural bytes, NO failed term), op 194/212 pinned 900/244");
                    check(hokka_doc_state_op(DOC_IMAGE_ADOPTED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 244 &&
                          hokka_doc_state_op(DOC_IMAGE_ADOPTED_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0,
                          "page idx 1 failed nat5x5 dec3x7 img9: op 231 page 244 (adopted both-dims decoded bytes, NO failed term), op 212/230 pinned 244/900");
                          check(hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
                                hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 0,
                                "page idx 1 failed nat5x5 dec3x7 img9: op 232 page 1 (failed both-dims count, NO img_id term), op 227 pinned 1");
                                check(hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&
                                      hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0,
                                      "page idx 1 failed nat5x5 dec3x7 img9: op 233 page 100 (failed both-dims natural bytes, NO img_id term), op 228/214 pinned 100/100");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "page idx 1 failed nat5x5 dec3x7 img9: op 234 page 84 (failed both-dims decoded bytes, NO img_id term), op 229/215/233 pinned 84/84/100");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "page idx 1 failed nat5x5 dec3x7 img9: op 235 page 100 (failed decoded-gated natural bytes, NO img_id term), op 214/215/216 pinned 100/84/1");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "page idx 1 failed nat5x5 dec3x7 img9: op 237 page 84 (failed natural-gated decoded bytes, NO img_id term), op 215/236 pinned 84/84");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "page idx 1 failed nat5x5 dec3x7 img9: op 238 page 100 (failed-with-img_id decoded-gated natural bytes), op 225/235 pinned 100/100");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100,
              "page idx 1 failed nat5x5 dec3x7 img9: op 239 page 84 (failed-with-img_id decoded-gated decoded bytes), op 224 pinned 84, op 238 pinned 100 (natural charge separates the twins)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84,
              "page idx 1 failed nat5x5 dec3x7 img9: op 240 page 84 (failed-with-img_id natural-gated decoded bytes), op 237/239 pinned 84/84 (natural gate separates op 240 from op 239 only at a zero dim)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84,
              "page idx 1 failed nat5x5 dec3x7 img9: op 241 page 100 (failed natural-gated natural bytes), op 214 pinned 100, op 237 pinned 84 (natural charge separates the twins)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84,
              "page idx 1 failed nat5x5 dec3x7 img9: op 242 page 100 (failed-with-img_id natural-gated natural bytes), op 225 pinned 100, op 240 pinned 84 (natural charge separates the twins)");
        check(hokka_doc_state_op(DOC_IMAGE_ID_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_ADOPTED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100,
              "page idx 1 failed nat5x5 dec3x7 img9: op 247 page 900 (both records weigh natural bytes under the img_id+dec gate: 800+100), op 230 pinned 900, op 238 pinned 100 (failed separation)");
        check(hokka_doc_state_op(DOC_IMAGE_ID_DEC_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 244 &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_ADOPTED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 244 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84 &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900,
              "page idx 1 failed nat5x5 dec3x7 img9: op 248 page 244 (both records weigh decoded bytes under the img_id+dec gate: 160+84), op 231 pinned 244, op 239 pinned 84 (failed separation), op 247 pinned 900 (charge separation)");
        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_LEDGER_IMAGE, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900,
              "page idx 1 failed nat5x5 dec3x7 img9: op 249 page 900 (both records weighed at natural dims: 800+100 - ungated), op 194/244 pinned 900/900, op 247 pinned 900");
        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 244 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_BYTES, DOC_PAGE, 0, 0, 0) == 244 &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 244 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900,
              "page idx 1 failed nat5x5 dec3x7 img9: op 250 page 244 (both records weighed at decoded dims: 160+84 - ungated), op 212/248 pinned 244/244, op 249 pinned 900 (charge separation)");
        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 244 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900,
              "page idx 1 failed nat5x5 dec3x7 img9: op 251 page 2 (both records stand at decoded dims: 160+84 bytes under op 250 - ungated), op 213/246 pinned 2/2, op 250 pinned 244 (count/charge separation), op 249 pinned 900 (charge separation)");
        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_LEDGER_ADOPTED, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_ID_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 2,
              "page idx 1 failed nat5x5 dec3x7 img9: op 252 page 2 (both records stand at natural dims: 800+100 bytes under op 249 - ungated), op 209/243 pinned 2/2, op 249 pinned 900 (count/charge separation), op 251 pinned 2 (twin overlap)");
        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 2,
              "page idx 1 failed nat5x5 dec3x7 img9: op 253 page 2 (both records stand at natural AND decoded dims - ungated), op 213 pinned 2 (pinned overlap), op 227 pinned 1 (failed separation), op 252/251 pinned 2/2 (twin overlap)");
        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_ADOPTED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900,
              "page idx 1 failed nat5x5 dec3x7 img9: op 254 page 900 (both records stand at natural AND decoded dims, weighed 800+100 - ungated), op 230 pinned 900 (pinned overlap), op 233 pinned 100 (failed separation), op 253 pinned 2 (count/charge separation), op 249 pinned 900 (charge overlap)");
        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 244 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_ADOPTED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 244 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 244 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900,
              "page idx 1 failed nat5x5 dec3x7 img9: op 255 page 244 (both records stand at natural AND decoded dims, weighed 160+84 - ungated), op 231 pinned 244 (pinned overlap), op 234 pinned 84 (failed separation), op 253 pinned 2 (count/charge separation), op 250 pinned 244 (charge overlap), op 254 pinned 900 (charge separation)");
        check(hokka_doc_state_op(DOC_IMAGE_ID_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1,
              "page idx 1 failed nat5x5 dec3x7 img9: op 246 page 2 (both records carry img_ids at decoded dims: 1+1), op 213 pinned 2, op 223 pinned 1 (failed separation)");
        stamp_image(DOC_PAGE, 1, 1, 0, 9, 1, 2, 3);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_ID, DOC_PAGE, 1, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_NAT_W, DOC_PAGE, 1, 0, 0) == 9 &&
              hokka_doc_state_op(DOC_IMAGE_NAT_H, DOC_PAGE, 1, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_DEC_W, DOC_PAGE, 1, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_DEC_H, DOC_PAGE, 1, 0, 0) == 3 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 24 &&
              hokka_doc_state_op(DOC_LEDGER_IMAGE, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_LEDGER_ADOPTED, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_COUNT, DOC_PAGE, 0, 0, 0) == 1,
              "page idx 1 failed img0 nat9x1 dec2x3: op 222 falls to 0, ops 216/217 pinned 1 (img_id separation)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 0,
              "page idx 1 failed img0 nat9x1 dec2x3: op 223 stays 0, op 216 pinned 1 (img_id separation)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 24 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_PAGE, 0, 0, 0) == 0,
              "page idx 1 failed img0 nat9x1 dec2x3: op 224 stays 0, op 215 pinned 24 (img_id separation)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_PAGE, 0, 0, 0) == 0,
              "page idx 1 failed img0 nat9x1 dec2x3: op 225 stays 0, op 214 pinned 36 (img_id separation)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_PAGE, 0, 0, 0) == 0,
              "page idx 1 failed img0 nat9x1 dec2x3: op 226 stays 0, op 217 pinned 1 (img_id separation)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_PAGE, 0, 0, 0) == 0,
              "page idx 1 failed img0 nat9x1 dec2x3: op 227 stays 0, op 217 pinned 1 (img_id separation)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0,
              "page idx 1 failed img0 nat9x1 dec2x3: op 228 stays 0, op 214 pinned 36 (img_id separation)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 24 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0,
              "page idx 1 failed img0 nat9x1 dec2x3: op 229 stays 0, op 215 pinned 24 (img_id separation)");
              check(hokka_doc_state_op(DOC_IMAGE_ADOPTED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
                    hokka_doc_state_op(DOC_IMAGE_ADOPTED_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0,
                    "page idx 1 failed img0 nat9x1 dec2x3: op 230 page 800 (idx 1 falls out), op 194 pinned 800 (img_id separation)");
                    check(hokka_doc_state_op(DOC_IMAGE_ADOPTED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
                          hokka_doc_state_op(DOC_IMAGE_ADOPTED_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0,
                          "page idx 1 failed img0 nat9x1 dec2x3: op 231 page 160 (idx 1 falls out), op 212 pinned 160 (img_id separation)");
                          check(hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
                                hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 0,
                                "page idx 1 failed img0 nat9x1 dec2x3: op 232 page 1, op 227 falls to 0 (img_id separation — NO img_id term here)");
                                check(hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&
                                      hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0,
                                      "page idx 1 failed img0 nat9x1 dec2x3: op 233 page 36, op 228 falls to 0 (img_id separation — NO img_id term here)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 24 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "page idx 1 failed img0 nat9x1 dec2x3: op 235 page 24, op 229 falls to 0 (img_id separation — NO img_id term here)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "page idx 1 failed img0 nat9x1 dec2x3: op 235 page 36, op 225 falls to 0 (img_id separation - NO img_id term here), op 214 pinned 36");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 24 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "page idx 1 failed img0 nat9x1 dec2x3: op 237 page 24, op 224 falls to 0 (img_id separation - NO img_id term here), op 215 pinned 24");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "page idx 1 failed img0 nat9x1 dec2x3: op 238 page 0 - the img_id term drops it while op 235 charges 36 (img_id separation), op 224 at 0");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 24,
              "page idx 1 failed img0 nat9x1 dec2x3: op 239 page 0 - the img_id term drops it while op 236 charges 24 (img_id separation), op 224 at 0");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 24,
              "page idx 1 failed img0 nat9x1 dec2x3: op 240 page 0 - the img_id term drops it while op 237 charges 24 (img_id separation), op 224 at 0");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36,
              "page idx 1 failed img0 nat9x1 dec2x3: op 241 page 36 in full - NO img_id term here while op 225 falls to 0 (img_id separation, inverted), op 214 pinned 36");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0,
              "page idx 1 failed img0 nat9x1 dec2x3: op 242 page 0 - the img_id term drops it while op 241 charges 36 in full (img_id separation), op 225 at 0");
        check(hokka_doc_state_op(DOC_IMAGE_ID_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_COUNT, DOC_PAGE, 0, 0, 0) == 1,
              "page idx 1 failed img0 nat9x1 dec2x3: op 246 page 1 (idx 1 falls at img_id 0, adopted idx 0 stands at dec 5x8 - the img_id term), op 211 pinned 1, op 216 pinned 1, op 223 pinned 0, op 213 pinned 1");
        check(hokka_doc_state_op(DOC_IMAGE_ID_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_ADOPTED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800,
              "page idx 1 failed img0 nat9x1 dec2x3: op 247 page 800 (idx 1 falls at img_id 0, adopted idx 0 weighs its natural bytes - the img_id term), op 235 pinned 36, op 238 pinned 0, op 230 pinned 800");
        check(hokka_doc_state_op(DOC_IMAGE_ID_DEC_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 24 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_ADOPTED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800,
              "page idx 1 failed img0 nat9x1 dec2x3: op 248 page 160 (idx 1 falls at img_id 0, adopted idx 0 weighs its decoded bytes - the img_id term), op 236 pinned 24, op 239 pinned 0, op 231 pinned 160, op 247 pinned 800 (charge separation)");
        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 836 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_LEDGER_IMAGE, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800,
              "page idx 1 failed img0 nat9x1 dec2x3: op 249 page 836 in full (idx 1 still weighs its 36 natural bytes here - NO img_id term; adopted idx 0 at nat 20x10), op 194/244 pinned 800/800 (img_id separation), op 241 pinned 36, op 247 pinned 800");
        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 184 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 24 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 836,
              "page idx 1 failed img0 nat9x1 dec2x3: op 250 page 184 in full (idx 1 still weighs its 24 decoded bytes here - NO img_id term; adopted idx 0 at dec 5x8), op 212/248 pinned 160/160 (img_id separation), op 236 pinned 24, op 249 pinned 836 (charge separation)");
        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 184 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 836,
              "page idx 1 failed img0 nat9x1 dec2x3: op 251 page 2 in full (idx 1 still counts here - NO img_id term; adopted idx 0 at dec 5x8), op 213/246 pinned 1/1 (img_id separation), op 216 pinned 1, op 250 pinned 184 (count/charge separation), op 249 pinned 836 (charge separation)");
        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_LEDGER_ADOPTED, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_ID_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 836 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 2,
              "page idx 1 failed img0 nat9x1 dec2x3: op 252 page 2 in full (idx 1 still counts here - NO img_id term; adopted idx 0 at nat 20x10), op 209/243 pinned 1/1 (img_id separation), op 217 pinned 1, op 249 pinned 836 (count/charge separation), op 251 pinned 2 (twin overlap)");
        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 2,
              "page idx 1 failed img0 nat9x1 dec2x3: op 253 page 2 in full (idx 1 still counts here - NO img_id term; adopted idx 0 at nat 20x10 dec 5x8), op 213/227 pinned 1/0 (img_id separation), op 252/251 pinned 2/2 (twin overlap)");
        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 836 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_ADOPTED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 836,
              "page idx 1 failed img0 nat9x1 dec2x3: op 254 page 836 in full (idx 1 still weighs 36 here - NO img_id term; adopted idx 0 stands at both dims), op 230/247 pinned 800/800 (img_id separation), op 233 pinned 36, op 253 pinned 2 (count/charge separation), op 249 pinned 836 (charge overlap)");
        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 184 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_ADOPTED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 24 &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 184 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 836,
              "page idx 1 failed img0 nat9x1 dec2x3: op 255 page 184 in full (idx 1 still weighs 24 here - NO img_id term; adopted idx 0 stands at both dims), op 231/248 pinned 160/160 (img_id separation), op 234 pinned 24, op 253 pinned 2 (count/charge separation), op 250 pinned 184 (charge overlap), op 254 pinned 836 (charge separation)");
        stamp_image(DOC_PAGE, 1, 1, 4, 0, 5, 3, 7);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84 &&
              hokka_doc_state_op(DOC_IMAGE_ID, DOC_PAGE, 1, 0, 0) == 4 &&
              hokka_doc_state_op(DOC_IMAGE_NAT_W, DOC_PAGE, 1, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_NAT_H, DOC_PAGE, 1, 0, 0) == 5 &&
              hokka_doc_state_op(DOC_IMAGE_DEC_W, DOC_PAGE, 1, 0, 0) == 3 &&
              hokka_doc_state_op(DOC_IMAGE_DEC_H, DOC_PAGE, 1, 0, 0) == 7 &&
              hokka_doc_state_op(DOC_LEDGER_IMAGE, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_LEDGER_ADOPTED, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_COUNT, DOC_PAGE, 0, 0, 0) == 1,
              "page idx 1 failed img4 nat0x5 dec3x7: op 222 climbs to 1, ops 217/218 pinned 0 (nat separation)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_PAGE, 0, 0, 0) == 1,
              "page idx 1 failed img4 nat0x5 dec3x7: op 223 climbs to 1, op 219 pinned 0 (nat separation, NO nat term)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84,
              "page idx 1 failed img4 nat0x5 dec3x7: op 224 climbs to 84, op 221 pinned 0 (nat separation, NO nat term)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84,
              "page idx 1 failed img4 nat0x5 dec3x7: op 225 charge is 0 (zero natural dim), op 224 pinned 84 (nat separation, NO nat-nonzero term)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_COUNT, DOC_PAGE, 0, 0, 0) == 0,
              "page idx 1 failed img4 nat0x5 dec3x7: op 226 falls to 0 (nat_w 0 drops the record), ops 222/223 pinned 1 (nat separation)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1,
              "page idx 1 failed img4 nat0x5 dec3x7: op 227 falls to 0 (nat_w 0 drops the record), ops 222/223 pinned 1 (nat separation)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0,
              "page idx 1 failed img4 nat0x5 dec3x7: op 228 falls to 0 (nat_w 0 drops the record), op 224 pinned 84 (nat separation)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0,
              "page idx 1 failed img4 nat0x5 dec3x7: op 229 falls to 0 (nat_w 0 drops the record), op 224 pinned 84 (nat separation)");
              check(hokka_doc_state_op(DOC_IMAGE_ADOPTED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
                    hokka_doc_state_op(DOC_IMAGE_ADOPTED_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0,
                    "page idx 1 failed img4 nat0x5 dec3x7: op 230 page 800 (nat_w 0 drops idx 1 from op 194 too), op 224 pinned 84 (shared nat terms)");
                    check(hokka_doc_state_op(DOC_IMAGE_ADOPTED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
                          hokka_doc_state_op(DOC_IMAGE_ADOPTED_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0,
                          "page idx 1 failed img4 nat0x5 dec3x7: op 231 page 160 (nat_w 0 drops idx 1 from op 194 too), op 212 pinned 160 (shared nat terms)");
                          check(hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
                                hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 0,
                                "page idx 1 failed img4 nat0x5 dec3x7: op 232 page 0, op 216 pinned 1 (nat separation)");
                                check(hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
                                      hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0,
                                      "page idx 1 failed img4 nat0x5 dec3x7: op 233 page 0, op 224 pinned 84 (nat separation)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "page idx 1 failed img4 nat0x5 dec3x7: op 234 page 0, op 224 pinned 84 (nat separation)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "page idx 1 failed img4 nat0x5 dec3x7: op 235 page 0 charging a zero term, op 216 pinned 1 (nat separation, NO nat-nonzero term here), op 224 pinned 84");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "page idx 1 failed img4 nat0x5 dec3x7: op 237 page 0, op 234 falls to 0 (nat separation), op 236 pinned 84 (no nat-nonzero terms separate it there)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0,
              "page idx 1 failed img4 nat0x5 dec3x7: op 238 page 0 charging a zero term (NO nat-nonzero term here), op 224 pinned 84 (nat separation), op 235 at 0");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0,
              "page idx 1 failed img4 nat0x5 dec3x7: op 239 page 84 in full (NO nat-nonzero term here), op 238 at 0 (natural zero term there), op 229 falls to 0 (nat separation)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84,
              "page idx 1 failed img4 nat0x5 dec3x7: op 240 page 0 - the nat terms drop it while op 224/239 charge 84/84 (nat separation)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84,
              "page idx 1 failed img4 nat0x5 dec3x7: op 241 page 0 - the nat terms drop it while op 214 charges a zero term and op 239 charges 84 (nat separation)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84,
              "page idx 1 failed img4 nat0x5 dec3x7: op 242 page 0 - the nat terms drop it while op 225 charges a zero term and op 239 charges 84 (nat separation)");
        check(hokka_doc_state_op(DOC_IMAGE_ID_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0,
              "page idx 1 failed img4 nat0x5 dec3x7: op 246 page 2 in full (NO nat-nonzero terms here), op 213 pinned 1, op 223 pinned 1, op 221 pinned 0 (nat separation)");
        check(hokka_doc_state_op(DOC_IMAGE_ID_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_ADOPTED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 2,
              "page idx 1 failed img4 nat0x5 dec3x7: op 247 page 800 (idx 1 charges a zero term here - NO nat-nonzero terms), op 230 pinned 800, op 238 pinned 0, op 246 pinned 2 (nat separation)");
        check(hokka_doc_state_op(DOC_IMAGE_ID_DEC_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 244 &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_ADOPTED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84 &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800,
              "page idx 1 failed img4 nat0x5 dec3x7: op 248 page 244 in full (idx 1 weighs its decoded bytes here - NO nat-nonzero terms), op 231 pinned 160, op 239 pinned 84, op 246 pinned 2, op 247 pinned 800 (nat separation + charge separation)");
        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_LEDGER_IMAGE, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800,
              "page idx 1 failed img4 nat0x5 dec3x7: op 249 page 800 (idx 1 charges a zero term here - NO nat-nonzero term drops it), op 194/244 pinned 800/800, op 247 pinned 800 (nat separation, product-zero)");
        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 244 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 244 &&
              hokka_doc_state_op(DOC_IMAGE_ADOPTED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800,
              "page idx 1 failed img4 nat0x5 dec3x7: op 250 page 244 in full (idx 1 weighs its decoded bytes here - NO nat-nonzero terms), op 248 pinned 244, op 231 pinned 160 (nat separation), op 249 pinned 800 (charge separation)");
        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 244 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800,
              "page idx 1 failed img4 nat0x5 dec3x7: op 251 page 2 in full (idx 1 counts here - NO nat-nonzero terms), op 213 pinned 1 (nat separation), op 246 pinned 2, op 250 pinned 244 (count/charge separation), op 249 pinned 800 (charge separation)");
        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_LEDGER_ADOPTED, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_ID_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 2,
              "page idx 1 failed img4 nat0x5 dec3x7: op 252 page 1 (idx 1 drops here by the nat terms themselves - nat_w 0; adopted idx 0 stands), op 209 pinned 1 (pinned overlap), op 243 pinned 2 (nat separation), op 249 pinned 800 (count/charge separation), op 251 pinned 2 (twin separation)");
        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 1,
              "page idx 1 failed img4 nat0x5 dec3x7: op 253 page 1 (idx 1 drops here by the nat terms themselves - nat_w 0; adopted idx 0 stands at both dims), op 213 pinned 1 (nat separation), op 251 pinned 2 (twin separation), op 252 pinned 1 (nat separation)");
        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_ADOPTED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800,
              "page idx 1 failed img4 nat0x5 dec3x7: op 254 page 800 (idx 1 drops here by the nat terms themselves - nat_w 0 charges nothing either way; adopted idx 0 stands at both dims), op 230 pinned 800 (pinned overlap), op 253 pinned 1 (count/charge separation), op 249 pinned 800 (charge overlap)");
        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_ADOPTED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 244 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800,
              "page idx 1 failed img4 nat0x5 dec3x7: op 255 page 160 (idx 1 drops here by the nat terms themselves - nat_w 0; adopted idx 0 stands at both dims), op 231 pinned 160 (pinned overlap), op 253 pinned 1 (count/charge separation), op 250 pinned 244 (nat separation), op 254 pinned 800 (charge separation)");
        stamp_image(DOC_PAGE, 1, 1, 4, 5, 0, 3, 7);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84 &&
              hokka_doc_state_op(DOC_IMAGE_NAT_W, DOC_PAGE, 1, 0, 0) == 5 &&
              hokka_doc_state_op(DOC_IMAGE_NAT_H, DOC_PAGE, 1, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_LEDGER_ADOPTED, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_COUNT, DOC_PAGE, 0, 0, 0) == 1,
              "page idx 1 failed nat5x0: op 222 stays 1 (nat_h 0 charges nothing either), op 211 pinned");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 0,
              "page idx 1 failed nat5x0: op 223 stays 1 (nat_h 0 likewise), op 219 pinned 0");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0,
              "page idx 1 failed nat5x0: op 224 stays 84 (nat_h 0 likewise), op 221 pinned 0");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84,
              "page idx 1 failed nat5x0: op 225 stays 0 (nat_h 0 likewise), op 224 pinned 84");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0,
              "page idx 1 failed nat5x0: op 226 stays 0 (nat_h 0 likewise), op 222 pinned 1");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0,
              "page idx 1 failed nat5x0: op 227 stays 0 (nat_h 0 likewise), op 222 pinned 1");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0,
              "page idx 1 failed nat5x0: op 228 stays 0 (nat_h 0 likewise), op 222 pinned 1");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_PAGE, 0, 0, 0) == 1,
              "page idx 1 failed nat5x0: op 229 stays 0 (nat_h 0 likewise), op 224 pinned 84");
              check(hokka_doc_state_op(DOC_IMAGE_ADOPTED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
                    hokka_doc_state_op(DOC_IMAGE_ADOPTED_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0,
                    "page idx 1 failed nat5x0: op 230 page 800 (nat_h 0 likewise)");
                    check(hokka_doc_state_op(DOC_IMAGE_ADOPTED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
                          hokka_doc_state_op(DOC_IMAGE_ADOPTED_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0,
                          "page idx 1 failed nat5x0: op 231 page 160 (nat_h 0 likewise)");
                          check(hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
                                hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 0,
                                "page idx 1 failed nat5x0: op 232 page 0 (nat_h 0 likewise)");
                                check(hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
                                      hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0,
                                      "page idx 1 failed nat5x0: op 233 page 0 (nat_h 0 likewise)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "page idx 1 failed nat5x0: op 235 page 0 (nat_h 0 likewise)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "page idx 1 failed nat5x0: op 235 page 0 (nat_h 0 likewise, zero term), op 216 pinned 1");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "page idx 1 failed nat5x0: op 237 page 0 (nat_h 0 likewise), op 236 pinned 84");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84,
              "page idx 1 failed nat5x0: op 238 page 0 (nat_h 0 likewise, zero term), op 236 pinned 84 (no nat-nonzero terms separate it there)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0,
              "page idx 1 failed nat5x0: op 239 page 84 (nat_h 0 likewise, no nat-nonzero term here), op 238 at 0");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84,
              "page idx 1 failed nat5x0: op 240 page 0 (nat_h 0 likewise), op 239 pinned 84 (no nat-nonzero terms separate it there)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84,
              "page idx 1 failed nat5x0: op 241 page 0 (nat_h 0 likewise), op 239 pinned 84 (no nat-nonzero terms separate it there)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84,
              "page idx 1 failed nat5x0: op 242 page 0 (nat_h 0 likewise), op 239 pinned 84 (no nat-nonzero terms separate it there)");
        check(hokka_doc_state_op(DOC_IMAGE_ID_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1,
              "page idx 1 failed nat5x0: op 246 page 2 in full (nat_h 0 likewise - NO nat-nonzero terms here), op 213 pinned 1, op 223 pinned 1");
        check(hokka_doc_state_op(DOC_IMAGE_ID_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_ADOPTED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 2,
              "page idx 1 failed img4 nat5x0 dec3x7: op 247 page 800 (nat_h 0 likewise - idx 1 charges a zero term here), op 230 pinned 800, op 246 pinned 2 (nat separation)");
        check(hokka_doc_state_op(DOC_IMAGE_ID_DEC_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 244 &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_ADOPTED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800,
              "page idx 1 failed img4 nat5x0 dec3x7: op 248 page 244 in full (nat_h 0 likewise - NO nat-nonzero terms here), op 231 pinned 160, op 246 pinned 2, op 247 pinned 800 (nat separation + charge separation)");
        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_LEDGER_IMAGE, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800,
              "page idx 1 failed img4 nat5x0 dec3x7: op 249 page 800 (nat_h 0 likewise - zero term here, NO nat-nonzero term), op 194/244 pinned 800/800");
        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 244 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 244 &&
              hokka_doc_state_op(DOC_IMAGE_ADOPTED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800,
              "page idx 1 failed img4 nat5x0 dec3x7: op 250 page 244 in full (nat_h 0 likewise - NO nat-nonzero terms here), op 248 pinned 244, op 231 pinned 160 (nat separation), op 249 pinned 800 (charge separation)");
        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 244 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800,
              "page idx 1 failed img4 nat5x0 dec3x7: op 251 page 2 in full (nat_h 0 likewise - NO nat-nonzero terms here), op 213 pinned 1 (nat separation), op 246 pinned 2, op 250 pinned 244 (count/charge separation), op 249 pinned 800 (charge separation)");
        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_LEDGER_ADOPTED, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_ID_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 2,
              "page idx 1 failed img4 nat5x0 dec3x7: op 252 page 1 in full (nat_h 0 likewise - idx 1 drops here by the nat terms themselves; adopted idx 0 stands), op 209 pinned 1 (pinned overlap), op 243 pinned 2 (nat separation), op 249 pinned 800 (count/charge separation), op 251 pinned 2 (twin separation)");
        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 1,
              "page idx 1 failed img4 nat5x0 dec3x7: op 253 page 1 in full (nat_h 0 likewise - idx 1 drops here by the nat terms themselves; adopted idx 0 stands at both dims), op 213 pinned 1 (nat separation), op 251 pinned 2 (twin separation), op 252 pinned 1 (nat separation)");
        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_ADOPTED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800,
              "page idx 1 failed img4 nat5x0 dec3x7: op 254 page 800 in full (nat_h 0 likewise - idx 1 drops here by the nat terms themselves; adopted idx 0 stands at both dims), op 230 pinned 800, op 253 pinned 1, op 249 pinned 800");
        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_ADOPTED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 244 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800,
              "page idx 1 failed img4 nat5x0 dec3x7: op 255 page 160 in full (nat_h 0 likewise - idx 1 drops here by the nat terms themselves; adopted idx 0 stands at both dims), op 231 pinned 160, op 253 pinned 1, op 250 pinned 244 (nat separation), op 254 pinned 800 (charge separation)");
        stamp_image(DOC_PAGE, 1, 1, 4, 5, 5, 0, 9);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_DEC_W, DOC_PAGE, 1, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_DEC_H, DOC_PAGE, 1, 0, 0) == 9 &&
              hokka_doc_state_op(DOC_LEDGER_IMAGE, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_LEDGER_ADOPTED, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_CHROME, 0, 0, 0) == 0,
              "page idx 1 failed img4 nat5x5 dec0x9: op 222 stays 1, ops 216/219 pinned 0 (dec separation)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_COUNT, DOC_PAGE, 0, 0, 0) == 1,
              "page idx 1 failed img4 nat5x5 dec0x9: op 223 falls to 0, ops 218/222 pinned 1 (dec separation)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_PAGE, 0, 0, 0) == 1,
              "page idx 1 failed img4 nat5x5 dec0x9: op 224 charge is 0 (zero decoded dim), ops 220/222 (dec separation)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_PAGE, 0, 0, 0) == 1,
              "page idx 1 failed img4 nat5x5 dec0x9: op 225 stays 100 (NO dec term), op 224 pinned 0 (dec separation)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_PAGE, 0, 0, 0) == 1,
              "page idx 1 failed img4 nat5x5 dec0x9: op 226 stays 1 (NO dec term), op 223 pinned 0 (dec separation)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 0,
              "page idx 1 failed img4 nat5x5 dec0x9: op 227 falls to 0 (dec_w 0 drops the record), ops 222/226 pinned 1 (dec separation)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0,
              "page idx 1 failed img4 nat5x5 dec0x9: op 228 drops to 0 (dec_w 0 drops the record), ops 220/225 pinned 100 (dec separation, NO dec term in op 225)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0,
              "page idx 1 failed img4 nat5x5 dec0x9: op 229 drops to 0 (dec_w 0 drops the record), op 225 pinned 100 (dec separation, NO dec term in op 225)");
              check(hokka_doc_state_op(DOC_IMAGE_ADOPTED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
                    hokka_doc_state_op(DOC_IMAGE_ADOPTED_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0,
                    "page idx 1 failed img4 nat5x5 dec0x9: op 230 page 800 WHILE op 194 climbs to 900 (dec separation, NO dec term in op 194)");
                    check(hokka_doc_state_op(DOC_IMAGE_ADOPTED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
                          hokka_doc_state_op(DOC_IMAGE_ADOPTED_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0,
                          "page idx 1 failed img4 nat5x5 dec0x9: op 231 page 160 (dec separation — idx 1 falls out, idx 0 stands)");
                          check(hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
                                hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 0,
                                "page idx 1 failed img4 nat5x5 dec0x9: op 232 page 0, op 217 pinned 1 (dec separation)");
                                check(hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
                                      hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0,
                                      "page idx 1 failed img4 nat5x5 dec0x9: op 233 page 0, op 225 pinned 100 (dec separation, NO dec term in op 225)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "page idx 1 failed img4 nat5x5 dec0x9: op 235 page 0, op 225 pinned 100 (dec separation)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "page idx 1 failed img4 nat5x5 dec0x9: op 235 page 0, op 214 pinned 100 (dec separation)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "page idx 1 failed img4 nat5x5 dec0x9: op 237 page 0 charging a zero term, op 217 pinned 1 (dec separation - NO dec-nonzero term here), op 214 pinned 100, op 236 falls to 0");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100,
              "page idx 1 failed img4 nat5x5 dec0x9: op 238 page 0 (dec_w 0 drops the record, dec separation), op 225 pinned 100 (NO dec term there)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0,
              "page idx 1 failed img4 nat5x5 dec0x9: op 239 page 0 (dec_w 0 drops the record, dec separation), op 225 pinned 100 (NO dec term there), op 224 at 0 (zero term there)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0,
              "page idx 1 failed img4 nat5x5 dec0x9: op 240 page 0 charging a zero term (NO dec-nonzero terms here), op 239/229 fall to 0 with it (dec separation), op 225 pinned 100");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100,
              "page idx 1 failed img4 nat5x5 dec0x9: op 241 page 100 in full (NO dec-nonzero terms here), op 233 falls to 0 (dec separation, inverted), op 225 pinned 100");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100,
              "page idx 1 failed img4 nat5x5 dec0x9: op 242 page 100 in full (NO dec-nonzero terms here), op 228 falls to 0 (dec separation), op 225 pinned 100");
        check(hokka_doc_state_op(DOC_IMAGE_ID_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_ID_COUNT, DOC_PAGE, 0, 0, 0) == 2,
              "page idx 1 failed img4 nat5x5 dec0x9: op 246 page 1 (idx 1 falls at dec_w 0 - the dec terms here; adopted idx 0 stands), op 213 pinned 1, op 223 pinned 0, op 243 pinned 2 (dec separation)");
        check(hokka_doc_state_op(DOC_IMAGE_ID_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_ADOPTED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800,
              "page idx 1 failed img4 nat5x5 dec0x9: op 247 page 800 (idx 1 falls at dec_w 0 - the dec terms here; adopted idx 0 stands), op 244 pinned 900, op 238 pinned 0, op 230 pinned 800 (dec separation)");
        check(hokka_doc_state_op(DOC_IMAGE_ID_DEC_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_ADOPTED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160,
              "page idx 1 failed img4 nat5x5 dec0x9: op 248 page 160 (idx 1 falls at dec_w 0 - the dec terms here; adopted idx 0 stands), op 245 pinned 160 (zero term there - dec-gate separation), op 247 pinned 800 (charge separation), op 239 pinned 0, op 231 pinned 160");
        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_LEDGER_IMAGE, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800,
              "page idx 1 failed img4 nat5x5 dec0x9: op 249 page 900 in full (idx 1 weighs its natural bytes here - NO dec terms), op 194/244 pinned 900/900, op 247 pinned 800 (dec separation)");
        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800,
              "page idx 1 failed img4 nat5x5 dec0x9: op 250 page 160 (idx 1 charges a zero decoded term here - NO dec-nonzero term drops it, the product is 0; adopted idx 0 stands), op 248 pinned 160, op 249 pinned 900 (charge separation), op 247 pinned 800 (dec separation)");
        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800,
              "page idx 1 failed img4 nat5x5 dec0x9: op 251 page 1 (idx 1 drops here by the dec terms themselves - dec_w 0; adopted idx 0 stands), op 213/246 pinned 1/1, op 250 pinned 160 (count/charge separation), op 249 pinned 900 (charge separation), op 247 pinned 800 (dec separation)");
        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_LEDGER_ADOPTED, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_ID_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1,
              "page idx 1 failed img4 nat5x5 dec0x9: op 252 page 2 in full (idx 1 still counts here - NO dec-nonzero terms; both records stand at natural dims), op 209/243 pinned 2/2 (pinned overlap), op 249 pinned 900 (count/charge separation), op 251 pinned 1 (dec separation - twin separation)");
        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 2,
              "page idx 1 failed img4 nat5x5 dec0x9: op 253 page 1 (idx 1 drops here by the dec terms themselves - dec_w 0; adopted idx 0 stands at both dims), op 213/251 pinned 1/1, op 252 pinned 2 (dec separation - twin separation)");
        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_ADOPTED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900,
              "page idx 1 failed img4 nat5x5 dec0x9: op 254 page 800 (idx 1 drops here by the dec terms themselves - dec_w 0; adopted idx 0 stands at both dims), op 230 pinned 800 (pinned overlap), op 253 pinned 1 (count/charge separation), op 249 pinned 900 (dec separation - charge separation)");
        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_ADOPTED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800,
              "page idx 1 failed img4 nat5x5 dec0x9: op 255 page 160 (idx 1 drops here by the dec terms themselves - dec_w 0 charges nothing either way; adopted idx 0 stands at both dims), op 231 pinned 160 (pinned overlap), op 253 pinned 1 (count/charge separation), op 250 pinned 160 (charge overlap, dec separation rides the gate), op 254 pinned 800 (charge separation)");
        stamp_image(DOC_PAGE, 1, 1, 4, 5, 5, 3, 0);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_DEC_W, DOC_PAGE, 1, 0, 0) == 3 &&
              hokka_doc_state_op(DOC_IMAGE_DEC_H, DOC_PAGE, 1, 0, 0) == 0,
              "page idx 1 failed img4 nat5x5 dec3x0: op 222 stays 1 (dec_h 0 likewise), op 211 pinned");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_PAGE, 0, 0, 0) == 1,
              "page idx 1 failed img4 nat5x5 dec3x0: op 223 stays 0 (dec_h 0 likewise), op 222 pinned 1");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_PAGE, 0, 0, 0) == 1,
              "page idx 1 failed img4 nat5x5 dec3x0: op 224 stays 0 (dec_h 0 likewise), op 222 pinned 1");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0,
              "page idx 1 failed img4 nat5x5 dec3x0: op 225 stays 100 (dec_h 0 likewise, NO dec term)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 0,
              "page idx 1 failed img4 nat5x5 dec3x0: op 226 stays 1 (dec_h 0 likewise, NO dec term)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 0,
              "page idx 1 failed img4 nat5x5 dec3x0: op 227 stays 0 (dec_h 0 likewise)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 0,
              "page idx 1 failed img4 nat5x5 dec3x0: op 228 stays 0 (dec_h 0 likewise), op 225 pinned 100");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0,
              "page idx 1 failed img4 nat5x5 dec3x0: op 229 stays 0 (dec_h 0 likewise), op 225 pinned 100");
              check(hokka_doc_state_op(DOC_IMAGE_ADOPTED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
                    hokka_doc_state_op(DOC_IMAGE_ADOPTED_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0,
                    "page idx 1 failed img4 nat5x5 dec3x0: op 230 page 800 (dec_h 0 likewise), op 194 pinned 900");
                    check(hokka_doc_state_op(DOC_IMAGE_ADOPTED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
                          hokka_doc_state_op(DOC_IMAGE_ADOPTED_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0,
                          "page idx 1 failed img4 nat5x5 dec3x0: op 231 page 160 (dec_h 0 likewise), op 212 pinned 160");
                          check(hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
                                hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 0,
                                "page idx 1 failed img4 nat5x5 dec3x0: op 232 page 0 (dec_h 0 likewise), op 217 pinned 1");
                                check(hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
                                      hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0,
                                      "page idx 1 failed img4 nat5x5 dec3x0: op 233 page 0 (dec_h 0 likewise), op 225 pinned 100");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "page idx 1 failed img4 nat5x5 dec3x0: op 235 page 0 (dec_h 0 likewise), op 225 pinned 100");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "page idx 1 failed img4 nat5x5 dec3x0: op 235 page 0 (dec_h 0 likewise), op 214 pinned 100");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "page idx 1 failed img4 nat5x5 dec3x0: op 237 page 0 (dec_h 0 likewise, zero term), op 217 pinned 1, op 214 pinned 100");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100,
              "page idx 1 failed img4 nat5x5 dec3x0: op 238 page 0 (dec_h 0 likewise), op 225 pinned 100 (dec separation)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100,
              "page idx 1 failed img4 nat5x5 dec3x0: op 239 page 0 (dec_h 0 likewise), op 225 pinned 100 (dec separation)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100,
              "page idx 1 failed img4 nat5x5 dec3x0: op 240 page 0 charging a zero term (dec_h 0 likewise), op 225 pinned 100 (dec separation)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100,
              "page idx 1 failed img4 nat5x5 dec3x0: op 241 page 100 in full (dec_h 0 likewise, NO dec-nonzero terms here), op 225 pinned 100");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100,
              "page idx 1 failed img4 nat5x5 dec3x0: op 242 page 100 in full (dec_h 0 likewise, NO dec-nonzero terms here), op 225 pinned 100");
        check(hokka_doc_state_op(DOC_IMAGE_ID_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160,
              "page idx 1 failed img4 nat5x5 dec3x0: op 246 page 1 in full (dec_h 0 likewise - idx 1 falls), op 213 pinned 1, op 245 pinned 160 (dec separation)");
        check(hokka_doc_state_op(DOC_IMAGE_ID_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160,
              "page idx 1 failed img4 nat5x5 dec3x0: op 247 page 800 (dec_h 0 likewise - idx 1 falls), op 244 pinned 900, op 213 pinned 1, op 245 pinned 160 (dec separation)");
        check(hokka_doc_state_op(DOC_IMAGE_ID_DEC_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_COUNT, DOC_PAGE, 0, 0, 0) == 1,
              "page idx 1 failed img4 nat5x5 dec3x0: op 248 page 160 (dec_h 0 likewise - idx 1 falls), op 245 pinned 160 (zero term there - dec-gate separation), op 247 pinned 800 (charge separation), op 213 pinned 1");
        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_LEDGER_IMAGE, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_COUNT, DOC_PAGE, 0, 0, 0) == 1,
              "page idx 1 failed img4 nat5x5 dec3x0: op 249 page 900 in full (dec_h 0 likewise - NO dec terms here), op 194 pinned 900, op 247 pinned 800 (dec separation), op 213 pinned 1");
        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800,
              "page idx 1 failed img4 nat5x5 dec3x0: op 250 page 160 in full (dec_h 0 likewise - zero decoded term here, NO dec-nonzero term), op 248 pinned 160, op 249 pinned 900 (charge separation), op 247 pinned 800 (dec separation)");
        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800,
              "page idx 1 failed img4 nat5x5 dec3x0: op 251 page 1 in full (dec_h 0 likewise - idx 1 drops here by the dec terms themselves; adopted idx 0 stands), op 213/246 pinned 1/1, op 250 pinned 160 (count/charge separation), op 249 pinned 900 (charge separation), op 247 pinned 800 (dec separation)");
        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_LEDGER_ADOPTED, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_ID_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1,
              "page idx 1 failed img4 nat5x5 dec3x0: op 252 page 2 in full (dec_h 0 likewise - idx 1 still counts here; NO dec-nonzero terms), op 209/243 pinned 2/2 (pinned overlap), op 249 pinned 900 (count/charge separation), op 251 pinned 1 (dec separation - twin separation)");
        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 2,
              "page idx 1 failed img4 nat5x5 dec3x0: op 253 page 1 in full (dec_h 0 likewise - idx 1 drops here by the dec terms themselves; adopted idx 0 stands at both dims), op 213/251 pinned 1/1, op 252 pinned 2 (dec separation - twin separation)");
        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_ADOPTED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900,
              "page idx 1 failed img4 nat5x5 dec3x0: op 254 page 800 in full (dec_h 0 likewise - idx 1 drops here by the dec terms themselves; adopted idx 0 stands at both dims), op 230 pinned 800, op 253 pinned 1, op 249 pinned 900 (dec separation - charge separation)");
        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_ADOPTED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800,
              "page idx 1 failed img4 nat5x5 dec3x0: op 255 page 160 in full (dec_h 0 likewise - idx 1 drops here by the dec terms themselves; adopted idx 0 stands at both dims), op 231 pinned 160, op 253 pinned 1, op 250 pinned 160 (charge overlap, dec separation rides the gate), op 254 pinned 800 (charge separation)");
    }

    // 5. Restamp-failed mirror: page idx 0 restamped to failed
    //    (img 7 kept, nat 20x10 dec 5x8): op 222 climbs to 2,
    //    op 218 -> 2, op 219 pinned 1, op 217 -> 2, op 216 pinned 1,
    //    op 211 -> 2, op 214 900 / op 215 160, op 220 900 / op 221
    //    160, WHILE op 194/209/212/213 stay pinned at 900/2/160/1
    //    (the same records still pass the adopted gate — the
    //    overlap from the other side).
    {
        stamp_image(DOC_PAGE, 0, 1, 7, 20, 10, 5, 8);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_LEDGER_IMAGE, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_LEDGER_ADOPTED, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_CHROME, 0, 0, 0) == 0,
              "page idx 0 restamped failed: op 222 page 2, op 218 page 2 (both failed records carry img_ids)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_COUNT, DOC_CHROME, 0, 0, 0) == 0,
              "page idx 0 restamped failed: op 223 page 1 (idx 0 decoded, idx 1 at dec_h 0), op 219 pinned 1");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_PAGE, 0, 0, 0) == 2,
              "page idx 0 restamped failed: op 224 page 160, op 215/221 pinned 160");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160,
              "page idx 0 restamped failed: op 225 page 900, op 224 pinned 160 (nat/dec twin separation)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_COUNT, DOC_PAGE, 0, 0, 0) == 2,
              "page idx 0 restamped failed: op 226 page 2 (idx 0 decoded, idx 1 at dec_h 0 only), op 223 pinned 1");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1,
              "page idx 0 restamped failed: op 227 page 1 (idx 0 both-dims, idx 1 at dec_h 0), op 219 pinned 1");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1,
              "page idx 0 restamped failed: op 228 page 800 (idx 0 both-dims nat 20x10, idx 1 at dec_h 0), op 225 pinned 900 (dec separation)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800,
              "page idx 0 restamped failed: op 229 page 160 (idx 0 both-dims dec 5x8, idx 1 at dec_h 0), op 228 pinned 800 (nat/dec twin separation)");
              check(hokka_doc_state_op(DOC_IMAGE_ADOPTED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
                    hokka_doc_state_op(DOC_IMAGE_ADOPTED_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0,
                    "page idx 0 restamped failed: op 230 page 800 (failed toggle moves nothing), op 228 pinned 800 (NO failed term)");
                    check(hokka_doc_state_op(DOC_IMAGE_ADOPTED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
                          hokka_doc_state_op(DOC_IMAGE_ADOPTED_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0,
                          "page idx 0 restamped failed: op 231 page 160 (failed toggle moves nothing), op 229 pinned 160 (NO failed term)");
                          check(hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
                                hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 0,
                                "page idx 0 restamped failed: op 232 page 1, op 227 pinned 1 (idx 0 at both dims, idx 1 at dec_h 0 falls out)");
                                check(hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
                                      hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0,
                                      "page idx 0 restamped failed: op 233 page 800, op 228 pinned 800 (idx 0 both-dims, idx 1 at dec_h 0 falls out)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "page idx 0 restamped failed: op 235 page 160, op 229 pinned 160 (idx 0 both-dims, idx 1 at dec_h 0 falls out)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "page idx 0 restamped failed: op 235 page 800, op 214 pinned 900 (idx 0 decoded-gated at natural dims, idx 1 at dec_h 0 falls out - dec separation)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "page idx 0 restamped failed: op 237 page 160, op 215 pinned 160 (idx 0 natural-gated at decoded dims, idx 1 at dec_h 0 also passes charging a zero term - dec separation), op 236 pinned 160");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "page idx 0 restamped failed: op 238 page 800, op 225 pinned 900 (idx 0 decoded-gated at natural dims, idx 1 at dec_h 0 falls out - dec separation), op 235 pinned 800");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800,
              "page idx 0 restamped failed: op 239 page 160 (idx 0 decoded-gated at decoded dims, idx 1 at dec_h 0 falls out - dec separation), op 238 pinned 800 (natural charge separates the twins)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800,
              "page idx 0 restamped failed: op 240 page 160 (idx 0 natural-gated at decoded dims, idx 1 at dec_h 0 charging a zero term - dec separation, NO dec-nonzero terms here), op 238 pinned 800");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900,
              "page idx 0 restamped failed: op 241 page 900 (idx 0 natural-gated at natural dims, idx 1 at dec_h 0 still weighing its natural bytes here in full - dec separation, NO dec-nonzero terms here; op 233 pinned 800, op 241 charges the dec_h-0 record's 100 that op 233 drops), op 214 pinned 900");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900,
              "page idx 0 restamped failed: op 242 page 900 (idx 0 natural-gated at natural dims, idx 1 at dec_h 0 still weighing its natural bytes here in full - dec separation, NO dec-nonzero terms here; op 228 pinned 800, op 242 charges the dec_h-0 record's 100 that op 228 drops), op 225 pinned 900");
        check(hokka_doc_state_op(DOC_IMAGE_ID_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1,
              "page idx 0 restamped failed: op 246 page 1 (failed toggle moves nothing here - NO failed term; idx 0 counts at dec 5x8, idx 1 falls at dec_h 0), op 211/222 pinned 2/2, op 213 pinned 1, op 223 pinned 1");
        check(hokka_doc_state_op(DOC_IMAGE_ID_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_COUNT, DOC_PAGE, 0, 0, 0) == 1,
              "page idx 0 restamped failed: op 247 page 800 (failed toggle moves nothing here - NO failed term; idx 0 weighs at nat 20x10, idx 1 falls at dec_h 0), op 211/222 pinned 2/2, op 238 pinned 800, op 213 pinned 1");
        check(hokka_doc_state_op(DOC_IMAGE_ID_DEC_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_COUNT, DOC_PAGE, 0, 0, 0) == 1,
              "page idx 0 restamped failed: op 248 page 160 (failed toggle moves nothing here - NO failed term; idx 0 weighs at dec 5x8, idx 1 falls at dec_h 0), op 211/222 pinned 2/2, op 239 pinned 160, op 247 pinned 800 (charge separation), op 213 pinned 1");
        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800,
              "page idx 0 restamped failed: op 249 page 900 (failed toggle moves nothing here - NO failed term; both records weigh natural bytes 800+100), op 211 pinned 2, op 214 pinned 900, op 247 pinned 800 (dec separation)");
        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900,
              "page idx 0 restamped failed: op 250 page 160 (failed toggle moves nothing here - NO failed term; idx 0 weighs decoded bytes 160, idx 1 charges a zero decoded term behind dec_h 0), op 211 pinned 2, op 215 pinned 160 (pinned overlap), op 249 pinned 900 (charge separation)");
        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900,
              "page idx 0 restamped failed: op 251 page 1 (failed toggle moves nothing here - NO failed term; idx 0 counts at dec 5x8, idx 1 drops here behind dec_h 0), op 211 pinned 2, op 246 pinned 1, op 250 pinned 160 (count/charge separation), op 249 pinned 900 (charge separation)");
        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_LEDGER_ADOPTED, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_ID_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1,
              "page idx 0 restamped failed: op 252 page 2 (failed toggle moves nothing here - NO failed term; both records stand at natural dims: idx 0 nat 20x10, idx 1 nat 5x5 behind dec_h 0), op 211 pinned 2, op 209 pinned 2 (pinned overlap), op 249 pinned 900 (count/charge separation), op 251 pinned 1 (twin separation)");
        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 2,
              "page idx 0 restamped failed: op 253 page 1 (failed toggle moves nothing here - NO failed term; idx 0 stands at both dims nat 20x10 dec 5x8, idx 1 drops behind dec_h 0), op 211 pinned 2, op 227/232 pinned 1/1 (pinned overlap), op 252/251 pinned 2/1 (twin separation)");
        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_ADOPTED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900,
              "page idx 0 restamped failed: op 254 page 800 (failed toggle moves nothing here - NO failed term; idx 0 stands at both dims nat 20x10 dec 5x8, idx 1 drops behind dec_h 0), op 211 pinned 2, op 230 pinned 800 (pinned overlap), op 233 pinned 800 (pinned overlap, failed-gated twin), op 253 pinned 1 (count/charge separation), op 249 pinned 900 (charge separation)");
        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_ADOPTED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800,
              "page idx 0 restamped failed: op 255 page 160 (failed toggle moves nothing here - NO failed term; idx 0 stands at both dims nat 20x10 dec 5x8, idx 1 drops behind dec_h 0), op 211 pinned 2, op 231 pinned 160 (pinned overlap), op 234 pinned 160 (pinned overlap, failed-gated twin), op 253 pinned 1 (count/charge separation), op 250 pinned 160 (charge overlap), op 254 pinned 800 (charge separation)");
    }

    // 6. Chrome mirror + out-of-range refusal + pure-read
    //    control: chrome idx 0 stamped failed nat 4x4 dec 2x6
    //    (img 11): op 222 chrome 1, op 221 chrome 48, op 220 chrome
    //    64, op 219/218/217/216/211 chrome 1, op 209 chrome 1,
    //    op 214 chrome 64 / op 215 chrome 48, op 194 chrome 64 /
    //    op 212 chrome 48 / op 213 chrome 1 (overlap pinned), page
    //    pins exactly at op 222 2 / op 218 2. An out-of-range failed
    //    stamp (idx 99) moves nothing. From EITHER selection both
    //    documents answer their standing figures (page 2, chrome
    //    1); repeated reads (and a far-arg read) move no image/node
    //    count, no accounted byte (op 19 both selections + op 208
    //    both documents), and no out_buf byte (text op 50).
    {
        stamp_image(DOC_CHROME, 0, 1, 11, 4, 4, 2, 6);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_DEC_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_LEDGER_ADOPTED, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48 &&
              hokka_doc_state_op(DOC_LEDGER_IMAGE, DOC_CHROME, 0, 0, 0) == 64 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_BYTES, DOC_CHROME, 0, 0, 0) == 48 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 2,
              "chrome idx 0 failed nat4x4 dec2x6: op 222 chrome 1, page pinned 2");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1,
              "chrome idx 0 failed nat4x4 dec2x6: op 223 chrome 1, page pinned 1");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160,
              "chrome idx 0 failed nat4x4 dec2x6: op 224 chrome 48, page pinned 160");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900,
              "chrome idx 0 failed nat4x4 dec2x6: op 225 chrome 64, page pinned 900");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 2,
              "chrome idx 0 failed nat4x4 dec2x6: op 226 chrome 1, page pinned 2");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1,
              "chrome idx 0 failed nat4x4 dec2x6: op 227 chrome 1, page pinned 1");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800,
              "chrome idx 0 failed nat4x4 dec2x6: op 228 chrome 64, page pinned 800");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160,
              "chrome idx 0 failed nat4x4 dec2x6: op 229 chrome 48, page pinned 160");
              check(hokka_doc_state_op(DOC_IMAGE_ADOPTED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
                    hokka_doc_state_op(DOC_IMAGE_ADOPTED_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64,
                    "chrome idx 0 failed nat4x4 dec2x6: op 230 chrome 64, page pinned 800");
                    check(hokka_doc_state_op(DOC_IMAGE_ADOPTED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
                          hokka_doc_state_op(DOC_IMAGE_ADOPTED_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48,
                          "chrome idx 0 failed nat4x4 dec2x6: op 231 chrome 48, page pinned 160");
                          check(hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
                                hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 1,
                                "chrome idx 0 failed nat4x4 dec2x6: op 232 chrome 1, page pinned 1");
                                check(hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
                                      hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64,
                                      "chrome idx 0 failed nat4x4 dec2x6: op 233 chrome 64, page pinned 800");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48,
              "chrome idx 0 failed nat4x4 dec2x6: op 235 chrome 48, page pinned 160");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64,
              "chrome idx 0 failed nat4x4 dec2x6: op 235 chrome 64, page pinned 800");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48,
              "chrome idx 0 failed nat4x4 dec2x6: op 237 chrome 48, page pinned 160");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64,
              "chrome idx 0 failed nat4x4 dec2x6: op 238 chrome 64, page pinned 800");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48,
              "chrome idx 0 failed nat4x4 dec2x6: op 239 chrome 48, page pinned 160");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48,
              "chrome idx 0 failed nat4x4 dec2x6: op 240 chrome 48, page pinned 160");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64,
              "chrome idx 0 failed nat4x4 dec2x6: op 241 chrome 64, page pinned 900");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64,
              "chrome idx 0 failed nat4x4 dec2x6: op 242 chrome 64, page pinned 900");
        check(hokka_doc_state_op(DOC_IMAGE_ID_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_COUNT, DOC_CHROME, 0, 0, 0) == 1,
              "chrome idx 0 failed nat4x4 dec2x6: op 246 chrome 1, page pinned 1");
        check(hokka_doc_state_op(DOC_IMAGE_ID_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64,
              "chrome idx 0 failed nat4x4 dec2x6: op 247 chrome 64, page pinned 800");
        check(hokka_doc_state_op(DOC_IMAGE_ID_DEC_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48 &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64,
              "chrome idx 0 failed nat4x4 dec2x6: op 248 chrome 48, page pinned 160 (op 247 pinned 800/64 - charge separation)");
        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64 &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64,
              "chrome idx 0 failed nat4x4 dec2x6: op 249 chrome 64, page pinned 900 (op 247 pinned 800/64 - dec separation)");
        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48 &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64,
              "chrome idx 0 failed nat4x4 dec2x6: op 250 chrome 48, page pinned 160 (op 248 pinned 160/48 - pinned overlap; op 249 pinned 900/64 - charge separation)");
        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64,
              "chrome idx 0 failed nat4x4 dec2x6: op 251 chrome 1, page pinned 1 (op 213 pinned 1/1 - pinned overlap; op 250 pinned 160/48 - count/charge separation; op 249 pinned 900/64 - charge separation)");
        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_LEDGER_ADOPTED, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_LEDGER_ADOPTED, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_COUNT, DOC_CHROME, 0, 0, 0) == 1,
              "chrome idx 0 failed nat4x4 dec2x6: op 252 chrome 1, page pinned 2 (op 209 pinned 2/1 - pinned overlap; op 249 pinned 900/64 - count/charge separation; op 251 pinned 1/1 - twin separation)");
        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_COUNT, DOC_CHROME, 0, 0, 0) == 1,
              "chrome idx 0 failed nat4x4 dec2x6: op 253 chrome 1, page pinned 1 (op 213 pinned 1/1 - pinned overlap; op 227 pinned 1/1 - failed separation pinned; op 252 pinned 2/1 - twin separation)");
        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64 &&
              hokka_doc_state_op(DOC_IMAGE_ADOPTED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_ADOPTED_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 1,
              "chrome idx 0 failed nat4x4 dec2x6: op 254 chrome 64, page pinned 800 (op 230 pinned 800/64 - pinned overlap; op 233 pinned 800/64 - failed-gated twin; op 253 pinned 1/1 - count/charge separation)");
        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48 &&
              hokka_doc_state_op(DOC_IMAGE_ADOPTED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_ADOPTED_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64,
              "chrome idx 0 failed nat4x4 dec2x6: op 255 chrome 48, page pinned 160 (op 231 pinned 160/48 - pinned overlap; op 234 pinned 160/48 - failed-gated twin; op 253 pinned 1/1 - count/charge separation; op 254 pinned 800/64 - charge separation)");
        stamp_image(DOC_PAGE, 99, 1, 3, 8, 8, 8, 8);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_CHROME, 0, 0, 0) == 1,
              "out-of-range failed stamp (idx 99) moves no failed-with-img_id count");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_CHROME, 0, 0, 0) == 1,
              "out-of-range failed stamp (idx 99) moves no failed-with-img_id decoded count");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE, 0, 0, 0) == 2,
              "out-of-range failed stamp (idx 99) moves no failed-with-img_id decoded bytes");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE, 0, 0, 0) == 2,
              "out-of-range failed stamp (idx 99) moves no failed-with-img_id natural bytes");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE, 0, 0, 0) == 2,
              "out-of-range failed stamp (idx 99) moves no failed-with-img_id natural count");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE, 0, 0, 0) == 2,
              "out-of-range failed stamp (idx 99) moves no failed-with-img_id both-dims count");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE, 0, 0, 0) == 2,
              "out-of-range failed stamp (idx 99) moves no failed-with-img_id both-dims natural bytes");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE, 0, 0, 0) == 2,
              "out-of-range failed stamp (idx 99) moves no failed-with-img_id both-dims decoded bytes");
        check(hokka_doc_state_op(DOC_IMAGE_ADOPTED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_ADOPTED_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64,
              "out-of-range stamp (idx 99) moves no adopted both-dims natural bytes");
        check(hokka_doc_state_op(DOC_IMAGE_ADOPTED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_ADOPTED_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48,
              "out-of-range stamp (idx 99) moves no adopted both-dims decoded bytes");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 1,
              "out-of-range stamp (idx 99) moves no failed both-dims count");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64,
              "out-of-range stamp (idx 99) moves no failed both-dims natural bytes");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48,
              "out-of-range stamp (idx 99) moves no failed both-dims decoded bytes");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64,
              "out-of-range stamp (idx 99) moves no failed decoded-gated natural bytes");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48,
              "out-of-range stamp (idx 99) moves no failed natural-gated decoded bytes");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64,
              "out-of-range stamp (idx 99) moves no failed-with-img_id decoded-gated natural bytes");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48,
              "out-of-range stamp (idx 99) moves no failed-with-img_id decoded-gated decoded bytes");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48,
              "out-of-range stamp (idx 99) moves no failed-with-img_id natural-gated decoded bytes");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64,
              "out-of-range stamp (idx 99) moves no failed natural-gated natural bytes");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64,
              "out-of-range stamp (idx 99) moves no failed-with-img_id natural-gated natural bytes");
        check(hokka_doc_state_op(DOC_IMAGE_ID_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_COUNT, DOC_CHROME, 0, 0, 0) == 1,
              "out-of-range stamp (idx 99) moves no with-img_id decoded count");
        check(hokka_doc_state_op(DOC_IMAGE_ID_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64,
              "out-of-range stamp (idx 99) moves no with-img_id decoded-gated natural bytes");
        check(hokka_doc_state_op(DOC_IMAGE_ID_DEC_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48,
              "out-of-range stamp (idx 99) moves no with-img_id decoded-gated decoded bytes");
        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64,
              "out-of-range stamp (idx 99) moves no total natural bytes");
        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48,
              "out-of-range stamp (idx 99) moves no total decoded bytes");
        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_COUNT, DOC_CHROME, 0, 0, 0) == 1,
              "out-of-range stamp (idx 99) moves no total decoded count");
        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_COUNT, DOC_CHROME, 0, 0, 0) == 1,
              "out-of-range stamp (idx 99) moves no total natural count");
        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 1,
              "out-of-range stamp (idx 99) moves no total both-dims count");
        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64,
              "out-of-range stamp (idx 99) moves no total both-dims natural bytes");
        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48,
              "out-of-range stamp (idx 99) moves no total both-dims decoded bytes");

        const uint64_t fused_page = hokka_doc_state_op(DOC_LEDGER_TOTAL, DOC_PAGE, 0, 0, 0);
        const uint64_t fused_chrome = hokka_doc_state_op(DOC_LEDGER_TOTAL, DOC_CHROME, 0, 0, 0);
        (void)hokka_doc_select(DOC_CHROME);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_PAGE, 4242u, 7u, 99ULL) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_COUNT, DOC_PAGE, 0, 0, 0) == 2,
              "nonzero op 222 identical from chrome selection (far args ignored)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_COUNT, DOC_PAGE, 4242u, 7u, 99ULL) == 1,
              "nonzero op 223 identical from chrome selection (far args ignored)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_BYTES, DOC_PAGE, 4242u, 7u, 99ULL) == 160,
              "nonzero op 224 identical from chrome selection (far args ignored)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_PAGE, 4242u, 7u, 99ULL) == 900,
              "nonzero op 225 identical from chrome selection (far args ignored)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_COUNT, DOC_PAGE, 4242u, 7u, 99ULL) == 2,
              "nonzero op 226 identical from chrome selection (far args ignored)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_PAGE, 4242u, 7u, 99ULL) == 1,
              "nonzero op 227 identical from chrome selection (far args ignored)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_NAT_BYTES, DOC_PAGE, 4242u, 7u, 99ULL) == 800,
              "nonzero op 228 identical from chrome selection (far args ignored)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_DEC_BYTES, DOC_PAGE, 4242u, 7u, 99ULL) == 160,
              "nonzero op 229 identical from chrome selection (far args ignored)");
              check(hokka_doc_state_op(DOC_IMAGE_ADOPTED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
                    hokka_doc_state_op(DOC_IMAGE_ADOPTED_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64,
                    "nonzero op 230 identical from chrome selection (far args ignored)");
                    check(hokka_doc_state_op(DOC_IMAGE_ADOPTED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
                          hokka_doc_state_op(DOC_IMAGE_ADOPTED_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48,
                          "nonzero op 231 identical from chrome selection (far args ignored)");
                          check(hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
                                hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 1,
                                "nonzero op 232 identical from chrome selection (far args ignored)");
                                check(hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
                                      hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64,
                                      "nonzero op 233 identical from chrome selection (far args ignored)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48,
              "nonzero op 235 identical from chrome selection (far args ignored)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_NAT_BYTES, DOC_PAGE, 4242u, 7u, 99ULL) == 800,
              "nonzero op 235 identical from chrome selection (far args ignored)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_DEC_BYTES, DOC_PAGE, 4242u, 7u, 99ULL) == 160,
              "nonzero op 237 identical from chrome selection (far args ignored)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_NAT_BYTES, DOC_PAGE, 4242u, 7u, 99ULL) == 800,
              "nonzero op 238 identical from chrome selection (far args ignored)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_DEC_BYTES, DOC_PAGE, 4242u, 7u, 99ULL) == 160,
              "nonzero op 239 identical from chrome selection (far args ignored)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_DEC_BYTES, DOC_PAGE, 4242u, 7u, 99ULL) == 160,
              "nonzero op 240 identical from chrome selection (far args ignored)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_NAT_BYTES, DOC_PAGE, 4242u, 7u, 99ULL) == 900,
              "nonzero op 241 identical from chrome selection (far args ignored)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_PAGE, 4242u, 7u, 99ULL) == 900,
              "nonzero op 242 identical from chrome selection (far args ignored)");
        check(hokka_doc_state_op(DOC_IMAGE_ID_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_COUNT, DOC_PAGE, 4242u, 7u, 99ULL) == 1,
              "nonzero op 246 identical from chrome selection (far args ignored)");
        check(hokka_doc_state_op(DOC_IMAGE_ID_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64 &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_NAT_BYTES, DOC_PAGE, 4242u, 7u, 99ULL) == 800,
              "nonzero op 247 identical from chrome selection (far args ignored)");
        check(hokka_doc_state_op(DOC_IMAGE_ID_DEC_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48 &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_DEC_BYTES, DOC_PAGE, 4242u, 7u, 99ULL) == 160,
              "nonzero op 248 identical from chrome selection (far args ignored)");
        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_PAGE, 4242u, 7u, 99ULL) == 900,
              "nonzero op 249 identical from chrome selection (far args ignored)");
        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_PAGE, 4242u, 7u, 99ULL) == 160,
              "nonzero op 250 identical from chrome selection (far args ignored)");
        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_COUNT, DOC_PAGE, 4242u, 7u, 99ULL) == 1,
              "nonzero op 251 identical from chrome selection (far args ignored)");
        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_COUNT, DOC_PAGE, 4242u, 7u, 99ULL) == 2,
              "nonzero op 252 identical from chrome selection (far args ignored)");
        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 4242u, 7u, 99ULL) == 1,
              "nonzero op 253 identical from chrome selection (far args ignored)");
        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_PAGE, 4242u, 7u, 99ULL) == 800,
              "nonzero op 254 identical from chrome selection (far args ignored)");
        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_PAGE, 4242u, 7u, 99ULL) == 160,
              "nonzero op 255 identical from chrome selection (far args ignored)");
        (void)hokka_doc_select(DOC_PAGE);
        const int64_t out_len = slice_len(DOC_TEXT_OUT_BUF, DOC_PAGE, 0);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) == page_nodes &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) == chrome_nodes &&
              hokka_doc_state_op(DOC_LEDGER_TOTAL, DOC_PAGE, 0, 0, 0) == fused_page &&
              hokka_doc_state_op(DOC_LEDGER_TOTAL, DOC_CHROME, 0, 0, 0) == fused_chrome &&
              slice_len(DOC_TEXT_OUT_BUF, DOC_PAGE, 0) == out_len,
              "pure reads: op 222/counts/bytes/out_buf unmoved (page selection)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              slice_len(DOC_TEXT_OUT_BUF, DOC_PAGE, 0) == out_len,
              "pure reads: op 223/counts/bytes/out_buf unmoved (page selection)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48 &&
              slice_len(DOC_TEXT_OUT_BUF, DOC_PAGE, 0) == out_len,
              "pure reads: op 224/counts/bytes/out_buf unmoved (page selection)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64 &&
              slice_len(DOC_TEXT_OUT_BUF, DOC_PAGE, 0) == out_len,
              "pure reads: op 225/counts/bytes/out_buf unmoved (page selection)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              slice_len(DOC_TEXT_OUT_BUF, DOC_PAGE, 0) == out_len,
              "pure reads: op 226/counts/bytes/out_buf unmoved (page selection)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              slice_len(DOC_TEXT_OUT_BUF, DOC_PAGE, 0) == out_len,
              "pure reads: op 227/counts/bytes/out_buf unmoved (page selection)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64 &&
              slice_len(DOC_TEXT_OUT_BUF, DOC_PAGE, 0) == out_len,
              "pure reads: op 228/counts/bytes/out_buf unmoved (page selection)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48 &&
              slice_len(DOC_TEXT_OUT_BUF, DOC_PAGE, 0) == out_len,
              "pure reads: op 229/counts/bytes/out_buf unmoved (page selection)");
              check(hokka_doc_state_op(DOC_IMAGE_ADOPTED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
                    hokka_doc_state_op(DOC_IMAGE_ADOPTED_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64,
                    "pure reads: op 230/counts/bytes/out_buf unmoved (page selection)");
                    check(hokka_doc_state_op(DOC_IMAGE_ADOPTED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
                          hokka_doc_state_op(DOC_IMAGE_ADOPTED_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48,
                          "pure reads: op 231/counts/bytes/out_buf unmoved (page selection)");
                          check(hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
                                hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 1,
                                "pure reads: op 232/counts/bytes/out_buf unmoved (page selection)");
                                check(hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
                                      hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64,
                                      "pure reads: op 233/counts/bytes/out_buf unmoved (page selection)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48,
              "pure reads: op 235/counts/bytes/out_buf unmoved (page selection)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64 &&
              slice_len(DOC_TEXT_OUT_BUF, DOC_PAGE, 0) == out_len,
              "pure reads: op 235/counts/bytes/out_buf unmoved (page selection)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48 &&
              slice_len(DOC_TEXT_OUT_BUF, DOC_PAGE, 0) == out_len,
              "pure reads: op 237/counts/bytes/out_buf unmoved (page selection)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64 &&
              slice_len(DOC_TEXT_OUT_BUF, DOC_PAGE, 0) == out_len,
              "pure reads: op 238/counts/bytes/out_buf unmoved (page selection)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48 &&
              slice_len(DOC_TEXT_OUT_BUF, DOC_PAGE, 0) == out_len,
              "pure reads: op 239/counts/bytes/out_buf unmoved (page selection)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48 &&
              slice_len(DOC_TEXT_OUT_BUF, DOC_PAGE, 0) == out_len,
              "pure reads: op 240/counts/bytes/out_buf unmoved (page selection)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64 &&
              slice_len(DOC_TEXT_OUT_BUF, DOC_PAGE, 0) == out_len,
              "pure reads: op 241/counts/bytes/out_buf unmoved (page selection)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64 &&
              slice_len(DOC_TEXT_OUT_BUF, DOC_PAGE, 0) == out_len,
              "pure reads: op 242/counts/bytes/out_buf unmoved (page selection)");
        check(hokka_doc_state_op(DOC_IMAGE_ID_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_COUNT, DOC_CHROME, 0, 0, 0) == 1,
              "pure reads: op 246/counts/bytes/out_buf unmoved (page selection)");
        check(hokka_doc_state_op(DOC_IMAGE_ID_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64,
              "pure reads: op 247/counts/bytes/out_buf unmoved (page selection)");
        check(hokka_doc_state_op(DOC_IMAGE_ID_DEC_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48,
              "pure reads: op 248/counts/bytes/out_buf unmoved (page selection)");
        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64,
              "pure reads: op 249/counts/bytes/out_buf unmoved (page selection)");
        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48,
              "pure reads: op 250/counts/bytes/out_buf unmoved (page selection)");
        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_COUNT, DOC_CHROME, 0, 0, 0) == 1,
              "pure reads: op 251/counts/bytes/out_buf unmoved (page selection)");
        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_COUNT, DOC_CHROME, 0, 0, 0) == 1,
              "pure reads: op 252/counts/bytes/out_buf unmoved (page selection)");
        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              slice_len(DOC_TEXT_OUT_BUF, DOC_PAGE, 0) == out_len,
              "pure reads: op 253/counts/bytes/out_buf unmoved (page selection)");
        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64 &&
              slice_len(DOC_TEXT_OUT_BUF, DOC_PAGE, 0) == out_len,
              "pure reads: op 254/counts/bytes/out_buf unmoved (page selection)");
        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48 &&
              slice_len(DOC_TEXT_OUT_BUF, DOC_PAGE, 0) == out_len,
              "pure reads: op 255/counts/bytes/out_buf unmoved (page selection)");
    }

    // 7. Reset pin: the routed lifecycle reset closes the NAMED
    //    document only — op 222 falls to 0 there (image records
    //    cleared; node/image counts 0), op 211 falls with them,
    //    chrome pins exactly at 1 (op 222). A reload restamps only
    //    that document (fresh unadopted records: ops
    //    211/214/215/216/217/218/219/220/221/222 back to 0, chrome
    //    pinned).
    {
        check(hokka_doc_lifecycle_op(LIFE_RESET, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48,
              "page reset: op 222 falls to 0 with cleared records, chrome pinned 1");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_DEC_COUNT, DOC_CHROME, 0, 0, 0) == 1,
              "page reset: op 223 falls to 0 with cleared records, chrome pinned 1");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48,
              "page reset: op 224 falls to 0 with cleared records, chrome pinned 48");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64,
              "page reset: op 225 falls to 0 with cleared records, chrome pinned 64");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_COUNT, DOC_CHROME, 0, 0, 0) == 1,
              "page reset: op 226 falls to 0 with cleared records, chrome pinned 1");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_COUNT, DOC_CHROME, 0, 0, 0) == 1,
              "page reset: op 227 falls to 0 with cleared records, chrome pinned 1");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64,
              "page reset: op 228 falls to 0 with cleared records, chrome pinned 64");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48,
              "page reset: op 229 falls to 0 with cleared records, chrome pinned 48");
              check(hokka_doc_state_op(DOC_IMAGE_ADOPTED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
                    hokka_doc_state_op(DOC_IMAGE_ADOPTED_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64,
                    "page reset: op 230 falls to 0 with cleared records, chrome pinned 64");
                    check(hokka_doc_state_op(DOC_IMAGE_ADOPTED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
                          hokka_doc_state_op(DOC_IMAGE_ADOPTED_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48,
                          "page reset: op 231 falls to 0 with cleared records, chrome pinned 48");
                          check(hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
                                hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 1,
                                "page reset: op 232 falls to 0 with cleared records, chrome pinned 1");
                                check(hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
                                      hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64,
                                      "page reset: op 233 falls to 0 with cleared records, chrome pinned 64");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48,
              "page reset: op 235 falls to 0 with cleared records, chrome pinned 48");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64,
              "page reset: op 235 falls to 0 with cleared records, chrome pinned 64");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48,
              "page reset: op 237 falls to 0 with cleared records, chrome pinned 48");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64,
              "page reset: op 238 falls to 0 with cleared records, chrome pinned 64");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48,
              "page reset: op 239 falls to 0 with cleared records, chrome pinned 48");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48,
              "page reset: op 240 falls to 0 with cleared records, chrome pinned 48");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64,
              "page reset: op 241 falls to 0 with cleared records, chrome pinned 64");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64,
              "page reset: op 242 falls to 0 with cleared records, chrome pinned 64");
        check(hokka_doc_state_op(DOC_IMAGE_ID_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_COUNT, DOC_CHROME, 0, 0, 0) == 1,
              "page reset: op 246 falls to 0 with cleared records, chrome pinned 1");
        check(hokka_doc_state_op(DOC_IMAGE_ID_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64,
              "page reset: op 247 falls to 0 with cleared records, chrome pinned 64");
        check(hokka_doc_state_op(DOC_IMAGE_ID_DEC_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48,
              "page reset: op 248 falls to 0 with cleared records, chrome pinned 48");
        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64,
              "page reset: op 249 falls to 0 with cleared records, chrome pinned 64");
        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48,
              "page reset: op 250 falls to 0 with cleared records, chrome pinned 48");
        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_COUNT, DOC_CHROME, 0, 0, 0) == 1,
              "page reset: op 251 falls to 0 with cleared records, chrome pinned 1");
        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_COUNT, DOC_CHROME, 0, 0, 0) == 1,
              "page reset: op 252 falls to 0 with cleared records, chrome pinned 1");
        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 1,
              "page reset: op 253 falls to 0 with cleared records, chrome pinned 1");
        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64,
              "page reset: op 254 falls to 0 with cleared records, chrome pinned 64");
        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48,
              "page reset: op 255 falls to 0 with cleared records, chrome pinned 48");
        (void)hokka_doc_select(DOC_PAGE);
        (void)legacy_load(kPageHtml, 800.0f);
        (void)hokka_doc_select(DOC_PAGE);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_COUNT, DOC_CHROME, 0, 0, 0) == 1,
              "page reload restamps its records (ops 211/214/215/216/217/218/219/220/221/222 0); chrome pinned 1");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE, 0, 0, 0) == 2,
              "page reload restamps its records (ops 211/214/215/216/217/218/219/220/221/222/223 0); chrome pinned 1");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 0,
              "page reload restamps its records (ops 211/214/215/216/217/218/219/220/221/222/223/224 0); chrome pinned 48");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 0,
              "page reload restamps its records (ops 211/214/215/216/217/218/219/220/221/222/223/224/225 0); chrome pinned 64");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 0,
              "page reload restamps its records (ops 211/214/215/216/217/218/219/220/221/222/223/224/225/226 0); chrome pinned 1");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 0,
              "page reload restamps its records (ops 211/214/215/216/217/218/219/220/221/222/223/224/225/226/227 0); chrome pinned 1");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 0,
              "page reload restamps its records (ops 211/214/215/216/217/218/219/220/221/222/223/224/225/226/227/228 0); chrome pinned 64");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 0,
              "page reload restamps its records (ops 211/214/215/216/217/218/219/220/221/222/223/224/225/226/227/228/229 0); chrome pinned 48");
        check(hokka_doc_state_op(DOC_IMAGE_ADOPTED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_ADOPTED_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64,
              "page reload restamps its records (ops 211/214/215/216/217/218/219/220/221/222/223/224/225/226/227/228/229/230 0); chrome pinned 64");
        check(hokka_doc_state_op(DOC_IMAGE_ADOPTED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_ADOPTED_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48,
              "page reload restamps its records (ops 211/214/215/216/217/218/219/220/221/222/223/224/225/226/227/228/229/230/231 0); chrome pinned 48");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 1,
              "page reload restamps its records (ops 211/214/215/216/217/218/219/220/221/222/223/224/225/226/227/228/229/230/231/232 0); chrome pinned 1");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64,
              "page reload restamps its records (ops 211/214/215/216/217/218/219/220/221/222/223/224/225/226/227/228/229/230/231/232/233 0); chrome pinned 64");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48,
              "page reload restamps its records (ops 211/214/215/216/217/218/219/220/221/222/223/224/225/226/227/228/229/230/231/232/233/234/235 0); chrome pinned 48");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64,
              "page reload restamps its records (ops 211/214/215/216/217/218/219/220/221/222/223/224/225/226/227/228/229/230/231/232/233/234/235 0); chrome pinned 64");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48,
              "page reload restamps its records (ops 211/214/215/216/217/218/219/220/221/222/223/224/225/226/227/228/229/230/231/232/233/234/235/236/237 0); chrome pinned 48");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64,
              "page reload restamps its records (ops 211/214/215/216/217/218/219/220/221/222/223/224/225/226/227/228/229/230/231/232/233/234/235/236/237/238 0); chrome pinned 64");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48,
              "page reload restamps its records (ops 211/214/215/216/217/218/219/220/221/222/223/224/225/226/227/228/229/230/231/232/233/234/235/236/237/238/239 0); chrome pinned 48");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48,
              "page reload restamps its records (ops 211/214/215/216/217/218/219/220/221/222/223/224/225/226/227/228/229/230/231/232/233/234/235/236/237/238/239/240 0); chrome pinned 48");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64,
              "page reload restamps its records (ops 211/214/215/216/217/218/219/220/221/222/223/224/225/226/227/228/229/230/231/232/233/234/235/236/237/238/239/240/241 0); chrome pinned 64");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64,
              "page reload restamps its records (ops 211/214/215/216/217/218/219/220/221/222/223/224/225/226/227/228/229/230/231/232/233/234/235/236/237/238/239/240/241/242 0); chrome pinned 64");
        check(hokka_doc_state_op(DOC_IMAGE_ID_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_COUNT, DOC_CHROME, 0, 0, 0) == 1,
              "page reload restamps its records (ops 211/214/215/216/217/218/219/220/221/222/223/224/225/226/227/228/229/230/231/232/233/234/235/236/237/238/239/240/241/242/243/244/245/246 0); chrome pinned 1");
        check(hokka_doc_state_op(DOC_IMAGE_ID_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64,
              "page reload restamps its records (ops 211/214/215/216/217/218/219/220/221/222/223/224/225/226/227/228/229/230/231/232/233/234/235/236/237/238/239/240/241/242/243/244/245/246/247 0); chrome pinned 64");
        check(hokka_doc_state_op(DOC_IMAGE_ID_DEC_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48,
              "page reload restamps its records (ops 211/214/215/216/217/218/219/220/221/222/223/224/225/226/227/228/229/230/231/232/233/234/235/236/237/238/239/240/241/242/243/244/245/246/247/248 0); chrome pinned 48");
        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64,
              "page reload restamps its records (ops 211/214/215/216/217/218/219/220/221/222/223/224/225/226/227/228/229/230/231/232/233/234/235/236/237/238/239/240/241/242/243/244/245/246/247/248/249 0); chrome pinned 64");
        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48,
              "page reload restamps its records (ops 211/214/215/216/217/218/219/220/221/222/223/224/225/226/227/228/229/230/231/232/233/234/235/236/237/238/239/240/241/242/243/244/245/246/247/248/249/250 0); chrome pinned 48");
        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_COUNT, DOC_CHROME, 0, 0, 0) == 1,
              "page reload restamps its records (ops 211/214/215/216/217/218/219/220/221/222/223/224/225/226/227/228/229/230/231/232/233/234/235/236/237/238/239/240/241/242/243/244/245/246/247/248/249/250/251 0); chrome pinned 1");
        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_COUNT, DOC_CHROME, 0, 0, 0) == 1,
              "page reload restamps its records (ops 211/214/215/216/217/218/219/220/221/222/223/224/225/226/227/228/229/230/231/232/233/234/235/236/237/238/239/240/241/242/243/244/245/246/247/248/249/250/251/252 0); chrome pinned 1");
    }

    // 8. Legacy pin + refusals: numeric ops 5/19/112/113/114/115/
    //    116/117/194/208/209/211/212/213/214/215/216/217/218/219/220/221/222/223
    //    and text op 0 stand untouched; on the final standing
    //    figures op 19 decomposes per selection (page:
    //    op208(page)+op208(chrome) — no tabs registered in this
    //    judge; chrome: op208(chrome)) and the selection-bound
    //    `hokka_ledger_total_bytes` keeps exactly those fused
    //    semantics under each selection; unknown doc_id answers
    //    0 for op 222/223/224/225/226/227, an unknown op (999) answers 0 from either
    //    document, arg1/arg2/arg_bytes are IGNORED
    //    (far-out-of-range args still answer the standing
    //    figures); none of the refusals mutates anything.
    {
        check(hokka_doc_state_op(DOC_LEDGER_TOTAL, DOC_PAGE, 0, 0, 0) ==
                  hokka_doc_state_op(DOC_LEDGER_CORE, DOC_PAGE, 0, 0, 0) +
                  hokka_doc_state_op(DOC_LEDGER_CORE, DOC_CHROME, 0, 0, 0) &&
              hokka_doc_state_op(DOC_LEDGER_TOTAL, DOC_CHROME, 0, 0, 0) ==
                  hokka_doc_state_op(DOC_LEDGER_CORE, DOC_CHROME, 0, 0, 0),
              "op 19 decomposition pinned on final figures (page fused, chrome alone)");
        (void)hokka_doc_select(DOC_PAGE);
        check(hokka_ledger_total_bytes() ==
                  hokka_doc_state_op(DOC_LEDGER_TOTAL, DOC_PAGE, 0, 0, 0),
              "legacy hokka_ledger_total_bytes under page selection keeps fused semantics (pinned)");
        (void)hokka_doc_select(DOC_CHROME);
        check(hokka_ledger_total_bytes() ==
                  hokka_doc_state_op(DOC_LEDGER_TOTAL, DOC_CHROME, 0, 0, 0),
              "legacy hokka_ledger_total_bytes under chrome selection keeps lone semantics (pinned)");
        (void)hokka_doc_select(DOC_PAGE);
        check(hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) == page_nodes &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) == chrome_nodes &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              slice_equals_str(DOC_TEXT_TITLE, DOC_PAGE, kPageTitle) &&
              slice_equals_str(DOC_TEXT_TITLE, DOC_CHROME, kChromeTitle),
              "batch-16 pinned reads stand (counts, titles)");

        const uint64_t page_failed_id_count = hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_PAGE, 0, 0, 0);
        const uint64_t chrome_failed_id_count = hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_CHROME, 0, 0, 0);
        const uint64_t page_failed_adopted_count = hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_COUNT, DOC_PAGE, 0, 0, 0);
        const uint64_t chrome_failed_adopted_count = hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_COUNT, DOC_CHROME, 0, 0, 0);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_UNKNOWN, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_COUNT, DOC_UNKNOWN, 0, 0, 0) == 0,
              "op 222 with unknown doc_id answers 0");
        const uint64_t page_failed_id_dec_count = hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_COUNT, DOC_PAGE, 0, 0, 0);
        const uint64_t chrome_failed_id_dec_count = hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_COUNT, DOC_CHROME, 0, 0, 0);
        const uint64_t page_failed_id_dec_bytes = hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0);
        const uint64_t chrome_failed_id_dec_bytes = hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_BYTES, DOC_CHROME, 0, 0, 0);
        const uint64_t page_failed_id_nat_bytes = hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0);
        const uint64_t chrome_failed_id_nat_bytes = hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_CHROME, 0, 0, 0);
        const uint64_t page_failed_id_nat_count = hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_COUNT, DOC_PAGE, 0, 0, 0);
        const uint64_t page_failed_id_both_count = hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0);
        const uint64_t chrome_failed_id_both_count = hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_CHROME, 0, 0, 0);
        const uint64_t page_failed_id_both_nat_bytes = hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0);
        const uint64_t chrome_failed_id_both_nat_bytes = hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0);
        const uint64_t page_failed_id_both_dec_bytes = hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0);
        const uint64_t chrome_failed_id_both_dec_bytes = hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0);
        const uint64_t page_adopted_both_nat_bytes = hokka_doc_state_op(DOC_IMAGE_ADOPTED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0);
        const uint64_t chrome_adopted_both_nat_bytes = hokka_doc_state_op(DOC_IMAGE_ADOPTED_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0);
        const uint64_t page_adopted_both_dec_bytes = hokka_doc_state_op(DOC_IMAGE_ADOPTED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0);
        const uint64_t chrome_adopted_both_dec_bytes = hokka_doc_state_op(DOC_IMAGE_ADOPTED_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0);
        const uint64_t page_failed_both_count = hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_COUNT, DOC_PAGE, 0, 0, 0);
        const uint64_t chrome_failed_both_count = hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_COUNT, DOC_CHROME, 0, 0, 0);
        const uint64_t page_failed_both_nat_bytes = hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0);
        const uint64_t chrome_failed_both_nat_bytes = hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0);
        const uint64_t page_failed_both_dec_bytes = hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0);
        const uint64_t chrome_failed_both_dec_bytes = hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0);
        const uint64_t page_failed_dec_nat_bytes = hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0);
        const uint64_t chrome_failed_dec_nat_bytes = hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_NAT_BYTES, DOC_CHROME, 0, 0, 0);
        const uint64_t page_failed_dec_dec_bytes = hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_DEC_BYTES, DOC_PAGE, 0, 0, 0);
        const uint64_t chrome_failed_dec_dec_bytes = hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_DEC_BYTES, DOC_CHROME, 0, 0, 0);
        const uint64_t page_failed_nat_dec_bytes = hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_DEC_BYTES, DOC_PAGE, 0, 0, 0);
        const uint64_t chrome_failed_nat_dec_bytes = hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_DEC_BYTES, DOC_CHROME, 0, 0, 0);
        const uint64_t page_failed_id_dec_nat_bytes = hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0);
        const uint64_t chrome_failed_id_dec_nat_bytes = hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_NAT_BYTES, DOC_CHROME, 0, 0, 0);
        const uint64_t page_failed_id_dec_dec_bytes = hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_DEC_BYTES, DOC_PAGE, 0, 0, 0);
        const uint64_t chrome_failed_id_dec_dec_bytes = hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_DEC_BYTES, DOC_CHROME, 0, 0, 0);
        const uint64_t page_failed_id_nat_dec_bytes = hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_DEC_BYTES, DOC_PAGE, 0, 0, 0);
        const uint64_t chrome_failed_id_nat_dec_bytes = hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_DEC_BYTES, DOC_CHROME, 0, 0, 0);
        const uint64_t page_failed_nat_nat_bytes = hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0);
        const uint64_t chrome_failed_nat_nat_bytes = hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0);
        const uint64_t page_failed_id_nat_nat_bytes = hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0);
        const uint64_t chrome_failed_id_nat_nat_bytes = hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0);
        const uint64_t page_id_count = hokka_doc_state_op(DOC_IMAGE_ID_COUNT, DOC_PAGE, 0, 0, 0);
        const uint64_t chrome_id_count = hokka_doc_state_op(DOC_IMAGE_ID_COUNT, DOC_CHROME, 0, 0, 0);
        const uint64_t page_id_nat_bytes = hokka_doc_state_op(DOC_IMAGE_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0);
        const uint64_t chrome_id_nat_bytes = hokka_doc_state_op(DOC_IMAGE_ID_NAT_BYTES, DOC_CHROME, 0, 0, 0);
        const uint64_t page_id_dec_count = hokka_doc_state_op(DOC_IMAGE_ID_DEC_COUNT, DOC_PAGE, 0, 0, 0);
        const uint64_t page_id_dec_bytes = hokka_doc_state_op(DOC_IMAGE_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0);
        const uint64_t chrome_id_dec_count = hokka_doc_state_op(DOC_IMAGE_ID_DEC_COUNT, DOC_CHROME, 0, 0, 0);
        const uint64_t chrome_id_dec_bytes = hokka_doc_state_op(DOC_IMAGE_ID_DEC_BYTES, DOC_CHROME, 0, 0, 0);
        const uint64_t page_id_dec_nat_bytes = hokka_doc_state_op(DOC_IMAGE_ID_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0);
        const uint64_t chrome_id_dec_nat_bytes = hokka_doc_state_op(DOC_IMAGE_ID_DEC_NAT_BYTES, DOC_CHROME, 0, 0, 0);
        const uint64_t page_id_dec_dec_bytes = hokka_doc_state_op(DOC_IMAGE_ID_DEC_DEC_BYTES, DOC_PAGE, 0, 0, 0);
        const uint64_t chrome_id_dec_dec_bytes = hokka_doc_state_op(DOC_IMAGE_ID_DEC_DEC_BYTES, DOC_CHROME, 0, 0, 0);
        const uint64_t page_total_nat_bytes = hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_PAGE, 0, 0, 0);
        const uint64_t chrome_total_nat_bytes = hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_CHROME, 0, 0, 0);
        const uint64_t page_total_dec_bytes = hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_PAGE, 0, 0, 0);
        const uint64_t chrome_total_dec_bytes = hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_CHROME, 0, 0, 0);
        const uint64_t page_total_dec_count = hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_COUNT, DOC_PAGE, 0, 0, 0);
        const uint64_t chrome_total_dec_count = hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_COUNT, DOC_CHROME, 0, 0, 0);
        const uint64_t page_total_nat_count = hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_COUNT, DOC_PAGE, 0, 0, 0);
        const uint64_t chrome_total_nat_count = hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_COUNT, DOC_CHROME, 0, 0, 0);
        const uint64_t page_total_both_count = hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0);
        const uint64_t chrome_total_both_count = hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_CHROME, 0, 0, 0);
        const uint64_t page_total_both_nat_bytes = hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0);
        const uint64_t chrome_total_both_nat_bytes = hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0);
        const uint64_t page_total_both_dec_bytes = hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0);
        const uint64_t chrome_total_both_dec_bytes = hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0);
        const uint64_t chrome_failed_id_nat_count = hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_COUNT, DOC_CHROME, 0, 0, 0);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_COUNT, DOC_UNKNOWN, 0, 0, 0) == 0,
              "op 223 with unknown doc_id answers 0");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_BYTES, DOC_UNKNOWN, 0, 0, 0) == 0,
              "op 224 with unknown doc_id answers 0");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_UNKNOWN, 0, 0, 0) == 0,
              "op 225 with unknown doc_id answers 0");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_COUNT, DOC_UNKNOWN, 0, 0, 0) == 0,
              "op 226 with unknown doc_id answers 0");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_UNKNOWN, 0, 0, 0) == 0,
              "op 227 with unknown doc_id answers 0");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_NAT_BYTES, DOC_UNKNOWN, 0, 0, 0) == 0,
              "op 228 with unknown doc_id answers 0");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_DEC_BYTES, DOC_UNKNOWN, 0, 0, 0) == 0,
              "op 229 with unknown doc_id answers 0");
              check(hokka_doc_state_op(DOC_IMAGE_ADOPTED_BOTH_NAT_BYTES, DOC_UNKNOWN, 0, 0, 0) == 0,
                    "op 230 with unknown doc_id answers 0");
                    check(hokka_doc_state_op(DOC_IMAGE_ADOPTED_BOTH_DEC_BYTES, DOC_UNKNOWN, 0, 0, 0) == 0,
                          "op 231 with unknown doc_id answers 0");
                          check(hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_COUNT, DOC_UNKNOWN, 0, 0, 0) == 0,
                                "op 232 with unknown doc_id answers 0");
                                check(hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_NAT_BYTES, DOC_UNKNOWN, 0, 0, 0) == 0,
                                      "op 233 with unknown doc_id answers 0");
                                check(hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_DEC_BYTES, DOC_UNKNOWN, 0, 0, 0) == 0,
                                      "op 234 with unknown doc_id answers 0");
                                check(hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_NAT_BYTES, DOC_UNKNOWN, 0, 0, 0) == 0,
                                      "op 235 with unknown doc_id answers 0");
                                check(hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_DEC_BYTES, DOC_UNKNOWN, 0, 0, 0) == 0,
                                      "op 236 with unknown doc_id answers 0");
                                check(hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_DEC_BYTES, DOC_UNKNOWN, 0, 0, 0) == 0,
                                      "op 237 with unknown doc_id answers 0");
                                check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_NAT_BYTES, DOC_UNKNOWN, 0, 0, 0) == 0,
                                      "op 238 with unknown doc_id answers 0");
                                check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_DEC_BYTES, DOC_UNKNOWN, 0, 0, 0) == 0,
                                      "op 239 with unknown doc_id answers 0");
                                check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_DEC_BYTES, DOC_UNKNOWN, 0, 0, 0) == 0,
                                      "op 240 with unknown doc_id answers 0");
                                check(hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_NAT_BYTES, DOC_UNKNOWN, 0, 0, 0) == 0,
                                      "op 241 with unknown doc_id answers 0");
                                check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_UNKNOWN, 0, 0, 0) == 0,
                                      "op 242 with unknown doc_id answers 0");
                                check(hokka_doc_state_op(DOC_IMAGE_ID_DEC_COUNT, DOC_UNKNOWN, 0, 0, 0) == 0,
              "op 246 with unknown doc_id answers 0");
        check(hokka_doc_state_op(DOC_IMAGE_ID_DEC_NAT_BYTES, DOC_UNKNOWN, 0, 0, 0) == 0,
              "op 247 with unknown doc_id answers 0");
        check(hokka_doc_state_op(DOC_IMAGE_ID_DEC_DEC_BYTES, DOC_UNKNOWN, 0, 0, 0) == 0,
              "op 248 with unknown doc_id answers 0");
        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_UNKNOWN, 0, 0, 0) == 0,
              "op 249 with unknown doc_id answers 0");
        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_UNKNOWN, 0, 0, 0) == 0,
              "op 250 with unknown doc_id answers 0");
        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_COUNT, DOC_UNKNOWN, 0, 0, 0) == 0,
              "op 251 with unknown doc_id answers 0");
        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_COUNT, DOC_UNKNOWN, 0, 0, 0) == 0,
              "op 252 with unknown doc_id answers 0");
        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_UNKNOWN, 0, 0, 0) == 0,
              "op 253 with unknown doc_id answers 0");
        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_UNKNOWN, 0, 0, 0) == 0,
              "op 254 with unknown doc_id answers 0");
        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_UNKNOWN, 0, 0, 0) == 0,
              "op 255 with unknown doc_id answers 0");
        check(hokka_doc_state_op(999, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(999, DOC_CHROME, 0, 0, 0) == 0,
              "unknown numeric op 999 answers 0 from either document");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_PAGE, 4242u, 7u, 99ULL) == page_failed_id_count &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_CHROME, 4242u, 7u, 99ULL) == chrome_failed_id_count &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_COUNT, DOC_PAGE, 4242u, 7u, 99ULL) == page_failed_adopted_count &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_COUNT, DOC_CHROME, 4242u, 7u, 99ULL) == chrome_failed_adopted_count &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_COUNT, DOC_PAGE, 4242u, 7u, 99ULL) == page_failed_id_dec_count &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_COUNT, DOC_CHROME, 4242u, 7u, 99ULL) == chrome_failed_id_dec_count,
              "arg1/arg2/arg_bytes ignored: far-out-of-range args still answer standing figures");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_BYTES, DOC_PAGE, 4242u, 7u, 99ULL) == page_failed_id_dec_bytes &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_BYTES, DOC_CHROME, 4242u, 7u, 99ULL) == chrome_failed_id_dec_bytes,
              "arg1/arg2/arg_bytes ignored for op 224: far-out-of-range args still answer standing figures");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_PAGE, 4242u, 7u, 99ULL) == page_failed_id_nat_bytes &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_CHROME, 4242u, 7u, 99ULL) == chrome_failed_id_nat_bytes,
              "arg1/arg2/arg_bytes ignored for op 225: far-out-of-range args still answer standing figures");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_COUNT, DOC_PAGE, 4242u, 7u, 99ULL) == page_failed_id_nat_count &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_COUNT, DOC_CHROME, 4242u, 7u, 99ULL) == chrome_failed_id_nat_count,
              "arg1/arg2/arg_bytes ignored for op 226: far-out-of-range args still answer standing figures");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_PAGE, 4242u, 7u, 99ULL) == page_failed_id_both_count &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_CHROME, 4242u, 7u, 99ULL) == chrome_failed_id_both_count,
              "arg1/arg2/arg_bytes ignored for op 227: far-out-of-range args still answer standing figures");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_NAT_BYTES, DOC_PAGE, 4242u, 7u, 99ULL) == page_failed_id_both_nat_bytes &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_NAT_BYTES, DOC_CHROME, 4242u, 7u, 99ULL) == chrome_failed_id_both_nat_bytes,
              "arg1/arg2/arg_bytes ignored for op 228: far-out-of-range args still answer standing figures");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_DEC_BYTES, DOC_PAGE, 4242u, 7u, 99ULL) == page_failed_id_both_dec_bytes &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_DEC_BYTES, DOC_CHROME, 4242u, 7u, 99ULL) == chrome_failed_id_both_dec_bytes,
              "arg1/arg2/arg_bytes ignored for op 229: far-out-of-range args still answer standing figures");
        check(hokka_doc_state_op(DOC_IMAGE_ADOPTED_BOTH_NAT_BYTES, DOC_PAGE, 4242u, 7u, 99ULL) == page_adopted_both_nat_bytes &&
              hokka_doc_state_op(DOC_IMAGE_ADOPTED_BOTH_NAT_BYTES, DOC_CHROME, 4242u, 7u, 99ULL) == chrome_adopted_both_nat_bytes,
              "arg1/arg2/arg_bytes ignored for op 230: far-out-of-range args still answer standing figures");
              check(hokka_doc_state_op(DOC_IMAGE_ADOPTED_BOTH_DEC_BYTES, DOC_PAGE, 4242u, 7u, 99ULL) == page_adopted_both_dec_bytes &&
                    hokka_doc_state_op(DOC_IMAGE_ADOPTED_BOTH_DEC_BYTES, DOC_CHROME, 4242u, 7u, 99ULL) == chrome_adopted_both_dec_bytes,
                    "arg1/arg2/arg_bytes ignored for op 231: far-out-of-range args still answer standing figures");
                    check(hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_COUNT, DOC_PAGE, 4242u, 7u, 99ULL) == page_failed_both_count &&
                          hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_COUNT, DOC_CHROME, 4242u, 7u, 99ULL) == chrome_failed_both_count,
                          "arg1/arg2/arg_bytes ignored for op 232: far-out-of-range args still answer standing figures");
                          check(hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_NAT_BYTES, DOC_PAGE, 4242u, 7u, 99ULL) == page_failed_both_nat_bytes &&
                                hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_NAT_BYTES, DOC_CHROME, 4242u, 7u, 99ULL) == chrome_failed_both_nat_bytes,
                                "arg1/arg2/arg_bytes ignored for op 233: far-out-of-range args still answer standing figures");
                          check(hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_DEC_BYTES, DOC_PAGE, 4242u, 7u, 99ULL) == page_failed_both_dec_bytes &&
                                hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_DEC_BYTES, DOC_CHROME, 4242u, 7u, 99ULL) == chrome_failed_both_dec_bytes,
                                "arg1/arg2/arg_bytes ignored for op 235: far-out-of-range args still answer standing figures");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_NAT_BYTES, DOC_PAGE, 4242u, 7u, 99ULL) == page_failed_dec_nat_bytes &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_NAT_BYTES, DOC_CHROME, 4242u, 7u, 99ULL) == chrome_failed_dec_nat_bytes,
              "arg1/arg2/arg_bytes ignored for op 235: far-out-of-range args still answer standing figures");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_DEC_BYTES, DOC_PAGE, 4242u, 7u, 99ULL) == page_failed_dec_dec_bytes &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_DEC_BYTES, DOC_CHROME, 4242u, 7u, 99ULL) == chrome_failed_dec_dec_bytes,
              "arg1/arg2/arg_bytes ignored for op 236: far-out-of-range args still answer standing figures");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_DEC_BYTES, DOC_PAGE, 4242u, 7u, 99ULL) == page_failed_nat_dec_bytes &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_DEC_BYTES, DOC_CHROME, 4242u, 7u, 99ULL) == chrome_failed_nat_dec_bytes,
              "arg1/arg2/arg_bytes ignored for op 237: far-out-of-range args still answer standing figures");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_NAT_BYTES, DOC_PAGE, 4242u, 7u, 99ULL) == page_failed_id_dec_nat_bytes &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_NAT_BYTES, DOC_CHROME, 4242u, 7u, 99ULL) == chrome_failed_id_dec_nat_bytes,
              "arg1/arg2/arg_bytes ignored for op 238: far-out-of-range args still answer standing figures");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_DEC_BYTES, DOC_PAGE, 4242u, 7u, 99ULL) == page_failed_id_dec_dec_bytes &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_DEC_BYTES, DOC_CHROME, 4242u, 7u, 99ULL) == chrome_failed_id_dec_dec_bytes,
              "arg1/arg2/arg_bytes ignored for op 239: far-out-of-range args still answer standing figures");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_DEC_BYTES, DOC_PAGE, 4242u, 7u, 99ULL) == page_failed_id_nat_dec_bytes &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_DEC_BYTES, DOC_CHROME, 4242u, 7u, 99ULL) == chrome_failed_id_nat_dec_bytes,
              "arg1/arg2/arg_bytes ignored for op 240: far-out-of-range args still answer standing figures");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_NAT_BYTES, DOC_PAGE, 4242u, 7u, 99ULL) == page_failed_nat_nat_bytes &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_NAT_BYTES, DOC_CHROME, 4242u, 7u, 99ULL) == chrome_failed_nat_nat_bytes,
              "arg1/arg2/arg_bytes ignored for op 241: far-out-of-range args still answer standing figures");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_PAGE, 4242u, 7u, 99ULL) == page_failed_id_nat_nat_bytes &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_CHROME, 4242u, 7u, 99ULL) == chrome_failed_id_nat_nat_bytes,
              "arg1/arg2/arg_bytes ignored for op 242: far-out-of-range args still answer standing figures");
        check(hokka_doc_state_op(DOC_IMAGE_ID_DEC_COUNT, DOC_PAGE, 4242u, 7u, 99ULL) == page_id_dec_count &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_COUNT, DOC_CHROME, 4242u, 7u, 99ULL) == chrome_id_dec_count,
              "arg1/arg2/arg_bytes ignored for op 246: far-out-of-range args still answer standing figures");
        check(hokka_doc_state_op(DOC_IMAGE_ID_DEC_NAT_BYTES, DOC_PAGE, 4242u, 7u, 99ULL) == page_id_dec_nat_bytes &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_NAT_BYTES, DOC_CHROME, 4242u, 7u, 99ULL) == chrome_id_dec_nat_bytes,
              "arg1/arg2/arg_bytes ignored for op 247: far-out-of-range args still answer standing figures");
        check(hokka_doc_state_op(DOC_IMAGE_ID_DEC_DEC_BYTES, DOC_PAGE, 4242u, 7u, 99ULL) == page_id_dec_dec_bytes &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_DEC_BYTES, DOC_CHROME, 4242u, 7u, 99ULL) == chrome_id_dec_dec_bytes,
              "arg1/arg2/arg_bytes ignored for op 248: far-out-of-range args still answer standing figures");
        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_PAGE, 4242u, 7u, 99ULL) == page_total_nat_bytes &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_CHROME, 4242u, 7u, 99ULL) == chrome_total_nat_bytes,
              "arg1/arg2/arg_bytes ignored for op 249: far-out-of-range args still answer standing figures");
        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_PAGE, 4242u, 7u, 99ULL) == page_total_dec_bytes &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_CHROME, 4242u, 7u, 99ULL) == chrome_total_dec_bytes,
              "arg1/arg2/arg_bytes ignored for op 250: far-out-of-range args still answer standing figures");
        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_COUNT, DOC_PAGE, 4242u, 7u, 99ULL) == page_total_dec_count &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_COUNT, DOC_CHROME, 4242u, 7u, 99ULL) == chrome_total_dec_count,
              "arg1/arg2/arg_bytes ignored for op 251: far-out-of-range args still answer standing figures");
        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_COUNT, DOC_PAGE, 4242u, 7u, 99ULL) == page_total_nat_count &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_COUNT, DOC_CHROME, 4242u, 7u, 99ULL) == chrome_total_nat_count,
              "arg1/arg2/arg_bytes ignored for op 252: far-out-of-range args still answer standing figures");
        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 4242u, 7u, 99ULL) == page_total_both_count &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_CHROME, 4242u, 7u, 99ULL) == chrome_total_both_count,
              "arg1/arg2/arg_bytes ignored for op 253: far-out-of-range args still answer standing figures");
        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_PAGE, 4242u, 7u, 99ULL) == page_total_both_nat_bytes &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_CHROME, 4242u, 7u, 99ULL) == chrome_total_both_nat_bytes,
              "arg1/arg2/arg_bytes ignored for op 254: far-out-of-range args still answer standing figures");
        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_PAGE, 4242u, 7u, 99ULL) == page_total_both_dec_bytes &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_CHROME, 4242u, 7u, 99ULL) == chrome_total_both_dec_bytes,
              "arg1/arg2/arg_bytes ignored for op 255: far-out-of-range args still answer standing figures");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_PAGE, 0, 0, 0) == page_failed_id_count &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_CHROME, 0, 0, 0) == chrome_failed_id_count &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_COUNT, DOC_PAGE, 0, 0, 0) == page_failed_adopted_count &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_COUNT, DOC_CHROME, 0, 0, 0) == chrome_failed_adopted_count &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_COUNT, DOC_PAGE, 0, 0, 0) == page_failed_id_dec_count &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_COUNT, DOC_CHROME, 0, 0, 0) == chrome_failed_id_dec_count &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == page_failed_id_dec_bytes &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_BYTES, DOC_CHROME, 0, 0, 0) == chrome_failed_id_dec_bytes &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == page_failed_id_nat_bytes &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_CHROME, 0, 0, 0) == chrome_failed_id_nat_bytes &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_COUNT, DOC_PAGE, 0, 0, 0) == page_failed_id_nat_count &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == page_failed_id_both_count &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == chrome_failed_id_both_count &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == page_failed_id_both_nat_bytes &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == chrome_failed_id_both_nat_bytes &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == page_failed_id_both_dec_bytes &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == chrome_failed_id_both_dec_bytes &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_COUNT, DOC_CHROME, 0, 0, 0) == chrome_failed_id_nat_count &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == page_failed_dec_nat_bytes &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_NAT_BYTES, DOC_CHROME, 0, 0, 0) == chrome_failed_dec_nat_bytes &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_DEC_BYTES, DOC_PAGE, 0, 0, 0) == page_failed_dec_dec_bytes &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_DEC_BYTES, DOC_CHROME, 0, 0, 0) == chrome_failed_dec_dec_bytes &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_DEC_BYTES, DOC_PAGE, 0, 0, 0) == page_failed_nat_dec_bytes &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_DEC_BYTES, DOC_CHROME, 0, 0, 0) == chrome_failed_nat_dec_bytes &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == page_failed_id_dec_nat_bytes &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_NAT_BYTES, DOC_CHROME, 0, 0, 0) == chrome_failed_id_dec_nat_bytes &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_DEC_BYTES, DOC_PAGE, 0, 0, 0) == page_failed_id_dec_dec_bytes &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_DEC_BYTES, DOC_CHROME, 0, 0, 0) == chrome_failed_id_dec_dec_bytes &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_DEC_BYTES, DOC_PAGE, 0, 0, 0) == page_failed_id_nat_dec_bytes &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_DEC_BYTES, DOC_CHROME, 0, 0, 0) == chrome_failed_id_nat_dec_bytes &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == page_failed_nat_nat_bytes &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == chrome_failed_nat_nat_bytes &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_PAGE, 0, 0, 0) == page_failed_id_nat_nat_bytes &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES, DOC_CHROME, 0, 0, 0) == chrome_failed_id_nat_nat_bytes &&
              hokka_doc_state_op(DOC_IMAGE_ID_COUNT, DOC_PAGE, 0, 0, 0) == page_id_count &&
              hokka_doc_state_op(DOC_IMAGE_ID_COUNT, DOC_CHROME, 0, 0, 0) == chrome_id_count &&
              hokka_doc_state_op(DOC_IMAGE_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == page_id_nat_bytes &&
              hokka_doc_state_op(DOC_IMAGE_ID_NAT_BYTES, DOC_CHROME, 0, 0, 0) == chrome_id_nat_bytes &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_COUNT, DOC_PAGE, 0, 0, 0) == page_id_dec_count &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_COUNT, DOC_CHROME, 0, 0, 0) == chrome_id_dec_count &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == page_id_dec_bytes &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_BYTES, DOC_CHROME, 0, 0, 0) == chrome_id_dec_bytes &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == page_id_dec_nat_bytes &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_NAT_BYTES, DOC_CHROME, 0, 0, 0) == chrome_id_dec_nat_bytes &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_DEC_BYTES, DOC_PAGE, 0, 0, 0) == page_id_dec_dec_bytes &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_DEC_BYTES, DOC_CHROME, 0, 0, 0) == chrome_id_dec_dec_bytes &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_PAGE, 0, 0, 0) == page_total_nat_bytes &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_BYTES, DOC_CHROME, 0, 0, 0) == chrome_total_nat_bytes &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_PAGE, 0, 0, 0) == page_total_dec_bytes &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_BYTES, DOC_CHROME, 0, 0, 0) == chrome_total_dec_bytes &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_COUNT, DOC_PAGE, 0, 0, 0) == page_total_dec_count &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_DEC_COUNT, DOC_CHROME, 0, 0, 0) == chrome_total_dec_count &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_COUNT, DOC_PAGE, 0, 0, 0) == page_total_nat_count &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_NAT_COUNT, DOC_CHROME, 0, 0, 0) == chrome_total_nat_count &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == page_total_both_count &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == chrome_total_both_count &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == page_total_both_nat_bytes &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == chrome_total_both_nat_bytes &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == page_total_both_dec_bytes &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == chrome_total_both_dec_bytes &&
              slice_len(999, DOC_PAGE, 0) == 0,
              "unknown-doc/op and ignored-arg reads mutate no figures or counts");
    }

    printf("RESULT %s\n", g_fail ? "FAIL" : "PASS");
    return g_fail ? 1 : 0;
}
