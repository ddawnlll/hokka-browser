#!/usr/bin/env python3
"""Batch219 judge: transpose batch218 ownidbothnb (nat op340) -> ownidbothdb
(dec op341). Same gate. Partition 329+335, inside 311. Values from
derive-batch219 (70 rows 0 bad): fresh 0/0; idx0 adopted 160; idx1 failed
244; bg stamps hold 244; idx0 zero-dims ->84; idx1 zero-dims ->160;
rec0 failed img7 244; rec0 failed img0 84 (<=op311 244); chrome 48.
Known transposition traps (from 218): companion count pins named ...COUNT
must stay count defines; partition-parent pins in body that were NAT (328/334)
become DEC (329/335) ONLY in partition expressions; standalone companion
pins (335==84 etc.) already DEC/nat-correct in 218 body -- check each."""
import pathlib
ROOT = pathlib.Path.cwd()
s = (ROOT / "judges/multidoc/ownidbothnb_route_doc_test.c").read_text()
hdr_end = s.index("#include <stdint.h>")
header = """// ============================================================================
// ownidbothdb_route_doc_test.c - the per-document OWNED image
//            IMG_ID+BOTH-GATED DECODED BYTES resolves in
//            the named document (batch 219)
// ============================================================================
//
// WHY
//   Op 340 (batch 218) sums the natural bytes of the owned
//   records at BOTH dims that ALSO carry a nonzero img_id
//   with NO failed term, op 329 (batch 207) sums the decoded
//   bytes of the unfailed owned records at BOTH dims that
//   ALSO carry a nonzero img_id, op 335 (batch 213) sums the
//   decoded bytes of the failed owned records at BOTH dims
//   that ALSO carry a nonzero img_id, op 311 (batch 189)
//   sums the decoded bytes of the owned records at BOTH
//   dims without the img_id split, op 276 sums the decoded
//   bytes of the unfailed adopted records at BOTH dims with
//   an img_id without the owner split, op 229 sums the
//   decoded bytes of the failed adopted records at BOTH
//   dims with an img_id without the owner split, op 293
//   sums the decoded bytes of the owned records without a
//   dims or img_id gate, op 255 sums the decoded bytes of
//   every record at BOTH dims, op 338 sums the decoded
//   bytes of the BACKGROUND records at BOTH dims with an
//   img_id and NO failed term, but no aggregate sums the
//   decoded bytes of the OWNED records at BOTH dims that
//   ALSO carry a nonzero img_id with NO failed term - the
//   decoded-bytes twin of `owned_id_both_natural_image_bytes`
//   op 340 (batch 218) on the charge, exactly as
//   `owned_both_decoded_image_bytes` op 311 (batch 189)
//   twins `owned_both_natural_image_bytes` op 310 (batch
//   188) on the charge and this sum twins op 311 on the
//   img_id term - the decoded-bytes twin of op 340; it also
//   twins `unfailed_owned_id_both_decoded_image_bytes` op
//   329 (batch 207) and `failed_owned_id_both_decoded_image_bytes`
//   op 335 (batch 213) on the failed gate. Closes the plain
//   owned img_id+both family (count 339 / natural 340 /
//   decoded 341). A host auditing owned resources could not
//   weigh how many decoded bytes the owned records at both
//   dims with an identity stand at without per-record
//   op-112/113/114/115/116/118 scans. This sum resolves op
//   341 == op 329 + op 335 on EVERY stamp (pinned 0==0+0
//   fresh, 160==160+0 at the owned adopted stamp,
//   244==160+84 with the owned record itself stamp-failed
//   at img 9, 244==160+84 with the background record failed
//   at img 0 - the owner gate drops the background record
//   here while op 330 still holds at 0 and op 314 weighs it
//   at 24, 244==160+84 with the background record adopted
//   not-failed at img 77 - the owner gate holds it out here
//   while op 326 weighs it at 24, 84==0+84 at the owned
//   zero-dims stamps beside the surviving failed owned
//   record, 244==0+244 with the second owned record
//   stamp-failed at img 7, 84==0+84 with that record
//   re-stamped failed at img_id 0 - the img_id gate drops
//   it here while op 311 still weighs 244, 48==0+48 in
//   chrome with the failed owned record beside the
//   background record failed/adopted at img 5). Op 341 also
//   sits inside op 311 (every weighed record is an owned
//   both-gated record): pinned 160<=160 at the owned
//   adopted stamp, 244<=244 at the owned-failed stamps,
//   84<=244 at the owned img_id-0 stamp, 0<=0 fresh,
//   48<=48 in chrome. Pure, keyed by nothing.
//
// WHAT
//   The figure rides the batch-16 numeric document-state
//   multiplex as one new op (no new export, no widening of any
//   pinned op, no signature change), keyed by nothing
//   (arg1/arg2/arg_bytes unused - the op-92/op-190 precedent):
//       numeric op 341 -> the OWNED img_id+both-gated
//                         DECODED BYTES of the document
//                         `doc_id` names (records with
//                         dom_dense != NONE_U32 AND img_id != 0
//                         AND nat_w/nat_h AND dec_w/dec_h all
//                         nonzero, each charging
//                         dec_w*dec_h*4 - NO failed term - the
//                         decoded-bytes twin of
//                         `owned_id_both_natural_image_bytes`
//                         op 340 (batch 218) on the charge,
//                         exactly as
//                         `owned_both_decoded_image_bytes`
//                         op 311 (batch 189) twins
//                         `owned_both_natural_image_bytes`
//                         op 310 (batch 188) on the charge and
//                         this sum twins op 311 on the img_id
//                         term; this sum twins op 329 on the
//                         failed gate and partitions op 311's
//                         img_id slice with op 329 and op 335)
//   Numeric op 341 is the next free slot after numeric op 340
//   (owned img_id+both-gated natural bytes, batch 218);
//   numeric ops 0-340 keep their exact semantics.
//   Loads disjoint fixtures side by side (page: <style> bg +
//   two <img> - three records, the last ownerless; chrome:
//   <style> bg + one <img> - two records, the last ownerless),
//   then requires, from EITHER selection, on every stamp:
//   op 311 read as the owned both-gated parent, op 329
//   and op 335 read as the partition parents, per-record op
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
//   img_id+both-gated count, op 340 owned
//   img_id+both-gated natural bytes, op 211 failed count),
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
s = s.replace("ownidbothnb_route_doc_test.c", "ownidbothdb_route_doc_test.c")
s = s.replace("ownidbothnb", "ownidbothdb")
# define 341 after 340
s = s.replace("""// Batch-218 owned img_id+both-gated NATURAL BYTES (plain, NO failed term).
#define DOC_IMAGE_OWNED_ID_BOTH_NAT_BYTES 340u""",
"""// Batch-218 owned img_id+both-gated natural bytes.
#define DOC_IMAGE_OWNED_ID_BOTH_NAT_BYTES 340u
// Batch-219 owned img_id+both-gated DECODED BYTES (plain, NO failed term).
#define DOC_IMAGE_OWNED_ID_BOTH_DEC_BYTES 341u""")
assert "341u" in s
for a, b in [("own218", "own219"), ("page218.png", "page219.png"),
             ("page2-218.png", "page2-219.png"), ("chrome218.png", "chrome219.png")]:
    assert a in s, a
    s = s.replace(a, b)
# scans wholesale (dec charge)
start = s.index("// Owned img_id+both-gated natural bytes by per-record")
end = s.index("int main(int argc, char **argv) {", start)
scans = """// Owned img_id+both-gated decoded bytes by per-record
// scan - cross-check of op 341. (partition: op 341 == op
// 329 + op 335 == unfailed_own_id_both_dec_scan +
// failed_own_id_both_dec_scan).
static uint64_t own_id_both_dec_scan(uint32_t doc_id) {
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
            sum += hokka_doc_state_op(DOC_IMAGE_DEC_W, doc_id, (uint32_t)i, 0, 0) *
                   hokka_doc_state_op(DOC_IMAGE_DEC_H, doc_id, (uint32_t)i, 0, 0) * 4;
        }
    }
    return sum;
}

// Unfailed owned img_id+both-gated decoded bytes by
// per-record scan - partition twin (op 341 == this scan +
// failed twin).
static uint64_t unfailed_own_id_both_dec_scan(uint32_t doc_id) {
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
                   hokka_doc_state_op(DOC_IMAGE_DEC_H, doc_id, (uint32_t)i, 0, 0) * 4;
        }
    }
    return sum;
}

// Failed owned img_id+both-gated decoded bytes by
// per-record scan - partition twin (op 341 == unfailed
// twin + this scan).
static uint64_t failed_own_id_both_dec_scan(uint32_t doc_id) {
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
            sum += hokka_doc_state_op(DOC_IMAGE_DEC_W, doc_id, (uint32_t)i, 0, 0) *
                   hokka_doc_state_op(DOC_IMAGE_DEC_H, doc_id, (uint32_t)i, 0, 0) * 4;
        }
    }
    return sum;
}

"""
s = s[:start] + scans + s[end:]
# target identifiers
s = s.replace("DOC_IMAGE_OWNED_ID_BOTH_NAT_BYTES", "DOC_IMAGE_OWNED_ID_BOTH_DEC_BYTES")
s = s.replace("own_id_both_nat_scan", "own_id_both_dec_scan")
s = s.replace("unfailed_own_id_both_nat_scan", "unfailed_own_id_both_dec_scan")
s = s.replace("failed_own_id_both_nat_scan", "failed_own_id_both_dec_scan")
# partition parents in expressions -> DEC twins
s = s.replace("DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_NAT_BYTES", "DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_DEC_BYTES")
s = s.replace("DOC_IMAGE_FAILED_OWNED_ID_BOTH_NAT_BYTES", "DOC_IMAGE_FAILED_OWNED_ID_BOTH_DEC_BYTES")
# inside parent
s = s.replace("DOC_IMAGE_OWNED_BOTH_NAT_BYTES", "DOC_IMAGE_OWNED_BOTH_DEC_BYTES")
s = s.replace("page_own_id_both_nat", "page_own_id_both_dec")
s = s.replace("chrome_own_id_both_nat", "chrome_own_id_both_dec")
s = s.replace("op 340", "op 341")
# restore companion defines renamed above (340 nat define line, 310 nat define line, 328/334 defines)
s = s.replace("#define DOC_IMAGE_OWNED_ID_BOTH_DEC_BYTES 340u", "#define DOC_IMAGE_OWNED_ID_BOTH_NAT_BYTES 340u")
s = s.replace("#define DOC_IMAGE_OWNED_BOTH_DEC_BYTES 310u", "#define DOC_IMAGE_OWNED_BOTH_NAT_BYTES 310u")
s = s.replace("#define DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_DEC_BYTES 328u", "#define DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_NAT_BYTES 328u")
s = s.replace("#define DOC_IMAGE_FAILED_OWNED_ID_BOTH_DEC_BYTES 334u", "#define DOC_IMAGE_FAILED_OWNED_ID_BOTH_NAT_BYTES 334u")
# 311 define line was OWNED_BOTH_DEC_BYTES 311u originally -- stage replace above turned 310 line only? check duplicates handled by grep later.
(ROOT / "judges/multidoc/ownidbothdb_route_doc_test.c").write_text(s)
print("stage1 done")
print("340 define:", "#define DOC_IMAGE_OWNED_ID_BOTH_NAT_BYTES 340u" in s,
      "341 define:", "#define DOC_IMAGE_OWNED_ID_BOTH_DEC_BYTES 341u" in s,
      "310 define:", "#define DOC_IMAGE_OWNED_BOTH_NAT_BYTES 310u" in s,
      "311 define:", "#define DOC_IMAGE_OWNED_BOTH_DEC_BYTES 311u" in s)
