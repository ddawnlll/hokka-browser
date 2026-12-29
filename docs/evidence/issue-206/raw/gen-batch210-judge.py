#!/usr/bin/env python3
"""Generate batch210 RED judge from batch209 judge by charge transpose.
Base: fbgbothidnb (failed bg img_id+both natural bytes, op331).
Target: fbgbothidb (failed bg img_id+both decoded bytes, op332).
Transpose: natural->decoded bytes (nat_w*nat_h*4 -> dec_w*dec_h*4),
partition op228->op229, inside-parent op313->op314; headline 331->332.
Figures per probe-batch210.log (0 MISMATCH): pred=24 page at bg-failed
img77, 8 chrome at bg-failed img5, else 0; pred+fown-dec-scan==op229;
pred<=op314."""
import pathlib
ROOT = pathlib.Path.cwd()
s = (ROOT / "judges/multidoc/fbgbothidnb_route_doc_test.c").read_text()

s = s.replace("fbgbothidnb_route_doc_test.c", "fbgbothidb_route_doc_test.c")
s = s.replace("fbgbothidnb", "fbgbothidb")
for a, b in [("page-bg331", "page-bg332"), ("chrome-bg331", "chrome-bg332"),
             ("cbg331.png", "cbg332.png"), ("bg331.png", "bg332.png"),
             ("page331.png", "page332.png"), ("page2-331.png", "page2-332.png"),
             ("chrome331.png", "chrome332.png"), ("probe-batch209.c", "probe-batch210.c")]:
    assert a in s, a
    s = s.replace(a, b)

hdr_end = s.index("#include <stdint.h>")
header = """// ============================================================================
// fbgbothidb_route_doc_test.c - the per-document FAILED
//            background image IMG_ID+BOTH-GATED DECODED
//            BYTES resolves in the named document (batch 210)
// ============================================================================
//
// WHY
//   Op 330 (batch 208) counts the failed background records
//   at BOTH dims that ALSO carry a nonzero img_id, op 331
//   weighs the failed background records at BOTH dims that
//   ALSO carry a nonzero img_id by natural bytes, op 314
//   weighs the failed background records at BOTH dims by
//   decoded bytes without the img_id split, op 229 weighs
//   the failed adopted records at BOTH dims by decoded
//   bytes without the owner split, op 326 weighs the
//   unfailed background records at BOTH dims that ALSO
//   carry a nonzero img_id by decoded bytes, op 312 counts
//   the failed background records at BOTH dims, op 253
//   counts every record at BOTH dims, and op 329 weighs
//   the unfailed owned records at BOTH dims with an img_id
//   by decoded bytes, but no aggregate weighs the FAILED
//   background records at BOTH dims that ALSO carry a
//   nonzero img_id by decoded bytes - the decoded-bytes
//   twin of `failed_background_id_both_image_count`
//   op 330 (batch 208) on the charge and of
//   `failed_background_id_both_natural_image_bytes`
//   op 331 (batch 209) on the charge, exactly as
//   `failed_background_both_decoded_image_bytes`
//   op 314 (batch 192) twins
//   `failed_background_both_image_count` op 312
//   (batch 190) on the charge, completing the failed
//   background img_id+both family on the both gate (count
//   op 330 / natural op 331 / decoded op 332; the failed
//   mirror of the unfailed background family 324/325/326,
//   and the failed-gate twin of op 326). A host auditing
//   failed background resources could not weigh how many
//   decoded bytes such records stand at without per-record
//   op-112/113/114/115/116/117/118 scans. This sum resolves
//   op 332 + (failed owned img_id+both-gated decoded scan)
//   == op 229 on EVERY stamp (pinned 0+0==0 fresh, 0+0==0
//   at the owned adopted stamp, 0+84==84 at the owned
//   failed stamp, 0+84==84 with the background record
//   failed at img_id 0 - the img_id gate drops it here
//   while op 314 still weighs it at 24, 0+84==84 with
//   the background record adopted at img_id 77 - the
//   failed gate drops it here while op 326 weighs it
//   at 24, 0+84==84 with the background record adopted
//   at img_id 0, 24+84==108 with the background record
//   failed at img_id 77, 0+84==84 with the background
//   record failed at img_id 0 again, 8+48==56 in chrome
//   with the background record failed at img_id 5 beside
//   the failed owned record, and 0+48==48 in chrome with
//   the background record adopted at img_id 5). Op 332
//   also sits inside op 314 (every weighed record is a
//   failed background both-gated record): pinned 24<=24
//   at the background-failed-img77 stamp, 0<=24 at the
//   img_id-0 stamp, 8<=8 in chrome at the bg-failed
//   stamp. Pure, keyed by nothing.
//
// WHAT
//   The figure rides the batch-16 numeric document-state
//   multiplex as one new op (no new export, no widening of any
//   pinned op, no signature change), keyed by nothing
//   (arg1/arg2/arg_bytes unused - the op-92/op-190 precedent):
//       numeric op 332 -> the FAILED background img_id+both-gated
//                         DECODED BYTES of the document `doc_id`
//                         names (dec_w*dec_h*4 over records with
//                         failed != 0 AND dom_dense == NONE_U32
//                         AND img_id != 0 AND nat_w/nat_h AND
//                         dec_w/dec_h all nonzero - the
//                         decoded-bytes twin of
//                         `failed_background_id_both_image_count`
//                         op 330 (batch 208) on the charge and
//                         of `failed_background_id_both_
//                         natural_image_bytes` op 331
//                         (batch 209) on the charge, exactly as
//                         `failed_background_both_decoded_
//                         image_bytes` op 314 (batch 192) twins
//                         `failed_background_both_image_count`
//                         op 312 (batch 190) on the charge;
//                         this sum twins
//                         `failed_id_nat_dec_decoded_image_
//                         bytes` op 229 (batch 107) on the
//                         owner gate and
//                         `unfailed_background_id_both_
//                         decoded_image_bytes` op 326
//                         (batch 204) on the failed gate;
//                         this sum partitions op 229 with
//                         the failed owned img_id+both-gated
//                         decoded scan)
//   Numeric op 332 is the next free slot after numeric op 331
//   (failed background img_id+both-gated natural bytes,
//   batch 209); numeric ops 0-331 keep their exact semantics.
//   Loads disjoint fixtures side by side (page: <style> bg +
//   two <img> - three records, the last ownerless; chrome:
//   <style> bg + one <img> - two records, the last ownerless),
//   then requires, from EITHER selection, on every stamp:
//   op 306/op 314 read as the background both-gated
//   parents, op 229 read as the partition parent, per-record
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
//   both-gated trio, op 312/313 failed background both-gated
//   count/natural twins, op 315/316/317 failed owned both-gated
//   trio, op 330 failed background img_id+both-gated count,
//   op 331 failed background img_id+both-gated natural bytes,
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
old_def = ("// Batch-208 failed background img_id+both-gated count (op 330, charge twin).\n"
           "#define DOC_IMAGE_FAILED_BG_ID_BOTH_COUNT 330u\n"
           "// Batch-107 failed img_id+both-dims natural bytes (op 228, partition parent).\n"
           "#define DOC_IMAGE_FAILED_ID_BOTH_NAT_BYTES 228u\n"
           "// Batch-209 failed background img_id+both-gated natural bytes.\n"
           "#define DOC_IMAGE_FAILED_BG_ID_BOTH_NAT_BYTES 331u")
assert s.count(old_def) == 1
s = s.replace(old_def,
    "// Batch-208 failed background img_id+both-gated count (op 330, charge twin).\n"
    "#define DOC_IMAGE_FAILED_BG_ID_BOTH_COUNT 330u\n"
    "// Batch-107 failed img_id+both-dims natural bytes (op 228, charge twin).\n"
    "#define DOC_IMAGE_FAILED_ID_BOTH_NAT_BYTES 228u\n"
    "// Batch-209 failed background img_id+both-gated natural bytes (op 331, charge twin).\n"
    "#define DOC_IMAGE_FAILED_BG_ID_BOTH_NAT_BYTES 331u\n"
    "// Batch-210 failed background img_id+both-gated decoded bytes.\n"
    "#define DOC_IMAGE_FAILED_BG_ID_BOTH_DEC_BYTES 332u")

H331 = "DOC_IMAGE_FAILED_BG_ID_BOTH_NAT_BYTES"
H332 = "DOC_IMAGE_FAILED_BG_ID_BOTH_DEC_BYTES"
# headline uses -> 332 (keep define lines intact: uses have ", DOC_")
s = s.replace(f"{H331}, DOC_PAGE", f"{H332}, DOC_PAGE")
s = s.replace(f"{H331}, DOC_CHROME", f"{H332}, DOC_CHROME")
s = s.replace(f"{H331}, DOC_UNKNOWN", f"{H332}, DOC_UNKNOWN")
assert f"{H331} 331u" in s and f"{H332} 332u" in s
# local var names in sec8
s = s.replace("page_fbg_id_both_nat", "page_fbg_id_both_dec")
s = s.replace("chrome_fbg_id_both_nat", "chrome_fbg_id_both_dec")

# --- scans: rewrite both helpers wholesale (failed bg / failed owned,
# decoded charge) ---
start = s.index("// Failed background img_id+both-gated natural bytes by")
end = s.index("int main(int argc, char **argv) {")
new_scans = """// Failed background img_id+both-gated decoded bytes by
// per-record scan - cross-check of op 332. (partition twin
// vs op 229: op 332 + failed_owned_id_both_dec_scan == op 229).
static uint64_t failed_bg_id_both_dec_scan(uint32_t doc_id) {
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
            sum += hokka_doc_state_op(DOC_IMAGE_DEC_W, doc_id, (uint32_t)i, 0, 0) *
                     hokka_doc_state_op(DOC_IMAGE_DEC_H, doc_id, (uint32_t)i, 0, 0) * 4ULL;
        }
    }
    return sum;
}

// Failed owned img_id+both-gated decoded bytes by per-record
// scan - partition twin vs op 229 (op 332 + this scan == op 229).
static uint64_t failed_owned_id_both_dec_scan(uint32_t doc_id) {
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
                     hokka_doc_state_op(DOC_IMAGE_DEC_H, doc_id, (uint32_t)i, 0, 0) * 4ULL;
        }
    }
    return sum;
}

"""
s = s[:start] + new_scans + s[end:]

# --- scan names in body: nat_scan -> dec_scan ---
s = s.replace("failed_bg_id_both_nat_scan", "failed_bg_id_both_dec_scan")
s = s.replace("failed_owned_id_both_nat_scan", "failed_owned_id_both_dec_scan")

# --- partition parent lines: op228 nat -> op229 dec ---
s = s.replace("failed_owned_id_both_dec_scan(DOC_PAGE) ==\n                  hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0)",
              "failed_owned_id_both_dec_scan(DOC_PAGE) ==\n                  hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0)")
s = s.replace("failed_owned_id_both_dec_scan(DOC_CHROME) ==\n                  hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0)",
              "failed_owned_id_both_dec_scan(DOC_CHROME) ==\n                  hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0)")

def rep(old, new, cnt=1):
    global s
    assert s.count(old) == cnt, (old[:90], s.count(old))
    s = s.replace(old, new)

# --- inside-parent lines: op313 nat -> op314 dec ---
# NOTE: the global H331->H332 headline replace already rewrote the LHS of
# these <= lines; the RHS stays FAILED_BG_BOTH_NAT_BYTES (313). Only the
# RHS changes here. (batch209 source: RHS is ..._BOTH_NAT_BYTES, chrome
# check line 656 also has a tautological self-<= in the source judge.)
rep("hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) <=\n                  hokka_doc_state_op(DOC_IMAGE_FAILED_BG_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) &&",
    "hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) <=\n                  hokka_doc_state_op(DOC_IMAGE_FAILED_BG_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) &&")
rep("hokka_doc_state_op(DOC_IMAGE_FAILED_BG_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) <=\n                  hokka_doc_state_op(DOC_IMAGE_FAILED_BG_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) &&",
    "hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) <=\n                  hokka_doc_state_op(DOC_IMAGE_FAILED_BG_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) &&")
# (pattern above uses DEC on RHS; if chrome source is tautological NAT<=NAT
# the first replace turns LHS to DEC leaving RHS NAT -- handled by rep 2.)

# --- figures: headline nonzero stamps 36->24 (page), 72->8 (chrome) ---
rep("check(hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&",
    "check(hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 24 &&")
rep("check(hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 72 &&",
    "check(hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 8 &&")

# --- companion op331 pins at the two nonzero stamps ---
rep("hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&",
    "hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&\n              hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&")
rep("hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&",
    "hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&\n              hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 72 &&", cnt=2)

out = ROOT / "judges/multidoc/fbgbothidb_route_doc_test.c"
out.write_text(s)
print("wrote", out, len(s))
print("HEAD332 uses:", s.count(f"{H332}, DOC_"), " scans:", s.count("failed_bg_id_both_dec_scan("), s.count("failed_owned_id_both_dec_scan("), " part229:", s.count("DOC_IMAGE_FAILED_ID_BOTH_DEC_BYTES, DOC_"))
