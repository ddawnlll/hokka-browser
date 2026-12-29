#!/usr/bin/env python3
"""Batch224 judge stage 1: transpose batch223 bgidcnt (background count op345)
-> bgidnatb (plain BACKGROUND img_id-gated NATURAL BYTES op346, no dims, no failed).
Same fixtures + same stamp sequence (titles bgx224 same length as bgx223 so
fresh cores 1593/1498 hold). Target values from derive-batch224-natural.py
(70 rows 0 bad; op244 computed from same words - probe log carries no op244
column - op289 column cross-checked):
fresh 0/0; owned stamps hold 0; bg failed img0 0; bg adopted img77 36;
bg adopted img0 0; bg failed img77 36; bg zero-dims stamps (img0) 0;
rec0 img0 stamp 0; chrome bg img5 72 (failed and adopted).
Value mapping count->natural bytes follows the bg record's nat stamps:
page bg nat9x1=36 wherever img_id!=0 (foundational stamps are all nat9x1),
nat0x1/nat9x0 give 0; chrome bg nat6x3=72. Owned pins 0 throughout.
nat-zero stamps on the bg record at img77 (sec9 legs) charge 0 here while
op345 holds 1 - the nat-charge separation rides the product.
Scans: op346 == unfailed_bg_id_nogate_nat_scan + failed_..._scan;
partition complement: op244 == op343-pin + op346 (owned natural scan).
Inside parents: op244 (id natural bytes) and op289 (background natural bytes).
"""
import pathlib
ROOT = pathlib.Path.cwd()
s = (ROOT / "judges/multidoc/bgidcnt_route_doc_test.c").read_text()

hdr_end = s.index("#include <stdint.h>")
header = """// ============================================================================
// bgidnatb_route_doc_test.c - the per-document BACKGROUND image
//            IMG_ID-GATED NATURAL BYTES resolve in the named
//            document (batch 224)
// ============================================================================
//
// WHY
//   Op 345 (batch 223) counts the background records with a
//   nonzero img_id with NO failed term and NO dims gate,
//   op 337 (batch 215) charges the background records at BOTH
//   dims with a nonzero img_id with NO failed term, op 244
//   (batch 122) charges every record with a nonzero img_id
//   charging natural bytes without the owner split, op 289
//   (batch 166) charges the ownerless records charging natural
//   bytes with NO img_id split and NO dims gate, op 343
//   (batch 221) charges the OWNED records with an img_id with
//   no dims gate, but no aggregate charges the BACKGROUND
//   records that carry a nonzero img_id with NO failed term
//   and NO dims gate - the natural-bytes twin of
//   `background_id_image_count` op 345 (batch 223) on the
//   charge, exactly as `id_natural_image_bytes` op 244
//   (batch 122) twins `id_image_count` op 243 (batch 121) on
//   the charge and this sum twins op 244 on the owner term -
//   the plain background img_id-gated family natural bytes;
//   it also partitions op 244's background slice (with the
//   owned complement) and op 289's img_id slice. A host
//   auditing background resources could not weigh how many
//   natural bytes the adopted background records stand for
//   without per-record op-112/118 scans. This sum resolves
//   op 346 == unfailed-background-id natural scan +
//   failed-background-id natural scan on EVERY stamp (pinned
//   0==0+0 fresh, 0==0+0 at the owned adopted stamp,
//   0==0+0 with the owned record itself stamp-failed at img 9,
//   0==0+0 with the background record failed at img 0 -
//   the img_id gate drops the background record here while
//   op 289 still weighs it at 36, 36==36+0 with the
//   background record adopted not-failed at img 77 - the
//   failed gate drops it from the failed scan while op 325
//   weighs it at 36, 0==0+0 with the background record
//   adopted at img 0 - the img_id gate drops it here while
//   op 289 still weighs it at 36, 36==0+36 with the background
//   record failed at img 77, 0==0+0 at every bg zero-dims
//   stamp, 0==0+0 with the second owned record stamp-failed
//   at img 7, 0==0+0 with that record re-stamped failed at
//   img_id 0, 72==0+72 in chrome with the failed owned record
//   beside the background record failed at img 5,
//   72==72+0 in chrome with the background record adopted at
//   img 5). Op 346 also sits inside op 289 (every weighed
//   record is a background record): pinned 36<=36 at the
//   bg-img77 stamps, 0<=36 at the bg-img0 stamps, 0<=0 fresh,
//   72<=72 in chrome; and inside op 244 (every weighed record
//   carries an img_id): pinned 36<=936 at the bg-img77
//   stamps, 0<=900 at the bg-img0 stamps, 0<=0 fresh,
//   72<=136 in chrome. Pure, keyed by nothing.
//
// WHAT
//   The figure rides the batch-16 numeric document-state
//   multiplex as one new op (no new export, no widening of any
//   pinned op, no signature change), keyed by nothing
//   (arg1/arg2/arg_bytes unused - the op-92/op-190 precedent):
//       numeric op 346 -> the BACKGROUND img_id-gated NATURAL
//                         BYTES of the document `doc_id` names
//                         (records with
//                         dom_dense == NONE_U32 AND img_id != 0
//                         - NO nat/dec terms - NO failed term -
//                         the natural-bytes twin of
//                         `background_id_image_count`
//                         op 345 (batch 223) on the charge,
//                         exactly as
//                         `id_natural_image_bytes` op 244
//                         (batch 122) twins `id_image_count`
//                         op 243 (batch 121) on the charge and
//                         this sum twins op 244 on the
//                         owner term; this sum partitions
//                         op 244's background slice with its
//                         owned complement)
//   Numeric op 346 is the next free slot after numeric op 345
//   (background img_id-gated count, batch 223); numeric
//   ops 0-345 keep their exact semantics.
//   Loads disjoint fixtures side by side (page: <style> bg +
//   two <img> - three records, the last ownerless; chrome:
//   <style> bg + one <img> - two records, the last ownerless),
//   then requires, from EITHER selection, on every stamp:
//   op 289 read as the background-natural parent, per-record op
//   112 pinning the img_id word on the background record,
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
//   bytes, op 344 owned img_id-gated decoded bytes, op 345
//   background img_id-gated count, op 243 with-img_id count,
//   op 244 with-img_id natural bytes, op 211 failed count),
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
for a, b in [("bgx223", "bgx224")]:
    assert a in s, a
    s = s.replace(a, b)

# defines: add 346 target + 244 parent; keep 345/343 companions
old_def = """// Batch-223 BACKGROUND img_id-gated COUNT (plain, NO failed/dims term).
#define DOC_IMAGE_BG_ID_COUNT 345u
// Batch-121 with-img_id count (op 243, partition parent).
#define DOC_IMAGE_ID_COUNT 243u
"""
new_def = """// Batch-223 background img_id-gated count (count twin, partition parent).
#define DOC_IMAGE_BG_ID_COUNT 345u
// Batch-224 BACKGROUND img_id-gated NATURAL BYTES (plain, NO failed/dims term).
#define DOC_IMAGE_BG_ID_NAT_BYTES 346u
// Batch-343 owned img_id-gated natural bytes (partition complement).
#define DOC_IMAGE_OWNED_ID_NAT_BYTES 343u
// Batch-121 with-img_id count (op 243, partition parent's count twin).
#define DOC_IMAGE_ID_COUNT 243u
// Batch-122 with-img_id natural bytes (op 244, partition parent).
#define DOC_IMAGE_ID_NAT_BYTES 244u
"""
assert old_def in s
s = s.replace(old_def, new_def)

# scans: wholesale replace between bg-id scan comment and int main
start = s.index("// Background img_id-gated count by per-record")
end = s.index("int main(int argc, char **argv) {", start)
scans = """// Background img_id-gated natural bytes by per-record scan -
// cross-check of op 346. (partition: op 346 ==
// unfailed_bg_id_nogate_nat_scan + failed_..._scan).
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

// Unfailed background img_id-gated natural bytes by
// per-record scan - partition twin (op 346 == this scan +
// failed twin).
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

// Failed background img_id-gated natural bytes by per-record
// scan - partition twin (op 346 == unfailed twin + this scan).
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

# body remap: definitions + scans + variable names, in body only
hdr_end2 = s.index("#include <stdint.h>")
head, body = s[:hdr_end2], s[hdr_end2:]
body = body.replace("DOC_IMAGE_BG_ID_COUNT", "DOC_IMAGE_BG_ID_NAT_BYTES")
# inside-parent legs only (op 288 count -> op 289 natural bytes): match the
# <= continuation shape so the companion BG_COUNT define/refs stay op 288.
body = body.replace("<=\n                  hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) &&",
                    "<=\n                  hokka_doc_state_op(DOC_IMAGE_BG_NAT_BYTES, DOC_PAGE, 0, 0, 0) &&")
body = body.replace("<=\n                  hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_CHROME, 0, 0, 0) &&",
                    "<=\n                  hokka_doc_state_op(DOC_IMAGE_BG_NAT_BYTES, DOC_CHROME, 0, 0, 0) &&")
body = body.replace("unfailed_bg_id_nogate_scan", "unfailed_bg_id_nogate_nat_scan")
body = body.replace("failed_bg_id_nogate_scan", "failed_bg_id_nogate_nat_scan")
body = body.replace("bg_id_nogate_scan(DOC_PAGE) ==\n                  hokka_doc_state_op(DOC_IMAGE_ID_COUNT",
                    "bg_id_nogate_nat_scan(DOC_PAGE) ==\n                  hokka_doc_state_op(DOC_IMAGE_ID_NAT_BYTES")
body = body.replace("page_bg_id_nogate", "page_bg_id_nogate_nat").replace("chrome_bg_id_nogate", "chrome_bg_id_nogate_nat")
body = body.replace("DOC_IMAGE_BG_ID_NAT_BYTES 345u", "DOC_IMAGE_BG_ID_COUNT 345u")
body = body.replace("#define DOC_IMAGE_BG_ID_NAT_BYTES 346u", "#define DOC_IMAGE_BG_ID_NAT_BYTES 346u")
body = body.replace(" op 345", " op 346").replace("op345", "op346")
s = head + body
(ROOT / "judges/multidoc/bgidnatb_route_doc_test.c").write_text(s)
print("stage1 done", "346u" in s, "DOC_IMAGE_BG_ID_NAT_BYTES 346u" in s)
print("leftover BG_ID_COUNT target refs (should be define only):", s.count("DOC_IMAGE_BG_ID_COUNT, DOC_PAGE"), s.count("DOC_IMAGE_BG_ID_COUNT, DOC_CHROME"))
