#!/usr/bin/env python3
"""Generate batch214 RED judge from batch213 judge by gate transpose.
Base: fownbothidb (failed owned img_id+both decoded bytes, op335).
Target: bgidbothc (background img_id+both-gated COUNT, op336).
Transpose: failed-gate -> no failed term; owner gate owned->background;
charge decoded-bytes -> count. Target gate: dom_dense==NONE && img_id!=0
&& nat/dec all nonzero, count 1 each. Partition: pred336 == op324
(unfailed bg id both count) + op330 (failed bg id both count) on every
stamp (1==1+0 bg adopted img77, 1==0+1 bg failed img77, 1==0+1 chrome
failed img5, 1==1+0 chrome adopted img5, else 0). Inside: pred336 <=
op306 (background both-gated count). Figures from probe-batch211
per-record words via derive-batch214.py (70 rows 0 MISMATCH)."""
import pathlib

ROOT = pathlib.Path.cwd()
s = (ROOT / "judges/multidoc/fownbothidb_route_doc_test.c").read_text()

s = s.replace("fownbothidb_route_doc_test.c", "bgidbothc_route_doc_test.c")
s = s.replace("fownbothidb", "bgidbothc")
for a, b in [("page-own335", "page-bg336"), ("chrome-own335", "chrome-bg336"),
             ("cbg335.png", "cbg336.png"), ("bg335.png", "bg336.png"),
             ("page335.png", "page336.png"), ("page2-335.png", "page2-336.png"),
             ("chrome335.png", "chrome336.png")]:
    assert a in s, a
    s = s.replace(a, b)

hdr_end = s.index("#include <stdint.h>")
header = """// ============================================================================
// bgidbothc_route_doc_test.c - the per-document BACKGROUND
//            image IMG_ID+BOTH-GATED COUNT resolves in the
//            named document (batch 214)
// ============================================================================
//
// WHY
//   Op 324 (batch 202) counts the unfailed background records
//   at BOTH dims that ALSO carry a nonzero img_id, op 330
//   (batch 208) counts the failed background records at BOTH
//   dims that ALSO carry a nonzero img_id, op 306 (batch 184)
//   counts the background records at BOTH dims without the
//   img_id split, op 277 counts the unfailed adopted records
//   at BOTH dims with an img_id without the owner split,
//   op 227 counts the failed adopted records at BOTH dims
//   with an img_id without the owner split, op 288 counts the
//   ownerless records without a dims or img_id gate, op 253
//   counts every record at BOTH dims, but no aggregate counts
//   the BACKGROUND records at BOTH dims that ALSO carry a
//   nonzero img_id with NO failed term - the plain-count twin
//   of `unfailed_background_id_both_image_count` op 324
//   (batch 202) on the failed gate and of
//   `failed_background_id_both_image_count` op 330 (batch 208)
//   on the failed gate, exactly as `background_both_image_count`
//   op 306 (batch 184) twins `unfailed_background_both_image_count`
//   op 321 (batch 199) and `failed_background_both_image_count`
//   op 312 on the failed gate, opening the plain background
//   img_id+both family on the both gate (count op 336, then
//   natural and decoded charges). A host auditing background
//   resources could not count how many such records stand at
//   both dims with an identity without per-record
//   op-112/113/114/115/116/118 scans. This count resolves
//   op 336 == op 324 + op 330 on EVERY stamp (pinned 0==0+0
//   fresh, 0==0+0 at the owned adopted/failed stamps,
//   0==0+0 with the background record failed at img_id 0 -
//   the img_id gate drops it here while op 306 still counts
//   it and op 312 counts it, 1==1+0 with the background record
//   adopted not-failed at img_id 77, 0==0+0 with the background
//   record adopted at img_id 0 - the img_id gate drops it here
//   while op 323 still weighs it, 1==0+1 with the background
//   record failed at img_id 77, 0==0+0 with the background
//   record failed at img_id 0 again, 1==0+1 in chrome with the
//   background record failed at img_id 5, and 1==1+0 in chrome
//   with the background record adopted not-failed at img_id
//   5). Op 336 also sits inside op 306 (every counted record
//   is a background both-gated record): pinned 1<=1 at the
//   background-adopted stamps, 0<=1 at the background img_id-0
//   stamps, 1<=1 in chrome. Pure, keyed by nothing.
//
// WHAT
//   The figure rides the batch-16 numeric document-state
//   multiplex as one new op (no new export, no widening of any
//   pinned op, no signature change), keyed by nothing
//   (arg1/arg2/arg_bytes unused - the op-92/op-190 precedent):
//       numeric op 336 -> the BACKGROUND img_id+both-gated
//                         COUNT of the document `doc_id`
//                         names (records with
//                         dom_dense == NONE_U32 AND img_id != 0
//                         AND nat_w/nat_h AND dec_w/dec_h all
//                         nonzero - NO failed term - the
//                         plain-count twin of
//                         `unfailed_background_id_both_image_count`
//                         op 324 (batch 202) on the failed gate
//                         and of
//                         `failed_background_id_both_image_count`
//                         op 330 (batch 208) on the failed gate,
//                         exactly as
//                         `background_both_image_count` op 306
//                         (batch 184) twins
//                         `unfailed_background_both_image_count`
//                         op 321 (batch 199) on the failed gate;
//                         this count twins op 324 on the failed
//                         gate and partitions op 306's img_id
//                         slice with op 324 and op 330)
//   Numeric op 336 is the next free slot after numeric op 335
//   (failed owned img_id+both-gated decoded bytes, batch 213);
//   numeric ops 0-335 keep their exact semantics.
//   Loads disjoint fixtures side by side (page: <style> bg +
//   two <img> - three records, the last ownerless; chrome:
//   <style> bg + one <img> - two records, the last ownerless),
//   then requires, from EITHER selection, on every stamp:
//   op 306 read as the background both-gated parent, op 324
//   and op 330 read as the partition parents, per-record op
//   112 pinning the img_id word on the background record,
//   per-record op 118 pinning the ownerless word on the
//   background record only, companion aggregates pinned (op 253
//   total both-gated count, op 254/op 255 total both-gated
//   charge twins, op 261 unfailed both-gated count, op 275/op 276
//   unfailed img_id+both-gated charge twins, op 263 unfailed
//   both-gated decoded bytes, op 318/319/320 unfailed owned
//   both-gated trio, op 321/322/323 unfailed background
//   both-gated trio, op 324/325/326 unfailed background
//   img_id+both-gated trio, op 327/328/329 unfailed owned
//   img_id+both-gated trio, op 227 failed img_id+both-gated
//   count, op 228 failed img_id+both-gated natural bytes,
//   op 229 failed img_id+both-gated decoded bytes,
//   op 231 adopted both-gated decoded bytes, op 288 ownerless
//   count, op 289 ownerless natural bytes, op 290 ownerless
//   decoded bytes, op 291 owned count, op 232/233/234 failed
//   both-gated trio, op 312/313/314 failed background both-gated
//   trio, op 315/316/317 failed owned both-gated trio,
//   op 330/331/332 failed background img_id+both-gated trio,
//   op 333 failed owned img_id+both-gated count,
//   op 334 failed owned img_id+both-gated natural bytes,
//   op 335 failed owned img_id+both-gated decoded bytes,
//   op 211 failed count), far-args identity,
//   unknown-doc 0, reset/reload lifecycle.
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

# Target define: add op336 after op335 define line.
s = s.replace(
"// Batch-213 failed owned img_id+both-gated decoded bytes.\n#define DOC_IMAGE_FAILED_OWNED_ID_BOTH_DEC_BYTES 335u\n",
"// Batch-213 failed owned img_id+both-gated decoded bytes.\n#define DOC_IMAGE_FAILED_OWNED_ID_BOTH_DEC_BYTES 335u\n// Batch-214 background img_id+both-gated count.\n#define DOC_IMAGE_BG_ID_BOTH_COUNT 336u\n")
assert "DOC_IMAGE_BG_ID_BOTH_COUNT 336u" in s

# Swap target scan helpers: replace the two scan fns wholesale.
start = s.index("// Failed owned img_id+both-gated decoded bytes by")
end = s.index("int main(int argc, char **argv) {", start)
new_scans = """// Background img_id+both-gated count by per-record scan -
// cross-check of op 336. (partition: op 336 == op 324 + op
// 330 == unfailed_bg_id_both_scan + failed_bg_id_both_scan).
static uint64_t bg_id_both_count_scan(uint32_t doc_id) {
    uint64_t n = hokka_doc_state_op(DOC_IMAGE_COUNT, doc_id, 0, 0, 0);
    uint64_t sum = 0;
    for (uint64_t i = 0; i < n; i++) {
        if (hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, doc_id, (uint32_t)i, 0, 0)
                == NONE_U32_WORD &&
            hokka_doc_state_op(DOC_IMAGE_IMG_ID, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_NAT_W, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_NAT_H, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_DEC_W, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_DEC_H, doc_id, (uint32_t)i, 0, 0) != 0) {
            sum += 1;
        }
    }
    return sum;
}

// Unfailed background img_id+both-gated count by per-record
// scan - partition twin (op 336 == this scan + failed twin).
static uint64_t unfailed_bg_id_both_count_scan(uint32_t doc_id) {
    uint64_t n = hokka_doc_state_op(DOC_IMAGE_COUNT, doc_id, 0, 0, 0);
    uint64_t sum = 0;
    for (uint64_t i = 0; i < n; i++) {
        if (hokka_doc_state_op(DOC_IMAGE_FAILED, doc_id, (uint32_t)i, 0, 0) == 0 &&
            hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, doc_id, (uint32_t)i, 0, 0)
                == NONE_U32_WORD &&
            hokka_doc_state_op(DOC_IMAGE_IMG_ID, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_NAT_W, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_NAT_H, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_DEC_W, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_DEC_H, doc_id, (uint32_t)i, 0, 0) != 0) {
            sum += 1;
        }
    }
    return sum;
}

// Failed background img_id+both-gated count by per-record
// scan - partition twin (op 336 == unfailed twin + this scan).
static uint64_t failed_bg_id_both_count_scan(uint32_t doc_id) {
    uint64_t n = hokka_doc_state_op(DOC_IMAGE_COUNT, doc_id, 0, 0, 0);
    uint64_t sum = 0;
    for (uint64_t i = 0; i < n; i++) {
        if (hokka_doc_state_op(DOC_IMAGE_FAILED, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, doc_id, (uint32_t)i, 0, 0)
                == NONE_U32_WORD &&
            hokka_doc_state_op(DOC_IMAGE_IMG_ID, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_NAT_W, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_NAT_H, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_DEC_W, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_DEC_H, doc_id, (uint32_t)i, 0, 0) != 0) {
            sum += 1;
        }
    }
    return sum;
}

"""
s = s[:start] + new_scans + s[end:]

(ROOT / "judges/multidoc/bgidbothc_route_doc_test.c").write_text(s)
print("wrote judges/multidoc/bgidbothc_route_doc_test.c (stage1: header+scans)")
