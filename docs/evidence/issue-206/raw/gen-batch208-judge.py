#!/usr/bin/env python3
"""Generate batch208 RED judge from batch207 judge by failed-gate transpose.
Base: uownidbothdb (unfailed owned img_id+both decoded bytes, op329).
Target: fbgbothidc (failed background img_id+both count, op330).
Transpose: failed gate mirrored (failed==0 -> !=0) in header/scans;
partition parent op276 -> op227 and inside parent op320 -> op312;
figures per probe-batch208.log (0 MISMATCH): partition pred+failed-owned-scan==op227;
pred <= op312. pred only at bg-failed img77 (page) / bg-failed img5 (chrome).
Stamp sequence: batch207 sequence PLUS one extra bg-failed-img0 restamp after
bg-failed-img77 (the img_id-0 failed pin), labelled -b everywhere."""
import pathlib, re
ROOT = pathlib.Path.cwd()
s = (ROOT / "judges/multidoc/uownidbothdb_route_doc_test.c").read_text()

# --- 0. extra stamp in sec6 after bg-failed-img77 block ---
anchor = '''        stamp_image(DOC_PAGE, 2, 1, 0, 9, 1, 0, 3);'''
assert s.count(anchor) == 1
extra = '''        stamp_image(DOC_PAGE, 2, 1, 0, 9, 1, 2, 3);
        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 3 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BG_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_IMG_ID, DOC_PAGE, 2, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) +
                  unfailed_bg_id_both_dec_scan(DOC_PAGE) ==
                  hokka_doc_state_op(DOC_IMAGE_UNFAILED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0),
              "page idx2 bg failed img0 nat9x1 dec2x3 (img_id gate re-pin): op 329 page 160 still (bg img_id-0 stamp adds nothing here; op 312 counts 1, op 227 counts 1), partition 160+0==160");
'''
s = s.replace(anchor, extra + anchor)

# --- 1. filename / fixture renames (329 -> 330, uownidbothdb -> fbgbothidc) ---
s = s.replace("uownidbothdb_route_doc_test.c", "fbgbothidc_route_doc_test.c")
s = s.replace("uownidbothdb", "fbgbothidc")
for a, b in [("page-bg329", "page-bg330"), ("chrome-bg329", "chrome-bg330"),
             ("cbg329.png", "cbg330.png"), ("bg329.png", "bg330.png"),
             ("page329.png", "page330.png"), ("page2-329.png", "page2-330.png"),
             ("chrome329.png", "chrome330.png"), ("probe-batch207.c", "probe-batch208.c")]:
    assert a in s, a
    s = s.replace(a, b)

hdr_end = s.index("#include <stdint.h>")
header = """// ============================================================================
// fbgbothidc_route_doc_test.c - the per-document FAILED
//            background image IMG_ID+BOTH-GATED COUNT
//            resolves in the named document (batch 208)
// ============================================================================
//
// WHY
//   Op 312 (batch 190) counts the failed background records
//   at BOTH dims without the img_id split, op 227 counts the
//   failed adopted records at BOTH dims without the owner
//   split, op 324 counts the unfailed background records at
//   BOTH dims with an img_id, op 321 counts the unfailed
//   background records at BOTH dims, op 253 counts every
//   record at BOTH dims, and op 329 weighs the unfailed
//   owned records at BOTH dims with an img_id by decoded
//   bytes, but no aggregate counts the FAILED background
//   records at BOTH dims that ALSO carry a nonzero img_id -
//   the count twin of `failed_background_both_image_count`
//   op 312 on the img_id term, beginning the failed
//   background img_id+both family on the both gate (count
//   op 330, then natural and decoded charges; the failed
//   mirror of the unfailed background family 324/325/326,
//   and the failed-gate twin of op 324). A host auditing
//   failed background resources could not count how many
//   such records stand at both dims without per-record
//   op-112/113/114/115/116/117/118 scans. This count resolves
//   op 330 + (failed owned img_id+both-gated count scan)
//   == op 227 on EVERY stamp (pinned 0+0==0 fresh, 0+0==0
//   at the owned adopted stamp, 0+1==1 at the owned failed
//   stamp, 0+1==1 with the background record failed at
//   img_id 0 - the img_id gate drops it here while op 312
//   still counts it, 0+1==1 with the background record
//   adopted at img_id 77 - the failed gate drops it here
//   while op 324 counts it, 0+1==1 with the background
//   record adopted at img_id 0, 1+1==2 with the background
//   record failed at img_id 77, 0+1==1 with the background
//   record failed at img_id 0 again, 0+1==1 in chrome with
//   the background record failed at img_id 5 beside the
//   failed owned record - read 1+1==2 at that stamp - and
//   0+1==1 in chrome with the background record adopted at
//   img_id 5). Op 330 also sits inside op 312 (every counted
//   record is a failed background both-gated record): pinned
//   1<=1 at the background-failed-img77 stamp, 0<=1 at the
//   img_id-0 stamp, 1<=1 in chrome at the bg-failed stamp.
//   Pure, keyed by nothing.
//
// WHAT
//   The figure rides the batch-16 numeric document-state
//   multiplex as one new op (no new export, no widening of any
//   pinned op, no signature change), keyed by nothing
//   (arg1/arg2/arg_bytes unused - the op-92/op-190 precedent):
//       numeric op 330 -> the FAILED background img_id+both-gated
//                         COUNT of the document `doc_id`
//                         names (records with failed != 0 AND
//                         dom_dense == NONE_U32
//                         AND img_id != 0 AND nat_w/nat_h AND
//                         dec_w/dec_h all nonzero, each
//                         counting 1 - the count twin of
//                         `failed_background_both_image_count`
//                         op 312 (batch 190) on the img_id
//                         term, opening the failed background
//                         img_id+both family; this count twins
//                         `failed_id_nat_dec_image_count`
//                         op 227 (batch 106) on the owner
//                         gate and `unfailed_background_id_
//                         both_image_count` op 324 (batch
//                         202) on the failed gate; this count
//                         partitions op 227 with the failed
//                         owned img_id+both-gated count scan)
//   Numeric op 330 is the next free slot after numeric op 329
//   (unfailed owned img_id+both-gated decoded bytes, batch 207);
//   numeric ops 0-329 keep their exact semantics.
//   Loads disjoint fixtures side by side (page: <style> bg +
//   two <img> - three records, the last ownerless; chrome:
//   <style> bg + one <img> - two records, the last ownerless),
//   then requires, from EITHER selection, on every stamp:
//   op 306/op 312 read as the background both-gated
//   parents, op 227 read as the partition parent, per-record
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
//   count, op 229 failed img_id+both-gated decoded bytes,
//   op 231 adopted both-gated decoded bytes, op 288 ownerless
//   count, op 289 ownerless natural bytes, op 290 ownerless
//   decoded bytes, op 291 owned count, op 232/233/234 failed
//   both-gated trio, op 313/314 failed background both-gated
//   charge twins, op 315/316/317 failed owned both-gated
//   trio, op 211 failed count), far-args identity,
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

# --- defines: add op330 headline; keep parents ---
old_def = ("// Batch-207 unfailed owned img_id+both-gated decoded bytes.\n"
           "#define DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_DEC_BYTES 329u")
assert s.count(old_def) == 1
s = s.replace(old_def, old_def +
    "\n// Batch-208 failed background img_id+both-gated count.\n"
    "#define DOC_IMAGE_FAILED_BG_ID_BOTH_COUNT 330u")

HEAD_OLD = "DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_DEC_BYTES"
HEAD = "DOC_IMAGE_FAILED_BG_ID_BOTH_COUNT"
# headline figure uses -> 330 (keep define lines intact: uses have ", DOC_")
s = s.replace(f"{HEAD_OLD}, DOC_PAGE", f"{HEAD}, DOC_PAGE")
s = s.replace(f"{HEAD_OLD}, DOC_CHROME", f"{HEAD}, DOC_CHROME")
s = s.replace(f"{HEAD_OLD}, DOC_UNKNOWN", f"{HEAD}, DOC_UNKNOWN")
assert f"{HEAD_OLD} 329u" in s and f"{HEAD} 330u" in s
# local var names in sec8
s = s.replace("page_own_id_both", "page_fbg_id_both")
s = s.replace("chrome_own_id_both", "chrome_fbg_id_both")

# --- scans: rewrite both helpers (failed gate) ---
start = s.index("// Unfailed owned img_id+both-gated decoded bytes by per-record")
end = s.index("int main(int argc, char **argv) {")
new_scans = """// Failed background img_id+both-gated count by per-record
// scan - cross-check of op 330. (partition twin vs op 227:
// op 330 + failed_owned_id_both_count_scan == op 227).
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

// Failed owned img_id+both-gated count by per-record scan -
// partition twin vs op 227 (op 330 + this scan == op 227).
static uint64_t failed_owned_id_both_count_scan(uint32_t doc_id) {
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
            sum += 1;
        }
    }
    return sum;
}

"""
s = s[:start] + new_scans + s[end:]

# --- partition/cross-check references ---
s = s.replace("unfailed_bg_id_both_dec_scan(DOC_PAGE)", "failed_owned_id_both_count_scan(DOC_PAGE)")
s = s.replace("unfailed_bg_id_both_dec_scan(DOC_CHROME)", "failed_owned_id_both_count_scan(DOC_CHROME)")
s = s.replace("unfailed_owned_id_both_dec_scan(DOC_PAGE)", "failed_bg_id_both_count_scan(DOC_PAGE)")
s = s.replace("unfailed_owned_id_both_dec_scan(DOC_CHROME)", "failed_bg_id_both_count_scan(DOC_CHROME)")
# partition parent op276 -> op227 (only in partition lines: "==\n <spaces>hokka_doc_state_op(DOC_IMAGE_UNFAILED_ID_BOTH_DEC_BYTES")
s = s.replace("hokka_doc_state_op(DOC_IMAGE_UNFAILED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0)",
              "hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0)")
s = s.replace("hokka_doc_state_op(DOC_IMAGE_UNFAILED_ID_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0)",
              "hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_CHROME, 0, 0, 0)")

out = ROOT / "judges/multidoc/fbgbothidc_route_doc_test.c"
out.write_text(s)
print("wrote", out, len(s))
print("HEAD330 uses:", s.count(f"{HEAD}, DOC_"), " scans:", s.count("failed_bg_id_both_count_scan("), s.count("failed_owned_id_both_count_scan("))
print("residual unfailed scans:", s.count("unfailed_owned_id_both_dec_scan"), s.count("unfailed_bg_id_both_dec_scan"))
print("residual 276 uses:", s.count("DOC_IMAGE_UNFAILED_ID_BOTH_DEC_BYTES, DOC_"))
