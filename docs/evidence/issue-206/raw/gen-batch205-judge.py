#!/usr/bin/env python3
"""Generate batch205 RED judge from batch204 judge by transpose.
Base: ubgidbothdb (bg img_id+both decoded, op326).
Target: uownidbothc (owned img_id+both count, op327).
Analogous to gen2-batch204 (which transposed ubgidbothnb->ubgidbothdb).
Transpose: owner gate mirrored (dom_dense==NONE -> !=NONE), charge group swapped
(decoded-bytes scans -> count scans), figures updated per probe-batch205.log:
  op327 pred: fresh 0/0, owned-adopted 1, owned-failed 1, bg-* 1 (owned holds),
  rec0 dec/nat-zero 0, restored 1, chrome-owned none 0 (chrome pred 0).
  Partition vs op277: op327 + op324-scan == op277 (1+1==2 at bg-adopted img77,
  1+0==1 at owned stamps, 0+1==1 chrome).
  Inside op318: op327 <= op318 (1<=1 owned, 0<=1 chrome bg-adopted)."""
import pathlib
ROOT = pathlib.Path.cwd()
s = (ROOT / "judges/multidoc/ubgidbothdb_route_doc_test.c").read_text()

# --- filename + fixture titles ---
s = s.replace("ubgidbothdb_route_doc_test.c", "uownidbothc_route_doc_test.c")
s = s.replace("ubgidbothdb", "uownidbothc")
for a, b in [("page-bg326", "page-bg327"), ("chrome-bg326", "chrome-bg327"),
             ("cbg326.png", "cbg327.png"), ("bg326.png", "bg327.png"),
             ("page326.png", "page327.png"), ("page2-326.png", "page2-327.png"),
             ("chrome326.png", "chrome327.png")]:
    assert a in s, a
    s = s.replace(a, b)

# --- header rewrite ---
hdr_end = s.index("#include <stdint.h>")
header = """// ============================================================================
// uownidbothc_route_doc_test.c — the per-document UNFAILED
//            owned image IMG_ID+BOTH-GATED COUNT
//            resolves in the named document (batch 205)
// ============================================================================
//
// WHY
//   Op 318 (batch 196) counts the unfailed owned records at
//   BOTH dims without the img_id split, op 324 (batch 202)
//   counts the unfailed background records at BOTH dims that
//   ALSO carry a nonzero img_id, op 277 counts every unfailed
//   adopted record at BOTH dims, op 309 counts the owned
//   records at BOTH dims, and op 253 counts every record at
//   BOTH dims, but no aggregate counts the UNFAILED owned
//   records at BOTH dims that ALSO carry a nonzero img_id —
//   the count twin of `unfailed_owned_both_image_count`
//   op 318 on the img_id term, completing the unfailed owned
//   img_id+both family on the both gate (count op 327 /
//   natural op 328 / decoded op 329, the owned mirror of the
//   unfailed background family 324/325/326). A host auditing
//   live owned resources could not count how many such records
//   stand at without per-record op-112/113/114/115/116/117/118
//   scans. This count resolves op 327 + (unfailed background
//   img_id+both-gated count scan == op 324) == op 277 on EVERY
//   stamp (pinned 0+0==0 fresh, 1+0==1 at the owned stamps,
//   1+1==2 with the background record adopted at img_id 77,
//   1+0==1 with the background record adopted at img_id 0 —
//   the img_id gate drops the background record from op 324
//   while op 321 still counts it and op 327 holds at 1 —
//   0+1==1 in chrome with the background record adopted at
//   img_id 5 and no owned record at both dims). Op 327 also
//   sits inside op 318 (every counted record is an unfailed
//   owned both-gated record): pinned 1<=1 at the owned stamps,
//   0<=0 in chrome. Pure, keyed by nothing.
//
// WHAT
//   The figure rides the batch-16 numeric document-state
//   multiplex as one new op (no new export, no widening of any
//   pinned op, no signature change), keyed by nothing
//   (arg1/arg2/arg_bytes unused — the op-92/op-190 precedent):
//       numeric op 327 -> the UNFAILED owned img_id+both-gated
//                         COUNT of the document `doc_id` names
//                         (records with failed == 0 AND
//                         dom_dense != NONE_U32 AND img_id != 0
//                         AND nat_w/nat_h AND dec_w/dec_h all
//                         nonzero — the count twin of
//                         `unfailed_owned_both_image_count`
//                         op 318 (batch 196) on the img_id term,
//                         exactly as
//                         `unfailed_background_id_both_image_count`
//                         op 324 (batch 202) twins
//                         `unfailed_background_both_image_count`
//                         op 321 (batch 199) on the img_id term
//                         and this count twins op 324 on the owner
//                         gate; this count twins
//                         `unfailed_id_nat_dec_image_count`
//                         op 277 (batch 155) on the owner gate;
//                         this count partitions op 277 with the
//                         unfailed background img_id+both-gated
//                         count op 324)
//   Numeric op 327 is the next free slot after numeric op 326
//   (unfailed background img_id+both-gated decoded bytes, batch 204);
//   numeric ops 0-326 keep their exact semantics.
//   Loads disjoint fixtures side by side (page: <style> bg +
//   two <img> — three records, the last ownerless; chrome:
//   <style> bg + one <img> — two records, the last ownerless),
//   then requires, from EITHER selection, on every stamp:
//   op 309/op 315/op 318 read as the owned both-gated
//   parents, op 277 read as the partition parent, per-record
//   op 112 pinning the img_id word on the owned record,
//   per-record op 118 pinning the ownerless word on the
//   background record only, companion aggregates pinned (op 253
//   total both-gated count, op 254/op 255 total both-gated
//   charge twins, op 261 unfailed both-gated count, op 275/op 276
//   unfailed img_id+both-gated charge twins, op 263 unfailed
//   both-gated decoded bytes, op 318/319/320 unfailed owned
//   both-gated trio, op 321/322/323 unfailed background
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
//   `make multidoc-test` ──builds/runs──▶ this test ──▶ core exports
//
// INVARIANTS
//   - Judge and implementation change in separate commits [M:I10].
//   - Exit 0 = PASS; every failed check prints one line and exits 1.
//
// MONOGRAPH   [M:I10] [M:I9] [M:I1] [M:Y8] [M:HOKKA_LEDGER] [M:M1c]
// ============================================================================
"""
s = header + s[hdr_end:]

# --- defines: add owned trio defines, retitle headline ---
HEAD326 = "DOC_IMAGE_UNFAILED_BG_ID_BOTH_DEC_BYTES"
HEAD327 = "DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_COUNT"
old_def = ("// Batch-201 unfailed background both-gated decoded bytes (op 323, inside parent).\n"
           "#define DOC_IMAGE_UNFAILED_BG_BOTH_DEC_BYTES 323u")
assert s.count(old_def) == 1
s = s.replace(old_def,
    "// Batch-196 unfailed owned both-gated count (op 318, inside parent).\n"
    "#define DOC_IMAGE_UNFAILED_OWNED_BOTH_COUNT 318u\n"
    "// Batch-201 unfailed background both-gated decoded bytes (op 323, inside parent).\n"
    "#define DOC_IMAGE_UNFAILED_BG_BOTH_DEC_BYTES 323u")
old_head = ("// Batch-204 unfailed background img_id+both-gated decoded bytes.\n"
            "#define DOC_IMAGE_UNFAILED_BG_ID_BOTH_DEC_BYTES 326u")
assert s.count(old_head) == 1
s = s.replace(old_head,
    "// Batch-204 unfailed background img_id+both-gated decoded bytes (op 326, partition twin).\n"
    "#define DOC_IMAGE_UNFAILED_BG_ID_BOTH_DEC_BYTES 326u\n\n"
    "// Batch-205 unfailed owned img_id+both-gated count.\n"
    "#define DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_COUNT 327u")

# headline uses -> 327 (keep define lines intact: uses have ", DOC_")
s = s.replace(f"{HEAD326}, DOC_PAGE", f"{HEAD327}, DOC_PAGE")
s = s.replace(f"{HEAD326}, DOC_CHROME", f"{HEAD327}, DOC_CHROME")
s = s.replace(f"{HEAD326}, DOC_UNKNOWN", f"{HEAD327}, DOC_UNKNOWN")
assert f"{HEAD326} 326u" in s and f"{HEAD327} 327u" in s

# --- scans: rewrite the two scan helpers wholesale ---
start = s.index("// Unfailed background img_id+both-gated decoded bytes by per-record scan —")
end = s.index("int main(int argc, char **argv) {")
new_scans = """// Unfailed owned img_id+both-gated count by per-record scan —
// cross-check of op 327. (also partition twin vs op 277:
// op 327 + unfailed_bg_id_both_cnt_scan == op 277).
static uint64_t unfailed_owned_id_both_cnt_scan(uint32_t doc_id) {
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
            sum += 1;
        }
    }
    return sum;
}

// Unfailed background img_id+both-gated count by per-record scan —
// partition twin vs op 277 (op 327 + this scan == op 277).
static uint64_t unfailed_bg_id_both_cnt_scan(uint32_t doc_id) {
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

"""
s = s[:start] + new_scans + s[end:]

# rename any remaining old scan calls (comments/messages) generically
s = s.replace("unfailed_bg_id_both_dec_scan", "unfailed_bg_id_both_cnt_scan")
s = s.replace("unfailed_owned_id_both_dec_scan", "unfailed_owned_id_both_cnt_scan")
# partition RHS currently op276 DEC_BYTES -> op277 COUNT where preceded by owned scan comparisons.
# The base file's partition checks read: HEAD + unfailed_owned_id_both_cnt_scan == op276.
# In transpose, headline is owned now, twin scan is bg; equality is symmetric, keep form but
# swap scan name order in text: headline + bg_scan == op277.
s = s.replace("DOC_IMAGE_UNFAILED_ID_BOTH_DEC_BYTES", "DOC_IMAGE_UNFAILED_ID_BOTH_COUNT")

# --- fixture/core comments ---
s = s.replace("// Probe-verified fixtures (raw/probe-batch204.c): page bg idx2,",
              "// Probe-verified fixtures (raw/probe-batch205.c): page bg idx2,")

# --- section-by-section figure/message fixes ---
# sec1 fresh: headline 0 still ok; partition text mentions op276 pinned -> op277
s = s.replace("op 326 page 0 / chrome 0 (no both dims yet), op 276 pinned 0/0, op 321 pinned 0/0, partition 0+0==0",
              "op 327 page 0 / chrome 0 (no both dims yet), op 277 pinned 0/0, op 318 pinned 0/0, partition 0+0==0")
s = s.replace("op 326 identical from chrome selection (fresh figures)", "op 327 identical from chrome selection (fresh figures)")
s = s.replace("op 326 identical from page selection (selection-independent)", "op 327 identical from page selection (selection-independent)")

# sec3 owned adopted: headline 0 -> 1 (owned idx0 img7 counts here now)
# pattern: DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_COUNT, DOC_PAGE ... == 0 && \n ... DOC_CHROME ... == 0 in sec3 check.
# Do targeted block replace for sec3 first occurrence after the comment marker.
marker = "// 3. Owned adopted stamp:"
i = s.index(marker)
seg = s[i:i+2500]
seg2 = seg.replace("hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&",
                   "hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&", 1)
seg2 = seg2.replace("op 326 page 0 still (owned record never weighs here; op 276 weighs 160 owned), op 253 pinned 1, partition 0+160==160",
                    "op 327 page 1 (unfailed owned record with img_id counts here; op 324 holds at 0, op 318 counts 1), op 253 pinned 1, partition 1+0==1")
seg2 = seg2.replace("// 3. Owned adopted stamp: op 325 holds at 0 (owned), op 253 to 1,",
                    "// 3. Owned adopted stamp: op 327 climbs to 1 (owned), op 253 to 1,")
seg2 = seg2.replace("//    op 277 to 1 (owned idx0 carries the img_id+both count).",
                    "//    op 277 to 1 (owned idx0 carries the img_id+both count).")
assert seg2 != seg
s = s[:i] + seg2 + s[i+2500:]

# sec4 owned failed: headline page 0 -> 1 (owned idx0 still counts; idx1 failed never)
marker = "// 4. Owned failed stamp:"
i = s.index(marker)
seg = s[i:i+3000]
seg2 = seg.replace("hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&",
                   "hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&", 1)
seg2 = seg2.replace("op 326 page 0 still (owned records never weigh here; op 276 holds at 160, op 275 holds at 800, op 227 counts 1), op 253 pinned 2, op 211 pinned 1, partition 0+160==160",
                    "op 327 page 1 still (failed owned record never counts here; op 318 holds at 1, op 277 holds at 1, op 227 counts 1), op 253 pinned 2, op 211 pinned 1, partition 1+0==1")
assert seg2 != seg
s = s[:i] + seg2 + s[i+3000:]

# sec5 bg failed: headline page 0 -> 1 (owned idx0 holds; bg failed never counts here)
marker = "// 5. Background stamp (failed, img 0):"
i = s.index(marker)
seg = s[i:i+3500]
seg2 = seg.replace("hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&",
                   "hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&", 1)
seg2 = seg2.replace("op 326 page 0 still (failed gate + img_id gate drop the bg record here; op 312 counts 1), op 253 pinned 3, partition 0+160==160",
                    "op 327 page 1 still (owner gate drops the failed bg record here; op 312 counts 1), op 253 pinned 3, partition 1+0==1")
seg2 = seg2.replace("// 5. Background stamp (failed, img 0): op 325 holds at 0 (failed\n    //    word AND img_id word both drop it here), op 253 to 3,",
                    "// 5. Background stamp (failed, img 0): op 327 holds at 1 (owned\n    //    record holds; owner word drops the bg record here), op 253 to 3,")
assert seg2 != seg
s = s[:i] + seg2 + s[i+3500:]

# sec6 big block: operate on whole remainder with careful replacements per sub-check.
# 6a bg adopted img77: headline 24 -> 1; message update.
s = s.replace(
 "check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 24 &&",
 "check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&", 1)
s = s.replace(
 "op 326 page 24 (unfailed bg record with img_id weighs here; op 312 falls to 0, op 323 weighs 24, op 325 weighs 36), partition 24+160==184",
 "op 327 page 1 still (owner gate holds the bg record out here; op 312 falls to 0, op 324 counts 1, op 277 climbs to 2), partition 1+1==2")
# 6b bg adopted img0: headline 0 -> 1
s = s.replace(
 "op 326 page 0 still (img_id gate drops the bg record here while op 323 still weighs 24 — the img_id separation; op 276 falls to 160), partition 0+160==160",
 "op 327 page 1 still (owner gate holds the bg record out here while op 321 still counts 1; op 324 falls to 0, op 277 falls to 1), partition 1+0==1")
# that replacement is message-only; figure line for 6b:
# first remaining "OWNED... == 0 &&" inside sec6 after 6a... handle via positional fix below.
s = s.replace(
 "op 326 page 24 (img_id restored weighs here again; op 323 24, op 325 36, op 324 1), partition 24+160==184",
 "op 327 page 1 still (bg img_id restored weighs in op 324 again; op 318 counts 1, op 277 climbs to 2), partition 1+1==2")
s = s.replace(
 "op 326 page 0 still (failed gate drops the bg record here; op 312 counts 1, op 227 counts 2), partition 0+160==160",
 "op 327 page 1 still (failed gate drops the bg record from op 324 here; op 312 counts 1, op 227 counts 2, op 277 holds at 1), partition 1+0==1")
s = s.replace("partition 0+160==160", "partition 1+0==1")
s = s.replace("partition 24+160==184", "partition 1+1==2")
s = s.replace("partition 0+800==800", "partition 1+0==1")

# sec7 chrome: headline chrome 8 -> 0, page 0 -> 1
s = s.replace(
 "op 326 chrome 8 (unfailed bg record with img_id weighs here; op 276 chrome 8 owned-side 0, op 323 chrome 8, op 325 chrome 72), op 326 page 0 still, partition 8+0==8 chrome",
 "op 327 chrome 0 (owner gate holds the bg record out here; op 277 chrome 1 bg-side, op 324 counts 1, op 318 chrome 0), op 327 page 1 still, partition 0+1==1 chrome")
# sec7 figure lines are handled positionally below.
# sec8: chrome var 8 -> 0, page 0 -> 1
s = s.replace("chrome_bg_id_both == 8 &&", "chrome_bg_id_both == 0 &&")
s = s.replace("page_bg_id_both == 0 && chrome_bg_id_both == 0", "page_bg_id_both == 1 && chrome_bg_id_both == 0")
s = s.replace("op 326 ignores arg1/arg2/arg_bytes (0/8)", "op 327 ignores arg1/arg2/arg_bytes (1/0)")
s = s.replace("out-of-range stamp moves nothing; op 326 ignores", "out-of-range stamp moves nothing; op 327 ignores")
# sec9 lifecycle: page 0 ok, chrome 8 -> 0
s = s.replace("op 326 page 0 (records cleared outright), chrome 8 still", "op 327 page 0 (records cleared outright), chrome 0 still")
s = s.replace("op 326 page 0 restored (records re-registered unstamped at load), partition 0+0==0",
              "op 327 page 0 restored (records re-registered unstamped at load), partition 0+0==0")
s = s.replace("repeated op 326 reads move nothing", "repeated op 327 reads move nothing")
# generic op-number prose leftovers
s = s.replace("op 326 page 0 still,", "op 327 page 1 still,")
s = s.replace("op 326 page 24", "op 327 page 1 still")
s = s.replace("op 326 chrome 8", "op 327 chrome 0")

outp = ROOT / "judges/multidoc/uownidbothc_route_doc_test.c"
outp.write_text(s)
print(f"wrote {outp} ({len(s)} bytes)")
assert f"{HEAD327} 327u" in s and f"{HEAD326} 326u" in s
print("sanity OK (figure positions still need review)")
