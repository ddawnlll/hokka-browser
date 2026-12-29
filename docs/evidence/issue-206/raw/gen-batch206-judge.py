#!/usr/bin/env python3
"""Generate batch206 RED judge from batch203 judge by owner-gate transpose.
Base: ubgidbothnb (bg img_id+both natural bytes, op325).
Target: uownidbothnb (owned img_id+both natural bytes, op328).
Transpose: owner gate mirrored (dom_dense==NONE -> !=NONE) in headline,
scans, and inside-parent (op322 -> op319); fixtures 325->328.
Figures per probe-batch206.log (0 MISMATCH): partition pred+bg-scan==op275;
pred <= op319. Owned record weighs 800 (=20*10*4); bg record weighs 36."""
import pathlib
ROOT = pathlib.Path.cwd()
s = (ROOT / "judges/multidoc/ubgidbothnb_route_doc_test.c").read_text()

s = s.replace("ubgidbothnb_route_doc_test.c", "uownidbothnb_route_doc_test.c")
s = s.replace("ubgidbothnb", "uownidbothnb")
for a, b in [("page-bg325", "page-bg328"), ("chrome-bg325", "chrome-bg328"),
             ("cbg325.png", "cbg328.png"), ("bg325.png", "bg328.png"),
             ("page325.png", "page328.png"), ("page2-325.png", "page2-328.png"),
             ("chrome325.png", "chrome328.png")]:
    assert a in s, a
    s = s.replace(a, b)

hdr_end = s.index("#include <stdint.h>")
header = """// ============================================================================
// uownidbothnb_route_doc_test.c - the per-document UNFAILED
//            owned image IMG_ID+BOTH-GATED NATURAL BYTES
//            resolves in the named document (batch 206)
// ============================================================================
//
// WHY
//   Op 327 (batch 205) counts the unfailed owned records at
//   BOTH dims that ALSO carry a nonzero img_id, op 319 weighs
//   the unfailed owned records at BOTH dims by natural bytes
//   without the img_id split, op 275 weighs the unfailed
//   adopted records at BOTH dims by natural bytes without the
//   owner split, op 325 weighs the unfailed background records
//   at BOTH dims that ALSO carry a nonzero img_id by natural
//   bytes, op 254 weighs every record at BOTH dims by natural
//   bytes, and op 253 counts every record at BOTH dims, but no
//   aggregate weighs the UNFAILED owned records at BOTH dims
//   that ALSO carry a nonzero img_id by natural bytes - the
//   natural-bytes twin of `unfailed_owned_id_both_image_count`
//   op 327 on the charge, completing the unfailed owned
//   img_id+both family on the both gate (count op 327 /
//   natural op 328 / decoded op 329, the owned mirror of the
//   unfailed background family 324/325/326). A host auditing
//   live owned resources could not weigh how many natural
//   bytes such records stand at without per-record
//   op-112/113/114/115/116/117/118 scans. This sum resolves
//   op 328 + (unfailed background img_id+both-gated natural
//   scan == op 325) == op 275 on EVERY stamp (pinned 0+0==0
//   fresh, 800+0==800 at the owned stamps, 800+36==836 with
//   the background record adopted at img_id 77, 800+0==800
//   with the background record adopted at img_id 0 - the
//   img_id gate drops the background record from op 325
//   while op 322 still weighs it and op 328 holds at 800 -
//   0+72==72 in chrome with the background record adopted at
//   img_id 5 and no owned record at both dims). Op 328 also
//   sits inside op 319 (every weighed record is an unfailed
//   owned both-gated record): pinned 800<=800 at the owned
//   stamps, 0<=0 in chrome. Pure, keyed by nothing.
//
// WHAT
//   The figure rides the batch-16 numeric document-state
//   multiplex as one new op (no new export, no widening of any
//   pinned op, no signature change), keyed by nothing
//   (arg1/arg2/arg_bytes unused - the op-92/op-190 precedent):
//       numeric op 328 -> the UNFAILED owned img_id+both-gated
//                         NATURAL BYTES of the document `doc_id`
//                         names (nat_w*nat_h*4 over records with
//                         failed == 0 AND dom_dense != NONE_U32
//                         AND img_id != 0 AND nat_w/nat_h AND
//                         dec_w/dec_h all nonzero - the
//                         natural-bytes twin of
//                         `unfailed_owned_id_both_image_count`
//                         op 327 (batch 205) on the charge,
//                         exactly as
//                         `unfailed_background_id_both_natural_
//                         image_bytes` op 325 (batch 203) twins
//                         `unfailed_background_id_both_image_
//                         count` op 324 (batch 202) on the charge
//                         and this sum twins op 327 on the
//                         charge; this sum twins
//                         `unfailed_owned_both_natural_image_
//                         bytes` op 319 (batch 197) on the
//                         img_id term and
//                         `unfailed_id_nat_dec_natural_image_
//                         bytes` op 275 (batch 154) on the owner
//                         gate; this sum twins op 325 on the
//                         owner gate; this sum partitions
//                         op 275 with the unfailed background
//                         img_id+both-gated natural scan (op 325))
//   Numeric op 328 is the next free slot after numeric op 327
//   (unfailed owned img_id+both-gated count, batch 205);
//   numeric ops 0-327 keep their exact semantics.
//   Loads disjoint fixtures side by side (page: <style> bg +
//   two <img> - three records, the last ownerless; chrome:
//   <style> bg + one <img> - two records, the last ownerless),
//   then requires, from EITHER selection, on every stamp:
//   op 309/op 315/op 319 read as the owned both-gated
//   parents, op 275 read as the partition parent, per-record
//   op 112 pinning the img_id word on the owned record,
//   per-record op 118 pinning the ownerless word on the
//   background record only, companion aggregates pinned (op 253
//   total both-gated count, op 254/op 255 total both-gated
//   charge twins, op 261 unfailed both-gated count, op 275/op 276
//   unfailed img_id+both-gated charge twins, op 263 unfailed
//   both-gated decoded bytes, op 319/320 unfailed owned
//   both-gated charge twins, op 327 unfailed owned
//   img_id+both-gated count, op 321/322/323 unfailed background
//   both-gated trio, op 324/325/326 unfailed background
//   img_id+both-gated trio, op 227 failed img_id+both-gated
//   count, op 229 failed img_id+both-gated decoded bytes, op 231
//   adopted both-gated decoded bytes, op 288 ownerless count,
//   op 289 ownerless natural bytes, op 290 ownerless decoded
//   bytes, op 291 owned count, op 232/233/234 failed both-gated
//   trio, op 211 failed count), far-args identity, unknown-doc 0,
//   reset/reload lifecycle.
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
    "// Batch-197 unfailed owned both-gated natural bytes (op 319, inside parent).\n"
    "#define DOC_IMAGE_UNFAILED_OWNED_BOTH_NAT_BYTES 319u\n"
    "// Batch-200 unfailed background both-gated natural bytes (op 322, partition twin).\n"
    "#define DOC_IMAGE_UNFAILED_BG_BOTH_NAT_BYTES 322u\n"
    "// Batch-202 unfailed background img_id+both-gated count (op 324, count twin).\n"
    "#define DOC_IMAGE_UNFAILED_BG_ID_BOTH_COUNT 324u")
old_head = ("// Batch-203 unfailed background img_id+both-gated natural bytes.\n"
            "#define DOC_IMAGE_UNFAILED_BG_ID_BOTH_NAT_BYTES 325u")
assert s.count(old_head) == 1
s = s.replace(old_head,
    "// Batch-203 unfailed background img_id+both-gated natural bytes (op 325, partition twin).\n"
    "#define DOC_IMAGE_UNFAILED_BG_ID_BOTH_NAT_BYTES 325u\n"
    "// Batch-205 unfailed owned img_id+both-gated count (op 327, charge twin).\n"
    "#define DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_COUNT 327u\n\n"
    "// Batch-206 unfailed owned img_id+both-gated natural bytes.\n"
    "#define DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_NAT_BYTES 328u")

H325 = "DOC_IMAGE_UNFAILED_BG_ID_BOTH_NAT_BYTES"
H328 = "DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_NAT_BYTES"
# headline uses -> 328 (keep define lines intact: uses have ", DOC_")
s = s.replace(f"{H325}, DOC_PAGE", f"{H328}, DOC_PAGE")
s = s.replace(f"{H325}, DOC_CHROME", f"{H328}, DOC_CHROME")
s = s.replace(f"{H325}, DOC_UNKNOWN", f"{H328}, DOC_UNKNOWN")
assert f"{H325} 325u" in s and f"{H328} 328u" in s
# local var names in sec8
s = s.replace("page_bg_id_both", "page_own_id_both")
s = s.replace("chrome_bg_id_both", "chrome_own_id_both")

# --- scans: rewrite both helpers wholesale (owner gates swapped) ---
start = s.index("// Unfailed background img_id+both-gated count by per-record scan")
end = s.index("int main(int argc, char **argv) {")
new_scans = """// Unfailed owned img_id+both-gated natural bytes by per-record
// scan - cross-check of op 328. (partition twin vs op 275:
// op 328 + unfailed_bg_id_both_nat_scan == op 275).
static uint64_t unfailed_owned_id_both_nat_scan(uint32_t doc_id) {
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
                     hokka_doc_state_op(DOC_IMAGE_NAT_H, doc_id, (uint32_t)i, 0, 0) * 4ULL;
        }
    }
    return sum;
}

// Unfailed background img_id+both-gated natural bytes by
// per-record scan - partition twin vs op 275
// (op 328 + this scan == op 275; == op 325).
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
                     hokka_doc_state_op(DOC_IMAGE_NAT_H, doc_id, (uint32_t)i, 0, 0) * 4ULL;
        }
    }
    return sum;
}

"""
s = s[:start] + new_scans + s[end:]

# --- partition lines: HEAD + OWNED_SCAN == op275  ->  HEAD + BG_SCAN == op275.
# In base file partition line is: HEAD... +\n unfailed_owned_id_both_nat_scan(DOC_X) ==\n op275
# and cross-check: HEAD ==\n unfailed_bg_id_both_nat_scan(DOC_X).
# After swap they are already correct names! Check: base partition uses owned scan
# (the OTHER side). For 328, partition other side is BG scan. So swap scan names
# in partition contexts only: "+\n ..._nat_scan" -> bg; "==\n ..._nat_scan" -> owned.
s = s.replace("unfailed_owned_id_both_nat_scan(DOC_PAGE) ==\n                  hokka_doc_state_op(DOC_IMAGE_UNFAILED_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0)",
              "unfailed_bg_id_both_nat_scan(DOC_PAGE) ==\n                  hokka_doc_state_op(DOC_IMAGE_UNFAILED_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0)")
s = s.replace("unfailed_owned_id_both_nat_scan(DOC_CHROME) ==\n                  hokka_doc_state_op(DOC_IMAGE_UNFAILED_ID_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0)",
              "unfailed_bg_id_both_nat_scan(DOC_CHROME) ==\n                  hokka_doc_state_op(DOC_IMAGE_UNFAILED_ID_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0)")
s = s.replace("==\n                  unfailed_bg_id_both_nat_scan(DOC_PAGE)",
              "==\n                  unfailed_owned_id_both_nat_scan(DOC_PAGE)")
s = s.replace("==\n                  unfailed_bg_id_both_nat_scan(DOC_CHROME)",
              "==\n                  unfailed_owned_id_both_nat_scan(DOC_CHROME)")

# --- inside-parent (sec6 bg-adopted-again): HEAD <= BG_BOTH_NAT (322) -> OWNED_BOTH_NAT (319)
s = s.replace("hokka_doc_state_op(DOC_IMAGE_UNFAILED_BG_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) &&",
              "hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) &&", 1)

out = ROOT / "judges/multidoc/uownidbothnb_route_doc_test.c"
out.write_text(s)
print("wrote", out, len(s))
print("HEAD328 uses:", s.count(f"{H328}, DOC_"), " scans:", s.count("unfailed_owned_id_both_nat_scan("), s.count("unfailed_bg_id_both_nat_scan("))
