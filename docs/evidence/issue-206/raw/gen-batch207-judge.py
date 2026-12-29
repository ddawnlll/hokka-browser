#!/usr/bin/env python3
"""Generate batch207 RED judge from batch204 judge by owner-gate transpose.
Base: ubgidbothdb (bg img_id+both decoded bytes, op326).
Target: uownidbothdb (owned img_id+both decoded bytes, op329).
Transpose: owner gate mirrored (dom_dense==NONE -> !=NONE) in headline,
scans, and inside-parent (op323 -> op320); fixtures 326->329.
Figures per probe-batch207.log (0 MISMATCH): partition pred+bg-scan==op276;
pred <= op320. Owned record weighs 160 (=5*8*4); bg record weighs 24."""
import pathlib
ROOT = pathlib.Path.cwd()
s = (ROOT / "judges/multidoc/ubgidbothdb_route_doc_test.c").read_text()

s = s.replace("ubgidbothdb_route_doc_test.c", "uownidbothdb_route_doc_test.c")
s = s.replace("ubgidbothdb", "uownidbothdb")
for a, b in [("page-bg326", "page-bg329"), ("chrome-bg326", "chrome-bg329"),
             ("cbg326.png", "cbg329.png"), ("bg326.png", "bg329.png"),
             ("page326.png", "page329.png"), ("page2-326.png", "page2-329.png"),
             ("chrome326.png", "chrome329.png"), ("probe-batch204.c", "probe-batch207.c")]:
    assert a in s, a
    s = s.replace(a, b)

hdr_end = s.index("#include <stdint.h>")
header = """// ============================================================================
// uownidbothdb_route_doc_test.c - the per-document UNFAILED
//            owned image IMG_ID+BOTH-GATED DECODED BYTES
//            resolves in the named document (batch 207)
// ============================================================================
//
// WHY
//   Op 328 (batch 206) weighs the unfailed owned records at
//   BOTH dims that ALSO carry a nonzero img_id by natural
//   bytes, op 320 weighs the unfailed owned records at BOTH
//   dims by decoded bytes without the img_id split, op 276
//   weighs the unfailed adopted records at BOTH dims by
//   decoded bytes without the owner split, op 326 weighs the
//   unfailed background records at BOTH dims that ALSO carry
//   a nonzero img_id by decoded bytes, op 255 weighs every
//   record at BOTH dims by decoded bytes, and op 253 counts
//   every record at BOTH dims, but no aggregate weighs the
//   UNFAILED owned records at BOTH dims that ALSO carry a
//   nonzero img_id by decoded bytes - the decoded-bytes twin
//   of `unfailed_owned_id_both_natural_image_bytes`
//   op 328 on the charge, exactly as
//   `unfailed_background_id_both_decoded_image_bytes`
//   op 326 (batch 204) twins
//   `unfailed_background_id_both_natural_image_bytes`
//   op 325 (batch 203) on the charge and this sum twins
//   op 328 on the charge, completing the unfailed owned
//   img_id+both family on the both gate (count op 327 /
//   natural op 328 / decoded op 329, the owned mirror of the
//   unfailed background family 324/325/326). A host auditing
//   live owned resources could not weigh how many decoded
//   bytes such records stand at without per-record
//   op-112/113/114/115/116/117/118 scans. This sum resolves
//   op 329 + (unfailed background img_id+both-gated decoded
//   scan == op 326) == op 276 on EVERY stamp (pinned 0+0==0
//   fresh, 160+0==160 at the owned stamps, 160+24==184 with
//   the background record adopted at img_id 77, 160+0==160
//   with the background record adopted at img_id 0 - the
//   img_id gate drops the background record from op 326
//   while op 323 still weighs it at 24 and op 329 holds at
//   160 - 0+8==8 in chrome with the background record adopted
//   at img_id 5 and no owned record at both dims). Op 329
//   also sits inside op 320 (every weighed record is an
//   unfailed owned both-gated record): pinned 160<=160 at the
//   owned stamps, 0<=0 in chrome. Pure, keyed by nothing.
//
// WHAT
//   The figure rides the batch-16 numeric document-state
//   multiplex as one new op (no new export, no widening of any
//   pinned op, no signature change), keyed by nothing
//   (arg1/arg2/arg_bytes unused - the op-92/op-190 precedent):
//       numeric op 329 -> the UNFAILED owned img_id+both-gated
//                         DECODED BYTES of the document `doc_id`
//                         names (dec_w*dec_h*4 over records with
//                         failed == 0 AND dom_dense != NONE_U32
//                         AND img_id != 0 AND nat_w/nat_h AND
//                         dec_w/dec_h all nonzero - the
//                         decoded-bytes twin of
//                         `unfailed_owned_id_both_natural_
//                         image_bytes`
//                         op 328 (batch 206) on the charge,
//                         exactly as
//                         `unfailed_background_id_both_decoded_
//                         image_bytes` op 326 (batch 204) twins
//                         `unfailed_background_id_both_natural_
//                         image_bytes` op 325 (batch 203) on the
//                         charge and this sum twins op 328 on
//                         the charge; this sum twins
//                         `unfailed_owned_both_decoded_image_
//                         bytes` op 320 (batch 198) on the
//                         img_id term and
//                         `unfailed_id_nat_dec_decoded_image_
//                         bytes` op 276 (batch 154) on the owner
//                         gate; this sum twins op 326 on the
//                         owner gate; this sum partitions
//                         op 276 with the unfailed background
//                         img_id+both-gated decoded scan (op 326))
//   Numeric op 329 is the next free slot after numeric op 328
//   (unfailed owned img_id+both-gated natural bytes, batch 206);
//   numeric ops 0-328 keep their exact semantics.
//   Loads disjoint fixtures side by side (page: <style> bg +
//   two <img> - three records, the last ownerless; chrome:
//   <style> bg + one <img> - two records, the last ownerless),
//   then requires, from EITHER selection, on every stamp:
//   op 309/op 315/op 320 read as the owned both-gated
//   parents, op 276 read as the partition parent, per-record
//   op 112 pinning the img_id word on the owned record,
//   per-record op 118 pinning the ownerless word on the
//   background record only, companion aggregates pinned (op 253
//   total both-gated count, op 254/op 255 total both-gated
//   charge twins, op 261 unfailed both-gated count, op 275/op 276
//   unfailed img_id+both-gated charge twins, op 263 unfailed
//   both-gated decoded bytes, op 319/320 unfailed owned
//   both-gated charge twins, op 327 unfailed owned
//   img_id+both-gated count, op 328 unfailed owned
//   img_id+both-gated natural bytes, op 321/322/323 unfailed
//   background both-gated trio, op 324/325/326 unfailed
//   background img_id+both-gated trio, op 227 failed
//   img_id+both-gated count, op 229 failed img_id+both-gated
//   decoded bytes, op 231 adopted both-gated decoded bytes,
//   op 288 ownerless count, op 289 ownerless natural bytes,
//   op 290 ownerless decoded bytes, op 291 owned count,
//   op 232/233/234 failed both-gated trio, op 211 failed
//   count), far-args identity, unknown-doc 0, reset/reload
//   lifecycle.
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
old_def = ("// Batch-200 unfailed background both-gated natural bytes (op 322, inside parent).\n"
           "#define DOC_IMAGE_UNFAILED_BG_BOTH_NAT_BYTES 322u\n"
           "// Batch-202 unfailed background img_id+both-gated count (op 324, count twin).\n"
           "#define DOC_IMAGE_UNFAILED_BG_ID_BOTH_COUNT 324u")
assert s.count(old_def) == 1
s = s.replace(old_def,
    "// Batch-198 unfailed owned both-gated decoded bytes (op 320, inside parent).\n"
    "#define DOC_IMAGE_UNFAILED_OWNED_BOTH_DEC_BYTES 320u\n"
    "// Batch-200 unfailed background both-gated natural bytes (op 322, partition twin).\n"
    "#define DOC_IMAGE_UNFAILED_BG_BOTH_NAT_BYTES 322u\n"
    "// Batch-202 unfailed background img_id+both-gated count (op 324, count twin).\n"
    "#define DOC_IMAGE_UNFAILED_BG_ID_BOTH_COUNT 324u")
old_head = ("// Batch-201 unfailed background both-gated decoded bytes (op 323, inside parent).\n"
            "#define DOC_IMAGE_UNFAILED_BG_BOTH_DEC_BYTES 323u\n"
            "// Batch-203 unfailed background img_id+both-gated natural bytes (op 325, charge twin).\n"
            "#define DOC_IMAGE_UNFAILED_BG_ID_BOTH_NAT_BYTES 325u\n\n"
            "// Batch-204 unfailed background img_id+both-gated decoded bytes.\n"
            "#define DOC_IMAGE_UNFAILED_BG_ID_BOTH_DEC_BYTES 326u")
assert s.count(old_head) == 1, s.count(old_head)
s = s.replace(old_head,
    "// Batch-201 unfailed background both-gated decoded bytes (op 323, partition twin).\n"
    "#define DOC_IMAGE_UNFAILED_BG_BOTH_DEC_BYTES 323u\n"
    "// Batch-203 unfailed background img_id+both-gated natural bytes (op 325, partition twin).\n"
    "#define DOC_IMAGE_UNFAILED_BG_ID_BOTH_NAT_BYTES 325u\n"
    "// Batch-204 unfailed background img_id+both-gated decoded bytes (op 326, partition twin).\n"
    "#define DOC_IMAGE_UNFAILED_BG_ID_BOTH_DEC_BYTES 326u\n"
    "// Batch-205 unfailed owned img_id+both-gated count (op 327, charge twin).\n"
    "#define DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_COUNT 327u\n"
    "// Batch-206 unfailed owned img_id+both-gated natural bytes (op 328, charge twin).\n"
    "#define DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_NAT_BYTES 328u\n\n"
    "// Batch-207 unfailed owned img_id+both-gated decoded bytes.\n"
    "#define DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_DEC_BYTES 329u")

H326 = "DOC_IMAGE_UNFAILED_BG_ID_BOTH_DEC_BYTES"
H329 = "DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_DEC_BYTES"
# headline uses -> 329 (keep define lines intact: uses have ", DOC_")
s = s.replace(f"{H326}, DOC_PAGE", f"{H329}, DOC_PAGE")
s = s.replace(f"{H326}, DOC_CHROME", f"{H329}, DOC_CHROME")
s = s.replace(f"{H326}, DOC_UNKNOWN", f"{H329}, DOC_UNKNOWN")
assert f"{H326} 326u" in s and f"{H329} 329u" in s
# local var names in sec8
s = s.replace("page_bg_id_both", "page_own_id_both")
s = s.replace("chrome_bg_id_both", "chrome_own_id_both")

# --- scans: rewrite both helpers wholesale (owner gates are already correct;
# roles swapped: owned scan is now the cross-check, bg scan the partition twin) ---
start = s.index("// Unfailed background img_id+both-gated decoded bytes by per-record scan")
end = s.index("int main(int argc, char **argv) {")
new_scans = """// Unfailed owned img_id+both-gated decoded bytes by per-record
// scan - cross-check of op 329. (partition twin vs op 276:
// op 329 + unfailed_bg_id_both_dec_scan == op 276).
static uint64_t unfailed_owned_id_both_dec_scan(uint32_t doc_id) {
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
                     hokka_doc_state_op(DOC_IMAGE_DEC_H, doc_id, (uint32_t)i, 0, 0) * 4ULL;
        }
    }
    return sum;
}

// Unfailed background img_id+both-gated decoded bytes by
// per-record scan - partition twin vs op 276
// (op 329 + this scan == op 276; == op 326).
static uint64_t unfailed_bg_id_both_dec_scan(uint32_t doc_id) {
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
            sum += hokka_doc_state_op(DOC_IMAGE_DEC_W, doc_id, (uint32_t)i, 0, 0) *
                     hokka_doc_state_op(DOC_IMAGE_DEC_H, doc_id, (uint32_t)i, 0, 0) * 4ULL;
        }
    }
    return sum;
}

"""
s = s[:start] + new_scans + s[end:]

# --- partition lines: HEAD + OWNED_SCAN == op276  ->  HEAD + BG_SCAN == op276.
# and cross-check: HEAD == BG_SCAN -> HEAD == OWNED_SCAN.
s = s.replace("unfailed_owned_id_both_dec_scan(DOC_PAGE) ==\n                  hokka_doc_state_op(DOC_IMAGE_UNFAILED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0)",
              "unfailed_bg_id_both_dec_scan(DOC_PAGE) ==\n                  hokka_doc_state_op(DOC_IMAGE_UNFAILED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0)")
s = s.replace("unfailed_owned_id_both_dec_scan(DOC_CHROME) ==\n                  hokka_doc_state_op(DOC_IMAGE_UNFAILED_ID_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0)",
              "unfailed_bg_id_both_dec_scan(DOC_CHROME) ==\n                  hokka_doc_state_op(DOC_IMAGE_UNFAILED_ID_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0)")
s = s.replace("==\n                  unfailed_bg_id_both_dec_scan(DOC_PAGE)",
              "==\n                  unfailed_owned_id_both_dec_scan(DOC_PAGE)")
s = s.replace("==\n                  unfailed_bg_id_both_dec_scan(DOC_CHROME)",
              "==\n                  unfailed_owned_id_both_dec_scan(DOC_CHROME)")

# --- inside-parent (sec6 bg-adopted-again): HEAD <= BG_BOTH_DEC (323) -> OWNED_BOTH_DEC (320)
s = s.replace("hokka_doc_state_op(DOC_IMAGE_UNFAILED_BG_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) &&",
              "hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) &&", 1)

out = ROOT / "judges/multidoc/uownidbothdb_route_doc_test.c"
out.write_text(s)
print("wrote", out, len(s))
print("HEAD329 uses:", s.count(f"{H329}, DOC_"), " scans:", s.count("unfailed_owned_id_both_dec_scan("), s.count("unfailed_bg_id_both_dec_scan("))
