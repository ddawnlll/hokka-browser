#!/usr/bin/env python3
"""Batch222 judge: transpose batch221 ownidnatb (natural op343)
-> owniddecb (plain owned img_id-gated DECODED BYTES op344, dec charge,
no dims term, no failed term).
Same fixtures + same stamp sequence (titles own222, same length as own221
so fresh cores 1593/1498 hold).
Target values (derive-batch222-decoded.py, 70 rows 0 bad; op290 col checked):
fresh 0/0; idx0 adopted 160; idx1 failed 244; bg-img77 stamps hold 244
(op245 jumps to 268, op244 to 936); dec-zero stamps fall to 84/160
(charge rides the product); nat-zero stamps hold 244; rec0 failed img7 244;
rec0 failed img0 84; chrome 48.
Scan partition: op344 == unfailed_own_id_dec_scan + failed_own_id_dec_scan.
Inside parents: op245 (id decoded bytes) and op293 (owned decoded bytes).
Complement: op245 == op344 + bg_id_dec_scan.
"""
import pathlib
ROOT = pathlib.Path.cwd()
s = (ROOT / "judges/multidoc/ownidnatb_route_doc_test.c").read_text()

# ---- header
hdr_end = s.index("#include <stdint.h>")
header = """// ============================================================================
// owniddecb_route_doc_test.c - the per-document OWNED image
//            IMG_ID-GATED DECODED BYTES resolves in the named
//            document (batch 222)
// ============================================================================
//
// WHY
//   Op 343 (batch 221) charges the natural bytes of the owned
//   records that carry a nonzero img_id with NO failed term
//   and NO dims gate, op 245 (batch 123) charges the decoded
//   bytes of every record with a nonzero img_id without the
//   owner split, op 293 (batch 171) charges the decoded
//   bytes of the owned records without the img_id split,
//   op 341 (batch 219) charges the decoded bytes of the owned
//   img_id records at BOTH dims, op 270 counts the unfailed
//   adopted records with an img_id without the owner split,
//   op 222 counts the failed adopted records with an img_id
//   without the owner split, op 306 (batch 184) counts the
//   background records at BOTH dims without the img_id split,
//   op 288 counts the ownerless records without a dims or
//   img_id gate, but no aggregate charges the OWNED records
//   that carry a nonzero img_id by decoded bytes with NO
//   failed term and NO dims gate - the decoded-bytes twin of
//   `owned_id_natural_image_bytes` op 343 (batch 221) on the
//   charge, exactly as `id_decoded_image_bytes` op 245 twins
//   `id_natural_image_bytes` op 244 (batch 122) on the charge
//   and this sum twins op 245 on the owner term - the plain
//   owned img_id-gated decoded-bytes family member; it also
//   partitions op 245's owned slice (with the background
//   complement) and sits inside op 293. A host auditing owned
//   resources could not weigh how many decoded bytes the
//   adopted owned records stand for without per-record
//   op-112/115/116/118 scans. This sum resolves op 344 ==
//   unfailed-owned-id decoded scan + failed-owned-id decoded
//   scan on EVERY stamp (pinned 0==0+0 fresh, 160==160+0 at
//   the owned adopted stamp, 244==160+84 with the owned
//   record itself stamp-failed at img 9, 244==160+84 with
//   the background record failed at img 0 - the owner gate
//   drops the background record here while op 314 weighs it
//   at 24, 244==160+84 with the background record adopted
//   not-failed at img 77 - the owner gate holds it out here
//   while op 326 weighs it at 24 and op 245 climbs to 268,
//   84==0+84 at every owned dec-zero stamp - the dec charge
//   rides the product, 244==160+84 at every owned nat-zero
//   stamp - no nat dims term here, 244==0+244 with the second
//   owned record stamp-failed at img 7, 84==0+84 with that
//   record re-stamped failed at img_id 0 - the img_id gate
//   drops it here while op 293 still weighs 244,
//   48==0+48 in chrome with the failed owned record beside
//   the background record failed at img 5, 48==0+48 in chrome
//   with the background record adopted not-failed at img 5).
//   Op 344 also sits inside op 245 and op 293 (every weighed
//   record is an owned adopted record): pinned 160<=160 at
//   the owned adopted stamp, 244<=244 at the owned-failed
//   stamps, 244<=268 at the bg-img77 stamps, 84<=244 at the
//   img_id-0 stamp, 0<=0 fresh, 48<=48 and 48<=56 in chrome.
//   Pure, keyed by nothing.
//
// WHAT
//   The figure rides the batch-16 numeric document-state
//   multiplex as one new op (no new export, no widening of any
//   pinned op, no signature change), keyed by nothing
//   (arg1/arg2/arg_bytes unused - the op-92/op-190 precedent):
//       numeric op 344 -> the OWNED img_id-gated DECODED
//                         BYTES of the document `doc_id`
//                         names (records with
//                         dom_dense != NONE_U32 AND img_id != 0
//                         - NO nat/dec terms - NO failed term,
//                         each charging dec_w*dec_h*4 - the
//                         decoded-bytes twin of
//                         `owned_id_natural_image_bytes`
//                         op 343 (batch 221) on the charge,
//                         exactly as `id_decoded_image_bytes`
//                         op 245 (batch 123) twins
//                         `id_natural_image_bytes` op 244
//                         (batch 122) on the charge and this
//                         sum twins op 245 on the owner term;
//                         this sum partitions op 245's owned
//                         slice with its background complement)
//   Numeric op 344 is the next free slot after numeric op 343
//   (owned img_id-gated natural bytes, batch 221); numeric
//   ops 0-343 keep their exact semantics.
//   Loads disjoint fixtures side by side (page: <style> bg +
//   two <img> - three records, the last ownerless; chrome:
//   <style> bg + one <img> - two records, the last ownerless),
//   then requires, from EITHER selection, on every stamp:
//   op 293 read as the owned-decoded parent, per-record op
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
//   img_id-gated count, op 343 owned img_id-gated natural
//   bytes, op 243 with-img_id count, op 244 with-img_id
//   natural bytes, op 211 failed count),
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
s = s.replace("ownidnatb_route_doc_test.c", "owniddecb_route_doc_test.c")
s = s.replace("ownidnatb", "owniddecb")
for a, b in [("own221", "own222"), ("page221.png", "page222.png"),
             ("page2-221.png", "page2-222.png"), ("chrome221.png", "chrome222.png")]:
    assert a in s, a
    s = s.replace(a, b)
# defines: 344 target; 245/293 parents; keep 343/244/292 (companions restored below)
old_def = """// Batch-221 owned img_id-gated NATURAL BYTES (plain, NO failed/dims term).
#define DOC_IMAGE_OWNED_ID_NAT_BYTES 343u
// Batch-121 with-img_id count (op 243).
#define DOC_IMAGE_ID_COUNT 243u
// Batch-122 with-img_id natural bytes (op 244, partition parent).
#define DOC_IMAGE_ID_NAT_BYTES 244u
// Batch-170 owned natural bytes (op 292, inside parent).
#define DOC_IMAGE_OWNED_NAT_BYTES 292u
"""
new_def = """// Batch-221 owned img_id-gated natural bytes.
#define DOC_IMAGE_OWNED_ID_NAT_BYTES 343u
// Batch-222 owned img_id-gated DECODED BYTES (plain, NO failed/dims term).
#define DOC_IMAGE_OWNED_ID_DEC_BYTES 344u
// Batch-121 with-img_id count (op 243).
#define DOC_IMAGE_ID_COUNT 243u
// Batch-122 with-img_id natural bytes (op 244).
#define DOC_IMAGE_ID_NAT_BYTES 244u
// Batch-123 with-img_id decoded bytes (op 245, partition parent).
#define DOC_IMAGE_ID_DEC_BYTES 245u
// Batch-170 owned natural bytes (op 292).
#define DOC_IMAGE_OWNED_NAT_BYTES 292u
// Batch-171 owned decoded bytes (op 293, inside parent).
#define DOC_IMAGE_OWNED_DEC_BYTES 293u
"""
assert old_def in s
s = s.replace(old_def, new_def)
# scans: wholesale replace between own-id scan comment and int main
start = s.index("// Owned img_id-gated natural bytes by per-record")
end = s.index("int main(int argc, char **argv) {", start)
scans = """// Owned img_id-gated decoded bytes by per-record scan -
// cross-check of op 344. (partition: op 344 ==
// unfailed_own_id_dec_scan + failed_own_id_dec_scan).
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

// Unfailed owned img_id-gated decoded bytes by per-record
// scan - partition twin (op 344 == this scan + failed twin).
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

// Failed owned img_id-gated decoded bytes by per-record
// scan - partition twin (op 344 == unfailed twin + this scan).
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

// Background img_id-gated decoded bytes by per-record scan -
// partition complement of op 344 inside op 245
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

"""
s = s[:start] + scans + s[end:]
# numeric/string remap: in body (after header) 343->344 except op343-companion strings we set explicitly
hdr_end2 = s.index("#include <stdint.h>")
head, body = s[:hdr_end2], s[hdr_end2:]
body = body.replace("_nat_scan", "_dec_scan")
body = body.replace("page_own_id_nat", "page_own_id_dec").replace("chrome_own_id_nat", "chrome_own_id_dec")
body = body.replace("DOC_IMAGE_OWNED_ID_NAT_BYTES", "DOC_IMAGE_OWNED_ID_DEC_BYTES")
body = body.replace("DOC_IMAGE_OWNED_NAT_BYTES", "DOC_IMAGE_OWNED_DEC_BYTES")
body = body.replace("DOC_IMAGE_ID_NAT_BYTES", "DOC_IMAGE_ID_DEC_BYTES")
body = body.replace(" op 343", " op 344").replace("op343", "op344")
body = body.replace("op 292", "op 293").replace("op 244", "op 245")
# restore op343 companion mentions inside new strings where they refer to 343 (nat) charge
body = body.replace("op 344 weighs 900", "op 343 weighs 900")
body = body.replace("op 343 weighs 244", "op 342 counts 2")  # idx0-failed string: op343 nat still 900; handled in sfix below
s = head + body
(ROOT / "judges/multidoc/owniddecb_route_doc_test.c").write_text(s)
print("stage1 done", "344u" in s, "DOC_IMAGE_OWNED_ID_DEC_BYTES 344u" in s)

# ---- inside legs T<=293 && T<=245 (body had T<=OWNED_NAT->DEC, T<=ID_NAT->DEC already) - verify
assert "DOC_IMAGE_OWNED_DEC_BYTES, DOC_PAGE" in s and "DOC_IMAGE_ID_DEC_BYTES, DOC_PAGE" in s
print("inside parents present")
