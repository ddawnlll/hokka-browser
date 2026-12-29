#!/usr/bin/env python3
"""Batch228 judge: transpose batch227 fbgidnatb (FAILED background img_id-gated
NATURAL BYTES op349) -> fbgiddecb (FAILED background img_id-gated DECODED BYTES
op350). Same stamp sequence (decoded charge replaces natural charge).
Parent: op346 natural 36/72 -> op347 decoded 24/8 (bg adopted 24, chrome adopted 8).
Inside-parents: op289 nat 36/72 -> op290 decoded 24/8. Partition companions:
op325 nat unfailed -> op326 decoded unfailed; op331 nat failed-both -> op332 decoded.
op245 total decoded (268 at bg-adopted stamps) is the decoded analogue of op244's
936 nat (= op347 + owned-id-dec scan 244-at-those-stamps... transposed in sec9).
Target charges: page bg-failed-img77 24 (2x3x4), chrome bg-failed-img5 8 (2x1x4).
Sec9 transposed: failed legs charge 24 except nat-zero failed legs still charge 24
(NO nat term -- dec separation, the mirror of 227's dec0 legs charging 36),
dec-zero failed legs fall to 0 by the dec product (nat legs' mirror).
Values from derive-batch228-faileddec.py (70 rows 0 bad; op347/op290/op332 columns cross-checked).
"""
import pathlib
ROOT = pathlib.Path.cwd()
s = (ROOT / "judges/multidoc/fbgidnatb_route_doc_test.c").read_text()

hdr_end = s.index("#include <stdint.h>")
header = """// ============================================================================
// fbgiddecb_route_doc_test.c - the per-document FAILED BACKGROUND
//            image IMG_ID-GATED DECODED BYTES resolves in the named
//            document (batch 228)
// ============================================================================
//
// WHY
//   Op 347 (batch 225) charges the background records with a
//   nonzero img_id with NO failed term and NO dims gate,
//   op 332 (batch 210) charges the failed background records
//   at BOTH dims that ALSO carry a nonzero img_id, op 314
//   (batch 192) charges the failed background records at BOTH
//   dims without the img_id split, op 290 (batch 166) charges
//   the ownerless records with NO img_id split and NO dims
//   gate, op 229 counts the failed adopted records with an
//   img_id without the owner split, op 349 (batch 227) charges
//   the failed background records with a nonzero img_id with
//   NO dims gate (natural charge), op 348 (batch 226) counts
//   the same slice, but no aggregate charges
//   the FAILED BACKGROUND records that carry a nonzero
//   img_id with NO dims gate - the failed twin of
//   `background_id_decoded_image_bytes` op 347 (batch 225) on
//   the failed term, exactly as
//   `failed_background_id_natural_image_bytes` op 349
//   (batch 227) twins `background_id_natural_image_bytes`
//   op 346 (batch 224) on the failed term and this charge
//   twins op 347 on the failed term - the failed background
//   img_id-gated decoded family member; it partitions op
//   347's failed slice (with the unfailed scan complement)
//   and sits inside op 290. A host auditing the decoded
//   bytes of failed background resources could not charge
//   how many failed background records stand with an identity
//   without per-record op-112/117/118 scans. This charge
//   resolves op 347 == unfailed-background-id decoded scan +
//   op 350 on EVERY stamp (pinned 0==0+0 fresh, 0==0+0 at the
//   owned adopted stamp, 0==0+0 with the owned record itself
//   stamp-failed at img 9, 0==0+0 with the background record
//   failed at img 0 - the img_id gate drops the background
//   record here while op 314 still charges it, 24==24+0 with
//   the background record adopted not-failed at img 77 - the
//   failed gate drops it here while op 326 charges it,
//   0==0+0 with the background record adopted at img 0 -
//   the img_id gate drops it here while op 290 still
//   charges it, 24==0+24 with the background record failed
//   at img 77, 0==0+0 at every bg zero-dims stamp - the bg
//   stamps there all stand at img_id 0, 0==0+0 with the
//   second owned record stamp-failed at img 7, 0==0+0 with
//   that record re-stamped failed at img_id 0, 8==0+8 in
//   chrome with the failed owned record beside the
//   background record failed at img 5, 8==8+0 in chrome with
//   the background record adopted at img 5). Op 350 also
//   sits inside op 347 (every charged record carries an
//   img_id and is a background record): pinned 24<=24 at the
//   bg-failed-img77 stamps, 0<=24 at the adopted stamps,
//   0<=0 fresh, 8<=8 in chrome; and inside op 290 (every
//   charged record is a background record): pinned 24<=24
//   at the bg-failed-img77 stamps, 0<=24 at the bg-img0
//   stamps, 0<=0 fresh, 8<=8 in chrome.
//   Pure, keyed by nothing.
//
// WHAT
//   The figure rides the batch-16 numeric document-state
//   multiplex as one new op (no new export, no widening of any
//   pinned op, no signature change), keyed by nothing
//   (arg1/arg2/arg_bytes unused - the op-92/op-190 precedent):
//       numeric op 350 -> the FAILED BACKGROUND img_id-gated
//                         DECODED BYTES of the document
//                         `doc_id` names (records with
//                         dom_dense == NONE_U32 AND img_id != 0
//                         AND failed != 0, each charging
//                         dec_w*dec_h*4
//                         - NO nat/dims terms -
//                         the failed twin of
//                         `background_id_decoded_image_bytes`
//                         op 347 (batch 225) on the failed
//                         term, exactly as
//                         `failed_background_id_natural_image_bytes`
//                         op 349 (batch 227) twins
//                         `background_id_natural_image_bytes`
//                         op 346 (batch 224) on the failed
//                         term and this charge twins op 347
//                         on the failed term; this charge
//                         partitions op 347's failed slice
//                         with its unfailed complement)
//   Numeric op 350 is the next free slot after numeric op 349
//   (failed background img_id-gated natural bytes, batch 227);
//   numeric ops 0-349 keep their exact semantics.
//   Loads disjoint fixtures side by side (page: <style> bg +
//   two <img> - three records, the last ownerless; chrome:
//   <style> bg + one <img> - two records, the last ownerless),
//   then requires, from EITHER selection, on every stamp:
//   op 347 read as the plain background parent, per-record op
//   112 pinning the img_id word on the background record,
//   per-record op 117 pinning the failed word, per-record op
//   118 pinning the ownerless word on the background record
//   only, companion aggregates pinned (op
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
//   natural bytes, op 232/233/234 failed both-gated trio, op
//   312/313/314 failed background both-gated trio, op
//   315/316/317 failed owned both-gated trio, op 330/331/332
//   failed background img_id+both-gated trio, op 333 failed
//   owned img_id+both-gated count, op 334 failed owned
//   img_id+both-gated natural bytes, op 335 failed owned
//   img_id+both-gated decoded bytes, op 336 background
//   img_id+both-gated count, op 337 background
//   img_id+both-gated natural bytes, op 338 background
//   img_id+both-gated decoded bytes, op 339 owned
//   img_id+both-gated count, op 340 owned
//   img_id+both-gated natural bytes, op 341 owned
//   img_id+both-gated decoded bytes, op 342 owned
//   img_id-gated count, op 343 owned img_id-gated natural
//   bytes, op 344 owned img_id-gated decoded bytes, op 345
//   background img_id-gated count, op 346 background
//   img_id-gated natural bytes, op 347 background
//   img_id-gated decoded bytes, op 348 failed background
//   img_id-gated count (count companion), op 349 failed
//   background img_id-gated natural bytes (natural-charge
//   companion), op 243 with-img_id count, op 211 failed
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
"""
s = header + s[hdr_end:]
for a, b in [("bgx227", "bgx228"), ("page227.png", "page228.png"),
             ("page2-227.png", "page2-228.png"), ("chrome227.png", "chrome228.png")]:
    assert a in s, a
    s = s.replace(a, b)

# defines: add 350 target + 347 parent + 245 total-decoded parent; keep 349 as companion
old_def = """// Batch-224 background img_id-gated natural bytes (plain parent).
#define DOC_IMAGE_BG_ID_NAT_BYTES 346u
// Batch-226 failed background img_id-gated count (count companion).
#define DOC_IMAGE_FAILED_BG_ID_COUNT 348u
// Batch-227 FAILED BACKGROUND img_id-gated NATURAL BYTES (no dims term).
#define DOC_IMAGE_FAILED_BG_ID_NAT_BYTES 349u
"""
new_def = """// Batch-224 background img_id-gated natural bytes (plain parent).
#define DOC_IMAGE_BG_ID_NAT_BYTES 346u
// Batch-225 background img_id-gated decoded bytes (plain parent).
#define DOC_IMAGE_BG_ID_DEC_BYTES 347u
// Batch-226 failed background img_id-gated count (count companion).
#define DOC_IMAGE_FAILED_BG_ID_COUNT 348u
// Batch-227 failed background img_id-gated natural bytes (natural companion).
#define DOC_IMAGE_FAILED_BG_ID_NAT_BYTES 349u
// Batch-228 FAILED BACKGROUND img_id-gated DECODED BYTES (no dims term).
#define DOC_IMAGE_FAILED_BG_ID_DEC_BYTES 350u
"""
assert old_def in s
s = s.replace(old_def, new_def)
s = s.replace("#define DOC_IMAGE_ID_NAT_BYTES 244u\n",
              "#define DOC_IMAGE_ID_NAT_BYTES 244u\n#define DOC_IMAGE_ID_DEC_BYTES 245u\n")

# scans: wholesale replace between failed scan comment and int main
start = s.index("// Failed background img_id-gated natural bytes by per-record")
end = s.index("int main(int argc, char **argv) {", start)
scans = """// Failed background img_id-gated decoded bytes by per-record
// scan - cross-check of op 350. (partition: op 347 ==
// unfailed_bg_id_nogate_dec_scan + op 350).
static uint64_t failed_bg_id_nogate_dec_scan(uint32_t doc_id) {
    uint64_t n = hokka_doc_state_op(DOC_IMAGE_COUNT, doc_id, 0, 0, 0);
    uint64_t sum = 0;
    for (uint64_t i = 0; i < n; i++) {
        if (hokka_doc_state_op(DOC_IMAGE_FAILED, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, doc_id, (uint32_t)i, 0, 0)
                == NONE_U32_WORD &&
            hokka_doc_state_op(DOC_IMAGE_IMG_ID, doc_id, (uint32_t)i, 0, 0) != 0) {
            sum += hokka_doc_state_op(DOC_IMAGE_DEC_W, doc_id, (uint32_t)i, 0, 0) *
                   hokka_doc_state_op(DOC_IMAGE_DEC_H, doc_id, (uint32_t)i, 0, 0) * 4;
        }
    }
    return sum;
}

// Unfailed background img_id-gated decoded bytes by
// per-record scan - partition complement (op 347 == this
// scan + op 350).
static uint64_t unfailed_bg_id_nogate_dec_scan(uint32_t doc_id) {
    uint64_t n = hokka_doc_state_op(DOC_IMAGE_COUNT, doc_id, 0, 0, 0);
    uint64_t sum = 0;
    for (uint64_t i = 0; i < n; i++) {
        if (hokka_doc_state_op(DOC_IMAGE_FAILED, doc_id, (uint32_t)i, 0, 0) == 0 &&
            hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, doc_id, (uint32_t)i, 0, 0)
                == NONE_U32_WORD &&
            hokka_doc_state_op(DOC_IMAGE_IMG_ID, doc_id, (uint32_t)i, 0, 0) != 0) {
            sum += hokka_doc_state_op(DOC_IMAGE_DEC_W, doc_id, (uint32_t)i, 0, 0) *
                   hokka_doc_state_op(DOC_IMAGE_DEC_H, doc_id, (uint32_t)i, 0, 0) * 4;
        }
    }
    return sum;
}

// Background img_id-gated decoded bytes by per-record scan -
// plain parent cross-check (op 347 == op 350 + unfailed twin).
static uint64_t bg_id_nogate_dec_scan(uint32_t doc_id) {
    uint64_t n = hokka_doc_state_op(DOC_IMAGE_COUNT, doc_id, 0, 0, 0);
    uint64_t sum = 0;
    for (uint64_t i = 0; i < n; i++) {
        if (hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, doc_id, (uint32_t)i, 0, 0)
                == NONE_U32_WORD &&
            hokka_doc_state_op(DOC_IMAGE_IMG_ID, doc_id, (uint32_t)i, 0, 0) != 0) {
            sum += hokka_doc_state_op(DOC_IMAGE_DEC_W, doc_id, (uint32_t)i, 0, 0) *
                   hokka_doc_state_op(DOC_IMAGE_DEC_H, doc_id, (uint32_t)i, 0, 0) * 4;
        }
    }
    return sum;
}

// Owned img_id-gated decoded bytes by per-record scan -
// partition complement of op 347 inside op 245
// (op 245 == op 347 + this scan).
static uint64_t own_id_nogate_dec_scan(uint32_t doc_id) {
    uint64_t n = hokka_doc_state_op(DOC_IMAGE_COUNT, doc_id, 0, 0, 0);
    uint64_t sum = 0;
    for (uint64_t i = 0; i < n; i++) {
        if (hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, doc_id, (uint32_t)i, 0, 0)
                != NONE_U32_WORD &&
            hokka_doc_state_op(DOC_IMAGE_IMG_ID, doc_id, (uint32_t)i, 0, 0) != 0) {
            sum += hokka_doc_state_op(DOC_IMAGE_DEC_W, doc_id, (uint32_t)i, 0, 0) *
                   hokka_doc_state_op(DOC_IMAGE_DEC_H, doc_id, (uint32_t)i, 0, 0) * 4;
        }
    }
    return sum;
}

"""
s = s[:start] + scans + s[end:]

# body remap: 349 target -> 350 target; 346 nat parent -> 347 dec parent;
# 289 nat inside-parent -> 290 dec. Keep 349 as natural companion text.
hdr_end2 = s.index("#include <stdint.h>")
head, body = s[:hdr_end2], s[hdr_end2:]
body = body.replace("DOC_IMAGE_FAILED_BG_ID_NAT_BYTES", "DOC_IMAGE_FAILED_BG_ID_DEC_BYTES")
body = body.replace("DOC_IMAGE_BG_ID_NAT_BYTES", "DOC_IMAGE_BG_ID_DEC_BYTES")
body = body.replace("DOC_IMAGE_BG_NAT_BYTES", "DOC_IMAGE_BG_DEC_BYTES")
body = body.replace(" op 349", " op 350").replace("op349", "op350")
body = body.replace("_nogate_nat_scan(", "_nogate_dec_scan(")
s = head + body

T = "DOC_IMAGE_FAILED_BG_ID_DEC_BYTES"
P = "DOC_IMAGE_BG_ID_DEC_BYTES"
# Per-stamp target pins: only bg-failed-img77 (page) and chrome-failed-img5 carry
# a charge (24 / 8). Transposed body has ==36 at bg-failed77 + sec9 legs and
# ==72 chrome. Flip by stamp anchor first, then sec9 rewrite fixes its own legs.
def fix_after(stamp_line, doc="PAGE", old="36", val="24"):
    global s
    pat = stamp_line + f"\n        check(hokka_doc_state_op({T}, DOC_{doc}, 0, 0, 0) == {old} &&"
    assert pat in s, (stamp_line, old, val)
    s = s.replace(pat, stamp_line + f"\n        check(hokka_doc_state_op({T}, DOC_{doc}, 0, 0, 0) == {val} &&", 1)

fix_after("        stamp_image(DOC_PAGE, 2, 1, 77, 9, 1, 2, 3);", "PAGE", "36", "24")
fix_after("        stamp_image(DOC_CHROME, 1, 1, 5, 6, 3, 2, 1);", "CHROME", "72", "8")

subs = [
 ("op 350 page 36 (failed bg record with img_id charges here while op 346 charges 36, op 331 charges 36, op 325 falls to 0, op 314 weighs 24, op 229 weighs 108), partition 36==0+36",
  "op 350 page 24 (failed bg record with img_id charges here while op 347 charges 24, op 332 charges 24, op 326 falls to 0, op 314 weighs 24, op 229 weighs 108), partition 24==0+24"),
 ("op 350 chrome 72 (failed background record with img_id charges here with no dims term; op 346 chrome charges 72, op 337 chrome charges 72, op 331 chrome 72 beside it, op 229 chrome 56), op 350 page 0 still, partition 72==0+72 chrome",
  "op 350 chrome 8 (failed background record with img_id charges here with no dims term; op 347 chrome charges 8, op 338 chrome charges 8, op 332 chrome 8 beside it, op 229 chrome 56), op 350 page 0 still, partition 8==0+8 chrome"),
 ("while op 346 charges 36, op 325 charges 36, op 314 falls to 0, op 326 weighs 24, op 331 holds at 0), partition 36==36+0",
  "while op 347 charges 24, op 326 charges 24, op 314 falls to 0, op 326 weighs 24, op 332 holds at 0), partition 24==24+0"),
 ("while op 346 charges 36, op 326 weighs 24, op 314 falls to 0, op 331 holds at 0), partition 36==36+0",
  "while op 347 charges 24, op 326 weighs 24, op 314 falls to 0, op 332 holds at 0), partition 24==24+0"),
 ("while op 346 chrome charges 72, op 325 chrome charges 72, op 326 weighs 8, op 331 falls to 0), partition 72==72+0 chrome",
  "while op 347 chrome charges 8, op 326 chrome charges 8, op 326 weighs 8, op 332 falls to 0), partition 8==8+0 chrome"),
]
for a, b in subs:
    if a in s:
        s = s.replace(a, b, 1)
    else:
        print("SKIP sub:", a[:110])

# ---- rewrite sec9: decoded-bytes failed semantics (adopted legs 0,
# failed legs 24 except dec-zero legs 0-by-product; nat-zero failed legs 24 -- no nat term)
start = s.index("    // 9. Dims/owner separations past the probe stamps:")
end = s.index("    // 10. Lifecycle:", start)
sec9 = """    // 9. Dims/owner separations past the probe stamps: bg record
    //    restamped img77 adopted at nat_w 0 (op350 holds at 0 - the
    //    failed gate drops the adopted record here while op347
    //    charges 24 - no nat term - and op346 falls to 0; op245
    //    charges 268 = op347 + owned scan), bg adopted restored
    //    (op350 still 0, op346 back to 36), owned idx0 adopted at
    //    nat_w 0 with img7 (op350 holds at 0 - the failed+owner
    //    gates keep the owned adopted record out while op339
    //    falls to 1; op347 charges the bg record at 24), bg img77
    //    adopted at dec_w 0 (op350 charges 0 here - the dec
    //    product - while op345 still counts 1 and op347 falls
    //    to 0), bg img77 adopted at dec_h 0 (op350 still 0), bg
    //    img77 adopted restored (op350 still 0, op346 back to
    //    36), then the failed separations: bg img77 failed at
    //    nat_w 0 (op350 climbs to 24 here - no nat dims term -
    //    while op346/op331 fall to 0 and op347 charges 24), bg
    //    img77 failed at dec_w 0 (op350 charges 0 - the dec
    //    product rides here - while op345 still counts 1), bg
    //    img77 failed restored at both dims (op350 charges 24,
    //    op332 back to 24), bg img77 adopted again (op350 falls
    //    to 0).
    {
        stamp_image(DOC_PAGE, 2, 0, 77, 0, 1, 2, 3);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  failed_bg_id_nogate_dec_scan(DOC_PAGE) &&
              hokka_doc_state_op(DOC_IMAGE_BG_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 24 &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 268 &&
              hokka_doc_state_op(DOC_IMAGE_BG_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) +
                  own_id_nogate_dec_scan(DOC_PAGE) ==
                  hokka_doc_state_op(DOC_IMAGE_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) <=
                  hokka_doc_state_op(DOC_IMAGE_BG_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0),
              "page idx2 bg adopted img77 nat0x1: op 350 page 0 (failed gate drops the adopted bg record here while op 347 charges 24 - no nat term - and op 346 falls to 0; op 245 charges 268 = op 347 + owned scan)");
        stamp_image(DOC_PAGE, 2, 0, 77, 9, 1, 2, 3);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 24 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  failed_bg_id_nogate_dec_scan(DOC_PAGE) &&
              hokka_doc_state_op(DOC_IMAGE_BG_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  unfailed_bg_id_nogate_dec_scan(DOC_PAGE) + failed_bg_id_nogate_dec_scan(DOC_PAGE),
              "page idx2 bg adopted img77 restored nat9x1: op 350 page 0 still (op 338 back to 24; op 347 charges 24 = unfailed scan + op 350 scan)");
        stamp_image(DOC_PAGE, 0, 0, 7, 0, 10, 5, 8);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  failed_bg_id_nogate_dec_scan(DOC_PAGE) &&
              hokka_doc_state_op(DOC_IMAGE_BG_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 24 &&
              hokka_doc_state_op(DOC_IMAGE_BG_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  unfailed_bg_id_nogate_dec_scan(DOC_PAGE) + failed_bg_id_nogate_dec_scan(DOC_PAGE),
              "page idx0 owned adopted img7 nat0x10 dec5x8: op 350 page 0 still (failed+owner gates keep the owned adopted record out here while op 339 falls to 1; op 347 charges the bg record at 24)");
        stamp_image(DOC_PAGE, 2, 0, 77, 9, 1, 0, 3);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  failed_bg_id_nogate_dec_scan(DOC_PAGE) &&
              hokka_doc_state_op(DOC_IMAGE_BG_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  unfailed_bg_id_nogate_dec_scan(DOC_PAGE) + failed_bg_id_nogate_dec_scan(DOC_PAGE) &&
              hokka_doc_state_op(DOC_IMAGE_BG_ID_COUNT, DOC_PAGE, 0, 0, 0) == 1,
              "page idx2 bg adopted img77 nat9x1 dec0x3: op 350 page 0 still (failed gate drops the adopted bg record here while op 345 counts 1, op 347 charges 0 by the dec product, op 338 falls to 0), partition 0==0+0");
        stamp_image(DOC_PAGE, 2, 0, 77, 9, 1, 2, 0);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_ID_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  failed_bg_id_nogate_dec_scan(DOC_PAGE),
              "page idx2 bg adopted img77 nat9x1 dec2x0: op 350 page 0 still (dec_h zero rides the product here while op 345 counts 1)");
        stamp_image(DOC_PAGE, 2, 0, 77, 9, 1, 2, 3);
        stamp_image(DOC_PAGE, 0, 0, 7, 20, 10, 5, 8);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_BG_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36,
              "page idx0 owned restored nat20x10 + bg restored: op 350 page 0 still (op 339 back to 2, op 337 back to 36)");
        stamp_image(DOC_PAGE, 2, 1, 77, 0, 1, 2, 3);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 24 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 24 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  failed_bg_id_nogate_dec_scan(DOC_PAGE) &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) <=
                  hokka_doc_state_op(DOC_IMAGE_BG_DEC_BYTES, DOC_PAGE, 0, 0, 0),
              "page idx2 bg failed img77 nat0x1 dec2x3: op 350 page 24 (no nat dims term here while op 346/op 331 fall to 0; op 347 charges 24, op 350 <= op 290)");
        stamp_image(DOC_PAGE, 2, 1, 77, 9, 1, 0, 3);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  unfailed_bg_id_nogate_dec_scan(DOC_PAGE) + failed_bg_id_nogate_dec_scan(DOC_PAGE) &&
              hokka_doc_state_op(DOC_IMAGE_BG_ID_COUNT, DOC_PAGE, 0, 0, 0) == 1,
              "page idx2 bg failed img77 nat9x1 dec0x3: op 350 page 0 (dec product rides the charge here while op 345 counts 1 and op 332 falls to 0), partition 0==0+0");
        stamp_image(DOC_PAGE, 2, 1, 77, 9, 1, 2, 3);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 24 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  unfailed_bg_id_nogate_dec_scan(DOC_PAGE) + hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0),
              "page idx2 bg failed img77 restored: op 350 page 24 still (op 332 back to 24; op 347 == unfailed scan + op 350)");
        stamp_image(DOC_PAGE, 2, 0, 77, 9, 1, 2, 3);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  unfailed_bg_id_nogate_dec_scan(DOC_PAGE) + failed_bg_id_nogate_dec_scan(DOC_PAGE),
              "page idx2 bg adopted img77 again: op 350 page 0 (failed gate drops it here while op 326 charges 24), partition 24==24+0");
    }

"""
s = s[:start] + sec9 + s[end:]

# chrome/lifecycle/far-args: chrome bg is ADOPTED img5 at that point -> 0 (unchanged).
# Add missing defines used only in new sec9 if absent.
s = s.replace("#define DOC_IMAGE_FAILED_BG_ID_BOTH_COUNT 330u\n",
              "#define DOC_IMAGE_FAILED_BG_ID_BOTH_COUNT 330u\n#define DOC_IMAGE_BG_ID_BOTH_DEC_BYTES 338u\n")
# BG_ID_BOTH_DEC_BYTES 338 already defined once above (line ~246) -- avoid duplicate:
if s.count("#define DOC_IMAGE_BG_ID_BOTH_DEC_BYTES 338u") > 1:
    s = s.replace("#define DOC_IMAGE_FAILED_BG_ID_BOTH_COUNT 330u\n#define DOC_IMAGE_BG_ID_BOTH_DEC_BYTES 338u\n",
                  "#define DOC_IMAGE_FAILED_BG_ID_BOTH_COUNT 330u\n", 1)

(ROOT / "judges/multidoc/fbgiddecb_route_doc_test.c").write_text(s)
print("gen228 done")
print("target ==350 define:", "DOC_IMAGE_FAILED_BG_ID_DEC_BYTES 350u" in s)
print("target page ==24 (expect bg-failed77 + sec9 nat0/restored):", s.count(f"{T}, DOC_PAGE, 0, 0, 0) == 24"))
print("target chrome ==8 (expect chrome failed img5 only):", s.count(f"{T}, DOC_CHROME, 0, 0, 0) == 8"))
print("bgx228:", "bgx228" in s, "bgx227 leftover:", "bgx227" in s)
print("parent dec pins:", s.count("DOC_IMAGE_BG_ID_DEC_BYTES"))
print("stale 349-as-target (expect companion text only):", s.count("op 349"))
