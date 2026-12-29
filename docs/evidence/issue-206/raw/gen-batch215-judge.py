#!/usr/bin/env python3
"""Generate batch215 RED judge from batch214 judge by charge transpose.
Base: bgidbothc (background img_id+both-gated COUNT, op336).
Target: bgidbothnb (background img_id+both-gated NATURAL BYTES, op337).
Transpose: count 1/record -> nat_w*nat_h*4 per record, same gate
(dom_dense==NONE && img_id!=0 && nat/dec all nonzero, NO failed term).
Partition: pred337 == op325 (unfailed bg id both nat bytes)
+ op331 (failed bg id both nat bytes) on every stamp
(36==36+0 bg adopted img77 page, 36==0+36 bg failed img77 page,
72==0+72 chrome bg failed img5, 72==72+0 chrome bg adopted img5,
else 0). Inside: pred337 <= op307 (background both-gated natural
bytes). Figures from probe-batch211 per-record words via
derive-batch215.py (70 rows 0 MISMATCH; op307 computed from the
same words, the probe log carrying no op307 column).
Target value pins (47, in file order of `DOC_IMAGE_BG_ID_BOTH_COUNT,
DOC_x ... == N` pins): the batch214 0/1 map scaled by the bg
record's nat area*4 - page bg 9x1 -> 36, chrome bg 6x3 -> 72 -
i.e. indices 12,15,16 (page bg img77 stamps) 1->36 and indices
40,42,44,46 (chrome bg img5 stamps) 1->72; everything else 0.
Companion op336 pins, partition parents (now op325/op331),
inside parent (now op307), scans (now nat-bytes scans), far-args
locals/values and lifecycle values change with the target; all
other companion pins stay verbatim."""
import pathlib, re

ROOT = pathlib.Path.cwd()
s = (ROOT / "judges/multidoc/bgidbothc_route_doc_test.c").read_text()

s = s.replace("bgidbothc_route_doc_test.c", "bgidbothnb_route_doc_test.c")
s = s.replace("bgidbothc", "bgidbothnb")
for a, b in [("page-bg336", "page-bg337"), ("chrome-bg336", "chrome-bg337"),
             ("cbg336.png", "cbg337.png"), ("bg336.png", "bg337.png"),
             ("page336.png", "page337.png"), ("page2-336.png", "page2-337.png"),
             ("chrome336.png", "chrome337.png")]:
    assert a in s, a
    s = s.replace(a, b)

hdr_end = s.index("#include <stdint.h>")
header = """// ============================================================================
// bgidbothnb_route_doc_test.c - the per-document BACKGROUND
//            image IMG_ID+BOTH-GATED NATURAL BYTES resolves
//            in the named document (batch 215)
// ============================================================================
//
// WHY
//   Op 336 (batch 214) counts the background records at BOTH
//   dims that ALSO carry a nonzero img_id with NO failed term,
//   op 325 (batch 203) sums the natural bytes of the unfailed
//   background records at BOTH dims that ALSO carry a nonzero
//   img_id, op 331 (batch 209) sums the natural bytes of the
//   failed background records at BOTH dims that ALSO carry a
//   nonzero img_id, op 307 sums the natural bytes of the
//   background records at BOTH dims without the img_id split,
//   op 275 sums the natural bytes of the unfailed adopted
//   records at BOTH dims with an img_id without the owner
//   split, op 228 sums the natural bytes of the failed adopted
//   records at BOTH dims with an img_id without the owner
//   split, op 289 sums the natural bytes of the ownerless
//   records without a dims or img_id gate, op 254 sums the
//   natural bytes of every record at BOTH dims, but no
//   aggregate sums the natural bytes of the BACKGROUND records
//   at BOTH dims that ALSO carry a nonzero img_id with NO
//   failed term - the natural-bytes twin of
//   `background_id_both_image_count` op 336 (batch 214) on the
//   charge, exactly as `background_both_natural_image_bytes`
//   op 307 twins `background_both_image_count` op 306
//   (batch 184) on the charge and this sum twins op 307 on the
//   img_id term - the natural-bytes twin of op 336; it also
//   twins `unfailed_background_id_both_natural_image_bytes`
//   op 325 (batch 203) on the failed gate and of
//   `failed_background_id_both_natural_image_bytes` op 331
//   (batch 209) on the failed gate. A host auditing background
//   resources could not weigh how many natural bytes the
//   background records at both dims with an identity stand at
//   without per-record op-112/113/114/115/116/118 scans. This
//   sum resolves op 337 == op 325 + op 331 on EVERY stamp
//   (pinned 0==0+0 fresh, 0==0+0 at the owned adopted/failed
//   stamps, 0==0+0 with the background record failed at img_id
//   0 - the img_id gate drops it here while op 307 still
//   weighs it and op 313 weighs it, 36==36+0 with the
//   background record adopted not-failed at img_id 77,
//   0==0+0 with the background record adopted at img_id 0 -
//   the img_id gate drops it here while op 322 still weighs
//   it, 36==0+36 with the background record failed at img_id
//   77, 0==0+0 with the background record failed at img_id 0
//   again, 72==0+72 in chrome with the background record
//   failed at img_id 5, and 72==72+0 in chrome with the
//   background record adopted not-failed at img_id 5). Op 337
//   also sits inside op 307 (every weighed record is a
//   background both-gated record): pinned 36<=36 at the
//   background-adopted stamps, 0<=36 at the background img_id-0
//   stamps, 72<=72 in chrome. Pure, keyed by nothing.
//
// WHAT
//   The figure rides the batch-16 numeric document-state
//   multiplex as one new op (no new export, no widening of any
//   pinned op, no signature change), keyed by nothing
//   (arg1/arg2/arg_bytes unused - the op-92/op-190 precedent):
//       numeric op 337 -> the BACKGROUND img_id+both-gated
//                         NATURAL BYTES of the document
//                         `doc_id` names (records with
//                         dom_dense == NONE_U32 AND img_id != 0
//                         AND nat_w/nat_h AND dec_w/dec_h all
//                         nonzero, each charging
//                         nat_w*nat_h*4 - NO failed term - the
//                         natural-bytes twin of
//                         `background_id_both_image_count`
//                         op 336 (batch 214) on the charge,
//                         exactly as
//                         `background_both_natural_image_bytes`
//                         op 307 twins
//                         `background_both_image_count` op 306
//                         (batch 184) on the charge and this
//                         sum twins op 307 on the img_id term;
//                         this sum twins op 325 on the failed
//                         gate and partitions op 307's img_id
//                         slice with op 325 and op 331)
//   Numeric op 337 is the next free slot after numeric op 336
//   (background img_id+both-gated count, batch 214);
//   numeric ops 0-336 keep their exact semantics.
//   Loads disjoint fixtures side by side (page: <style> bg +
//   two <img> - three records, the last ownerless; chrome:
//   <style> bg + one <img> - two records, the last ownerless),
//   then requires, from EITHER selection, on every stamp:
//   op 307 read as the background both-gated parent, op 325
//   and op 331 read as the partition parents, per-record op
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
//   op 336 background img_id+both-gated count,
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

# Target define: add op337 after op336 define line; add op307 define.
s = s.replace(
"// Batch-214 background img_id+both-gated count.\n#define DOC_IMAGE_BG_ID_BOTH_COUNT 336u\n",
"// Batch-214 background img_id+both-gated count.\n#define DOC_IMAGE_BG_ID_BOTH_COUNT 336u\n// Batch-185 background both-gated natural bytes (op 307, inside parent).\n#define DOC_IMAGE_BG_BOTH_NAT_BYTES 307u\n// Batch-215 background img_id+both-gated natural bytes.\n#define DOC_IMAGE_BG_ID_BOTH_NAT_BYTES 337u\n")
assert "DOC_IMAGE_BG_ID_BOTH_NAT_BYTES 337u" in s
assert "DOC_IMAGE_BG_BOTH_NAT_BYTES 307u" in s

# Swap target scan helpers: replace the three scan fns wholesale.
start = s.index("// Background img_id+both-gated count by")
end = s.index("int main(int argc, char **argv) {", start)
new_scans = """// Background img_id+both-gated natural bytes by per-record
// scan - cross-check of op 337. (partition: op 337 == op 325
// + op 331 == unfailed_bg_id_both_nat_scan +
// failed_bg_id_both_nat_scan).
static uint64_t bg_id_both_nat_scan(uint32_t doc_id) {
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
            sum += hokka_doc_state_op(DOC_IMAGE_NAT_W, doc_id, (uint32_t)i, 0, 0) *
                   hokka_doc_state_op(DOC_IMAGE_NAT_H, doc_id, (uint32_t)i, 0, 0) * 4;
        }
    }
    return sum;
}

// Unfailed background img_id+both-gated natural bytes by
// per-record scan - partition twin (op 337 == this scan +
// failed twin).
static uint64_t unfailed_bg_id_both_nat_scan(uint32_t doc_id) {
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
            sum += hokka_doc_state_op(DOC_IMAGE_NAT_W, doc_id, (uint32_t)i, 0, 0) *
                   hokka_doc_state_op(DOC_IMAGE_NAT_H, doc_id, (uint32_t)i, 0, 0) * 4;
        }
    }
    return sum;
}

// Failed background img_id+both-gated natural bytes by
// per-record scan - partition twin (op 337 == unfailed twin +
// this scan).
static uint64_t failed_bg_id_both_nat_scan(uint32_t doc_id) {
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
            sum += hokka_doc_state_op(DOC_IMAGE_NAT_W, doc_id, (uint32_t)i, 0, 0) *
                   hokka_doc_state_op(DOC_IMAGE_NAT_H, doc_id, (uint32_t)i, 0, 0) * 4;
        }
    }
    return sum;
}

"""
s = s[:start] + new_scans + s[end:]

(ROOT / "judges/multidoc/bgidbothnb_route_doc_test.c").write_text(s)
print("wrote judges/multidoc/bgidbothnb_route_doc_test.c (stage1: header+scans)")
