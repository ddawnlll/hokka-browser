#!/usr/bin/env python3
"""Generate batch213 RED judge from batch212 judge by charge transpose.
Base: fownbothidnb (failed owned img_id+both natural bytes, op334).
Target: fownbothidb (failed owned img_id+both decoded bytes, op335).
Transpose: natural->decoded bytes (dec_w*dec_h*4), partition parent
op228->op229 (twin scan becomes bg decoded == op332), inside parent
op316->op317. Figures: pred335 = 84 page at owned-failed stamps, 244 at
second-failed-owned, 84 at img_id-0 re-stamp, 48 chrome, else 0;
pred335+op332==op229; pred335<=op317 (derive-batch213.py from
probe-batch211 per-record words, 70 rows 0 MISMATCH)."""
import pathlib

ROOT = pathlib.Path.cwd()
s = (ROOT / "judges/multidoc/fownbothidnb_route_doc_test.c").read_text()

s = s.replace("fownbothidnb_route_doc_test.c", "fownbothidb_route_doc_test.c")
s = s.replace("fownbothidnb", "fownbothidb")
for a, b in [("page-own334", "page-own335"), ("chrome-own334", "chrome-own335"),
             ("cbg334.png", "cbg335.png"), ("bg334.png", "bg335.png"),
             ("page334.png", "page335.png"), ("page2-334.png", "page2-335.png"),
             ("chrome334.png", "chrome335.png")]:
    assert a in s, a
    s = s.replace(a, b)

hdr_end = s.index("#include <stdint.h>")
header = """// ============================================================================
// fownbothidb_route_doc_test.c - the per-document FAILED
//            owned image IMG_ID+BOTH-GATED DECODED
//            BYTES resolves in the named document (batch 213)
// ============================================================================
//
// WHY
//   Op 334 (batch 212) weighs the failed owned records at
//   BOTH dims that ALSO carry a nonzero img_id by natural
//   bytes, op 317 (batch 195) weighs the failed owned
//   records at BOTH dims by decoded bytes without the
//   img_id split, op 229 weighs the failed adopted records
//   at BOTH dims by decoded bytes without the owner split,
//   op 332 (batch 210) weighs the failed background records
//   at BOTH dims with an img_id by decoded bytes, op 329
//   (batch 207) weighs the unfailed owned records at BOTH
//   dims with an img_id by decoded bytes, op 315 counts the
//   failed owned records at BOTH dims, op 253 counts every
//   record at BOTH dims, but no aggregate weighs the FAILED
//   owned records at BOTH dims that ALSO carry a nonzero
//   img_id by decoded bytes - the decoded-bytes twin of
//   `failed_owned_id_both_natural_image_bytes` op 334
//   (batch 212) on the charge, exactly as
//   `failed_background_id_both_decoded_image_bytes`
//   op 332 (batch 210) twins
//   `failed_background_id_both_natural_image_bytes`
//   op 331 (batch 209) on the charge, completing the failed
//   owned img_id+both family on the both gate (count op 333 /
//   natural op 334 / decoded op 335; the failed mirror of
//   the unfailed owned family 327/328/329, and the
//   failed-gate twin of op 329). A host auditing failed
//   owned resources could not weigh how many decoded bytes
//   such records stand at without per-record
//   op-112/113/114/115/116/117/118 scans. This sum resolves
//   op 335 + (failed background img_id+both-gated decoded
//   scan == op 332) == op 229 on EVERY stamp (pinned 0+0==0
//   fresh, 0+0==0 at the owned adopted stamp, 84+0==84 at
//   the owned failed stamp, 84+0==84 with the background
//   record failed at img_id 0 - the owner gate drops it
//   here while op 332 holds at 0 and op 314 weighs it at
//   24, 84+0==84 with the background record adopted at
//   img_id 77 - the owner gate holds it out here while
//   op 326 weighs it at 24, 84+0==84 with the background
//   record adopted at img_id 0, 84+24==108 with the
//   background record failed at img_id 77, 84+0==84 with
//   the background record failed at img_id 0 again,
//   48+8==56 in chrome with the background record failed
//   at img_id 5 beside the failed owned record, and
//   48+0==48 in chrome with the background record adopted
//   at img_id 5). Op 335 also
//   sits inside op 317 (every weighed record is a failed
//   owned both-gated record): pinned 84<=84 at the
//   owned-failed stamp, 244<=244 at the
//   second-failed-owned stamp, 84<=244 at the owned
//   img_id-0 stamp, 0<=0 at the owned zero-dims stamps,
//   48<=48 in chrome at the owned-failed stamp. Pure,
//   keyed by nothing.
//
// WHAT
//   The figure rides the batch-16 numeric document-state
//   multiplex as one new op (no new export, no widening of any
//   pinned op, no signature change), keyed by nothing
//   (arg1/arg2/arg_bytes unused - the op-92/op-190 precedent):
//       numeric op 335 -> the FAILED owned img_id+both-gated
//                         DECODED BYTES of the document `doc_id`
//                         names (dec_w*dec_h*4 over records with
//                         failed != 0 AND dom_dense != NONE_U32
//                         AND img_id != 0 AND nat_w/nat_h AND
//                         dec_w/dec_h all nonzero - the
//                         decoded-bytes twin of
//                         `failed_owned_id_both_natural_image_
//                         bytes` op 334 (batch 212) on the charge,
//                         exactly as
//                         `failed_background_id_both_decoded_
//                         image_bytes` op 332 (batch 210) twins
//                         `failed_background_id_both_natural_
//                         image_bytes` op 331 (batch 209) on the
//                         charge; this sum twins
//                         `failed_id_nat_dec_decoded_image_
//                         bytes` op 229 (batch 107) on the
//                         owner gate and
//                         `unfailed_owned_id_both_decoded_
//                         image_bytes` op 329 (batch 207) on
//                         the failed gate; this sum twins
//                         op 332 on the owner gate and
//                         partitions op 229 with the failed
//                         background img_id+both-gated
//                         decoded scan)
//   Numeric op 335 is the next free slot after numeric op 334
//   (failed owned img_id+both-gated natural bytes, batch 212);
//   numeric ops 0-334 keep their exact semantics.
//   Loads disjoint fixtures side by side (page: <style> bg +
//   two <img> - three records, the last ownerless; chrome:
//   <style> bg + one <img> - two records, the last ownerless),
//   then requires, from EITHER selection, on every stamp:
//   op 306/op 317 read as the owned both-gated
//   parents, op 229 read as the partition parent, per-record
//   op 112 pinning the img_id word on the owned record,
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

# --- defines: relabel 229 as partition parent + add 335 ---
old = ("// Batch-212 failed owned img_id+both-gated natural bytes.\n"
       "#define DOC_IMAGE_FAILED_OWNED_ID_BOTH_NAT_BYTES 334u")
assert s.count(old) == 1
s = s.replace(old,
    "// Batch-212 failed owned img_id+both-gated natural bytes (op 334, charge twin).\n"
    "#define DOC_IMAGE_FAILED_OWNED_ID_BOTH_NAT_BYTES 334u\n"
    "// Batch-213 failed owned img_id+both-gated decoded bytes.\n"
    "#define DOC_IMAGE_FAILED_OWNED_ID_BOTH_DEC_BYTES 335u")

H = "DOC_IMAGE_FAILED_OWNED_ID_BOTH_NAT_BYTES"
HD = "DOC_IMAGE_FAILED_OWNED_ID_BOTH_DEC_BYTES"
# headline uses -> 335 (keep define lines: uses have ", DOC_")
s = s.replace(f"{H}, DOC_PAGE", f"{HD}, DOC_PAGE")
s = s.replace(f"{H}, DOC_CHROME", f"{HD}, DOC_CHROME")
s = s.replace(f"{H}, DOC_UNKNOWN", f"{HD}, DOC_UNKNOWN")
assert f"{H} 334u" in s and f"{HD} 335u" in s
# inside-parent RHS: op316 nat -> op317 dec
s = s.replace(f"{HD}, DOC_PAGE, 0, 0, 0) <=\n                  hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0)",
              f"{HD}, DOC_PAGE, 0, 0, 0) <=\n                  hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0)")
s = s.replace(f"{HD}, DOC_CHROME, 0, 0, 0) <=\n                  hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0)",
              f"{HD}, DOC_CHROME, 0, 0, 0) <=\n                  hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0)")
# local var names in sec8
s = s.replace("page_fown_id_both_nat", "page_fown_id_both_dec")
s = s.replace("chrome_fown_id_both_nat", "chrome_fown_id_both_dec")

# --- scans: rewrite both helpers (decoded charge) ---
start = s.index("// Failed owned img_id+both-gated natural bytes by")
end = s.index("int main(int argc, char **argv) {")
new_scans = """// Failed owned img_id+both-gated decoded bytes by
// per-record scan - cross-check of op 335. (partition twin
// vs op 229: op 335 + failed_bg_id_both_dec_scan == op 229).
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

// Failed background img_id+both-gated decoded bytes by
// per-record scan - partition twin vs op 229
// (op 335 + this scan == op 229).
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

"""
s = s[:start] + new_scans + s[end:]

# scan names in body
s = s.replace("failed_bg_id_both_nat_scan", "failed_bg_id_both_dec_scan")
s = s.replace("failed_owned_id_both_nat_scan", "failed_owned_id_both_dec_scan")

# partition parent: op228 nat -> op229 dec (headline uses only; the
# define/uses in companion pins keep NAT via the _NAT_BYTES names:
# DOC_IMAGE_FAILED_ID_BOTH_NAT_BYTES contains the partition substring
# only as DOC_IMAGE_FAILED_ID_BOTH_NAT_BYTES, DOC_ -- replace that.)
s = s.replace("DOC_IMAGE_FAILED_ID_BOTH_NAT_BYTES, DOC_PAGE", "DOC_IMAGE_FAILED_ID_BOTH_DEC_BYTES, DOC_PAGE")
s = s.replace("DOC_IMAGE_FAILED_ID_BOTH_NAT_BYTES, DOC_CHROME", "DOC_IMAGE_FAILED_ID_BOTH_DEC_BYTES, DOC_CHROME")

# --- figures: headline pins bytes->84/48/244 (probe-verified) ---
np_ = s.count("DOC_IMAGE_FAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&")
s = s.replace("DOC_IMAGE_FAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&",
              "DOC_IMAGE_FAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84 &&")
print("page ==100 pins -> 84:", np_)
nc = s.count("DOC_IMAGE_FAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 64 &&")
s = s.replace("DOC_IMAGE_FAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 64 &&",
              "DOC_IMAGE_FAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48 &&")
print("chrome ==64 pins -> 48:", nc)
assert s.count("DOC_IMAGE_FAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&") == 1
s = s.replace("DOC_IMAGE_FAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&",
              "DOC_IMAGE_FAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 244 &&")
assert s.count("check(page_fown_id_both_dec == 100 && chrome_fown_id_both_dec == 64 &&") == 1
s = s.replace("check(page_fown_id_both_dec == 100 && chrome_fown_id_both_dec == 64 &&",
              "check(page_fown_id_both_dec == 84 && chrome_fown_id_both_dec == 48 &&")
print("residual page ==100 (any context):", s.count("DOC_IMAGE_FAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 100"))
print("residual chrome ==64 (any context):", s.count("DOC_IMAGE_FAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 64"))
print("residual page ==900:", s.count("DOC_IMAGE_FAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 900"))

out = ROOT / "judges/multidoc/fownbothidb_route_doc_test.c"
out.write_text(s)
print("wrote (stage1)", out, len(s))
print("HEAD335 uses:", s.count(f"{HD}, DOC_"), "ownscan:", s.count("failed_owned_id_both_dec_scan("), "bgscan:", s.count("failed_bg_id_both_dec_scan("), "part229:", s.count("DOC_IMAGE_FAILED_ID_BOTH_DEC_BYTES, DOC_"))
