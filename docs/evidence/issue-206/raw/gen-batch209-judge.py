#!/usr/bin/env python3
"""Generate batch209 RED judge from batch208 judge by charge transpose.
Base: fbgbothidc (failed bg img_id+both count, op330).
Target: fbgbothidnb (failed bg img_id+both natural bytes, op331).
Transpose: count->natural bytes (sum+=1 -> nat_w*nat_h*4), partition
op227->op228, inside-parent op312->op313; headline 330->331.
Figures per probe-batch209.log (0 MISMATCH): pred=36 page at bg-failed
img77, 72 chrome at bg-failed img5, else 0; pred+fown-scan==op228;
pred<=op313."""
import pathlib
ROOT = pathlib.Path.cwd()
s = (ROOT / "judges/multidoc/fbgbothidc_route_doc_test.c").read_text()

s = s.replace("fbgbothidc_route_doc_test.c", "fbgbothidnb_route_doc_test.c")
s = s.replace("fbgbothidc", "fbgbothidnb")
for a, b in [("page-bg330", "page-bg331"), ("chrome-bg330", "chrome-bg331"),
             ("cbg330.png", "cbg331.png"), ("bg330.png", "bg331.png"),
             ("page330.png", "page331.png"), ("page2-330.png", "page2-331.png"),
             ("chrome330.png", "chrome331.png"), ("probe-batch208.c", "probe-batch209.c")]:
    assert a in s, a
    s = s.replace(a, b)

hdr_end = s.index("#include <stdint.h>")
header = """// ============================================================================
// fbgbothidnb_route_doc_test.c - the per-document FAILED
//            background image IMG_ID+BOTH-GATED NATURAL
//            BYTES resolves in the named document (batch 209)
// ============================================================================
//
// WHY
//   Op 330 (batch 208) counts the failed background records
//   at BOTH dims that ALSO carry a nonzero img_id, op 313
//   weighs the failed background records at BOTH dims by
//   natural bytes without the img_id split, op 228 weighs
//   the failed adopted records at BOTH dims by natural
//   bytes without the owner split, op 325 weighs the
//   unfailed background records at BOTH dims that ALSO
//   carry a nonzero img_id by natural bytes, op 312 counts
//   the failed background records at BOTH dims, op 253
//   counts every record at BOTH dims, and op 329 weighs
//   the unfailed owned records at BOTH dims with an img_id
//   by decoded bytes, but no aggregate weighs the FAILED
//   background records at BOTH dims that ALSO carry a
//   nonzero img_id by natural bytes - the natural-bytes
//   twin of `failed_background_id_both_image_count`
//   op 330 (batch 208) on the charge, exactly as
//   `failed_background_both_natural_image_bytes`
//   op 313 (batch 191) twins
//   `failed_background_both_image_count` op 312
//   (batch 190) on the charge, continuing the failed
//   background img_id+both family on the both gate (count
//   op 330 / natural op 331 / decoded follows; the failed
//   mirror of the unfailed background family 324/325/326,
//   and the failed-gate twin of op 325). A host auditing
//   failed background resources could not weigh how many
//   natural bytes such records stand at without per-record
//   op-112/113/114/115/116/117/118 scans. This sum resolves
//   op 331 + (failed owned img_id+both-gated natural scan)
//   == op 228 on EVERY stamp (pinned 0+0==0 fresh, 0+0==0
//   at the owned adopted stamp, 0+100==100 at the owned
//   failed stamp, 0+100==100 with the background record
//   failed at img_id 0 - the img_id gate drops it here
//   while op 313 still weighs it at 36, 0+100==100 with
//   the background record adopted at img_id 77 - the
//   failed gate drops it here while op 325 weighs it
//   at 36, 0+100==100 with the background record adopted
//   at img_id 0, 36+100==136 with the background record
//   failed at img_id 77, 0+100==100 with the background
//   record failed at img_id 0 again, 72+64==136 in chrome
//   with the background record failed at img_id 5 beside
//   the failed owned record, and 0+64==64 in chrome with
//   the background record adopted at img_id 5). Op 331
//   also sits inside op 313 (every weighed record is a
//   failed background both-gated record): pinned 36<=36
//   at the background-failed-img77 stamp, 0<=36 at the
//   img_id-0 stamp, 72<=72 in chrome at the bg-failed
//   stamp. Pure, keyed by nothing.
//
// WHAT
//   The figure rides the batch-16 numeric document-state
//   multiplex as one new op (no new export, no widening of any
//   pinned op, no signature change), keyed by nothing
//   (arg1/arg2/arg_bytes unused - the op-92/op-190 precedent):
//       numeric op 331 -> the FAILED background img_id+both-gated
//                         NATURAL BYTES of the document `doc_id`
//                         names (nat_w*nat_h*4 over records with
//                         failed != 0 AND dom_dense == NONE_U32
//                         AND img_id != 0 AND nat_w/nat_h AND
//                         dec_w/dec_h all nonzero - the
//                         natural-bytes twin of
//                         `failed_background_id_both_image_count`
//                         op 330 (batch 208) on the charge,
//                         exactly as
//                         `failed_background_both_natural_
//                         image_bytes` op 313 (batch 191) twins
//                         `failed_background_both_image_count`
//                         op 312 (batch 190) on the charge;
//                         this sum twins
//                         `failed_id_nat_dec_natural_image_
//                         bytes` op 228 (batch 107) on the
//                         owner gate and
//                         `unfailed_background_id_both_
//                         natural_image_bytes` op 325
//                         (batch 203) on the failed gate;
//                         this sum partitions op 228 with
//                         the failed owned img_id+both-gated
//                         natural scan)
//   Numeric op 331 is the next free slot after numeric op 330
//   (failed background img_id+both-gated count, batch 208);
//   numeric ops 0-330 keep their exact semantics.
//   Loads disjoint fixtures side by side (page: <style> bg +
//   two <img> - three records, the last ownerless; chrome:
//   <style> bg + one <img> - two records, the last ownerless),
//   then requires, from EITHER selection, on every stamp:
//   op 306/op 313 read as the background both-gated
//   parents, op 228 read as the partition parent, per-record
//   op 112 pinning the img_id word on the background record,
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
//   both-gated trio, op 312/314 failed background both-gated
//   count/decoded twins, op 315/316/317 failed owned both-gated
//   trio, op 330 failed background img_id+both-gated count,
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

# --- defines ---
old_def = ("// Batch-208 failed background img_id+both-gated count.\n"
           "#define DOC_IMAGE_FAILED_BG_ID_BOTH_COUNT 330u")
assert s.count(old_def) == 1
s = s.replace(old_def,
    "// Batch-208 failed background img_id+both-gated count (op 330, charge twin).\n"
    "#define DOC_IMAGE_FAILED_BG_ID_BOTH_COUNT 330u\n"
    "// Batch-107 failed img_id+both-dims natural bytes (op 228, partition parent).\n"
    "#define DOC_IMAGE_FAILED_ID_BOTH_NAT_BYTES 228u\n"
    "// Batch-209 failed background img_id+both-gated natural bytes.\n"
    "#define DOC_IMAGE_FAILED_BG_ID_BOTH_NAT_BYTES 331u")

H330 = "DOC_IMAGE_FAILED_BG_ID_BOTH_COUNT"
H331 = "DOC_IMAGE_FAILED_BG_ID_BOTH_NAT_BYTES"
# headline uses -> 331 (keep define lines intact: uses have ", DOC_")
s = s.replace(f"{H330}, DOC_PAGE", f"{H331}, DOC_PAGE")
s = s.replace(f"{H330}, DOC_CHROME", f"{H331}, DOC_CHROME")
s = s.replace(f"{H330}, DOC_UNKNOWN", f"{H331}, DOC_UNKNOWN")
assert f"{H330} 330u" in s and f"{H331} 331u" in s
# local var names in sec8
s = s.replace("page_fbg_id_both", "page_fbg_id_both_nat")
s = s.replace("chrome_fbg_id_both", "chrome_fbg_id_both_nat")

# --- scans: rewrite both helpers wholesale (failed bg / failed owned,
# natural charge) ---
start = s.index("// Failed background img_id+both-gated count by per-record")
end = s.index("int main(int argc, char **argv) {")
new_scans = """// Failed background img_id+both-gated natural bytes by
// per-record scan - cross-check of op 331. (partition twin
// vs op 228: op 331 + failed_owned_id_both_nat_scan == op 228).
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
                     hokka_doc_state_op(DOC_IMAGE_NAT_H, doc_id, (uint32_t)i, 0, 0) * 4ULL;
        }
    }
    return sum;
}

// Failed owned img_id+both-gated natural bytes by per-record
// scan - partition twin vs op 228 (op 331 + this scan == op 228).
static uint64_t failed_owned_id_both_nat_scan(uint32_t doc_id) {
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
                     hokka_doc_state_op(DOC_IMAGE_NAT_H, doc_id, (uint32_t)i, 0, 0) * 4ULL;
        }
    }
    return sum;
}

"""
s = s[:start] + new_scans + s[end:]

# --- scan names in body: count_scan -> nat_scan ---
s = s.replace("failed_bg_id_both_count_scan", "failed_bg_id_both_nat_scan")
s = s.replace("failed_owned_id_both_count_scan", "failed_owned_id_both_nat_scan")

# --- partition parent lines: op227 count -> op228 nat ---
# The partition equality lines read H331 + owned_scan == FAILED_ID_BOTH_COUNT;
# retarget the parent define on those lines only. All such lines contain
# failed_owned_id_both_nat_scan before the parent, or the parent follows the
# scan in the next operand. Global replace of the partition parent define
# would hit companion pins of op227 (keep those). Instead replace the exact
# two-line pattern.
s = s.replace("failed_owned_id_both_nat_scan(DOC_PAGE) ==\n                  hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0)",
              "failed_owned_id_both_nat_scan(DOC_PAGE) ==\n                  hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0)")
s = s.replace("failed_owned_id_both_nat_scan(DOC_CHROME) ==\n                  hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_CHROME, 0, 0, 0)",
              "failed_owned_id_both_nat_scan(DOC_CHROME) ==\n                  hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0)")

out = ROOT / "judges/multidoc/fbgbothidnb_route_doc_test.c"
out.write_text(s)
print("wrote", out, len(s))
print("HEAD331 uses:", s.count(f"{H331}, DOC_"), " scans:", s.count("failed_bg_id_both_nat_scan("), s.count("failed_owned_id_both_nat_scan("), " part228:", s.count("DOC_IMAGE_FAILED_ID_BOTH_NAT_BYTES, DOC_"))
