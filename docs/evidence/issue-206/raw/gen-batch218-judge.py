#!/usr/bin/env python3
"""Generate batch218 RED judge by transposing batch217 ownidbothc (count op339)
to batch218 ownidbothnb (natural bytes op340). Same gate. Partition 328+334,
inside 310. Values from derive-batch218 (70 rows 0 bad):
 fresh 0/0; owned adopted idx0 800; owned failed 900; bg stamps hold 900;
 owned zero-dims idx0 ->100 (idx1 surviving), idx1 ->800 (idx0 surviving);
 rec0 failed img7 900; rec0 failed img0 100 (<=op310 900);
 chrome owned failed 64 (64==0+64), chrome bg adopted holds 64.
Fresh cores: own218 titles same length as own217 -> 1593/1498 (judge pins).
Judge-leg fixups vs 217 (companion pins unchanged except target values):
 target compares use ==800/900/100/64 instead of ==1/2/0 counts."""
import pathlib, re
ROOT = pathlib.Path.cwd()
s = (ROOT / "judges/multidoc/ownidbothc_route_doc_test.c").read_text()

hdr_end = s.index("#include <stdint.h>")
header = """// ============================================================================
// ownidbothnb_route_doc_test.c - the per-document OWNED image
//            IMG_ID+BOTH-GATED NATURAL BYTES resolves in
//            the named document (batch 218)
// ============================================================================
//
// WHY
//   Op 339 (batch 217) counts the owned records at BOTH dims
//   that ALSO carry a nonzero img_id with NO failed term,
//   op 328 (batch 206) sums the natural bytes of the
//   unfailed owned records at BOTH dims that ALSO carry a
//   nonzero img_id, op 334 (batch 212) sums the natural
//   bytes of the failed owned records at BOTH dims that
//   ALSO carry a nonzero img_id, op 310 (batch 188) sums
//   the natural bytes of the owned records at BOTH dims
//   without the img_id split, op 275 sums the natural bytes
//   of the unfailed adopted records at BOTH dims with an
//   img_id without the owner split, op 228 sums the natural
//   bytes of the failed adopted records at BOTH dims with
//   an img_id without the owner split, op 291 counts the
//   owned records without a dims or img_id gate, op 254
//   sums the natural bytes of every record at BOTH dims,
//   op 337 sums the natural bytes of the BACKGROUND records
//   at BOTH dims with an img_id and NO failed term, but no
//   aggregate sums the natural bytes of the OWNED records
//   at BOTH dims that ALSO carry a nonzero img_id with NO
//   failed term - the natural-bytes twin of
//   `owned_id_both_image_count` op 339 (batch 217) on the
//   charge, exactly as `owned_both_natural_image_bytes`
//   op 310 (batch 188) twins `owned_both_image_count` op
//   309 (batch 187) on the charge and this sum twins op 310
//   on the img_id term - the natural-bytes twin of op 339;
//   it also twins `unfailed_owned_id_both_natural_image_bytes`
//   op 328 (batch 206) and `failed_owned_id_both_natural_image_bytes`
//   op 334 (batch 212) on the failed gate. A host auditing
//   owned resources could not weigh how many natural bytes
//   the owned records at both dims with an identity stand
//   at without per-record op-112/113/114/115/116/118 scans.
//   This sum resolves op 340 == op 328 + op 334 on EVERY
//   stamp (pinned 0==0+0 fresh, 800==800+0 at the owned
//   adopted stamp, 900==800+100 with the owned record
//   itself stamp-failed at img 9, 900==800+100 with the
//   background record failed at img 0 - the owner gate
//   drops the background record here while op 330 still
//   holds at 0 and op 313 weighs it at 36, 900==800+100
//   with the background record adopted not-failed at img
//   77 - the owner gate holds it out here while op 325
//   weighs it at 36, 100==0+100 at the owned zero-dims
//   stamps beside the surviving failed owned record,
//   900==0+900 with the second owned record stamp-failed
//   at img 7, 100==0+100 with that record re-stamped failed
//   at img_id 0 - the img_id gate drops it here while op
//   310 still weighs 900, 64==0+64 in chrome with the failed
//   owned record beside the background record
//   failed/adopted at img 5). Op 340 also sits inside op
//   310 (every weighed record is an owned both-gated
//   record): pinned 800<=800 at the owned adopted stamp,
//   900<=900 at the owned-failed stamps, 100<=900 at the
//   owned img_id-0 stamp, 0<=0 fresh, 64<=64 in chrome.
//   Pure, keyed by nothing.
//
// WHAT
//   The figure rides the batch-16 numeric document-state
//   multiplex as one new op (no new export, no widening of any
//   pinned op, no signature change), keyed by nothing
//   (arg1/arg2/arg_bytes unused - the op-92/op-190 precedent):
//       numeric op 340 -> the OWNED img_id+both-gated
//                         NATURAL BYTES of the document
//                         `doc_id` names (records with
//                         dom_dense != NONE_U32 AND img_id != 0
//                         AND nat_w/nat_h AND dec_w/dec_h all
//                         nonzero, each charging
//                         nat_w*nat_h*4 - NO failed term - the
//                         natural-bytes twin of
//                         `owned_id_both_image_count` op 339
//                         (batch 217) on the charge, exactly as
//                         `owned_both_natural_image_bytes`
//                         op 310 (batch 188) twins
//                         `owned_both_image_count` op 309
//                         (batch 187) on the charge and this
//                         sum twins op 310 on the img_id term;
//                         this sum twins op 328 on the failed
//                         gate and partitions op 310's img_id
//                         slice with op 328 and op 334)
//   Numeric op 340 is the next free slot after numeric op 339
//   (owned img_id+both-gated count, batch 217); numeric ops
//   0-339 keep their exact semantics.
//   Loads disjoint fixtures side by side (page: <style> bg +
//   two <img> - three records, the last ownerless; chrome:
//   <style> bg + one <img> - two records, the last ownerless),
//   then requires, from EITHER selection, on every stamp:
//   op 310 read as the owned both-gated parent, op 328
//   and op 334 read as the partition parents, per-record op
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
//   ownerless decoded bytes, op 291 owned count, op
//   232/233/234 failed both-gated trio, op 312/313/314 failed
//   background both-gated trio, op 315/316/317 failed owned
//   both-gated trio, op 330/331/332 failed background
//   img_id+both-gated trio, op 333 failed owned
//   img_id+both-gated count, op 334 failed owned
//   img_id+both-gated natural bytes, op 335 failed owned
//   img_id+both-gated decoded bytes, op 336 background
//   img_id+both-gated count, op 337 background
//   img_id+both-gated natural bytes, op 338 background
//   img_id+both-gated decoded bytes, op 339 owned
//   img_id+both-gated count, op 211 failed count), far-args
//   identity, unknown-doc 0, reset/reload lifecycle.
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
s = s.replace("ownidbothc_route_doc_test.c", "ownidbothnb_route_doc_test.c")
s = s.replace("ownidbothc", "ownidbothnb")

# defines: add 340 next to 339; keep 339 as companion count
s = s.replace("""// Batch-217 owned img_id+both-gated count (plain, NO failed term).
#define DOC_IMAGE_OWNED_ID_BOTH_COUNT 339u""",
"""// Batch-217 owned img_id+both-gated count.
#define DOC_IMAGE_OWNED_ID_BOTH_COUNT 339u
// Batch-188 owned both-gated natural bytes (op 310, inside parent) -- companion in body.
// Batch-218 owned img_id+both-gated NATURAL BYTES (plain, NO failed term).
#define DOC_IMAGE_OWNED_ID_BOTH_NAT_BYTES 340u""")
assert "DOC_IMAGE_OWNED_ID_BOTH_NAT_BYTES 340u" in s
# fix stray comment line (310 define is added below if missing; check)
if "DOC_IMAGE_OWNED_BOTH_NAT_BYTES 310u" not in s:
    s = s.replace("""// Batch-188 owned both-gated natural bytes (op 310).
#define DOC_IMAGE_OWNED_BOTH_NAT_BYTES 310u""",
"""// Batch-188 owned both-gated natural bytes (op 310, inside parent).
#define DOC_IMAGE_OWNED_BOTH_NAT_BYTES 310u""")

# fixtures own217 -> own218 (same length; cores unchanged)
for a, b in [("own217", "own218"), ("page217.png", "page218.png"),
             ("page2-217.png", "page2-218.png"), ("chrome217.png", "chrome218.png")]:
    assert a in s, a
    s = s.replace(a, b)

# scans: wholesale replace (charge nat, gate owned, partition 328/334)
start = s.index("// Owned img_id+both-gated count by per-record")
end = s.index("int main(int argc, char **argv) {", start)
scans = """// Owned img_id+both-gated natural bytes by per-record
// scan - cross-check of op 340. (partition: op 340 == op
// 328 + op 334 == unfailed_own_id_both_nat_scan +
// failed_own_id_both_nat_scan).
static uint64_t own_id_both_nat_scan(uint32_t doc_id) {
    uint64_t n = hokka_doc_state_op(DOC_IMAGE_COUNT, doc_id, 0, 0, 0);
    uint64_t sum = 0;
    for (uint64_t i = 0; i < n; i++) {
        if (hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, doc_id, (uint32_t)i, 0, 0)
                != NONE_U32_WORD &&
            hokka_doc_state_op(DOC_IMAGE_IMG_ID, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_NAT_W, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_NAT_H, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_DEC_W, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_DEC_H, doc_id, (uint32_t)i, 0, 0) != 0) {
            sum += hokka_doc_state_op(DOC_IMAGE_NAT_W, doc_id, (uint32_t)i, 0, 0) *
                   hokka_doc_state_op(DOC_IMAGE_NAT_H, doc_id, (uint32_t)i, 0, 0) * 4;
        }
    }
    return sum;
}

// Unfailed owned img_id+both-gated natural bytes by
// per-record scan - partition twin (op 340 == this scan +
// failed twin).
static uint64_t unfailed_own_id_both_nat_scan(uint32_t doc_id) {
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
            sum += hokka_doc_state_op(DOC_IMAGE_NAT_W, doc_id, (uint32_t)i, 0, 0) *
                   hokka_doc_state_op(DOC_IMAGE_NAT_H, doc_id, (uint32_t)i, 0, 0) * 4;
        }
    }
    return sum;
}

// Failed owned img_id+both-gated natural bytes by
// per-record scan - partition twin (op 340 == unfailed
// twin + this scan).
static uint64_t failed_own_id_both_nat_scan(uint32_t doc_id) {
    uint64_t n = hokka_doc_state_op(DOC_IMAGE_COUNT, doc_id, 0, 0, 0);
    uint64_t sum = 0;
    for (uint64_t i = 0; i < n; i++) {
        if (hokka_doc_state_op(DOC_IMAGE_FAILED, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, doc_id, (uint32_t)i, 0, 0)
                != NONE_U32_WORD &&
            hokka_doc_state_op(DOC_IMAGE_IMG_ID, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_NAT_W, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_NAT_H, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_DEC_W, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_DEC_H, doc_id, (uint32_t)i, 0, 0) != 0) {
            sum += hokka_doc_state_op(DOC_IMAGE_NAT_W, doc_id, (uint32_t)i, 0, 0) *
                   hokka_doc_state_op(DOC_IMAGE_NAT_H, doc_id, (uint32_t)i, 0, 0) * 4;
        }
    }
    return sum;
}

"""
s = s[:start] + scans + s[end:]

# target identifiers (only the 339 target ones)
s = s.replace("DOC_IMAGE_OWNED_ID_BOTH_COUNT", "DOC_IMAGE_OWNED_ID_BOTH_NAT_BYTES")
s = s.replace("own_id_both_count_scan", "own_id_both_nat_scan")
s = s.replace("unfailed_own_id_both_count_scan", "unfailed_own_id_both_nat_scan")
s = s.replace("failed_own_id_both_count_scan", "failed_own_id_both_nat_scan")
# partition parents in expressions: UNFAILED_OWNED_ID_BOTH_COUNT -> NAT (328), FAILED_..._COUNT -> NAT (334)
s = s.replace("DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_COUNT", "DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_NAT_BYTES")
s = s.replace("DOC_IMAGE_FAILED_OWNED_ID_BOTH_COUNT", "DOC_IMAGE_FAILED_OWNED_ID_BOTH_NAT_BYTES")
# inside parent: OWNED_BOTH_COUNT -> OWNED_BOTH_NAT_BYTES in <=/pin spots (all body occurrences are parent pins)
s = s.replace("DOC_IMAGE_OWNED_BOTH_COUNT", "DOC_IMAGE_OWNED_BOTH_NAT_BYTES")
s = s.replace("page_own_id_both_count", "page_own_id_both_nat")
s = s.replace("chrome_own_id_both_count", "chrome_own_id_both_nat")
s = s.replace("op 339", "op 340")
# restore companion op339 count define (was renamed by target replace above? define line was DOC_IMAGE_OWNED_ID_BOTH_COUNT 339u -> now NAT 339u conflict)
s = s.replace("#define DOC_IMAGE_OWNED_ID_BOTH_NAT_BYTES 339u", "#define DOC_IMAGE_OWNED_ID_BOTH_COUNT 339u")

(ROOT / "judges/multidoc/ownidbothnb_route_doc_test.c").write_text(s)
print("stage1 done")
print("target page ==0:", s.count("DOC_IMAGE_OWNED_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0"))
print("target chrome ==1:", s.count("DOC_IMAGE_OWNED_ID_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 1"))
print("count companion refs:", s.count("DOC_IMAGE_OWNED_ID_BOTH_COUNT,"))
