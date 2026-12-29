#!/usr/bin/env python3
"""Batch227 judge: transpose batch226 fbgidcnt (FAILED background img_id-gated
COUNT op348) -> fbgidnatb (FAILED background img_id-gated NATURAL BYTES op349).
Same stamp sequence (charge replaces count); fixture tokens 226->227 (same
length). Guards the stale-count-vs-charge charge column (count 1 vs bytes 36/72)
by pinning op349 itself (own scan) everywhere, exactly like batch226 did.
Keep op348 as companion + parent op346 reads (transpose-safe: fbgidcnt reads
op345/op348 by define; here parent is op346 natural).
Values from derive-batch227-failednat.py (70 rows 0 bad; op346 computed from
same words, op289/op331 columns cross-checked): fresh 0/0; owned stamps 0;
bg failed img0 0; bg adopted img77 0; bg adopted img0 0; bg adopted img77
again 0; bg failed img77 36; bg failed img0 b 0; bg rec2 zero-dims stamps all
at img0 -> 0; rec0/rec1 owned stamps 0; chrome bg failed img5 72, chrome bg
adopted img5 0. Partition: op346 == unfailed_bg_id_nogate_nat_scan + op349
(failed nat scan) on every stamp (0==0+0 everywhere except bg-failed-img77
36==0+36 and chrome-failed-img5 72==0+72). Inside parents: op346 (36<=36,
0<=36, 72<=72), op289 (36<=36, 0<=36, 72<=72).
Sec9 (past probe, bg img77 adopted unless noted): dec0x3 adopted -> 0,
restored adopted -> 0, owned idx0 dec0x8 adopted -> 0, nat0x1 adopted -> 0
(product), nat9x0 adopted -> 0, restored adopted -> 0; plus failed separations:
bg img77 dec0x3 FAILED -> 36 (dec separation vs op337/op331), bg img77 nat0x1
FAILED -> 0 (nat product), bg img77 restored FAILED -> 36, then adopted -> 0.
"""
import pathlib
ROOT = pathlib.Path.cwd()
s = (ROOT / "judges/multidoc/fbgidcnt_route_doc_test.c").read_text()

hdr_end = s.index("#include <stdint.h>")
header = """// ============================================================================
// fbgidnatb_route_doc_test.c - the per-document FAILED BACKGROUND
//            image IMG_ID-GATED NATURAL BYTES resolves in the named
//            document (batch 227)
// ============================================================================
//
// WHY
//   Op 346 (batch 224) charges the background records with a
//   nonzero img_id with NO failed term and NO dims gate,
//   op 331 (batch 209) charges the failed background records
//   at BOTH dims that ALSO carry a nonzero img_id, op 313
//   (batch 191) charges the failed background records at BOTH
//   dims without the img_id split, op 289 (batch 166) charges
//   the ownerless records with NO img_id split and NO dims
//   gate, op 222 counts the failed adopted records with an
//   img_id without the owner split, op 348 (batch 226) counts
//   the failed background records with a nonzero img_id with
//   NO dims gate (count charge), but no aggregate charges
//   the FAILED BACKGROUND records that carry a nonzero
//   img_id with NO dims gate - the failed twin of
//   `background_id_natural_image_bytes` op 346 (batch 224) on
//   the failed term, exactly as
//   `failed_background_id_image_count` op 348 (batch 226)
//   twins `background_id_image_count` op 345 (batch 223) on
//   the failed term and this charge twins op 346 on the
//   failed term - the failed background img_id-gated natural
//   family member; it partitions op 346's failed slice (with
//   the unfailed scan complement) and sits inside op 289. A
//   host auditing the natural bytes of failed background
//   resources could not charge how many failed background
//   records stand with an identity without per-record
//   op-112/117/118 scans. This charge resolves op 346 ==
//   unfailed-background-id natural scan + op 349 on EVERY
//   stamp (pinned 0==0+0 fresh, 0==0+0 at the owned adopted
//   stamp, 0==0+0 with the owned record itself stamp-failed
//   at img 9, 0==0+0 with the background record failed at
//   img 0 - the img_id gate drops the background record
//   here while op 313 still charges it, 36==36+0 with the
//   background record adopted not-failed at img 77 - the
//   failed gate drops it here while op 325 charges it,
//   0==0+0 with the background record adopted at img 0 -
//   the img_id gate drops it here while op 289 still
//   charges it, 36==0+36 with the background record failed
//   at img 77, 0==0+0 at every bg zero-dims stamp - the bg
//   stamps there all stand at img_id 0, 0==0+0 with the
//   second owned record stamp-failed at img 7, 0==0+0 with
//   that record re-stamped failed at img_id 0, 72==0+72 in
//   chrome with the failed owned record beside the
//   background record failed at img 5, 72==72+0 in chrome
//   with the background record adopted at img 5). Op 349
//   also sits inside op 346 (every charged record carries
//   an img_id and is a background record): pinned 36<=36
//   at the bg-failed-img77 stamps, 0<=36 at the adopted
//   stamps, 0<=0 fresh, 72<=72 in chrome; and inside op 289
//   (every charged record is a background record): pinned
//   36<=36 at the bg-failed-img77 stamps, 0<=36 at the
//   bg-img0 stamps, 0<=0 fresh, 72<=72 in chrome.
//   Pure, keyed by nothing.
//
// WHAT
//   The figure rides the batch-16 numeric document-state
//   multiplex as one new op (no new export, no widening of any
//   pinned op, no signature change), keyed by nothing
//   (arg1/arg2/arg_bytes unused - the op-92/op-190 precedent):
//       numeric op 349 -> the FAILED BACKGROUND img_id-gated
//                         NATURAL BYTES of the document
//                         `doc_id` names (records with
//                         dom_dense == NONE_U32 AND img_id != 0
//                         AND failed != 0, each charging
//                         nat_w*nat_h*4
//                         - NO dec/dims terms -
//                         the failed twin of
//                         `background_id_natural_image_bytes`
//                         op 346 (batch 224) on the failed term,
//                         exactly as
//                         `failed_background_id_image_count`
//                         op 348 (batch 226) twins
//                         `background_id_image_count` op 345
//                         (batch 223) on the failed term and
//                         this charge twins op 346 on the
//                         failed term; this charge partitions
//                         op 346's failed slice with its
//                         unfailed complement)
//   Numeric op 349 is the next free slot after numeric op 348
//   (failed background img_id-gated count, batch 226); numeric
//   ops 0-348 keep their exact semantics.
//   Loads disjoint fixtures side by side (page: <style> bg +
//   two <img> - three records, the last ownerless; chrome:
//   <style> bg + one <img> - two records, the last ownerless),
//   then requires, from EITHER selection, on every stamp:
//   op 346 read as the plain background parent, per-record op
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
//   img_id-gated count (count charge companion), op 243
//   with-img_id count, op 211 failed count),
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
for a, b in [("bgx226", "bgx227"), ("page226.png", "page227.png"),
             ("page2-226.png", "page2-227.png"), ("chrome226.png", "chrome227.png")]:
    assert a in s, a
    s = s.replace(a, b)

# defines: add 349 target + 346 parent + 244 nat parent; keep others (348 stays companion)
old_def = """// Batch-223 background img_id-gated count (plain parent).
#define DOC_IMAGE_BG_ID_COUNT 345u
// Batch-226 FAILED BACKGROUND img_id-gated COUNT (no dims term).
#define DOC_IMAGE_FAILED_BG_ID_COUNT 348u
"""
new_def = """// Batch-223 background img_id-gated count (plain parent).
#define DOC_IMAGE_BG_ID_COUNT 345u
// Batch-224 background img_id-gated natural bytes (plain parent).
#define DOC_IMAGE_BG_ID_NAT_BYTES 346u
// Batch-226 failed background img_id-gated count (count companion).
#define DOC_IMAGE_FAILED_BG_ID_COUNT 348u
// Batch-227 FAILED BACKGROUND img_id-gated NATURAL BYTES (no dims term).
#define DOC_IMAGE_FAILED_BG_ID_NAT_BYTES 349u
"""
assert old_def in s
s = s.replace(old_def, new_def)

# scans: wholesale replace between failed scan comment and int main
start = s.index("// Failed background img_id-gated count by per-record scan -")
end = s.index("int main(int argc, char **argv) {", start)
scans = """// Failed background img_id-gated natural bytes by per-record
// scan - cross-check of op 349. (partition: op 346 ==
// unfailed_bg_id_nogate_nat_scan + op 349).
static uint64_t failed_bg_id_nogate_nat_scan(uint32_t doc_id) {
    uint64_t n = hokka_doc_state_op(DOC_IMAGE_COUNT, doc_id, 0, 0, 0);
    uint64_t sum = 0;
    for (uint64_t i = 0; i < n; i++) {
        if (hokka_doc_state_op(DOC_IMAGE_FAILED, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, doc_id, (uint32_t)i, 0, 0)
                == NONE_U32_WORD &&
            hokka_doc_state_op(DOC_IMAGE_IMG_ID, doc_id, (uint32_t)i, 0, 0) != 0) {
            sum += hokka_doc_state_op(DOC_IMAGE_NAT_W, doc_id, (uint32_t)i, 0, 0) *
                   hokka_doc_state_op(DOC_IMAGE_NAT_H, doc_id, (uint32_t)i, 0, 0) * 4;
        }
    }
    return sum;
}

// Unfailed background img_id-gated natural bytes by
// per-record scan - partition complement (op 346 == this
// scan + op 349).
static uint64_t unfailed_bg_id_nogate_nat_scan(uint32_t doc_id) {
    uint64_t n = hokka_doc_state_op(DOC_IMAGE_COUNT, doc_id, 0, 0, 0);
    uint64_t sum = 0;
    for (uint64_t i = 0; i < n; i++) {
        if (hokka_doc_state_op(DOC_IMAGE_FAILED, doc_id, (uint32_t)i, 0, 0) == 0 &&
            hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, doc_id, (uint32_t)i, 0, 0)
                == NONE_U32_WORD &&
            hokka_doc_state_op(DOC_IMAGE_IMG_ID, doc_id, (uint32_t)i, 0, 0) != 0) {
            sum += hokka_doc_state_op(DOC_IMAGE_NAT_W, doc_id, (uint32_t)i, 0, 0) *
                   hokka_doc_state_op(DOC_IMAGE_NAT_H, doc_id, (uint32_t)i, 0, 0) * 4;
        }
    }
    return sum;
}

// Background img_id-gated natural bytes by per-record scan -
// plain parent cross-check (op 346 == op 349 + unfailed twin).
static uint64_t bg_id_nogate_nat_scan(uint32_t doc_id) {
    uint64_t n = hokka_doc_state_op(DOC_IMAGE_COUNT, doc_id, 0, 0, 0);
    uint64_t sum = 0;
    for (uint64_t i = 0; i < n; i++) {
        if (hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, doc_id, (uint32_t)i, 0, 0)
                == NONE_U32_WORD &&
            hokka_doc_state_op(DOC_IMAGE_IMG_ID, doc_id, (uint32_t)i, 0, 0) != 0) {
            sum += hokka_doc_state_op(DOC_IMAGE_NAT_W, doc_id, (uint32_t)i, 0, 0) *
                   hokka_doc_state_op(DOC_IMAGE_NAT_H, doc_id, (uint32_t)i, 0, 0) * 4;
        }
    }
    return sum;
}

// Owned img_id-gated natural bytes by per-record scan -
// partition complement of op 346 inside op 244
// (op 244 == op 346 + this scan).
static uint64_t own_id_nogate_nat_scan(uint32_t doc_id) {
    uint64_t n = hokka_doc_state_op(DOC_IMAGE_COUNT, doc_id, 0, 0, 0);
    uint64_t sum = 0;
    for (uint64_t i = 0; i < n; i++) {
        if (hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, doc_id, (uint32_t)i, 0, 0)
                != NONE_U32_WORD &&
            hokka_doc_state_op(DOC_IMAGE_IMG_ID, doc_id, (uint32_t)i, 0, 0) != 0) {
            sum += hokka_doc_state_op(DOC_IMAGE_NAT_W, doc_id, (uint32_t)i, 0, 0) *
                   hokka_doc_state_op(DOC_IMAGE_NAT_H, doc_id, (uint32_t)i, 0, 0) * 4;
        }
    }
    return sum;
}

"""
s = s[:start] + scans + s[end:]

# body remap: target define (values handled per-stamp below); parent 345 count -> 346 nat parent
hdr_end2 = s.index("#include <stdint.h>")
head, body = s[:hdr_end2], s[hdr_end2:]
body = body.replace("DOC_IMAGE_BG_ID_COUNT, DOC_PAGE", "DOC_IMAGE_BG_ID_NAT_BYTES, DOC_PAGE")
body = body.replace("DOC_IMAGE_BG_ID_COUNT, DOC_CHROME", "DOC_IMAGE_BG_ID_NAT_BYTES, DOC_CHROME")
# now the transposed target reads (failed bg count ==348 pins) become nat target
body = body.replace("DOC_IMAGE_FAILED_BG_ID_COUNT", "DOC_IMAGE_FAILED_BG_ID_NAT_BYTES")
body = body.replace(" op 348", " op 349").replace("op348", "op349")
body = body.replace("_nogate_scan(", "_nogate_nat_scan(")
s = head + body

T = "DOC_IMAGE_FAILED_BG_ID_NAT_BYTES"
P = "DOC_IMAGE_BG_ID_NAT_BYTES"
# Per-stamp target pins: op349 charges 36 only where bg record is failed AND
# img!=0 at nat9x1 (one stamp), 72 in chrome at nat6x3. All other stamps stay 0.
# In the transposed fbgidcnt body, target ==1 occurs at: bg failed 77, chrome
# failed img5, sec9 failed legs. Flip those to 36/72 by stamp anchor.
def fix_after(stamp_line, doc="PAGE", val="36"):
    global s
    pat = stamp_line + f"\n        check(hokka_doc_state_op({T}, DOC_{doc}, 0, 0, 0) == 1 &&"
    assert pat in s, (stamp_line, val)
    s = s.replace(pat, stamp_line + f"\n        check(hokka_doc_state_op({T}, DOC_{doc}, 0, 0, 0) == {val} &&", 1)

fix_after("        stamp_image(DOC_PAGE, 2, 1, 77, 9, 1, 2, 3);", "PAGE", "36")   # bg failed 77
fix_after("        stamp_image(DOC_CHROME, 1, 1, 5, 6, 3, 2, 1);", "CHROME", "72")  # chrome failed img5 (first leg after two stamps; stamp line preceded by chrome idx0 stamp)

subs = [
 ("op 349 page 1 (failed bg record with img_id counts here while op 345 counts 1, op 330 climbs to 1, op 324 falls to 0, op 314 weighs 24, op 229 weighs 108), partition 1==0+1",
  "op 349 page 36 (failed bg record with img_id charges here while op 346 charges 36, op 331 charges 36, op 325 falls to 0, op 314 weighs 24, op 229 weighs 108), partition 36==0+36"),
 ("op 349 chrome 1 (failed background record with img_id counts here with no dims term; op 345 chrome counts 1, op 336 counts 1, op 331 chrome 72 beside it, op 229 chrome 56), op 349 page 0 still, partition 1==0+1 chrome",
  "op 349 chrome 72 (failed background record with img_id charges here with no dims term; op 346 chrome charges 72, op 337 chrome charges 72, op 331 chrome 72 beside it, op 229 chrome 56), op 349 page 0 still, partition 72==0+72 chrome"),
]
for a, b in subs:
    if a in s:
        s = s.replace(a, b, 1)
    else:
        print("SKIP sub:", a[:110])

# ---- rewrite sec9: natural-bytes failed semantics (adopted legs 0, failed legs 36/0-by-product)
start = s.index("    // 9. Dims/owner separations past the probe stamps:")
end = s.index("    // 10. Lifecycle:", start)
sec9 = """    // 9. Dims/owner separations past the probe stamps: bg record
    //    restamped img77 adopted at dec_w 0 (op349 holds at 0 - the
    //    failed gate drops the adopted record here while op346
    //    still charges 36 and op337 falls to 0; op244 charges 936 =
    //    op346 + owned scan), bg adopted restored (op349 still 0,
    //    op337 back to 36), owned idx0 adopted at dec_w 0 with img7
    //    (op349 holds at 0 - the failed+owner gates keep the owned
    //    adopted record out while op339 falls to 1; op346 charges
    //    the bg record at 36), bg img77 adopted at nat_w 0 (op349
    //    charges 0 here - the nat product - while op345 still
    //    counts 1 and op337 falls to 0; op346 charges 0), bg img77
    //    adopted at nat_h 0 (op349 still 0), bg img77 adopted
    //    restored (op349 still 0, op337 back to 36), then the failed
    //    separations: bg img77 failed at dec_w 0 (op349 climbs to
    //    36 here - no dec dims term - while op337/op331 fall to 0
    //    and op346 charges 36), bg img77 failed at nat_w 0 (op349
    //    charges 0 - the nat product rides here - while op345
    //    still counts 1), bg img77 failed restored at both dims
    //    (op349 charges 36, op331 back to 36), bg img77 adopted
    //    again (op349 falls to 0).
    {
        stamp_image(DOC_PAGE, 2, 0, 77, 9, 1, 0, 3);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) ==
                  failed_bg_id_nogate_nat_scan(DOC_PAGE) &&
              hokka_doc_state_op(DOC_IMAGE_BG_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&
              hokka_doc_state_op(DOC_IMAGE_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 936 &&
              hokka_doc_state_op(DOC_IMAGE_BG_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) +
                  own_id_nogate_nat_scan(DOC_PAGE) ==
                  hokka_doc_state_op(DOC_IMAGE_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) <=
                  hokka_doc_state_op(DOC_IMAGE_BG_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0),
              "page idx2 bg adopted img77 dec0x3: op 349 page 0 (failed gate drops the adopted bg record here while op 346 charges 36 and op 337 falls to 0; op 244 charges 936 = op 346 + owned scan)");
        stamp_image(DOC_PAGE, 2, 0, 77, 9, 1, 2, 3);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) ==
                  failed_bg_id_nogate_nat_scan(DOC_PAGE) &&
              hokka_doc_state_op(DOC_IMAGE_BG_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) ==
                  unfailed_bg_id_nogate_nat_scan(DOC_PAGE) + failed_bg_id_nogate_nat_scan(DOC_PAGE),
              "page idx2 bg adopted img77 restored dec2x3: op 349 page 0 still (op 337 back to 36; op 346 charges 36 = unfailed scan + op 349 scan)");
        stamp_image(DOC_PAGE, 0, 0, 7, 20, 10, 0, 8);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) ==
                  failed_bg_id_nogate_nat_scan(DOC_PAGE) &&
              hokka_doc_state_op(DOC_IMAGE_BG_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&
              hokka_doc_state_op(DOC_IMAGE_BG_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) ==
                  unfailed_bg_id_nogate_nat_scan(DOC_PAGE) + failed_bg_id_nogate_nat_scan(DOC_PAGE),
              "page idx0 owned adopted img7 dec0x8: op 349 page 0 still (failed+owner gates keep the owned adopted record out here while op 339 falls to 1; op 346 charges the bg record at 36)");
        stamp_image(DOC_PAGE, 2, 0, 77, 0, 1, 2, 3);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) ==
                  failed_bg_id_nogate_nat_scan(DOC_PAGE) &&
              hokka_doc_state_op(DOC_IMAGE_BG_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) ==
                  unfailed_bg_id_nogate_nat_scan(DOC_PAGE) + failed_bg_id_nogate_nat_scan(DOC_PAGE) &&
              hokka_doc_state_op(DOC_IMAGE_BG_ID_COUNT, DOC_PAGE, 0, 0, 0) == 1,
              "page idx2 bg adopted img77 nat0x1 dec2x3: op 349 page 0 still (failed gate drops the adopted bg record here while op 345 counts 1, op 346 charges 0 by the nat product, op 337 falls to 0), partition 0==0+0");
        stamp_image(DOC_PAGE, 2, 0, 77, 9, 0, 2, 3);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_ID_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) ==
                  failed_bg_id_nogate_nat_scan(DOC_PAGE),
              "page idx2 bg adopted img77 nat9x0 dec2x3: op 349 page 0 still (nat_h zero rides the product here while op 345 counts 1)");
        stamp_image(DOC_PAGE, 2, 0, 77, 9, 1, 2, 3);
        stamp_image(DOC_PAGE, 0, 0, 7, 20, 10, 5, 8);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_BG_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36,
              "page idx0 owned restored dec5x8 + bg restored: op 349 page 0 still (op 339 back to 2, op 337 back to 36)");
        stamp_image(DOC_PAGE, 2, 1, 77, 9, 1, 0, 3);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) ==
                  failed_bg_id_nogate_nat_scan(DOC_PAGE) &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) <=
                  hokka_doc_state_op(DOC_IMAGE_BG_NAT_BYTES, DOC_PAGE, 0, 0, 0),
              "page idx2 bg failed img77 dec0x3: op 349 page 36 (no dec dims term here while op 337/op 331 fall to 0; op 346 charges 36, op 349 <= op 289)");
        stamp_image(DOC_PAGE, 2, 1, 77, 0, 1, 2, 3);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) ==
                  unfailed_bg_id_nogate_nat_scan(DOC_PAGE) + failed_bg_id_nogate_nat_scan(DOC_PAGE) &&
              hokka_doc_state_op(DOC_IMAGE_BG_ID_COUNT, DOC_PAGE, 0, 0, 0) == 1,
              "page idx2 bg failed img77 nat0x1 dec2x3: op 349 page 0 (nat product rides the charge here while op 345 counts 1 and op 331 falls to 0), partition 0==0+0");
        stamp_image(DOC_PAGE, 2, 1, 77, 9, 1, 2, 3);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) ==
                  unfailed_bg_id_nogate_nat_scan(DOC_PAGE) + hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0),
              "page idx2 bg failed img77 restored: op 349 page 36 still (op 331 back to 36; op 346 == unfailed scan + op 349)");
        stamp_image(DOC_PAGE, 2, 0, 77, 9, 1, 2, 3);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) ==
                  unfailed_bg_id_nogate_nat_scan(DOC_PAGE) + failed_bg_id_nogate_nat_scan(DOC_PAGE),
              "page idx2 bg adopted img77 again: op 349 page 0 (failed gate drops it here while op 325 charges 36), partition 36==36+0");
    }

"""
s = s[:start] + sec9 + s[end:]

# chrome/lifecycle/far-args: chrome bg is ADOPTED img5 at that point -> 0 in fbgidcnt;
# in bgidnatb source chrome adopted still charged 72 for op346, but op349 charges 0.
# fbgidcnt sec10/sec8 already pin chrome target ==0 (after chrome adopted), so no change.
# Add missing defines used only in new sec9 if absent.
s = s.replace("#define DOC_IMAGE_FAILED_BG_ID_BOTH_COUNT 330u\n",
              "#define DOC_IMAGE_FAILED_BG_ID_BOTH_COUNT 330u\n#define DOC_IMAGE_BG_ID_BOTH_NAT_BYTES 337u\n")
s = s.replace("#define DOC_IMAGE_ID_COUNT 243u\n",
              "#define DOC_IMAGE_ID_COUNT 243u\n#define DOC_IMAGE_ID_NAT_BYTES 244u\n")

(ROOT / "judges/multidoc/fbgidnatb_route_doc_test.c").write_text(s)
print("gen227 done")
print("target ==349 define:", "DOC_IMAGE_FAILED_BG_ID_NAT_BYTES 349u" in s)
print("target page ==36 (expect bg-failed77 only in 1-8):", s.count(f"{T}, DOC_PAGE, 0, 0, 0) == 36"))
print("target chrome ==72 (expect chrome failed img5 only):", s.count(f"{T}, DOC_CHROME, 0, 0, 0) == 72"))
print("bgx227:", "bgx227" in s, "bgx226 leftover:", "bgx226" in s)
print("parent nat pins:", s.count("DOC_IMAGE_BG_ID_NAT_BYTES"))
print("stale op348 pins in body (expect companion text only):", s.count("348"))
