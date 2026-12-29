#!/usr/bin/env python3
"""Batch221 judge stage 1: transpose batch220 ownidcnt (count op342)
-> ownidnatb (plain owned img_id-gated NATURAL BYTES op343, nat charge,
no dims term, no failed term).
Same fixtures + same 34-stamp sequence (probe-batch211, titles own221 same
length as own220 so fresh cores 1593/1498 hold).
Target values (derive-batch221-natural.py, 70 rows 0 bad; op289 col checked):
fresh 0/0; idx0 adopted 800; idx1 failed 900; bg stamps hold 900
(op244 jumps to 936 at bg-img77 stamps while op343 holds 900);
dec zero-dims stamps hold 900 (no dims term - separation from op340 which
falls to 100/800); nat zero-dims stamps fall to 100/800 (charge rides the
product - separation from op340 which falls to 100 there too but via the
gate); rec0 failed img7 900; rec0 failed img0 100 (img_id gate - op292
still 900); chrome 64.
Scan partition: op343 == unfailed_own_id_nat_scan + failed_own_id_nat_scan
(no plain failed/unfailed owned-id nogate ops exist).
Inside parents: op244 (id natural bytes) and op292 (owned natural bytes).
Op243 partition complement needs a bg natural scan (op244 == op343 + bgidnat_scan).
"""
import pathlib
ROOT = pathlib.Path.cwd()
s = (ROOT / "judges/multidoc/ownidcnt_route_doc_test.c").read_text()
hdr_end = s.index("#include <stdint.h>")
header = """// ============================================================================
// ownidnatb_route_doc_test.c - the per-document OWNED image
//            IMG_ID-GATED NATURAL BYTES resolves in the named
//            document (batch 221)
// ============================================================================
//
// WHY
//   Op 342 (batch 220) counts the owned records that carry a
//   nonzero img_id with NO failed term and NO dims gate, op
//   244 (batch 122) charges the natural bytes of every record
//   with a nonzero img_id without the owner split, op 292
//   (batch 170) charges the natural bytes of the owned
//   records without the img_id split, op 340 (batch 218)
//   charges the natural bytes of the owned img_id records at
//   BOTH dims, op 270 counts the unfailed adopted records
//   with an img_id without the owner split, op 222 counts the
//   failed adopted records with an img_id without the owner
//   split, op 306 (batch 184) counts the background records
//   at BOTH dims without the img_id split, op 288 counts the
//   ownerless records without a dims or img_id gate, but no
//   aggregate charges the OWNED records that carry a nonzero
//   img_id by natural bytes with NO failed term and NO dims
//   gate - the natural-bytes twin of `owned_id_image_count`
//   op 342 (batch 220) on the charge, exactly as
//   `id_natural_image_bytes` op 244 (batch 122) twins
//   `id_image_count` op 243 (batch 121) on the charge and
//   this sum twins op 244 on the owner term - the plain
//   owned img_id-gated natural-bytes family member; it also
//   partitions op 244's owned slice (with the background
//   complement) and sits inside op 292. A host auditing owned
//   resources could not weigh how many natural bytes the
//   adopted owned records stand for without per-record
//   op-112/113/114/118 scans. This sum resolves op 343 ==
//   unfailed-owned-id natural scan + failed-owned-id natural
//   scan on EVERY stamp (pinned 0==0+0 fresh, 800==800+0 at
//   the owned adopted stamp, 900==800+100 with the owned
//   record itself stamp-failed at img 9, 900==800+100 with
//   the background record failed at img 0 - the owner gate
//   drops the background record here while op 307 still
//   weighs it at 36, 900==800+100 with the background record
//   adopted not-failed at img 77 - the owner gate holds it
//   out here while op 324's natural twin weighs it at 36 and
//   op 244 climbs to 936, 900==800+100 at every dec
//   zero-dims stamp - the dims gate drops nothing here while
//   op 340 falls to 100, 100==0+100 at the owned nat_w-0
//   stamp - the nat charge rides the product, 800==800+0 at
//   the owned nat_h-0 stamps of the failed record, 900==0+900
//   with the second owned record stamp-failed at img 7,
//   100==0+100 with that record re-stamped failed at img_id
//   0 - the img_id gate drops it here while op 292 still
//   weighs 900, 64==0+64 in chrome with the failed owned
//   record beside the background record failed at img 5,
//   64==0+64 in chrome with the background record adopted
//   not-failed at img 5). Op 343 also sits inside op 244 and
//   op 292 (every weighed record is an owned adopted record):
//   pinned 800<=800 at the owned adopted stamp, 900<=900 at
//   the owned-failed stamps, 900<=936 at the bg-img77 stamps,
//   100<=900 at the img_id-0 stamp, 0<=0 fresh, 64<=64 and
//   64<=136 in chrome. Pure, keyed by nothing.
//
// WHAT
//   The figure rides the batch-16 numeric document-state
//   multiplex as one new op (no new export, no widening of any
//   pinned op, no signature change), keyed by nothing
//   (arg1/arg2/arg_bytes unused - the op-92/op-190 precedent):
//       numeric op 343 -> the OWNED img_id-gated NATURAL
//                         BYTES of the document `doc_id`
//                         names (records with
//                         dom_dense != NONE_U32 AND img_id != 0
//                         - NO nat/dec terms - NO failed term,
//                         each charging nat_w*nat_h*4 - the
//                         natural-bytes twin of
//                         `owned_id_image_count` op 342
//                         (batch 220) on the charge, exactly
//                         as `id_natural_image_bytes` op 244
//                         (batch 122) twins `id_image_count`
//                         op 243 (batch 121) on the charge and
//                         this sum twins op 244 on the owner
//                         term; this sum partitions op 244's
//                         owned slice with its background
//                         complement)
//   Numeric op 343 is the next free slot after numeric op 342
//   (owned img_id-gated count, batch 220); numeric ops 0-342
//   keep their exact semantics.
//   Loads disjoint fixtures side by side (page: <style> bg +
//   two <img> - three records, the last ownerless; chrome:
//   <style> bg + one <img> - two records, the last ownerless),
//   then requires, from EITHER selection, on every stamp:
//   op 292 read as the owned-natural parent, per-record op
//   112 pinning the img_id word on the owned record,
//   per-record op 118 pinning the ownerless word on the
//   background record only, companion aggregates pinned (op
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
//   img_id-gated count, op 243 with-img_id count, op 244
//   with-img_id natural bytes, op 211 failed count),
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
s = s.replace("ownidcnt_route_doc_test.c", "ownidnatb_route_doc_test.c")
s = s.replace("ownidcnt", "ownidnatb")
for a, b in [("own220", "own221"), ("page220.png", "page221.png"),
             ("page2-220.png", "page2-221.png"), ("chrome220.png", "chrome221.png")]:
    assert a in s, a
    s = s.replace(a, b)
# define 343 after 342 (+ op292/op244 companion defines)
s = s.replace("""// Batch-220 owned img_id-gated COUNT (plain, NO failed/dims term).
#define DOC_IMAGE_OWNED_ID_COUNT 342u
// Batch-121 with-img_id count (op 243, partition parent).
#define DOC_IMAGE_ID_COUNT 243u""",
"""// Batch-220 owned img_id-gated count.
#define DOC_IMAGE_OWNED_ID_COUNT 342u
// Batch-221 owned img_id-gated NATURAL BYTES (plain, NO failed/dims term).
#define DOC_IMAGE_OWNED_ID_NAT_BYTES 343u
// Batch-121 with-img_id count (op 243).
#define DOC_IMAGE_ID_COUNT 243u
// Batch-122 with-img_id natural bytes (op 244, partition parent).
#define DOC_IMAGE_ID_NAT_BYTES 244u
// Batch-170 owned natural bytes (op 292, inside parent).
#define DOC_IMAGE_OWNED_NAT_BYTES 292u
// Batch-113/114 per-record natural dims (charge words).
#define DOC_IMAGE_NAT_W 113u
#define DOC_IMAGE_NAT_H 114u""")
assert "343u" in s and "DOC_IMAGE_ID_NAT_BYTES 244u" in s and "292u" in s
# wholesale scans: natural charge, no dims terms; partition = unfailed/failed owned-id nat scans
start = s.index("// Owned img_id-gated count by per-record")
end = s.index("int main(int argc, char **argv) {", start)
scans = """// Owned img_id-gated natural bytes by per-record scan -
// cross-check of op 343. (partition: op 343 ==
// unfailed_own_id_nat_scan + failed_own_id_nat_scan).
static uint64_t own_id_nat_scan(uint32_t doc_id) {
    uint64_t n = hokka_doc_state_op(DOC_IMAGE_COUNT, doc_id, 0, 0, 0);
    uint64_t sum = 0;
    for (uint64_t i = 0; i < n; i++) {
        if (hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, doc_id, (uint32_t)i, 0, 0)
                != NONE_U32_WORD &&
            hokka_doc_state_op(DOC_IMAGE_IMG_ID, doc_id, (uint32_t)i, 0, 0) != 0) {
            sum += hokka_doc_state_op(DOC_IMAGE_NAT_W, doc_id, (uint32_t)i, 0, 0) *
                   hokka_doc_state_op(DOC_IMAGE_NAT_H, doc_id, (uint32_t)i, 0, 0) * 4ULL;
        }
    }
    return sum;
}

// Unfailed owned img_id-gated natural bytes by per-record
// scan - partition twin (op 343 == this scan + failed twin).
static uint64_t unfailed_own_id_nat_scan(uint32_t doc_id) {
    uint64_t n = hokka_doc_state_op(DOC_IMAGE_COUNT, doc_id, 0, 0, 0);
    uint64_t sum = 0;
    for (uint64_t i = 0; i < n; i++) {
        if (hokka_doc_state_op(DOC_IMAGE_FAILED, doc_id, (uint32_t)i, 0, 0) == 0 &&
            hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, doc_id, (uint32_t)i, 0, 0)
                != NONE_U32_WORD &&
            hokka_doc_state_op(DOC_IMAGE_IMG_ID, doc_id, (uint32_t)i, 0, 0) != 0) {
            sum += hokka_doc_state_op(DOC_IMAGE_NAT_W, doc_id, (uint32_t)i, 0, 0) *
                   hokka_doc_state_op(DOC_IMAGE_NAT_H, doc_id, (uint32_t)i, 0, 0) * 4ULL;
        }
    }
    return sum;
}

// Failed owned img_id-gated natural bytes by per-record
// scan - partition twin (op 343 == unfailed twin + this scan).
static uint64_t failed_own_id_nat_scan(uint32_t doc_id) {
    uint64_t n = hokka_doc_state_op(DOC_IMAGE_COUNT, doc_id, 0, 0, 0);
    uint64_t sum = 0;
    for (uint64_t i = 0; i < n; i++) {
        if (hokka_doc_state_op(DOC_IMAGE_FAILED, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, doc_id, (uint32_t)i, 0, 0)
                != NONE_U32_WORD &&
            hokka_doc_state_op(DOC_IMAGE_IMG_ID, doc_id, (uint32_t)i, 0, 0) != 0) {
            sum += hokka_doc_state_op(DOC_IMAGE_NAT_W, doc_id, (uint32_t)i, 0, 0) *
                   hokka_doc_state_op(DOC_IMAGE_NAT_H, doc_id, (uint32_t)i, 0, 0) * 4ULL;
        }
    }
    return sum;
}

// Background img_id-gated natural bytes by per-record scan -
// partition complement of op 343 inside op 244
// (op 244 == op 343 + this scan).
static uint64_t bg_id_nat_scan(uint32_t doc_id) {
    uint64_t n = hokka_doc_state_op(DOC_IMAGE_COUNT, doc_id, 0, 0, 0);
    uint64_t sum = 0;
    for (uint64_t i = 0; i < n; i++) {
        if (hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, doc_id, (uint32_t)i, 0, 0)
                == NONE_U32_WORD &&
            hokka_doc_state_op(DOC_IMAGE_IMG_ID, doc_id, (uint32_t)i, 0, 0) != 0) {
            sum += hokka_doc_state_op(DOC_IMAGE_NAT_W, doc_id, (uint32_t)i, 0, 0) *
                   hokka_doc_state_op(DOC_IMAGE_NAT_H, doc_id, (uint32_t)i, 0, 0) * 4ULL;
        }
    }
    return sum;
}

"""
s = s[:start] + scans + s[end:]
# target identifiers: COUNT (342) -> NAT_BYTES (343) everywhere in body, then restore companion
s = s.replace("DOC_IMAGE_OWNED_ID_COUNT", "DOC_IMAGE_OWNED_ID_NAT_BYTES")
s = s.replace("own_id_nogate_scan", "own_id_nat_scan")
s = s.replace("unfailed_own_id_nogate_scan", "unfailed_own_id_nat_scan")
s = s.replace("failed_own_id_nogate_scan", "failed_own_id_nat_scan")
s = s.replace("bg_id_nogate_scan", "bg_id_nat_scan")
s = s.replace("page_own_id_nogate", "page_own_id_nat")
s = s.replace("chrome_own_id_nogate", "chrome_own_id_nat")
s = s.replace("op 342", "op 343")
# restore companion defines renamed above
s = s.replace("#define DOC_IMAGE_OWNED_ID_NAT_BYTES 342u", "#define DOC_IMAGE_OWNED_ID_COUNT 342u")
# duplicate per-record dim defines from original file still present later; drop the later ones
# (they were already defined at 240-246 in the 220 file; our added ones at the 343 block would dup)
s = s.replace("""// Batch-113/114 per-record natural dims (charge words).
#define DOC_IMAGE_NAT_W 113u
#define DOC_IMAGE_NAT_H 114u
""", "")
(ROOT / "judges/multidoc/ownidnatb_route_doc_test.c").write_text(s)
print("stage1 done")
print("343 define:", "#define DOC_IMAGE_OWNED_ID_NAT_BYTES 343u" in s,
      "342 define:", "#define DOC_IMAGE_OWNED_ID_COUNT 342u" in s,
      "244 define:", "#define DOC_IMAGE_ID_NAT_BYTES 244u" in s)
