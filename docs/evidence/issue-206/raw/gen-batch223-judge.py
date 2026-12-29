#!/usr/bin/env python3
"""Batch223 judge stage 1+2: transpose batch220 ownidcnt (owned count op342)
-> bgidcnt (plain BACKGROUND img_id-gated COUNT op345, no dims, no failed).
Same fixtures + same stamp sequence (titles bg223 same length as own220 so
fresh cores 1593/1498 hold). Target values from derive-batch223-count.py
(70 rows 0 bad; op243 computed from same words - probe log carries no op243
column - and op288 column cross-checked):
fresh 0/0; owned stamps hold 0; bg failed img0 0; bg adopted img77 1;
bg adopted img0 0; bg failed img77 1; bg zero-dims stamps (img0) 0;
rec0 img0 stamp 0; chrome bg img5 1 (failed and adopted).
Scans: op345 == unfailed_bg_id_nogate_scan + failed_bg_id_nogate_scan;
partition complement: op243 == op342-pin + op345 (owned scan).
Inside parents: op243 (id count) and op288 (background count)."""
import pathlib
ROOT = pathlib.Path.cwd()
s = (ROOT / "judges/multidoc/ownidcnt_route_doc_test.c").read_text()

hdr_end = s.index("#include <stdint.h>")
header = """// ============================================================================
// bgidcnt_route_doc_test.c - the per-document BACKGROUND image
//            IMG_ID-GATED COUNT resolves in the named
//            document (batch 223)
// ============================================================================
//
// WHY
//   Op 336 (batch 214) counts the background records at BOTH
//   dims that ALSO carry a nonzero img_id with NO failed term,
//   op 288 (batch 166) counts the ownerless records with NO
//   img_id split and NO dims gate, op 243 (batch 121) counts
//   every record with a nonzero img_id without the owner
//   split, op 270 counts the unfailed adopted records with an
//   img_id without the owner split, op 222 counts the failed
//   adopted records with an img_id without the owner split,
//   op 306 (batch 184) counts the background records at BOTH
//   dims without the img_id split, op 342 (batch 220) counts
//   the OWNED records with an img_id with no dims gate, but no
//   aggregate counts the BACKGROUND records that carry a
//   nonzero img_id with NO failed term and NO dims gate - the
//   count twin of `background_id_both_image_count` op 336
//   (batch 214) on the dims gate, exactly as
//   `id_image_count` op 243 (batch 121) twins
//   `id_natural_image_count` op 285 (batch 163) on the charge
//   and this count twins op 243 on the owner term - the plain
//   background img_id-gated family count; it also partitions
//   op 243's background slice (with the owned complement) and
//   op 288's img_id slice. A host auditing background
//   resources could not count how many background records
//   stand adopted without per-record op-112/118 scans. This
//   count resolves op 345 == unfailed-background-id scan +
//   failed-background-id scan on EVERY stamp (pinned 0==0+0
//   fresh, 0==0+0 at the owned adopted stamp, 0==0+0 with the
//   owned record itself stamp-failed at img 9,
//   0==0+0 with the background record failed at img 0 -
//   the img_id gate drops the background record here while
//   op 306 still counts it, 1==1+0 with the background record
//   adopted not-failed at img 77 - the failed gate drops it
//   from the failed scan while op 324 counts it, 0==0+0 with
//   the background record adopted at img 0 - the img_id gate
//   drops it here while op 306 still counts it,
//   1==0+1 with the background record failed at img 77,
//   0==0+0 at every bg zero-dims stamp, 0==0+0 with the
//   second owned record stamp-failed at img 7, 0==0+0 with
//   that record re-stamped failed at img_id 0, 1==0+1 in
//   chrome with the failed owned record beside the background
//   record failed at img 5, 1==1+0 in chrome with the
//   background record adopted at img 5). Op 345 also sits
//   inside op 288 (every counted record is a background
//   record): pinned 1<=1 at the bg-img77 stamps, 0<=1 at the
//   bg-img0 stamps, 0<=1 fresh, 1<=1 in chrome; and inside
//   op 243 (every counted record carries an img_id): pinned
//   1<=3 at the bg-img77 stamps, 0<=2 at the bg-img0 stamps,
//   0<=0 fresh, 1<=2 in chrome. Pure, keyed by nothing.
//
// WHAT
//   The figure rides the batch-16 numeric document-state
//   multiplex as one new op (no new export, no widening of any
//   pinned op, no signature change), keyed by nothing
//   (arg1/arg2/arg_bytes unused - the op-92/op-190 precedent):
//       numeric op 345 -> the BACKGROUND img_id-gated COUNT
//                         of the document `doc_id` names
//                         (records with
//                         dom_dense == NONE_U32 AND img_id != 0
//                         - NO nat/dec terms - NO failed term -
//                         the count twin of
//                         `background_id_both_image_count`
//                         op 336 (batch 214) on the dims gate,
//                         exactly as
//                         `id_image_count` op 243 (batch 121)
//                         twins `id_natural_image_count`
//                         op 285 (batch 163) on the charge and
//                         this count twins op 243 on the
//                         owner term; this count partitions
//                         op 243's background slice with its
//                         owned complement)
//   Numeric op 345 is the next free slot after numeric op 344
//   (owned img_id-gated decoded bytes, batch 222); numeric
//   ops 0-344 keep their exact semantics.
//   Loads disjoint fixtures side by side (page: <style> bg +
//   two <img> - three records, the last ownerless; chrome:
//   <style> bg + one <img> - two records, the last ownerless),
//   then requires, from EITHER selection, on every stamp:
//   op 288 read as the background-count parent, per-record op
//   112 pinning the img_id word on the background record,
//   per-record op 118 pinning the ownerless word on the
//   background record only, companion aggregates pinned (op
//   253 total both-gated count, op 254/op 255 total both-gated
//   charge twins, op 261 unfailed both-gated count, op 275/op
//   276 unfailed img_id+both-gated charge twins, op 263
//   unfailed both-gated decoded bytes, op 318/319/320
//   unfailed owned both-gated trio, op 321/322/323 unfailed
//   background both-gated trio, op 324/325/326 unfailed
//   background img_id+both-gated trio, op 327/328/329
//   unfailed owned img_id+both-gated trio, op 227 failed
//   img_id+both-gated count, op 228 failed img_id+both-gated
//   natural bytes, op 229 failed img_id+both-gated decoded
//   bytes, op 231 adopted both-gated decoded bytes, op 288
//   ownerless count, op 289 ownerless natural bytes, op 290
//   ownerless decoded bytes, op 291 owned count, op 292 owned
//   natural bytes, op 232/233/234 failed both-gated trio, op
//   312/313/314 failed background both-gated trio, op
//   315/316/317 failed owned both-gated trio, op 330/331/332
//   failed background img_id+both-gated trio, op 333 failed
//   owned img_id+both-gated count, op 334 failed owned
//   img_id+both-gated natural bytes, op 335 failed owned
//   img_id+both-gated decoded bytes, op 336 background
//   img_id+both-gated count, op 337 background
//   img_id+both-gated natural bytes, op 338 background
//   img_id+both-gated decoded bytes, op 339 owned
//   img_id+both-gated count, op 340 owned
//   img_id+both-gated natural bytes, op 341 owned
//   img_id+both-gated decoded bytes, op 342 owned
//   img_id-gated count, op 343 owned img_id-gated natural
//   bytes, op 344 owned img_id-gated decoded bytes, op 243
//   with-img_id count, op 211 failed count),
//   far-args identity, unknown-doc 0, reset/reload lifecycle.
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
for a, b in [("own220", "bgx223"), ("page220.png", "page223.png"),
             ("page2-220.png", "page2-223.png"), ("chrome220.png", "chrome223.png")]:
    assert a in s, a
    s = s.replace(a, b)

# defines: add 345 target + 342/344 companions; keep 243; 288 already defined
old_def = """// Batch-220 owned img_id-gated COUNT (plain, NO failed/dims term).
#define DOC_IMAGE_OWNED_ID_COUNT 342u
// Batch-121 with-img_id count (op 243, partition parent).
#define DOC_IMAGE_ID_COUNT 243u
"""
new_def = """// Batch-220 owned img_id-gated count.
#define DOC_IMAGE_OWNED_ID_COUNT 342u
// Batch-222 owned img_id-gated decoded bytes (partition complement).
#define DOC_IMAGE_OWNED_ID_DEC_BYTES 344u
// Batch-223 BACKGROUND img_id-gated COUNT (plain, NO failed/dims term).
#define DOC_IMAGE_BG_ID_COUNT 345u
// Batch-121 with-img_id count (op 243, partition parent).
#define DOC_IMAGE_ID_COUNT 243u
"""
assert old_def in s
s = s.replace(old_def, new_def)

# scans: wholesale replace between own-id scan comment and int main
start = s.index("// Owned img_id-gated count by per-record")
end = s.index("int main(int argc, char **argv) {", start)
scans = """// Background img_id-gated count by per-record scan -
// cross-check of op 345. (partition: op 345 ==
// unfailed_bg_id_nogate_scan + failed_bg_id_nogate_scan).
static uint64_t bg_id_nogate_scan(uint32_t doc_id) {
    uint64_t n = hokka_doc_state_op(DOC_IMAGE_COUNT, doc_id, 0, 0, 0);
    uint64_t sum = 0;
    for (uint64_t i = 0; i < n; i++) {
        if (hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, doc_id, (uint32_t)i, 0, 0)
                == NONE_U32_WORD &&
            hokka_doc_state_op(DOC_IMAGE_IMG_ID, doc_id, (uint32_t)i, 0, 0) != 0) {
            sum += 1;
        }
    }
    return sum;
}

// Unfailed background img_id-gated count by per-record
// scan - partition twin (op 345 == this scan + failed twin).
static uint64_t unfailed_bg_id_nogate_scan(uint32_t doc_id) {
    uint64_t n = hokka_doc_state_op(DOC_IMAGE_COUNT, doc_id, 0, 0, 0);
    uint64_t sum = 0;
    for (uint64_t i = 0; i < n; i++) {
        if (hokka_doc_state_op(DOC_IMAGE_FAILED, doc_id, (uint32_t)i, 0, 0) == 0 &&
            hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, doc_id, (uint32_t)i, 0, 0)
                == NONE_U32_WORD &&
            hokka_doc_state_op(DOC_IMAGE_IMG_ID, doc_id, (uint32_t)i, 0, 0) != 0) {
            sum += 1;
        }
    }
    return sum;
}

// Failed background img_id-gated count by per-record
// scan - partition twin (op 345 == unfailed twin + this scan).
static uint64_t failed_bg_id_nogate_scan(uint32_t doc_id) {
    uint64_t n = hokka_doc_state_op(DOC_IMAGE_COUNT, doc_id, 0, 0, 0);
    uint64_t sum = 0;
    for (uint64_t i = 0; i < n; i++) {
        if (hokka_doc_state_op(DOC_IMAGE_FAILED, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, doc_id, (uint32_t)i, 0, 0)
                == NONE_U32_WORD &&
            hokka_doc_state_op(DOC_IMAGE_IMG_ID, doc_id, (uint32_t)i, 0, 0) != 0) {
            sum += 1;
        }
    }
    return sum;
}

// Owned img_id-gated count by per-record scan -
// partition complement of op 345 inside op 243
// (op 243 == op 345 + this scan).
static uint64_t own_id_nogate_scan(uint32_t doc_id) {
    uint64_t n = hokka_doc_state_op(DOC_IMAGE_COUNT, doc_id, 0, 0, 0);
    uint64_t sum = 0;
    for (uint64_t i = 0; i < n; i++) {
        if (hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, doc_id, (uint32_t)i, 0, 0)
                != NONE_U32_WORD &&
            hokka_doc_state_op(DOC_IMAGE_IMG_ID, doc_id, (uint32_t)i, 0, 0) != 0) {
            sum += 1;
        }
    }
    return sum;
}

"""
s = s[:start] + scans + s[end:]

# body remap: target define + scans + variable names, in body only
hdr_end2 = s.index("#include <stdint.h>")
head, body = s[:hdr_end2], s[hdr_end2:]
body = body.replace("unfailed_own_id_nogate_scan", "unfailed_bg_id_nogate_scan")
body = body.replace("failed_own_id_nogate_scan", "failed_bg_id_nogate_scan")
body = body.replace("own_id_nogate_scan(DOC_PAGE) ==\n                  hokka_doc_state_op(DOC_IMAGE_ID_COUNT", "bg_id_nogate_scan(DOC_PAGE) ==\n                  hokka_doc_state_op(DOC_IMAGE_ID_COUNT")
body = body.replace("page_own_id_nogate", "page_bg_id_nogate").replace("chrome_own_id_nogate", "chrome_bg_id_nogate")
body = body.replace("DOC_IMAGE_OWNED_ID_COUNT", "DOC_IMAGE_BG_ID_COUNT")
body = body.replace(" op 342", " op 345").replace("op342", "op345")
# inside-parent legs: owned-count parent (291) -> background-count parent (288)
body = body.replace("<=                                              hokka_doc_state_op(DOC_IMAGE_OWNED_COUNT", "<= hokka_doc_state_op(DOC_IMAGE_BG_COUNT")
body = body.replace("hokka_doc_state_op(DOC_IMAGE_OWNED_COUNT, DOC_PAGE, 0, 0, 0) &&\n              hokka_doc_state_op(DOC_IMAGE_BG_ID_COUNT, DOC_PAGE, 0, 0, 0) <=\n                  hokka_doc_state_op(DOC_IMAGE_OWNED_COUNT, DOC_PAGE, 0, 0, 0) &&",
                    "hokka_doc_state_op(DOC_IMAGE_OWNED_COUNT, DOC_PAGE, 0, 0, 0) &&\n              hokka_doc_state_op(DOC_IMAGE_BG_ID_COUNT, DOC_PAGE, 0, 0, 0) <=\n                  hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) &&")
body = body.replace("hokka_doc_state_op(DOC_IMAGE_OWNED_COUNT, DOC_CHROME, 0, 0, 0) &&\n              hokka_doc_state_op(DOC_IMAGE_BG_ID_COUNT, DOC_CHROME, 0, 0, 0) <=\n                  hokka_doc_state_op(DOC_IMAGE_OWNED_COUNT, DOC_CHROME, 0, 0, 0) &&",
                    "hokka_doc_state_op(DOC_IMAGE_OWNED_COUNT, DOC_CHROME, 0, 0, 0) &&\n              hokka_doc_state_op(DOC_IMAGE_BG_ID_COUNT, DOC_CHROME, 0, 0, 0) <=\n                  hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_CHROME, 0, 0, 0) &&")
body = body.replace("// partition complement of op 345 inside op 243\n// (op 243 == op 345 + this scan).\nstatic uint64_t bg_id_nogate_scan", "// partition complement of op 345 inside op 243\n// (op 243 == op 345 + this scan).\nstatic uint64_t own_id_nogate_scan")
body = body.replace("#define DOC_IMAGE_BG_ID_COUNT 342u", "#define DOC_IMAGE_OWNED_ID_COUNT 342u")
s = head + body
(ROOT / "judges/multidoc/bgidcnt_route_doc_test.c").write_text(s)
print("stage1 done", "345u" in s, "DOC_IMAGE_BG_ID_COUNT 345u" in s, "<= DOC_IMAGE_BG_COUNT" in s or "DOC_IMAGE_BG_COUNT, DOC_PAGE" in s)
print("leftover OWNED_ID_COUNT target refs:", s.count("DOC_IMAGE_OWNED_ID_COUNT, DOC_PAGE"), s.count("DOC_IMAGE_OWNED_ID_COUNT, DOC_CHROME"))
