#!/usr/bin/env python3
"""Batch229 judge: transpose batch226 fbgidcnt (FAILED background img_id-gated
COUNT op348) -> fownidcnt (FAILED OWNED img_id-gated COUNT op351).
Same stamp sequence. Target: dom_dense!=NONE_U32 AND img_id!=0 AND failed!=0,
NO dims term. Parent op342 (plain owned id count): partition
op342 == unfailed-owned-id scan + op351. Inside op342/op291, >= op333 (dims).
Values from derive-batch229-failedowncount.py (70 rows 0 bad; op291/op333 checked).
"""
import pathlib
ROOT = pathlib.Path.cwd()
s = (ROOT / "judges/multidoc/fbgidcnt_route_doc_test.c").read_text()

hdr_end = s.index("#include <stdint.h>")
header = """// ============================================================================
// fownidcnt_route_doc_test.c - the per-document FAILED OWNED
//            image IMG_ID-GATED COUNT resolves in the named
//            document (batch 229)
// ============================================================================
//
// WHY
//   Op 342 (batch 220) counts the owned records with a
//   nonzero img_id with NO failed term and NO dims gate,
//   op 333 (batch 211) counts the failed owned records
//   at BOTH dims that ALSO carry a nonzero img_id, op 315
//   (batch 193) counts the failed owned records at BOTH
//   dims without the img_id split, op 291 (batch 166) counts
//   the owned records with NO img_id split and NO dims
//   gate, op 222 counts the failed adopted records with an
//   img_id without the owner split, op 348 (batch 226) counts
//   the failed background records with a nonzero img_id
//   with NO dims gate, but no aggregate counts
//   the FAILED OWNED records that carry a nonzero
//   img_id with NO dims gate - the failed twin of
//   `owned_id_image_count` op 342 (batch 220) on the
//   failed term, exactly as `failed_background_id_image_count`
//   op 348 (batch 226) twins `background_id_image_count`
//   op 345 (batch 223) on the failed term and this count
//   twins op 342 on the failed term - the failed owned
//   img_id-gated family member; it partitions op 342's failed
//   slice (with the unfailed scan complement) and sits inside
//   op 291. A host auditing failed owned resources could
//   not count how many failed owned records stand with
//   an identity without per-record op-112/117/118 scans. This
//   count resolves op 342 == unfailed-owned-id scan +
//   op 351 on EVERY stamp (pinned 0==0+0 fresh, 1==1+0 at the
//   owned adopted stamp, 2==1+1 with the owned record itself
//   stamp-failed at img 9, 2==1+1 with the background record
//   failed at img 0 - the owner gate drops the background
//   record here while op 312 counts it, 2==1+1 with the
//   background record adopted at img 77 - the failed gate
//   drops the background record here while op 324 counts it,
//   2==1+1 with the background record adopted at img 0 - the
//   img_id gate drops the background record here while op 306
//   still counts it, 2==1+1 with the background record failed
//   at img 77, 2==1+1 at every bg zero-dims stamp - the bg
//   stamps there all stand at img_id 0, 2==0+2 with the owned
//   idx0 record stamp-failed at dec_w 0 / nat_w 0 beside the
//   surviving failed owned record, 1==0+1 with that record
//   re-stamped failed at img_id 0 while op 309 still counts 2,
//   1==0+1 in chrome with the failed owned record beside the
//   background record failed at img 5, 1==0+1 in chrome with
//   the background record adopted at img 5). Op 351 also
//   sits inside op 342 (every counted record carries an img_id
//   and is an owned record): pinned 1<=1 at the owned-failed
//   stamp, 2<=2 at the both-failed stamp, 0<=0 fresh, 1<=1 in
//   chrome; and inside op 291 (every counted record is an owned
//   record): pinned 1<=2 at the owned-failed stamp, 2<=2 at the
//   both-failed stamps, 0<=2 fresh, 1<=1 in chrome.
//   Pure, keyed by nothing.
//
// WHAT
//   The figure rides the batch-16 numeric document-state
//   multiplex as one new op (no new export, no widening of any
//   pinned op, no signature change), keyed by nothing
//   (arg1/arg2/arg_bytes unused - the op-92/op-190 precedent):
//       numeric op 351 -> the FAILED OWNED img_id-gated
//                         COUNT of the document `doc_id` names
//                         (records with
//                         dom_dense != NONE_U32 AND img_id != 0
//                         AND failed != 0
//                         - NO nat/dec terms -
//                         the failed twin of
//                         `owned_id_image_count`
//                         op 342 (batch 220) on the failed term,
//                         exactly as
//                         `failed_background_id_image_count`
//                         op 348 (batch 226) twins
//                         `background_id_image_count`
//                         op 345 (batch 223) on the failed term
//                         and this count twins op 342 on the
//                         failed term; this count partitions
//                         op 342's failed slice with its
//                         unfailed complement)
//   Numeric op 351 is the next free slot after numeric op 350
//   (failed background img_id-gated decoded bytes, batch 228); numeric
//   ops 0-350 keep their exact semantics.
//   Loads disjoint fixtures side by side (page: <style> bg +
//   two <img> - three records, the last ownerless; chrome:
//   <style> bg + one <img> - two records, the last ownerless),
//   then requires, from EITHER selection, on every stamp:
//   op 342 read as the plain owned parent, per-record op
//   112 pinning the img_id word on the owned record,
//   per-record op 117 pinning the failed word, per-record op
//   118 pinning the owner word on the owned record only,
//   companion aggregates pinned (op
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
//   bytes, op 344 owned img_id-gated decoded bytes, op 345
//   background img_id-gated count, op 346 background
//   img_id-gated natural bytes, op 347 background
//   img_id-gated decoded bytes, op 348 failed background
//   img_id-gated count (count companion), op 243 with-img_id count,
//   op 211 failed count),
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
body = s[hdr_end:]

# Defines: replace target define, add parent/companion defines near it.
body = body.replace(
"""// Batch-226 FAILED BACKGROUND img_id-gated COUNT (no dims term).
#define DOC_IMAGE_FAILED_BG_ID_COUNT 348u""",
"""// Batch-226 failed background img_id-gated count (background companion).
#define DOC_IMAGE_FAILED_BG_ID_COUNT 348u
// Batch-349 failed background img_id-gated natural bytes (companion).
#define DOC_IMAGE_FAILED_BG_ID_NAT_BYTES 349u
// Batch-350 failed background img_id-gated decoded bytes (companion).
#define DOC_IMAGE_FAILED_BG_ID_DEC_BYTES 350u
// Batch-229 FAILED OWNED img_id-gated COUNT (no dims term).
#define DOC_IMAGE_FAILED_OWNED_ID_COUNT 351u""")

# Also add missing defines used: OWNED_ID_NAT_BYTES 343, BG_ID_NAT/DEC 346/347 if absent
for old, new in [
 ("// Batch-222 owned img_id-gated decoded bytes (partition complement).\n#define DOC_IMAGE_OWNED_ID_DEC_BYTES 344u",
  "// Batch-221 owned img_id-gated natural bytes (plain parent companion).\n#define DOC_IMAGE_OWNED_ID_NAT_BYTES 343u\n// Batch-222 owned img_id-gated decoded bytes (partition complement).\n#define DOC_IMAGE_OWNED_ID_DEC_BYTES 344u"),
]:
    if old in body and new.split("\n")[0] not in body:
        body = body.replace(old, new)

# Fixtures 226 -> 229 (same length)
body = body.replace("page-bgx226", "page-bgx229").replace("chrome-bgx226", "chrome-bgx229")
body = body.replace("bgx226.png", "bgx229.png").replace("page226.png", "page229.png")
body = body.replace("page2-226.png", "page2-229.png").replace("cbgx226.png", "cbgx229.png")
body = body.replace("chrome226.png", "chrome229.png")

# Scan helpers: repoint failed/unfailed/bg scans to failed-owned family.
old_scans = body[body.index("// Failed background img_id-gated count by per-record scan"):body.index("int main(int argc, char **argv) {")]
new_scans = """// Failed owned img_id-gated count by per-record scan -
// cross-check of op 351. (partition: op 342 ==
// unfailed_own_id_nogate_scan + op 351).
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

// Unfailed owned img_id-gated count by per-record
// scan - partition complement (op 342 == this scan + op 351).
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

// Owned img_id-gated count by per-record scan -
// plain parent cross-check (op 342 == op 351 + unfailed twin).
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

// Background img_id-gated count by per-record scan -
// partition complement of op 351 inside op 243
// (op 243 == op 351 + this scan + unfailed-owned scan... pinned via
// op 243 == own scan + bg scan in sec9).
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
body = body.replace(old_scans, new_scans)

def rep(a, b):
    global body
    if a not in body:
        print("MISSING:", a[:90])
    body = body.replace(a, b)

# Global token swaps for target/parent/scans (companions kept as BG defines where still referenced).
# Order matters: specific first.
rep("DOC_IMAGE_FAILED_BG_ID_COUNT", "DOC_IMAGE_FAILED_OWNED_ID_COUNT")
rep("failed_bg_id_nogate_scan", "failed_own_id_nogate_scan")
rep("unfailed_bg_id_nogate_scan", "unfailed_own_id_nogate_scan")

out = header + body
(ROOT / "judges/multidoc/fownidcnt_route_doc_test.c").write_text(out)
print("wrote", len(out))
