#!/usr/bin/env python3
"""Batch230 judge: transpose batch229 fownidcnt (FAILED OWNED img_id-gated
COUNT op351) -> fownidnatb (FAILED OWNED img_id-gated NATURAL BYTES op352).
Same stamp sequence. Target: dom_dense!=NONE_U32 AND img_id!=0 AND failed!=0,
charge nat_w*nat_h*4, NO dec term and NO dims gate.
Parent op343 (plain owned id natural): partition
op343 == unfailed-owned-id natural scan + op352. Inside op343/op292, >= op334
(dims). Companion: op351 count (failed-owned id count).
Per-stamp target values (probe-derived, derive-batch230-failednatown.py):
fresh 0; owned-adopted 0; owned-failed idx1 (5x5) 100; bg stamps 100 still;
idx0-failed-dec0 900; idx0-adopted-dec0/decH0 100; idx0-failed-nat0 100
(nat product 0 + idx1 100); idx1-failed-dec0/decH0 100 (no dec term);
idx1-failed-nat0/natH0 0 (nat product); both-failed 900; img0-failed 100;
restored3 100; chrome failed owned (4x4) 64; chrome bg-adopted 64 still.
Sec9 transposed: all legs target=100 (idx1 failed owned survives) except
none - bg legs never count (owner gate), owned idx0 adopted legs never count
(failed gate); <= op343 (nat parent) replaces <= op342/op291/op288.
Values from derive-batch230-failednatown.py (70 rows 0 bad; op292/op334/op316 cross-checked).
"""
import pathlib, re
ROOT = pathlib.Path.cwd()
s = (ROOT / "judges/multidoc/fownidcnt_route_doc_test.c").read_text()

hdr_end = s.index("#include <stdint.h>")
header = """// ============================================================================
// fownidnatb_route_doc_test.c - the per-document FAILED OWNED
//            image IMG_ID-GATED NATURAL BYTES resolves in the named
//            document (batch 230)
// ============================================================================
//
// WHY
//   Op 343 (batch 221) charges the owned records with a
//   nonzero img_id with NO failed term and NO dims gate,
//   op 334 (batch 212) charges the failed owned records
//   at BOTH dims that ALSO carry a nonzero img_id, op 316
//   (batch 194) charges the failed owned records at BOTH
//   dims without the img_id split, op 292 charges the
//   owned records without the img_id split and NO dims
//   gate, op 228 charges the failed adopted records with an
//   img_id without the owner split, op 349 (batch 227) charges
//   the failed background records with a nonzero img_id
//   with NO dims gate (natural charge), op 351 (batch 229)
//   counts the failed owned records with a nonzero img_id
//   with NO dims gate, but no aggregate charges
//   the FAILED OWNED records that carry a nonzero
//   img_id with NO dims gate - the natural-bytes twin of
//   `failed_owned_id_image_count` op 351 (batch 229) on the
//   charge, exactly as `owned_id_natural_image_bytes`
//   op 343 (batch 221) twins `owned_id_image_count`
//   op 342 (batch 220) on the charge and this charge
//   twins op 343 on the failed term - the failed owned
//   img_id-gated family natural member; it partitions op
//   343's failed slice (with the unfailed scan complement)
//   and sits inside op 292. A host auditing the natural
//   bytes of failed owned resources could not charge
//   how many failed owned records stand with an identity
//   without per-record op-112/113/114/117/118 scans. This
//   charge resolves op 343 == unfailed-owned-id natural
//   scan + op 352 on EVERY stamp (pinned 0==0+0 fresh,
//   800==800+0 at the owned adopted stamp, 900==800+100
//   with the owned record itself stamp-failed at img 9 -
//   the failed gate drops the adopted record here while
//   op 343 holds at 900, 900==800+100 with the background
//   record failed at img 0 - the owner gate drops the
//   background record here while op 313 charges it,
//   900==800+100 with the background record adopted at
//   img 77 - the failed gate drops the background record
//   here while op 325 charges it, 900==800+100 with the
//   background record adopted at img 0 - the img_id gate
//   drops the background record here while op 322 charges
//   it, 900==800+100 with the background record failed at
//   img 77, 900==800+100 at every bg zero-dims stamp - the
//   bg stamps there all stand at img_id 0, 900==0+900 with
//   the owned idx0 record itself stamp-failed at dec_w 0
//   beside the surviving failed owned record - no dec
//   term drops nothing here while op 334 falls to 100,
//   100==0+100 with that record re-stamped failed at
//   img_id 0 while op 292 still charges 900, 64==0+64 in
//   chrome with the failed owned record beside the
//   background record failed at img 5, 64==0+64 in chrome
//   with the background record adopted at img 5). Op 352
//   also sits inside op 343 (every charged record carries
//   an img_id and is an owned record): pinned 100<=900 at
//   the owned-failed stamp, 900<=900 at the both-failed
//   stamp, 0<=0 fresh, 64<=64 in chrome; and inside op 292
//   (every charged record is an owned record): pinned
//   100<=900 at the owned-failed stamp, 900<=900 at the
//   both-failed stamps, 0<=0 fresh, 64<=64 in chrome.
//   Pure, keyed by nothing.
//
// WHAT
//   The figure rides the batch-16 numeric document-state
//   multiplex as one new op (no new export, no widening of any
//   pinned op, no signature change), keyed by nothing
//   (arg1/arg2/arg_bytes unused - the op-92/op-190 precedent):
//       numeric op 352 -> the FAILED OWNED img_id-gated
//                         NATURAL BYTES of the document
//                         `doc_id` names (records with
//                         dom_dense != NONE_U32 AND img_id != 0
//                         AND failed != 0, each charging
//                         nat_w*nat_h*4
//                         - NO dec/dims terms -
//                         the failed twin of
//                         `owned_id_natural_image_bytes`
//                         op 343 (batch 221) on the failed term,
//                         exactly as
//                         `failed_background_id_natural_image_bytes`
//                         op 349 (batch 227) twins
//                         `background_id_natural_image_bytes`
//                         op 346 (batch 224) on the failed
//                         term and this charge twins op 343
//                         on the failed term; this charge
//                         partitions op 343's failed slice
//                         with its unfailed complement)
//   Numeric op 352 is the next free slot after numeric op 351
//   (failed owned img_id-gated count, batch 229); numeric
//   ops 0-351 keep their exact semantics.
//   Loads disjoint fixtures side by side (page: <style> bg +
//   two <img> - three records, the last ownerless; chrome:
//   <style> bg + one <img> - two records, the last ownerless),
//   then requires, from EITHER selection, on every stamp:
//   op 343 read as the plain owned parent, per-record op
//   112 pinning the img_id word on the owned record,
//   per-record op 113/114 pinning the nat words, per-record
//   op 117 pinning the failed word, per-record op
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
//   img_id-gated count, op 349 failed background
//   img_id-gated natural bytes, op 350 failed background
//   img_id-gated decoded bytes, op 351 failed owned
//   img_id-gated count (count companion), op 243 with-img_id count,
//   op 244 with-img_id natural bytes, op 211 failed
//   count),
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

body = body.replace(
"""// Batch-229 FAILED OWNED img_id-gated COUNT (no dims term).
#define DOC_IMAGE_FAILED_OWNED_ID_COUNT 351u""",
"""// Batch-229 failed owned img_id-gated count (count companion).
#define DOC_IMAGE_FAILED_OWNED_ID_COUNT 351u
// Batch-230 FAILED OWNED img_id-gated NATURAL BYTES (no dims term).
#define DOC_IMAGE_FAILED_OWNED_ID_NAT_BYTES 352u
// Batch-170 owned natural bytes (op 292, inside parent).
#define DOC_IMAGE_OWNED_NAT_BYTES 292u
// Batch-122 with-img_id natural bytes (op 244, partition parent).
#define DOC_IMAGE_ID_NAT_BYTES 244u""")
assert "DOC_IMAGE_FAILED_OWNED_ID_NAT_BYTES 352u" in body

for a, b in [("page-bgx229", "page-bgx230"), ("chrome-bgx229", "chrome-bgx230"),
             ("bgx229", "bgx230"), ("cbgx230", "cbgx230"),
             ("page229.png", "page230.png"),
             ("page2-229.png", "page2-230.png"),
             ("chrome229.png", "chrome230.png")]:
    assert a in body, a
    body = body.replace(a, b)

start = body.index("// Failed owned img_id-gated count by per-record scan -")
end = body.index("int main(int argc, char **argv) {", start)
scans = """// Failed owned img_id-gated natural bytes by per-record
// scan - cross-check of op 352. (partition: op 343 ==
// unfailed_own_id_nat_scan + op 352).
static uint64_t failed_own_id_nat_scan(uint32_t doc_id) {
    uint64_t n = hokka_doc_state_op(DOC_IMAGE_COUNT, doc_id, 0, 0, 0);
    uint64_t sum = 0;
    for (uint64_t i = 0; i < n; i++) {
        if (hokka_doc_state_op(DOC_IMAGE_FAILED, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, doc_id, (uint32_t)i, 0, 0)
                != NONE_U32_WORD &&
            hokka_doc_state_op(DOC_IMAGE_IMG_ID, doc_id, (uint32_t)i, 0, 0) != 0) {
            sum += hokka_doc_state_op(DOC_IMAGE_NAT_W, doc_id, (uint32_t)i, 0, 0) *
                   hokka_doc_state_op(DOC_IMAGE_NAT_H, doc_id, (uint32_t)i, 0, 0) * 4ULL;
        }
    }
    return sum;
}

// Unfailed owned img_id-gated natural bytes by
// per-record scan - partition complement (op 343 ==
// this scan + op 352).
static uint64_t unfailed_own_id_nat_scan(uint32_t doc_id) {
    uint64_t n = hokka_doc_state_op(DOC_IMAGE_COUNT, doc_id, 0, 0, 0);
    uint64_t sum = 0;
    for (uint64_t i = 0; i < n; i++) {
        if (hokka_doc_state_op(DOC_IMAGE_FAILED, doc_id, (uint32_t)i, 0, 0) == 0 &&
            hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, doc_id, (uint32_t)i, 0, 0)
                != NONE_U32_WORD &&
            hokka_doc_state_op(DOC_IMAGE_IMG_ID, doc_id, (uint32_t)i, 0, 0) != 0) {
            sum += hokka_doc_state_op(DOC_IMAGE_NAT_W, doc_id, (uint32_t)i, 0, 0) *
                   hokka_doc_state_op(DOC_IMAGE_NAT_H, doc_id, (uint32_t)i, 0, 0) * 4ULL;
        }
    }
    return sum;
}

// Owned img_id-gated natural bytes by per-record scan -
// plain parent cross-check (op 343 == op 352 + unfailed twin).
static uint64_t own_id_nat_scan(uint32_t doc_id) {
    uint64_t n = hokka_doc_state_op(DOC_IMAGE_COUNT, doc_id, 0, 0, 0);
    uint64_t sum = 0;
    for (uint64_t i = 0; i < n; i++) {
        if (hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, doc_id, (uint32_t)i, 0, 0)
                != NONE_U32_WORD &&
            hokka_doc_state_op(DOC_IMAGE_IMG_ID, doc_id, (uint32_t)i, 0, 0) != 0) {
            sum += hokka_doc_state_op(DOC_IMAGE_NAT_W, doc_id, (uint32_t)i, 0, 0) *
                   hokka_doc_state_op(DOC_IMAGE_NAT_H, doc_id, (uint32_t)i, 0, 0) * 4ULL;
        }
    }
    return sum;
}

// Background img_id-gated natural bytes by per-record scan -
// partition complement of op 352 inside op 244
// (op 244 == op 343 + this scan).
static uint64_t bg_id_nat_scan(uint32_t doc_id) {
    uint64_t n = hokka_doc_state_op(DOC_IMAGE_COUNT, doc_id, 0, 0, 0);
    uint64_t sum = 0;
    for (uint64_t i = 0; i < n; i++) {
        if (hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, doc_id, (uint32_t)i, 0, 0)
                == NONE_U32_WORD &&
            hokka_doc_state_op(DOC_IMAGE_IMG_ID, doc_id, (uint32_t)i, 0, 0) != 0) {
            sum += hokka_doc_state_op(DOC_IMAGE_NAT_W, doc_id, (uint32_t)i, 0, 0) *
                   hokka_doc_state_op(DOC_IMAGE_NAT_H, doc_id, (uint32_t)i, 0, 0) * 4ULL;
        }
    }
    return sum;
}

"""
body = body[:start] + scans + body[end:]

# Remap target: FAILED_OWNED_ID_COUNT -> FAILED_OWNED_ID_NAT_BYTES as TARGET.
# Existing 229 judge uses FAILED_OWNED_ID_COUNT both as target and (in sec9
# parent legs) as plain parent? In transpose: target->352; parent checks that
# read DOC_IMAGE_OWNED_ID_COUNT (342) -> DOC_IMAGE_OWNED_ID_NAT_BYTES (343).
body = body.replace("DOC_IMAGE_FAILED_OWNED_ID_COUNT", "DOC_IMAGE_FAILED_OWNED_ID_NAT_BYTES")
body = body.replace("DOC_IMAGE_OWNED_ID_COUNT", "DOC_IMAGE_OWNED_ID_NAT_BYTES")
body = body.replace("_nogate_scan(", "_nat_scan(")
body = body.replace("failed_own_id_nogate", "failed_own_id_nat")
body = body.replace("unfailed_own_id_nogate", "unfailed_own_id_nat")
body = body.replace("own_id_nogate", "own_id_nat")
body = body.replace("bg_id_nogate", "bg_id_nat")
body = body.replace(" op 351", " op 352").replace("op351", "op352")
# Parent op342 references -> op343 in text where they name the plain parent.
# Careful: companion op342 counts appear ("op 342 counts 1" in sec3/4 strings,
# pinned companions). Only rewrite parent-role phrases:
body = body.replace("op 342 ==\n// unfailed", "op 343 ==\n// unfailed")
body = body.replace("op 342 == this scan", "op 343 == this scan")
# Inside-parent op292/op244 pins: existing uses OWNED_COUNT <= ; add nat parents via defines later if needed.

s = header + body

# --- per-stamp target value fixes (probe-derived) ---
# Strategy: replace exact pin lines keyed by the preceding stamp_image line.
def pin_after(stamp, doc, old, val):
    global s
    a = f"        stamp_image({stamp});\n        check(hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_NAT_BYTES, DOC_{doc}, 0, 0, 0) == {old} &&"
    b = f"        stamp_image({stamp});\n        check(hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_NAT_BYTES, DOC_{doc}, 0, 0, 0) == {val} &&"
    assert a in s, (stamp, old)
    s = s.replace(a, b, 1)

P = "DOC_PAGE, 2, 1, 0, 9, 1, 2, 3"  # placeholder unused
# Sec4: idx1 owned failed 5x5 -> 100 (229 pin was 1)
pin_after("DOC_PAGE, 1, 1, 9, 5, 5, 3, 7", "PAGE", "1", "100")
# Sec5: bg failed img0 -> still 100 (229 pin 1)
# (first occurrence after sec5 stamp; sec6 restored-failed also 1->100 handled by sequential replaces)
# Sec6 sequence pins (page target): values in order:
seq6 = [("DOC_PAGE, 2, 0, 77, 9, 1, 2, 3", "1", "100"),
        ("DOC_PAGE, 2, 0, 0, 9, 1, 2, 3", "1", "100"),
        ("DOC_PAGE, 2, 0, 77, 9, 1, 2, 3", "1", "100"),
        ("DOC_PAGE, 2, 1, 77, 9, 1, 2, 3", "1", "100"),
        ("DOC_PAGE, 2, 1, 0, 9, 1, 2, 3", "1", "100"),
        ("DOC_PAGE, 2, 1, 0, 9, 1, 0, 3", "1", "100"),
        ("DOC_PAGE, 2, 1, 0, 9, 1, 2, 0", "1", "100"),
        ("DOC_PAGE, 2, 1, 0, 0, 1, 2, 3", "1", "100"),
        ("DOC_PAGE, 2, 1, 0, 9, 0, 2, 3", "1", "100"),
        ("DOC_PAGE, 2, 1, 0, 9, 1, 2, 3", "1", "100"),
        ("DOC_PAGE, 0, 1, 7, 20, 10, 0, 8", "2", "900"),
        ("DOC_PAGE, 0, 0, 7, 20, 10, 5, 0", "1", "100"),
        ("DOC_PAGE, 0, 1, 7, 0, 10, 5, 8", "2", "100"),
        ("DOC_PAGE, 0, 0, 7, 20, 0, 5, 8", "1", "100"),
        ("DOC_PAGE, 1, 1, 9, 5, 5, 0, 7", "1", "100"),
        ("DOC_PAGE, 1, 1, 9, 0, 5, 3, 7", "1", "0"),
        ("DOC_PAGE, 1, 1, 9, 5, 0, 3, 7", "1", "0"),
        ("DOC_PAGE, 1, 1, 9, 5, 5, 3, 0", "1", "100"),
        ("DOC_PAGE, 0, 1, 7, 20, 10, 5, 8", "2", "900"),
        ("DOC_PAGE, 0, 1, 0, 20, 10, 5, 8", "1", "100")]
for stamp, old, val in seq6:
    pin_after(stamp, "PAGE", old, val)

# Sec5 pin (before sec6): patch by unique context - the check right after
# stamp DOC_PAGE, 2, 1, 0, 9, 1, 2, 3 (first occurrence in sec5). Remaining
# first ==1 pins for that stamp in sec6 were just handled in order above;
# sec5 is earlier, so pin_after on it now would hit sec6's already-fixed? No:
# sec5's pin still == 1 and appears FIRST in file. Replace first occurrence.
a5 = "        stamp_image(DOC_PAGE, 2, 1, 0, 9, 1, 2, 3);\n        check(hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 1 &&"
b5 = "        stamp_image(DOC_PAGE, 2, 1, 0, 9, 1, 2, 3);\n        check(hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&"
assert a5 in s
s = s.replace(a5, b5, 1)

# Sec7 chrome: target chrome 1 -> 64 (4x4x4), page still 100 (229 pin 1)
a7 = "        check(hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 1 &&"
assert a7 in s
s = s.replace(a7, "        check(hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64 &&", 1)
# chrome idx1 bg adopted leg pin ==1 -> 64
a7b = "        stamp_image(DOC_CHROME, 1, 0, 5, 6, 3, 2, 1);\n        check(hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 1 &&"
assert a7b in s
s = s.replace(a7b, a7b.replace("== 1 &&", "== 64 &&"), 1)
# page pins inside sec7 checks: == 1 (page) -> 100. Two occurrences.
n_page1 = s.count("hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 1 &&")
print("page ==1 pins before sec7 fix:", n_page1)
s = s.replace("hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 1 &&",
              "hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&")
# Sec8: page_bg_id_nogate == 1 -> 100 ; chrome == 1 -> 64
s = s.replace("check(page_bg_id_nogate == 1 && chrome_bg_id_nogate == 1 &&",
              "check(page_bg_id_nogate == 100 && chrome_bg_id_nogate == 64 &&")

# Sec9 pins: all page target == 1 -> 100 (229 pins 1 everywhere; idx1 failed
# owned survives all sec9 stamps). Remaining ==1 pins are sec9's.
s = s.replace("hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 1 &&",
              "hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&")
# Sec10: chrome == 1 -> 64 (two legs)
s = s.replace("hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 1 &&",
              "hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64 &&")
# Sec7 <= legs: target <= DOC_IMAGE_BG_COUNT -> <= DOC_IMAGE_BG_NAT_BYTES (72)
s = s.replace("hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_NAT_BYTES, DOC_CHROME, 0, 0, 0) <=\n                  hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_CHROME, 0, 0, 0) &&",
              "hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_NAT_BYTES, DOC_CHROME, 0, 0, 0) <=\n                  hokka_doc_state_op(DOC_IMAGE_BG_NAT_BYTES, DOC_CHROME, 0, 0, 0) &&")
# <= DOC_IMAGE_OWNED_COUNT legs -> <= DOC_IMAGE_OWNED_NAT_BYTES (292)
s = s.replace("hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) <=\n                  hokka_doc_state_op(DOC_IMAGE_OWNED_COUNT, DOC_PAGE, 0, 0, 0) &&",
              "hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) <=\n                  hokka_doc_state_op(DOC_IMAGE_OWNED_NAT_BYTES, DOC_PAGE, 0, 0, 0) &&")
# Sec9 <= DOC_IMAGE_OWNED_ID_NAT_BYTES (now 343 parent) is correct as-is (343>=352).
# Partition text fixes: partition equalities now in bytes.
for a, b in [
    ("partition 0==0+0", "partition 0==0+0"),  # fresh/adopted unchanged
]:
    pass

(ROOT / "judges/multidoc/fownidnatb_route_doc_test.c").write_text(s)
print("wrote fownidnatb")
print("target 352 define:", "DOC_IMAGE_FAILED_OWNED_ID_NAT_BYTES 352u" in s)
print("page ==100 pins:", s.count("DOC_IMAGE_FAILED_OWNED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100"))
print("page ==900 pins:", s.count("DOC_IMAGE_FAILED_OWNED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900"))
print("page ==0 pins:", s.count("DOC_IMAGE_FAILED_OWNED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0"))
print("chrome ==64 pins:", s.count("DOC_IMAGE_FAILED_OWNED_ID_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64"))
print("bgx230:", s.count("bgx230"), "bgx229 leftover:", s.count("bgx229"))
print("bare target ==1 leftover:", len(re.findall(r"FAILED_OWNED_ID_NAT_BYTES, DOC_(PAGE|CHROME), 0, 0, 0\) == 1\b", s)))
print("bare target ==2 leftover:", len(re.findall(r"FAILED_OWNED_ID_NAT_BYTES, DOC_(PAGE|CHROME), 0, 0, 0\) == 2\b", s)))
