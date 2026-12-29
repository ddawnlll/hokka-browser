#!/usr/bin/env python3
"""Batch220 judge stage 1: transpose batch219 ownidbothdb (dec bytes op341)
-> ownidcnt (plain owned img_id-gated COUNT op342, no dims term).
Same fixtures + same 34-stamp sequence (probe-batch211, titles own220 same
length as own219 so fresh cores 1593/1498 hold).
Target values (derive-batch220-count.py, 70 rows 0 bad; op243 col checked):
fresh 0/0; idx0 adopted 1; idx1 failed 2; bg stamps hold 2; ALL zero-dims
stamps hold 2 (no dims term - separation from op339 which falls to 1);
rec0 failed img7 2; rec0 failed img0 1; chrome 1.
New separation legs appended in stage 2 (final sec9): bg zero-dims stamps
with img77 (op306 falls, op342 holds 2), owned zero-dims pins op339==1.
Scan partition: op342 == unfailed_own_id_nogate_scan + failed_own_id_nogate_scan
(plain owned counts at the failed split; no plain failed/unfailed owned-id
nogate ops exist yet). Inside parent: op291 owned count (op342 <= op291).
"""
import pathlib
ROOT = pathlib.Path.cwd()
s = (ROOT / "judges/multidoc/ownidbothdb_route_doc_test.c").read_text()
hdr_end = s.index("#include <stdint.h>")
header = """// ============================================================================
// ownidcnt_route_doc_test.c - the per-document OWNED image
//            IMG_ID-GATED COUNT resolves in the named
//            document (batch 220)
// ============================================================================
//
// WHY
//   Op 339 (batch 217) counts the owned records at BOTH dims
//   that ALSO carry a nonzero img_id with NO failed term, op
//   291 (batch 169) counts the owned records with NO img_id
//   split and NO dims gate, op 243 (batch 121) counts every
//   record with a nonzero img_id without the owner split, op
//   270 counts the unfailed adopted records with an img_id
//   without the owner split, op 222 counts the failed adopted
//   records with an img_id without the owner split, op 306
//   (batch 184) counts the background records at BOTH dims
//   without the img_id split, op 288 counts the ownerless
//   records without a dims or img_id gate, but no aggregate
//   counts the OWNED records that carry a nonzero img_id
//   with NO failed term and NO dims gate - the count twin
//   of `owned_id_both_image_count` op 339 (batch 217) on the
//   dims gate, exactly as `id_image_count` op 243 (batch
//   121) twins `id_natural_image_count` op 285 (batch 163) on
//   the charge and this count twins op 243 on the owner term
//   - the plain owned img_id-gated family count; it also
//   partitions op 243's owned slice (with the background
//   complement) and op 291's img_id slice. A host auditing
//   owned resources could not count how many owned records
//   stand adopted without per-record op-112/118 scans. This
//   count resolves op 342 == unfailed-owned-id scan +
//   failed-owned-id scan on EVERY stamp (pinned 0==0+0
//   fresh, 1==1+0 at the owned adopted stamp, 2==1+1 with
//   the owned record itself stamp-failed at img 9,
//   2==1+1 with the background record failed at img 0 -
//   the owner gate drops the background record here while
//   op 306 still counts it and op 314 weighs it at 24,
//   2==1+1 with the background record adopted not-failed
//   at img 77 - the owner gate holds it out here while op
//   324 counts it, 2==1+1 at every zero-dims stamp - the
//   dims gate drops nothing here while op 339 falls to 1,
//   2==0+2 with the second owned record stamp-failed at
//   img 7, 1==0+1 with that record re-stamped failed at
//   img_id 0 - the img_id gate drops it here while op 309
//   still counts 2, 1==0+1 in chrome with the failed owned
//   record beside the background record failed/adopted at
//   img 5). Op 342 also sits inside op 291 (every counted
//   record is an owned record): pinned 1<=2 at the owned
//   adopted stamp, 2<=2 at the owned-failed stamps, 1<=2 at
//   the owned img_id-0 stamp, 0<=2 fresh, 1<=1 in chrome.
//   Pure, keyed by nothing.
//
// WHAT
//   The figure rides the batch-16 numeric document-state
//   multiplex as one new op (no new export, no widening of any
//   pinned op, no signature change), keyed by nothing
//   (arg1/arg2/arg_bytes unused - the op-92/op-190 precedent):
//       numeric op 342 -> the OWNED img_id-gated COUNT of
//                         the document `doc_id` names
//                         (records with
//                         dom_dense != NONE_U32 AND img_id != 0
//                         - NO nat/dec terms - NO failed term -
//                         the count twin of
//                         `owned_id_both_image_count`
//                         op 339 (batch 217) on the dims gate,
//                         exactly as
//                         `id_image_count` op 243 (batch 121)
//                         twins `id_natural_image_count`
//                         op 285 (batch 163) on the charge and
//                         this count twins op 243 on the
//                         owner term; this count partitions
//                         op 243's owned slice with its
//                         background complement)
//   Numeric op 342 is the next free slot after numeric op 341
//   (owned img_id+both-gated decoded bytes, batch 219);
//   numeric ops 0-341 keep their exact semantics.
//   Loads disjoint fixtures side by side (page: <style> bg +
//   two <img> - three records, the last ownerless; chrome:
//   <style> bg + one <img> - two records, the last ownerless),
//   then requires, from EITHER selection, on every stamp:
//   op 291 read as the owned-count parent, per-record op
//   112 pinning the img_id word on the owned record,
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
//   ownerless decoded bytes, op 291 owned count, op
//   232/233/234 failed both-gated trio, op 312/313/314 failed
//   background both-gated trio, op 315/316/317 failed owned
//   both-gated trio, op 330/331/332 failed background
//   img_id+both-gated trio, op 333 failed owned
//   img_id+both-gated count, op 334 failed owned
//   img_id+both-gated natural bytes, op 335 failed owned
//   img_id+both-gated decoded bytes, op 336 background
//   img_id+both-gated count, op 337 background
//   img_id+both-gated natural bytes, op 338 background
//   img_id+both-gated decoded bytes, op 339 owned
//   img_id+both-gated count, op 340 owned
//   img_id+both-gated natural bytes, op 341 owned
//   img_id+both-gated decoded bytes, op 243 with-img_id
//   count, op 211 failed count),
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
s = s.replace("ownidbothdb_route_doc_test.c", "ownidcnt_route_doc_test.c")
s = s.replace("ownidbothdb", "ownidcnt")
for a, b in [("own219", "own220"), ("page219.png", "page220.png"),
             ("page2-219.png", "page2-220.png"), ("chrome219.png", "chrome220.png")]:
    assert a in s, a
    s = s.replace(a, b)
# define 342 after 341
s = s.replace("""// Batch-219 owned img_id+both-gated DECODED BYTES (plain, NO failed term).
#define DOC_IMAGE_OWNED_ID_BOTH_DEC_BYTES 341u""",
"""// Batch-219 owned img_id+both-gated decoded bytes.
#define DOC_IMAGE_OWNED_ID_BOTH_DEC_BYTES 341u
// Batch-220 owned img_id-gated COUNT (plain, NO failed/dims term).
#define DOC_IMAGE_OWNED_ID_COUNT 342u
// Batch-121 with-img_id count (op 243, partition parent).
#define DOC_IMAGE_ID_COUNT 243u""")
assert "342u" in s and "DOC_IMAGE_ID_COUNT 243u" in s
# wholesale scans: count charge, no dims terms; partition = unfailed/failed owned-id scans
start = s.index("// Owned img_id+both-gated decoded bytes by per-record")
end = s.index("int main(int argc, char **argv) {", start)
scans = """// Owned img_id-gated count by per-record scan -
// cross-check of op 342. (partition: op 342 ==
// unfailed_own_id_nogate_scan + failed_own_id_nogate_scan).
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

// Unfailed owned img_id-gated count by per-record scan -
// partition twin (op 342 == this scan + failed twin).
static uint64_t unfailed_own_id_nogate_scan(uint32_t doc_id) {
    uint64_t n = hokka_doc_state_op(DOC_IMAGE_COUNT, doc_id, 0, 0, 0);
    uint64_t sum = 0;
    for (uint64_t i = 0; i < n; i++) {
        if (hokka_doc_state_op(DOC_IMAGE_FAILED, doc_id, (uint32_t)i, 0, 0) == 0 &&
            hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, doc_id, (uint32_t)i, 0, 0)
                != NONE_U32_WORD &&
            hokka_doc_state_op(DOC_IMAGE_IMG_ID, doc_id, (uint32_t)i, 0, 0) != 0) {
            sum += 1;
        }
    }
    return sum;
}

// Failed owned img_id-gated count by per-record scan -
// partition twin (op 342 == unfailed twin + this scan).
static uint64_t failed_own_id_nogate_scan(uint32_t doc_id) {
    uint64_t n = hokka_doc_state_op(DOC_IMAGE_COUNT, doc_id, 0, 0, 0);
    uint64_t sum = 0;
    for (uint64_t i = 0; i < n; i++) {
        if (hokka_doc_state_op(DOC_IMAGE_FAILED, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, doc_id, (uint32_t)i, 0, 0)
                != NONE_U32_WORD &&
            hokka_doc_state_op(DOC_IMAGE_IMG_ID, doc_id, (uint32_t)i, 0, 0) != 0) {
            sum += 1;
        }
    }
    return sum;
}

// Background img_id-gated count by per-record scan -
// partition complement of op 342 inside op 243
// (op 243 == op 342 + this scan).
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

"""
s = s[:start] + scans + s[end:]
# target identifiers: DEC_BYTES (341) -> COUNT (342) everywhere in body, then restore companion
s = s.replace("DOC_IMAGE_OWNED_ID_BOTH_DEC_BYTES", "DOC_IMAGE_OWNED_ID_COUNT")
s = s.replace("own_id_both_dec_scan", "own_id_nogate_scan")
s = s.replace("unfailed_own_id_both_dec_scan", "unfailed_own_id_nogate_scan")
s = s.replace("failed_own_id_both_dec_scan", "failed_own_id_nogate_scan")
s = s.replace("page_own_id_both_dec", "page_own_id_nogate")
s = s.replace("chrome_own_id_both_dec", "chrome_own_id_nogate")
s = s.replace("op 341", "op 342")
# partition expressions: unfailed(329 DEC)/failed(335 DEC) -> scans; restore 341 define name
s = s.replace("""hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE, 0, 0, 0) ==
                  hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) +
                      hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) &&""",
"""hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE, 0, 0, 0) ==
                  unfailed_own_id_nogate_scan(DOC_PAGE) +
                      failed_own_id_nogate_scan(DOC_PAGE) &&""")
s = s.replace("""hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_CHROME, 0, 0, 0) ==
                  hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) +
                      hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) &&""",
"""hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_CHROME, 0, 0, 0) ==
                  unfailed_own_id_nogate_scan(DOC_CHROME) +
                      failed_own_id_nogate_scan(DOC_CHROME) &&""")
# restore companion defines renamed above
s = s.replace("#define DOC_IMAGE_OWNED_ID_COUNT 341u", "#define DOC_IMAGE_OWNED_ID_BOTH_DEC_BYTES 341u")
(ROOT / "judges/multidoc/ownidcnt_route_doc_test.c").write_text(s)
print("stage1 done")
print("342 define:", "#define DOC_IMAGE_OWNED_ID_COUNT 342u" in s,
      "341 define:", "#define DOC_IMAGE_OWNED_ID_BOTH_DEC_BYTES 341u" in s)
