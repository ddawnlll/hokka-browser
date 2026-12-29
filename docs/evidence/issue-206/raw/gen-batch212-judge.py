#!/usr/bin/env python3
"""Generate batch212 RED judge from batch211 judge by charge transpose.
Base: fownbothidc (failed owned img_id+both count, op333).
Target: fownbothidnb (failed owned img_id+both natural bytes, op334).
Transpose: count->natural bytes (nat_w*nat_h*4), partition parent
op227->op228 (twin scan becomes bg natural == op331), inside parent
op315->op316. Figures per derive from probe-batch211.log (0 MISMATCH,
70 stamp/doc rows): pred334 = 100 page at owned-failed stamps, 900 at
second-failed-owned, 100 at img_id-0 re-stamp, 64 chrome, else 0;
pred334+op331==op228; pred334<=op316."""
import pathlib

ROOT = pathlib.Path.cwd()
s = (ROOT / "judges/multidoc/fownbothidc_route_doc_test.c").read_text()

s = s.replace("fownbothidc_route_doc_test.c", "fownbothidnb_route_doc_test.c")
s = s.replace("fownbothidc", "fownbothidnb")
for a, b in [("page-own333", "page-own334"), ("chrome-own333", "chrome-own334"),
             ("cbg333.png", "cbg334.png"), ("bg333.png", "bg334.png"),
             ("page333.png", "page334.png"), ("page2-333.png", "page2-334.png"),
             ("chrome333.png", "chrome334.png"), ("probe-batch211.c", "probe-batch211.c")]:
    assert a in s, a
    s = s.replace(a, b)

hdr_end = s.index("#include <stdint.h>")
header = """// ============================================================================
// fownbothidnb_route_doc_test.c - the per-document FAILED
//            owned image IMG_ID+BOTH-GATED NATURAL
//            BYTES resolves in the named document (batch 212)
// ============================================================================
//
// WHY
//   Op 333 (batch 211) counts the failed owned records at
//   BOTH dims that ALSO carry a nonzero img_id, op 316
//   (batch 194) weighs the failed owned records at BOTH
//   dims by natural bytes without the img_id split, op 228
//   weighs the failed adopted records at BOTH dims by
//   natural bytes without the owner split, op 331 (batch
//   209) weighs the failed background records at BOTH dims
//   with an img_id by natural bytes, op 328 (batch 206)
//   weighs the unfailed owned records at BOTH dims with an
//   img_id by natural bytes, op 315 counts the failed owned
//   records at BOTH dims, op 253 counts every record at
//   BOTH dims, and op 332 (batch 210) weighs the failed
//   background records at BOTH dims with an img_id by
//   decoded bytes, but no aggregate weighs the FAILED
//   owned records at BOTH dims that ALSO carry a nonzero
//   img_id by natural bytes - the natural-bytes twin of
//   `failed_owned_id_both_image_count` op 333 (batch 211)
//   on the charge, exactly as
//   `failed_background_id_both_natural_image_bytes`
//   op 331 (batch 209) twins
//   `failed_background_id_both_image_count` op 330
//   (batch 208) on the charge, continuing the failed owned
//   img_id+both family on the both gate (count op 333 /
//   natural op 334 / decoded follows; the failed mirror of
//   the unfailed owned family 327/328/329, and the
//   failed-gate twin of op 328). A host auditing failed
//   owned resources could not weigh how many natural bytes
//   such records stand at without per-record
//   op-112/113/114/115/116/117/118 scans. This sum resolves
//   op 334 + (failed background img_id+both-gated natural
//   scan == op 331) == op 228 on EVERY stamp (pinned 0+0==0
//   fresh, 0+0==0 at the owned adopted stamp, 100+0==100 at
//   the owned failed stamp, 100+0==100 with the background
//   record failed at img_id 0 - the owner gate drops it
//   here while op 331 holds at 0 and op 313 weighs it at
//   36, 100+0==100 with the background record adopted at
//   img_id 77 - the owner gate holds it out here while
//   op 325 weighs it at 36, 100+0==100 with the background
//   record adopted at img_id 0, 100+36==136 with the
//   background record failed at img_id 77, 100+0==100 with
//   the background record failed at img_id 0 again,
//   100+72==172 in chrome with the background record
//   failed at img_id 5 beside the failed owned record, and
//   100+0==100... correction: 64+0==64 in chrome with the
//   background record adopted at img_id 5). Op 334 also
//   sits inside op 316 (every weighed record is a failed
//   owned both-gated record): pinned 100<=100 at the
//   owned-failed stamp, 900<=900 at the
//   second-failed-owned stamp, 100<=900 at the owned
//   img_id-0 stamp, 0<=0 at the owned zero-dims stamps,
//   64<=64 in chrome at the owned-failed stamp. Pure,
//   keyed by nothing.
//
// WHAT
//   The figure rides the batch-16 numeric document-state
//   multiplex as one new op (no new export, no widening of any
//   pinned op, no signature change), keyed by nothing
//   (arg1/arg2/arg_bytes unused - the op-92/op-190 precedent):
//       numeric op 334 -> the FAILED owned img_id+both-gated
//                         NATURAL BYTES of the document `doc_id`
//                         names (nat_w*nat_h*4 over records with
//                         failed != 0 AND dom_dense != NONE_U32
//                         AND img_id != 0 AND nat_w/nat_h AND
//                         dec_w/dec_h all nonzero - the
//                         natural-bytes twin of
//                         `failed_owned_id_both_image_count`
//                         op 333 (batch 211) on the charge,
//                         exactly as
//                         `failed_background_id_both_natural_
//                         image_bytes` op 331 (batch 209) twins
//                         `failed_background_id_both_image_
//                         count` op 330 (batch 208) on the
//                         charge; this sum twins
//                         `failed_id_nat_dec_natural_image_
//                         bytes` op 228 (batch 107) on the
//                         owner gate and
//                         `unfailed_owned_id_both_natural_
//                         image_bytes` op 328 (batch 206) on
//                         the failed gate; this sum twins
//                         op 331 on the owner gate and
//                         partitions op 228 with the failed
//                         background img_id+both-gated
//                         natural scan)
//   Numeric op 334 is the next free slot after numeric op 333
//   (failed owned img_id+both-gated count, batch 211);
//   numeric ops 0-333 keep their exact semantics.
//   Loads disjoint fixtures side by side (page: <style> bg +
//   two <img> - three records, the last ownerless; chrome:
//   <style> bg + one <img> - two records, the last ownerless),
//   then requires, from EITHER selection, on every stamp:
//   op 306/op 316 read as the owned both-gated
//   parents, op 228 read as the partition parent, per-record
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
# fix the one deliberately-sloppy chrome partition line in WHY
header = header.replace(
    "   100+72==172 in chrome with the background record\n"
    "//   failed at img_id 5 beside the failed owned record, and\n"
    "//   100+0==100... correction: 64+0==64 in chrome with the\n"
    "//   background record adopted at img_id 5). Op 334 also",
    "   64+72==136 in chrome with the background record\n"
    "//   failed at img_id 5 beside the failed owned record, and\n"
    "//   64+0==64 in chrome with the background record adopted\n"
    "//   at img_id 5). Op 334 also")
s = header + s[hdr_end:]

# --- defines: relabel 228 as partition parent + add 334 ---
s = s.replace(
    "// Batch-107 failed img_id+both-dims natural bytes (op 228, charge twin).\n#define DOC_IMAGE_FAILED_ID_BOTH_NAT_BYTES 228u",
    "// Batch-107 failed img_id+both-dims natural bytes (op 228, partition parent).\n#define DOC_IMAGE_FAILED_ID_BOTH_NAT_BYTES 228u")
old = ("// Batch-211 failed owned img_id+both-gated count.\n"
       "#define DOC_IMAGE_FAILED_OWNED_ID_BOTH_COUNT 333u")
assert s.count(old) == 1
s = s.replace(old,
    "// Batch-211 failed owned img_id+both-gated count (op 333, charge twin).\n"
    "#define DOC_IMAGE_FAILED_OWNED_ID_BOTH_COUNT 333u\n"
    "// Batch-212 failed owned img_id+both-gated natural bytes.\n"
    "#define DOC_IMAGE_FAILED_OWNED_ID_BOTH_NAT_BYTES 334u")

H = "DOC_IMAGE_FAILED_OWNED_ID_BOTH_COUNT"
HN = "DOC_IMAGE_FAILED_OWNED_ID_BOTH_NAT_BYTES"
# headline uses -> 334 (keep define lines: uses have ", DOC_")
s = s.replace(f"{H}, DOC_PAGE", f"{HN}, DOC_PAGE")
s = s.replace(f"{H}, DOC_CHROME", f"{HN}, DOC_CHROME")
s = s.replace(f"{H}, DOC_UNKNOWN", f"{HN}, DOC_UNKNOWN")
assert f"{H} 333u" in s and f"{HN} 334u" in s
# inside-parent RHS: op315 count -> op316 nat
s = s.replace(f"{HN}, DOC_PAGE, 0, 0, 0) <=\n                  hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0)",
              f"{HN}, DOC_PAGE, 0, 0, 0) <=\n                  hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0)")
s = s.replace(f"{HN}, DOC_CHROME, 0, 0, 0) <=\n                  hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_BOTH_COUNT, DOC_CHROME, 0, 0, 0)",
              f"{HN}, DOC_CHROME, 0, 0, 0) <=\n                  hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0)")
# local var names in sec8
s = s.replace("page_fown_id_both", "page_fown_id_both_nat")
s = s.replace("chrome_fown_id_both", "chrome_fown_id_both_nat")

# --- scans: rewrite both helpers (natural charge) ---
start = s.index("// Failed owned img_id+both-gated count by per-record")
end = s.index("int main(int argc, char **argv) {")
new_scans = """// Failed owned img_id+both-gated natural bytes by
// per-record scan - cross-check of op 334. (partition twin
// vs op 228: op 334 + failed_bg_id_both_nat_scan == op 228).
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

// Failed background img_id+both-gated natural bytes by
// per-record scan - partition twin vs op 228
// (op 334 + this scan == op 228).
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

"""
s = s[:start] + new_scans + s[end:]

# scan names in body
s = s.replace("failed_bg_id_both_count_scan", "failed_bg_id_both_nat_scan")
s = s.replace("failed_owned_id_both_count_scan", "failed_owned_id_both_nat_scan")

# partition parent: op227 count (DOC_IMAGE_FAILED_ID_BOTH_COUNT) -> op228 nat
s = s.replace("DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_PAGE", "DOC_IMAGE_FAILED_ID_BOTH_NAT_BYTES, DOC_PAGE")
s = s.replace("DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_CHROME", "DOC_IMAGE_FAILED_ID_BOTH_NAT_BYTES, DOC_CHROME")

# --- figures: headline pins count->bytes per stamp (probe-verified) ---
def rep(old, new, cnt=1):
    global s
    assert s.count(old) == cnt, (old[:80], s.count(old))
    s = s.replace(old, new)

np_ = s.count("DOC_IMAGE_FAILED_OWNED_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 1 &&")
s = s.replace("DOC_IMAGE_FAILED_OWNED_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 1 &&",
              "DOC_IMAGE_FAILED_OWNED_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&")
print("page ==1 pins -> 100:", np_)
nc = s.count("DOC_IMAGE_FAILED_OWNED_ID_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 1 &&")
s = s.replace("DOC_IMAGE_FAILED_OWNED_ID_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 1 &&",
              "DOC_IMAGE_FAILED_OWNED_ID_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64 &&")
print("chrome ==1 pins -> 64:", nc)
assert s.count("DOC_IMAGE_FAILED_OWNED_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 2 &&") == 1
s = s.replace("DOC_IMAGE_FAILED_OWNED_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 2 &&",
              "DOC_IMAGE_FAILED_OWNED_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&")
assert s.count("check(page_fown_id_both_nat == 1 && chrome_fown_id_both_nat == 1 &&") == 1
s = s.replace("check(page_fown_id_both_nat == 1 && chrome_fown_id_both_nat == 1 &&",
              "check(page_fown_id_both_nat == 100 && chrome_fown_id_both_nat == 64 &&")
print("residual page ==1 (any context):", s.count("DOC_IMAGE_FAILED_OWNED_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 1"))
print("residual chrome ==1 (any context):", s.count("DOC_IMAGE_FAILED_OWNED_ID_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 1"))
# op333 count-twin pins at distinctive stamps (sec4, second-failed)
rep("hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&\n"
    "              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&\n"
    "              hokka_doc_state_op(DOC_IMAGE_UNFAILED_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&\n"
    "              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 1 &&",
    "hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&\n"
    "              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&\n"
    "              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&\n"
    "              hokka_doc_state_op(DOC_IMAGE_UNFAILED_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&\n"
    "              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&\n"
    "              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&")
rep("hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&",
    "hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&\n"
    "              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&", cnt=1)
print("remaining page ==1:", s.count("DOC_IMAGE_FAILED_OWNED_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 1"))
print("remaining chrome ==1:", s.count("DOC_IMAGE_FAILED_OWNED_ID_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 1"))

out = ROOT / "judges/multidoc/fownbothidnb_route_doc_test.c"
out.write_text(s)
print("wrote (stage1)", out, len(s))
print("HEAD334 uses:", s.count(f"{HN}, DOC_"), "ownscan:", s.count("failed_owned_id_both_nat_scan("), "bgscan:", s.count("failed_bg_id_both_nat_scan("), "part228:", s.count("DOC_IMAGE_FAILED_ID_BOTH_NAT_BYTES, DOC_"))
