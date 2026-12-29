#!/usr/bin/env python3
"""Generate batch211 RED judge from batch208 judge by owner-gate transpose.
Base: fbgbothidc (failed background img_id+both count, op330).
Target: fownbothidc (failed owned img_id+both count, op333).
Transpose: owner gate mirrored (dom_dense==NONE -> !=NONE) in scans;
headline macro 330 -> 333; partition twin becomes op330 scan;
inside parent op312 -> op315. Figures per probe-batch211.log
(0 MISMATCH): partition pred333+op330==op227; pred333<=op315.
pred=1 page at owned-failed stamps, 2 at second-failed-owned stamp,
1 chrome at owned-failed stamp, else 0. Extra stamps after sec6
restored2: rec1 nath0 / restored3 / dech0 / restored4, rec0 failed
img7 (pred 2) / failed img0 / restored adopted. Chrome sec7 stamps
bg FAILED img5 (not adopted) so op330 chrome counts 1 beside op333."""
import pathlib

ROOT = pathlib.Path.cwd()
s = (ROOT / "judges/multidoc/fbgbothidc_route_doc_test.c").read_text()

# --- fixture / name renames ---
s = s.replace("fbgbothidc_route_doc_test.c", "fownbothidc_route_doc_test.c")
s = s.replace("fbgbothidc", "fownbothidc")
for a, b in [("page-bg330", "page-own333"), ("chrome-bg330", "chrome-own333"),
             ("cbg330.png", "cbg333.png"), ("bg330.png", "bg333.png"),
             ("page330.png", "page333.png"), ("page2-330.png", "page2-333.png"),
             ("chrome330.png", "chrome333.png"), ("probe-batch208.c", "probe-batch211.c")]:
    assert a in s, a
    s = s.replace(a, b)

# --- cores (probe-batch211 fresh: page 1590 / chrome 1495) ---
assert s.count("#define PAGE_CORE_FRESH    1589ULL") == 1
s = s.replace("#define PAGE_CORE_FRESH    1589ULL", "#define PAGE_CORE_FRESH    1590ULL")
assert s.count("#define CHROME_CORE_FRESH  1494ULL") == 1
s = s.replace("#define CHROME_CORE_FRESH  1494ULL", "#define CHROME_CORE_FRESH  1495ULL")
assert s.count("fresh cores page 1589 / chrome 1494.") == 1
s = s.replace("fresh cores page 1589 / chrome 1494.", "fresh cores page 1590 / chrome 1495.")
assert s.count("(3083/1494)") == 1
s = s.replace("(3083/1494)", "(3085/1495)")

# --- header ---
hdr_end = s.index("#include <stdint.h>")
header = """// ============================================================================
// fownbothidc_route_doc_test.c - the per-document FAILED
//            owned image IMG_ID+BOTH-GATED COUNT
//            resolves in the named document (batch 211)
// ============================================================================
//
// WHY
//   Op 315 (batch 193) counts the failed owned records at
//   BOTH dims without the img_id split, op 330 (batch 208)
//   counts the failed background records at BOTH dims that
//   ALSO carry a nonzero img_id, op 227 counts the failed
//   adopted records at BOTH dims without the owner split,
//   op 327 (batch 205) counts the unfailed owned records at
//   BOTH dims with an img_id, op 318 (batch 196) counts the
//   unfailed owned records at BOTH dims, op 253 counts every
//   record at BOTH dims, and op 332 (batch 210) weighs the
//   failed background records at BOTH dims with an img_id by
//   decoded bytes, but no aggregate counts the FAILED owned
//   records at BOTH dims that ALSO carry a nonzero img_id -
//   the count twin of `failed_owned_both_image_count`
//   op 315 on the img_id term, exactly as
//   `failed_background_id_both_image_count` op 330 twins
//   `failed_background_both_image_count` op 312 on the img_id
//   term and this count twins op 330 on the owner gate -
//   opening the failed owned img_id+both family on the both
//   gate (count op 333, then natural and decoded charges; the
//   failed mirror of the unfailed owned family 327/328/329,
//   and the failed-gate twin of op 327). A host auditing
//   failed owned resources could not count how many such
//   records stand at both dims without per-record
//   op-112/113/114/115/116/117/118 scans. This count resolves
//   op 333 + (failed background img_id+both-gated count scan
//   == op 330) == op 227 on EVERY stamp (pinned 0+0==0 fresh,
//   0+0==0 at the owned adopted stamp, 1+0==1 at the owned
//   failed stamp, 1+0==1 with the background record failed at
//   img_id 0 - the owner gate drops it here while op 330
//   holds at 0 and op 312 counts it, 1+0==1 with the
//   background record adopted at img_id 77 - the owner gate
//   holds it out here while op 324 counts it, 1+0==1 with the
//   background record adopted at img_id 0, 1+1==2 with the
//   background record failed at img_id 77, 1+0==1 with the
//   background record failed at img_id 0 again, 1+1==2 in
//   chrome with the background record failed at img_id 5
//   beside the failed owned record, and 1+0==1 in chrome with
//   the background record adopted at img_id 5). Op 333 also
//   sits inside op 315 (every counted record is a failed
//   owned both-gated record): pinned 1<=1 at the owned-failed
//   stamp, 2<=2 at the second-failed-owned stamp, 1<=2 at the
//   owned img_id-0 stamp, 0<=0 at the owned zero-dims stamps,
//   1<=1 in chrome at the owned-failed stamp. Pure, keyed by
//   nothing.
//
// WHAT
//   The figure rides the batch-16 numeric document-state
//   multiplex as one new op (no new export, no widening of any
//   pinned op, no signature change), keyed by nothing
//   (arg1/arg2/arg_bytes unused - the op-92/op-190 precedent):
//       numeric op 333 -> the FAILED owned img_id+both-gated
//                         COUNT of the document `doc_id`
//                         names (records with failed != 0 AND
//                         dom_dense != NONE_U32
//                         AND img_id != 0 AND nat_w/nat_h AND
//                         dec_w/dec_h all nonzero, each
//                         counting 1 - the count twin of
//                         `failed_owned_both_image_count`
//                         op 315 (batch 193) on the img_id
//                         term, opening the failed owned
//                         img_id+both family; this count twins
//                         `failed_id_nat_dec_image_count`
//                         op 227 (batch 106) on the owner
//                         gate and `unfailed_owned_id_both_
//                         image_count` op 327 (batch 205) on
//                         the failed gate; this count twins
//                         op 330 on the owner gate and
//                         partitions op 227 with the failed
//                         background img_id+both-gated
//                         count op 330)
//   Numeric op 333 is the next free slot after numeric op 332
//   (failed background img_id+both-gated decoded bytes,
//   batch 210); numeric ops 0-332 keep their exact semantics.
//   Loads disjoint fixtures side by side (page: <style> bg +
//   two <img> - three records, the last ownerless; chrome:
//   <style> bg + one <img> - two records, the last ownerless),
//   then requires, from EITHER selection, on every stamp:
//   op 306/op 315 read as the owned both-gated
//   parents, op 227 read as the partition parent, per-record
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

# --- defines: add 315/316/317 trio, 331/332 twins, 333 headline ---
old_def = ("// Batch-207 unfailed owned img_id+both-gated decoded bytes.\n"
           "#define DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_DEC_BYTES 329u\n"
           "// Batch-208 failed background img_id+both-gated count.\n"
           "#define DOC_IMAGE_FAILED_BG_ID_BOTH_COUNT 330u")
assert s.count(old_def) == 1
new_def = ("// Batch-207 unfailed owned img_id+both-gated decoded bytes.\n"
           "#define DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_DEC_BYTES 329u\n"
           "// Batch-208 failed background img_id+both-gated count (op 330, partition twin).\n"
           "#define DOC_IMAGE_FAILED_BG_ID_BOTH_COUNT 330u\n"
           "// Batch-209 failed background img_id+both-gated natural bytes (op 331, charge twin).\n"
           "#define DOC_IMAGE_FAILED_BG_ID_BOTH_NAT_BYTES 331u\n"
           "// Batch-210 failed background img_id+both-gated decoded bytes (op 332, charge twin).\n"
           "#define DOC_IMAGE_FAILED_BG_ID_BOTH_DEC_BYTES 332u\n"
           "// Batch-193 failed owned both-gated count (op 315, inside parent).\n"
           "#define DOC_IMAGE_FAILED_OWNED_BOTH_COUNT 315u\n"
           "// Batch-194 failed owned both-gated natural bytes (op 316, charge twin).\n"
           "#define DOC_IMAGE_FAILED_OWNED_BOTH_NAT_BYTES 316u\n"
           "// Batch-195 failed owned both-gated decoded bytes (op 317, charge twin).\n"
           "#define DOC_IMAGE_FAILED_OWNED_BOTH_DEC_BYTES 317u\n"
           "// Batch-211 failed owned img_id+both-gated count.\n"
           "#define DOC_IMAGE_FAILED_OWNED_ID_BOTH_COUNT 333u")
s = s.replace(old_def, new_def)

# --- headline macro swap in uses (keep define lines: uses have ", DOC_") ---
s = s.replace("DOC_IMAGE_FAILED_BG_ID_BOTH_COUNT, DOC_PAGE", "DOC_IMAGE_FAILED_OWNED_ID_BOTH_COUNT, DOC_PAGE")
s = s.replace("DOC_IMAGE_FAILED_BG_ID_BOTH_COUNT, DOC_CHROME", "DOC_IMAGE_FAILED_OWNED_ID_BOTH_COUNT, DOC_CHROME")
s = s.replace("DOC_IMAGE_FAILED_BG_ID_BOTH_COUNT, DOC_UNKNOWN", "DOC_IMAGE_FAILED_OWNED_ID_BOTH_COUNT, DOC_UNKNOWN")
assert "DOC_IMAGE_FAILED_BG_ID_BOTH_COUNT 330u" in s and "DOC_IMAGE_FAILED_OWNED_ID_BOTH_COUNT 333u" in s
s = s.replace("page_fbg_id_both", "page_fown_id_both")
s = s.replace("chrome_fbg_id_both", "chrome_fown_id_both")

# --- scan references in main: swap names (headline<->twin) ---
main_idx = s.index("int main(int argc, char **argv) {")
head, tail = s[:main_idx], s[main_idx:]
tail = tail.replace("failed_bg_id_both_count_scan", "@@BGSCAN@@")
tail = tail.replace("failed_owned_id_both_count_scan", "failed_bg_id_both_count_scan")
tail = tail.replace("@@BGSCAN@@", "failed_owned_id_both_count_scan")
s = head + tail

# --- scans region: rewrite wholesale (owned headline / bg twin) ---
start = s.index("// Failed background img_id+both-gated count by per-record")
end = s.index("int main(int argc, char **argv) {")
new_scans = """// Failed owned img_id+both-gated count by per-record
// scan - cross-check of op 333. (partition twin vs op 227:
// op 333 + failed_bg_id_both_count_scan == op 227).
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

// Failed background img_id+both-gated count by per-record scan -
// partition twin vs op 227 (op 333 + this scan == op 227).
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

HEAD = "DOC_IMAGE_FAILED_OWNED_ID_BOTH_COUNT"
def flip_page(old_msg, new_msg):
    """Replace message; flip first page-headline ==0 -> ==1 in its check."""
    global s
    assert s.count(old_msg) == 1, old_msg[:60]
    s = s.replace(old_msg, new_msg)
    midx = s.index(new_msg)
    cstart = s.rindex("check(", 0, midx)
    pat = f"{HEAD}, DOC_PAGE, 0, 0, 0) == 0"
    pidx = s.index(pat, cstart)
    assert pidx < midx
    s = s[:pidx] + s[pidx:].replace(pat, f"{HEAD}, DOC_PAGE, 0, 0, 0) == 1", 1)

def msg_only(old_msg, new_msg):
    global s
    assert s.count(old_msg) == 1, old_msg[:60]
    s = s.replace(old_msg, new_msg)

# --- sec1/sec2/sec3 messages (headline stays 0) ---
msg_only("fresh loads: op 330 page 0 / chrome 0 (no both dims yet), op 227 pinned 0/0, op 321 pinned 0/0, partition 0+0==0",
         "fresh loads: op 333 page 0 / chrome 0 (no both dims yet), op 227 pinned 0/0, op 330 pinned 0/0, partition 0+0==0")
msg_only("op 330 identical from chrome selection (fresh figures)",
         "op 333 identical from chrome selection (fresh figures)")
msg_only("op 330 identical from page selection (selection-independent)",
         "op 333 identical from page selection (selection-independent)")
msg_only("page idx0 owned adopted img7 nat20x10 dec5x8: op 330 page 0 still (owned record never weighs here; op 227 holds at 0), op 253 pinned 1, partition 0+0==0",
         "page idx0 owned adopted img7 nat20x10 dec5x8: op 333 page 0 still (unfailed owned record never counts here; op 327 counts 1, op 227 holds at 0), op 253 pinned 1, partition 0+0==0")

# --- sec4/sec5: page flips 0 -> 1 ---
flip_page("page idx1 owned failed img9 nat5x5 dec3x7: op 330 page 0 still (failed owned record never weighs here; op 227 counts 1, op 275 holds at 800), op 253 pinned 2, op 211 pinned 1, partition 0+1==1",
          "page idx1 owned failed img9 nat5x5 dec3x7: op 333 page 1 (failed owned record with img_id counts here; op 330 holds at 0, op 227 counts 1, op 275 holds at 800), op 253 pinned 2, op 211 pinned 1, partition 1+0==1")
flip_page("page idx2 bg failed img0 nat9x1 dec2x3: op 330 page 0 still (img_id gate drops the bg record here while op 312 counts 1; op 227 holds at 1), op 253 pinned 3, partition 0+1==1",
          "page idx2 bg failed img0 nat9x1 dec2x3: op 333 page 1 still (owner gate drops the failed bg record here while op 330 holds at 0 and op 312 counts 1; op 227 holds at 1), op 253 pinned 3, partition 1+0==1")

# --- sec6 intro comment ---
cstart = s.index("    // 6. Pinning restamps:")
cend = s.index("    {\n        stamp_image(DOC_PAGE, 2, 0, 77, 9, 1, 2, 3);", cstart)
new_comment = """    // 6. Pinning restamps: bg adopted img77 (op 333 holds at 1 -
    //    the owner gate holds the bg record out here; op 312
    //    falls to 0, op 324 climbs to 1, op 330 holds at 0), bg
    //    adopted img0 (holds at 1), bg adopted img77 again
    //    (holds at 1; op 333 <= op 315), bg failed img77 (holds
    //    at 1 - the failed bg stamp moves nothing here; op 330
    //    counts 1, op 227 counts 2), bg failed img0 again (holds
    //    at 1 - the owner gate; op 330 falls to 0 while op 312
    //    still counts 1), bg dec_w 0 / dec_h 0 / nat_w 0 / nat_h 0
    //    failed restamps (hold at 1), bg restored-failed (holds
    //    at 1), owned idx0 dec/nat zero restamps + restores
    //    (hold at 1 - the surviving failed owned record still
    //    counts), owned idx1 dec/nat zero restamps (fall to 0 -
    //    the both gate drops the failed owned record here) +
    //    restores (back to 1; nat_h 0 / dec_h 0 pins, rec0 failed
    //    img7 pin (climbs to 2 - second failed owned record),
    //    rec0 failed img0 pin (falls to 1 - the img_id gate;
    //    op 315 still counts 2), rec0 restored adopted (holds
    //    at 1)).
"""
s = s[:cstart] + new_comment + s[cend:]

# --- sec6 bg blocks: page flips ---
flip_page("page idx2 bg adopted img77 not-failed: op 330 page 0 still (failed gate holds the bg record out here; op 312 falls to 0, op 324 counts 1), partition 0+1==1",
          "page idx2 bg adopted img77 not-failed: op 333 page 1 still (owner gate holds the bg record out here; op 312 falls to 0, op 324 counts 1, op 330 holds at 0), partition 1+0==1")
flip_page("page idx2 bg adopted img0 not-failed: op 330 page 0 still (failed gate holds the bg record out here while op 321 still counts 1; op 227 holds at 1), partition 0+1==1",
          "page idx2 bg adopted img0 not-failed: op 333 page 1 still (owner gate holds the bg record out here while op 321 still counts 1; op 227 holds at 1), partition 1+0==1")
flip_page("page idx2 bg adopted img77 again: op 330 page 0 still (failed gate holds the bg record out here; op 324 counts 1, op 312 falls to 0), partition 0+1==1",
          "page idx2 bg adopted img77 again: op 333 page 1 still (owner gate holds the bg record out here; op 324 counts 1, op 312 falls to 0, op 330 holds at 0), partition 1+0==1")
# inside-parent <= in that block: RHS op312 -> op315
le_old = ("hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) <=\n"
          "                  hokka_doc_state_op(DOC_IMAGE_FAILED_BG_BOTH_COUNT, DOC_PAGE, 0, 0, 0)")
assert s.count(le_old) == 1
s = s.replace(le_old, le_old.replace("DOC_IMAGE_FAILED_BG_BOTH_COUNT", "DOC_IMAGE_FAILED_OWNED_BOTH_COUNT"))
# bg failed img77: numeric stays 1, message only
msg_only("page idx2 bg failed img77: op 330 page 1 (failed bg record with img_id weighs here; op 312 counts 1, op 227 counts 2), partition 1+1==2",
         "page idx2 bg failed img77: op 333 page 1 still (owner gate holds the failed bg record out here; op 330 counts 1, op 312 counts 1, op 227 counts 2), partition 1+1==2")
flip_page("page idx2 bg failed img0 nat9x1 dec2x3 (img_id gate re-pin): op 330 page 0 still (img_id gate drops the bg record here while op 312 still counts 1; op 227 counts 1), partition 0+1==1",
          "page idx2 bg failed img0 nat9x1 dec2x3 (bg img_id gate re-pin): op 333 page 1 still (owner gate holds the bg record out here while op 330 falls to 0 and op 312 still counts 1; op 227 counts 1), partition 1+0==1")
flip_page("page idx2 bg failed img0 nat9x1 dec0x3: op 330 page 0 still (bg zero-dec stamp moves nothing here; op 306 falls to 0)",
          "page idx2 bg failed img0 nat9x1 dec0x3: op 333 page 1 still (bg zero-dec stamp moves nothing here; op 306 falls to 0)")
flip_page("page idx2 bg failed img0 nat9x1 dec2x0: op 330 page 0 still (bg dec_h zero stamp moves nothing here)",
          "page idx2 bg failed img0 nat9x1 dec2x0: op 333 page 1 still (bg dec_h zero stamp moves nothing here)")
flip_page("page idx2 bg failed img0 nat0x1 dec2x3: op 330 page 0 still (bg nat zero stamp moves nothing here)",
          "page idx2 bg failed img0 nat0x1 dec2x3: op 333 page 1 still (bg nat zero stamp moves nothing here)")
flip_page("page idx2 bg failed img0 nat9x0 dec2x3: op 330 page 0 still (bg nat_h zero stamp moves nothing here)",
          "page idx2 bg failed img0 nat9x0 dec2x3: op 333 page 1 still (bg nat_h zero stamp moves nothing here)")
flip_page("page idx2 bg restored-failed nat9x1 dec2x3: op 330 page 0 still (img_id gate holds the bg record out here; op 312 back to 1, op 289 pinned 36), partition 0+1==1",
          "page idx2 bg restored-failed nat9x1 dec2x3: op 333 page 1 still (owner gate holds the bg record out here while op 330 holds at 0; op 312 back to 1, op 289 pinned 36), partition 1+0==1")

# --- sec6 rec0 blocks: page flips (surviving rec1 still counts) ---
flip_page("page idx0 owned img7 nat20x10 dec0x8: op 330 page 0 still (owned stamps move nothing here; op 227 holds at 1 beside it)",
          "page idx0 owned img7 nat20x10 dec0x8: op 333 page 1 still (dec gate drops the owned failed record here while the surviving failed owned record still counts; op 227 holds at 1 beside it)")
flip_page("page idx0 owned img7 nat20x10 dec5x0: op 330 page 0 still (owned stamps move nothing here)",
          "page idx0 owned img7 nat20x10 dec5x0: op 333 page 1 still (owned dec_h zero stamp moves nothing here; surviving failed owned record still counts)")
flip_page("page idx0 owned restored nat20x10 dec5x8: op 330 page 0 still (owned restored moves nothing here), op 253 pinned 3",
          "page idx0 owned restored nat20x10 dec5x8: op 333 page 1 still (owned restored adopted record never counts here), op 253 pinned 3")
flip_page("page idx0 owned img7 nat0x10 dec5x8: op 330 page 0 still (owned stamps move nothing here)",
          "page idx0 owned img7 nat0x10 dec5x8: op 333 page 1 still (owned nat zero stamp moves nothing here; surviving failed owned record still counts)")
flip_page("page idx0 owned img7 nat20x0 dec5x8: op 330 page 0 still (owned stamps move nothing here)",
          "page idx0 owned img7 nat20x0 dec5x8: op 333 page 1 still (owned nat_h zero stamp moves nothing here; surviving failed owned record still counts)")
flip_page("page idx0 owned restored2 nat20x10 dec5x8: op 330 page 0 still (owned restored moves nothing here), op 253 pinned 3",
          "page idx0 owned restored2 nat20x10 dec5x8: op 333 page 1 still (owned restored moves nothing here), op 253 pinned 3")

# --- sec6 rec1 zero blocks: headline stays 0, message only ---
msg_only("page idx1 owned failed img9 nat5x5 dec0x7: op 330 page 0 still (owned stamps move nothing here; op 227 falls to 0 beside it)",
         "page idx1 owned failed img9 nat5x5 dec0x7: op 333 page 0 (dec gate drops the failed owned record here; op 315 falls to 0, op 227 falls to 0 beside it)")
msg_only("page idx1 owned failed img9 nat0x5 dec3x7: op 330 page 0 still (owned stamps move nothing here; op 227 falls to 0 beside it)",
         "page idx1 owned failed img9 nat0x5 dec3x7: op 333 page 0 (nat gate drops the failed owned record here; op 315 falls to 0, op 227 falls to 0 beside it)")
flip_page("page idx1 owned failed restored nat5x5 dec3x7: op 330 page 0 still, partition 0+1==1",
          "page idx1 owned failed restored nat5x5 dec3x7: op 333 page 1 (failed owned record restored counts here), partition 1+0==1")
flip_page("page idx1 owned failed restored2 nat5x5 dec3x7: op 330 page 0 still, partition 0+1==1",
          "page idx1 owned failed restored2 nat5x5 dec3x7: op 333 page 1 still, partition 1+0==1")

# --- extra sec6 stamps (insert before sec6 closing brace) ---
anchor_msg = "page idx1 owned failed restored2 nat5x5 dec3x7: op 333 page 1 still, partition 1+0==1"
aidx = s.index(anchor_msg)
close = s.index(");\n", aidx) + len(");\n")
extra = """        stamp_image(DOC_PAGE, 1, 1, 9, 5, 0, 3, 7);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) <=
                  hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) ==
                  failed_owned_id_both_count_scan(DOC_PAGE),
              "page idx1 owned failed img9 nat5x0 dec3x7: op 333 page 0 (nat_h gate drops the failed owned record here; op 315 falls to 0, op 227 falls to 0 beside it)");
        stamp_image(DOC_PAGE, 1, 1, 9, 5, 5, 3, 7);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 3 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) +
                  failed_bg_id_both_count_scan(DOC_PAGE) ==
                  hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0),
              "page idx1 owned failed restored3 nat5x5 dec3x7: op 333 page 1 (nat_h restored counts here again), op 253 pinned 3, partition 1+0==1");
        stamp_image(DOC_PAGE, 1, 1, 9, 5, 5, 3, 0);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) <=
                  hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) ==
                  failed_owned_id_both_count_scan(DOC_PAGE),
              "page idx1 owned failed img9 nat5x5 dec3x0: op 333 page 0 (dec_h gate drops the failed owned record here; op 315 falls to 0, op 227 falls to 0 beside it)");
        stamp_image(DOC_PAGE, 1, 1, 9, 5, 5, 3, 7);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 3 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) +
                  failed_bg_id_both_count_scan(DOC_PAGE) ==
                  hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0),
              "page idx1 owned failed restored4 nat5x5 dec3x7: op 333 page 1 still (dec_h restored counts here again), op 253 pinned 3, partition 1+0==1");
        stamp_image(DOC_PAGE, 0, 1, 7, 20, 10, 5, 8);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) <=
                  hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 244 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 3 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) +
                  failed_bg_id_both_count_scan(DOC_PAGE) ==
                  hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) ==
                  failed_owned_id_both_count_scan(DOC_PAGE),
              "page idx0 owned failed img7 nat20x10 dec5x8: op 333 page 2 (second failed owned record with img_id counts here beside the surviving one; op 330 holds at 0, op 315 counts 2, op 227 counts 2), partition 2+0==2");
        stamp_image(DOC_PAGE, 0, 1, 0, 20, 10, 5, 8);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) <=
                  hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 3 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_IMG_ID, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) +
                  failed_bg_id_both_count_scan(DOC_PAGE) ==
                  hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0),
              "page idx0 owned failed img0 nat20x10 dec5x8: op 333 page 1 still (img_id gate drops the rec0 record here while op 315 still counts 2; op 227 counts 1), partition 1+0==1");
        stamp_image(DOC_PAGE, 0, 0, 7, 20, 10, 5, 8);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 3 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) +
                  failed_bg_id_both_count_scan(DOC_PAGE) ==
                  hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0),
              "page idx0 owned restored3 adopted nat20x10 dec5x8: op 333 page 1 still (unfailed owned record never counts here; op 327 counts 1, op 315 holds at 1), op 253 pinned 3, partition 1+0==1");
"""
s = s[:close] + extra + s[close:]

# --- sec7 wholesale replacement (chrome bg FAILED img5) ---
s7start = s.index("    // 7. Chrome stamps:")
s7end = s.index("    // 8. Out-of-range stamp moves nothing;", s7start)
new_sec7 = """    // 7. Chrome stamps: owned failed + bg failed with img_id
    //    (op 333 chrome 1 - the failed owned record counts here;
    //    op 330 counts 1 beside it, partition 1+1==2).
    {
        stamp_image(DOC_CHROME, 0, 1, 11, 4, 4, 2, 6);
        stamp_image(DOC_CHROME, 1, 1, 5, 6, 3, 2, 1);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_BOTH_COUNT, DOC_CHROME, 0, 0, 0) <=
                  hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_BOTH_COUNT, DOC_CHROME, 0, 0, 0) &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_IMG_ID, DOC_CHROME, 1, 0, 0) == 5 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BG_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BG_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 72 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BG_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 8 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_BG_ID_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_BG_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_ID_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_ID_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_ID_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 136 &&
              hokka_doc_state_op(DOC_IMAGE_ADOPTED_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 56 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 136 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 56 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 72 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 8 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 136 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 56 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_CHROME, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_BOTH_COUNT, DOC_CHROME, 0, 0, 0) +
                  failed_bg_id_both_count_scan(DOC_CHROME) ==
                  hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_CHROME, 0, 0, 0) &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) +
                  failed_bg_id_both_count_scan(DOC_PAGE) ==
                  hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0),
              "chrome idx0 failed img11 nat4x4 dec2x6 + idx1 bg failed img5 nat6x3 dec2x1: op 333 chrome 1 (failed owned record counts here; op 330 counts 1 beside it, op 227 chrome 2), op 333 page 1 still, partition 1+1==2 chrome");
        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, DOC_CHROME, 1, 0, 0) == NONE_U32_WORD &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_BOTH_COUNT, DOC_CHROME, 0, 0, 0) ==
                  failed_owned_id_both_count_scan(DOC_CHROME),
              "chrome stamps: op 253 pinned 2, op 118 NONE_U32 on chrome idx1 still");
    }

"""
s = s[:s7start] + new_sec7 + s[s7end:]
# sec7 needs op228/op315-family defines already added; FAILED_ID_BOTH_NAT define?
if "DOC_IMAGE_FAILED_ID_BOTH_NAT_BYTES 228u" not in s:
    anchor = "#define DOC_IMAGE_FAILED_ID_BOTH_COUNT 227u"
    assert s.count(anchor) == 1
    s = s.replace(anchor, anchor + "\n// Batch-107 failed img_id+both-dims natural bytes (op 228, charge twin).\n#define DOC_IMAGE_FAILED_ID_BOTH_NAT_BYTES 228u")
# UNFAILED_OWNED_ID_BOTH_COUNT define (327) exists in base; UNFAILED_BG_BOTH_COUNT (321) exists.

# --- sec8: values 1/1 ---
old8 = "check(page_fown_id_both == 0 && chrome_fown_id_both == 0 &&"
assert s.count(old8) == 1
s = s.replace(old8, "check(page_fown_id_both == 1 && chrome_fown_id_both == 1 &&")
msg_only("out-of-range stamp moves nothing; op 330 ignores arg1/arg2/arg_bytes (0/0); unknown doc answers 0",
         "out-of-range stamp moves nothing; op 333 ignores arg1/arg2/arg_bytes (1/1); unknown doc answers 0")
msg_only("(op 330 page 0 / chrome 0).", "(op 333 page 1 / chrome 1).")

# --- sec9: chrome stays 1 after page reset ---
old_reset_msg = "page reset: op 330 page 0 (records cleared outright), chrome 0 still; closed-document op 118 answers 0 not NONE_U32"
assert s.count(old_reset_msg) == 1
s = s.replace(old_reset_msg, "page reset: op 333 page 0 (records cleared outright), chrome 1 still; closed-document op 118 answers 0 not NONE_U32")
midx = s.index("page reset: op 333 page 0")
cstart = s.rindex("check(", 0, midx)
pat_c = f"{HEAD}, DOC_CHROME, 0, 0, 0) == 0"
pidx = s.index(pat_c, cstart)
assert pidx < midx
s = s[:pidx] + s[pidx:].replace(pat_c, f"{HEAD}, DOC_CHROME, 0, 0, 0) == 1", 1)
msg_only("page reload: op 330 page 0 restored (records re-registered unstamped at load), partition 0+0==0",
         "page reload: op 333 page 0 restored (records re-registered unstamped at load), partition 0+0==0")
# reload leg: chrome op333 stays 1 (chrome records never reset; probe-batch211 reload pred chrome=1)
_seg = s[s.index("(void)legacy_load(kPageHtml, 800.0f);", s.index("page reset:")):]
_idx = _seg.index(f"{HEAD}, DOC_CHROME, 0, 0, 0) == 0")
_abs = len(s) - len(_seg) + _idx
s = s[:_abs] + s[_abs:].replace(f"{HEAD}, DOC_CHROME, 0, 0, 0) == 0", f"{HEAD}, DOC_CHROME, 0, 0, 0) == 1", 1)
msg_only("fresh (op 330 page 0 -> 0 -> 0).", "fresh (op 333 page 0 -> 0 -> 0).")

# --- sec3/sec4/sec5 comments + sec10 ---
msg_only("// 3. Owned adopted stamp: op 330 holds at 0 (owned),",
         "// 3. Owned adopted stamp: op 333 holds at 0 (unfailed owned),")
msg_only("// 4. Owned failed stamp: op 330 holds at 0, op 253 climbs to 2,",
         "// 4. Owned failed stamp: op 333 climbs to 1, op 253 climbs to 2,")
msg_only("// 5. Background stamp (failed, img 0): op 330 holds at 0 (failed\n    //    word AND img_id word both drop it here), op 253 to 3,",
         "// 5. Background stamp (failed, img 0): op 333 holds at 1 (owner\n    //    word drops the bg record here), op 253 to 3,")
msg_only("pure-read control: repeated op 330 reads move nothing",
         "pure-read control: repeated op 333 reads move nothing")
msg_only("// 10. Pure-read control (op 330 reads move nothing).",
         "// 10. Pure-read control (op 333 reads move nothing).")
# sec1 comment
msg_only("    // 1. Fresh loads: op 330 0/0 (no record at both dims), op 227 0/0,\n    //    op 321 0/0, op 253 0/0, op 288 1/1, op 291 2/1, op 118 NONE on\n    //    bg only, fused cores 3083/1494.",
         "    // 1. Fresh loads: op 333 0/0 (no record at both dims), op 227 0/0,\n    //    op 330 0/0, op 253 0/0, op 288 1/1, op 291 2/1, op 118 NONE on\n    //    bg only, fused cores 3085/1495.")

out = ROOT / "judges/multidoc/fownbothidc_route_doc_test.c"
out.write_text(s)
print("wrote", out, len(s))
print("HEAD333 uses:", s.count(f"{HEAD}, DOC_"), "ownscan:", s.count("failed_owned_id_both_count_scan("), "bgscan:", s.count("failed_bg_id_both_count_scan("))
print("residual fbgbothidc:", s.count("fbgbothidc"), "residual op330 headline msgs:", s.count("op 330 page"))
