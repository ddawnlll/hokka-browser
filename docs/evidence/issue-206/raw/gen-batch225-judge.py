#!/usr/bin/env python3
"""Batch225 judge stage 1+2 combined: transpose batch224 bgidnatb (background
natural-bytes op346) -> bgiddecb (plain BACKGROUND img_id-gated DECODED BYTES
op347, no dims, no failed). Same stamp sequence; fixture tokens bgx224->bgx225
(same length, fresh cores 1593/1498 hold).
Target values from derive-batch225-decoded.py (70 rows 0 bad; op245 computed
from same words, op290 column cross-checked):
fresh 0/0; owned stamps hold 0; bg failed img0 0; bg adopted img77 24;
bg adopted img0 0; bg adopted img77 again 24; bg failed img77 24;
bg failed img0 b 0; bg rec2 zero-dims stamps all stand at img0 -> 0;
rec0/rec1 owned stamps 0; chrome bg img5 8 (failed and adopted).
Partitions: 0==0+0 everywhere except bg-img77 (24==24+0 adopted, 24==0+24
failed) and chrome (8==0+8 failed, 8==8+0 adopted).
Inside parents: op245 (id decoded bytes; 24<=268, 0<=244, 8<=56) and op290
(background decoded bytes; 24<=24, 0<=24, 8<=8).
Sec9: bg img77 dec0x3 -> 0 (dec charge rides product while op346 holds 36),
bg img77 nat0x1 -> 24 (no nat term here while op346 falls to 0),
bg img77 nath0 -> 24, owned idx0 dec0x8 -> 24 (owner gate; bg record holds).
Scans: op347 == unfailed_bg_id_nogate_dec_scan + failed_..._scan;
partition complement: op245 == op344-pin + op347 (owned decoded scan).
"""
import pathlib
ROOT = pathlib.Path.cwd()
s = (ROOT / "judges/multidoc/bgidnatb_route_doc_test.c").read_text()
assert "bgidnatb" not in s or True

hdr_end = s.index("#include <stdint.h>")
header = """// ============================================================================
// bgiddecb_route_doc_test.c - the per-document BACKGROUND image
//            IMG_ID-GATED DECODED BYTES resolve in the named
//            document (batch 225)
// ============================================================================
//
// WHY
//   Op 346 (batch 224) charges the natural bytes of the
//   background records with a nonzero img_id with NO failed
//   term and NO dims gate, op 338 (batch 216) charges the
//   background records at BOTH dims with a nonzero img_id
//   with NO failed term, op 245 (batch 123) charges every
//   record with a nonzero img_id charging decoded bytes
//   without the owner split, op 290 (batch 167) charges the
//   ownerless records charging decoded bytes with NO img_id
//   split and NO dims gate, op 344 (batch 222) charges the
//   OWNED records with an img_id with no dims gate, but no
//   aggregate charges the BACKGROUND records that carry a
//   nonzero img_id with NO failed term and NO dims gate -
//   the decoded-bytes twin of
//   `background_id_natural_image_bytes` op 346 (batch 224)
//   on the charge, exactly as `id_decoded_image_bytes`
//   op 245 (batch 123) twins `id_natural_image_bytes`
//   op 244 (batch 122) on the charge and this sum twins
//   op 245 on the owner term - the plain background formyl
//   id-gated decoded-bytes family member; it completes the
//   plain background img_id-gated family (345 count / 346
//   natural / 347 decoded); it also partitions op 245's
//   background slice (with the owned complement) and sits
//   inside op 290. A host auditing background resources
//   could not weigh how many decoded bytes the adopted
//   background records stand for without per-record
//   op-112/118 scans. This sum resolves op 347 ==
//   unfailed-background-id decoded scan +
//   failed-background-id decoded scan on EVERY stamp (pinned
//   0==0+0 fresh, 0==0+0 at the owned adopted stamp,
//   0==0+0 with the owned record itself stamp-failed at
//   img 9, 0==0+0 with the background record failed at
//   img 0 - the img_id gate drops the background record
//   here while op 290 still weighs it at 24, 24==24+0 with
//   the background record adopted not-failed at img 77 -
//   the failed gate drops it from the failed scan while
//   op 326 weighs it at 24, 0==0+0 with the background
//   record adopted at img 0 - the img_id gate drops it here
//   while op 290 still weighs it at 24, 24==0+24 with the
//   background record failed at img 77, 0==0+0 at every bg
//   zero-dims stamp - the bg stamps there all stand at
//   img_id 0, 0==0+0 with the second owned record
//   stamp-failed at img 7, 0==0+0 with that record
//   re-stamped failed at img_id 0, 8==0+8 in chrome with
//   the failed owned record beside the background record
//   failed at img 5, 8==8+0 in chrome with the background
//   record adopted at img 5). Op 347 also sits inside
//   op 290 (every weighed record is a background record):
//   pinned 24<=24 at the bg-img77 stamps, 0<=24 at the
//   bg-img0 stamps, 0<=0 fresh, 8<=8 in chrome; and inside
//   op 245 (every weighed record carries an img_id): pinned
//   24<=268 at the bg-img77 stamps, 0<=244 at the bg-img0
//   stamps, 0<=0 fresh, 8<=56 in chrome. Pure, keyed by
//   nothing.
//
// WHAT
//   The figure rides the batch-16 numeric document-state
//   multiplex as one new op (no new export, no widening of any
//   pinned op, no signature change), keyed by nothing
//   (arg1/arg2/arg_bytes unused - the op-92/op-190 precedent):
//       numeric op 347 -> the BACKGROUND img_id-gated DECODED
//                         BYTES of the document `doc_id` names
//                         (records with
//                         dom_dense == NONE_U32 AND img_id != 0
//                         - NO nat/dec terms - NO failed term,
//                         each charging dec_w*dec_h*4 - the
//                         decoded-bytes twin of
//                         `background_id_natural_image_bytes`
//                         op 346 (batch 224) on the charge,
//                         exactly as `id_decoded_image_bytes`
//                         op 245 (batch 123) twins
//                         `id_natural_image_bytes` op 244
//                         (batch 122) on the charge and this
//                         sum twins op 245 on the owner term;
//                         this sum partitions op 245's
//                         background slice with its owned
//                         complement)
//   Numeric op 347 is the next free slot after numeric op 346
//   (background img_id-gated natural bytes, batch 224); numeric
//   ops 0-346 keep their exact semantics.
//   Loads disjoint fixtures side by side (page: <style> bg +
//   two <img> - three records, the last ownerless; chrome:
//   <style> bg + one <img> - two records, the last ownerless),
//   then requires, from EITHER selection, on every stamp:
//   op 290 read as the background-decoded parent, per-record op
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
//   bytes, op 344 owned img_id-gated decoded bytes, op 345
//   background img_id-gated count, op 346 background
//   img_id-gated natural bytes, op 243 with-img_id count,
//   op 244 with-img_id natural bytes, op 245 with-img_id
//   decoded bytes, op 211 failed count),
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
for a, b in [("bgx224", "bgx225"), ("page224.png", "page225.png"),
             ("page2-224.png", "page2-225.png"), ("chrome224.png", "chrome225.png")]:
    assert a in s, a
    s = s.replace(a, b)

# defines: add 347 target + 245 parent + 290/344 companions; keep 346 twin
old_def = """// Batch-224 BACKGROUND img_id-gated NATURAL BYTES (plain, NO failed/dims term).
#define DOC_IMAGE_BG_ID_NAT_BYTES 346u
// Batch-343 owned img_id-gated natural bytes (partition complement).
#define DOC_IMAGE_OWNED_ID_NAT_BYTES 343u
"""
new_def = """// Batch-224 background img_id-gated natural bytes (natural twin, partition parent).
#define DOC_IMAGE_BG_ID_NAT_BYTES 346u
// Batch-225 BACKGROUND img_id-gated DECODED BYTES (plain, NO failed/dims term).
#define DOC_IMAGE_BG_ID_DEC_BYTES 347u
// Batch-344 owned img_id-gated decoded bytes (partition complement).
#define DOC_IMAGE_OWNED_ID_DEC_BYTES 344u
"""
assert old_def in s
s = s.replace(old_def, new_def)
old2 = """// Batch-122 with-img_id natural bytes (op 244, partition parent).
#define DOC_IMAGE_ID_NAT_BYTES 244u
"""
new2 = """// Batch-122 with-img_id natural bytes (op 244, partition parent's natural twin).
#define DOC_IMAGE_ID_NAT_BYTES 244u
// Batch-123 with-img_id decoded bytes (op 245, partition parent).
#define DOC_IMAGE_ID_DEC_BYTES 245u
// Batch-167 background decoded bytes (op 290, inside parent).
#define DOC_IMAGE_BG_DEC_BYTES 290u
"""
assert old2 in s
s = s.replace(old2, new2)

# scans: wholesale replace between bg scan comment and int main
start = s.index("// Background img_id-gated natural bytes by per-record scan -")
end = s.index("int main(int argc, char **argv) {", start)
scans = """// Background img_id-gated decoded bytes by per-record scan -
// cross-check of op 347. (partition: op 347 ==
// unfailed_bg_id_nogate_dec_scan + failed_..._scan).
static uint64_t bg_id_nogate_dec_scan(uint32_t doc_id) {
    uint64_t n = hokka_doc_state_op(DOC_IMAGE_COUNT, doc_id, 0, 0, 0);
    uint64_t sum = 0;
    for (uint64_t i = 0; i < n; i++) {
        if (hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, doc_id, (uint32_t)i, 0, 0)
                == NONE_U32_WORD &&
            hokka_doc_state_op(DOC_IMAGE_IMG_ID, doc_id, (uint32_t)i, 0, 0) != 0) {
            sum += hokka_doc_state_op(DOC_IMAGE_DEC_W, doc_id, (uint32_t)i, 0, 0) *
                   hokka_doc_state_op(DOC_IMAGE_DEC_H, doc_id, (uint32_t)i, 0, 0) * 4ULL;
        }
    }
    return sum;
}

// Unfailed background img_id-gated decoded bytes by
// per-record scan - partition twin (op 347 == this scan +
// failed twin).
static uint64_t unfailed_bg_id_nogate_dec_scan(uint32_t doc_id) {
    uint64_t n = hokka_doc_state_op(DOC_IMAGE_COUNT, doc_id, 0, 0, 0);
    uint64_t sum = 0;
    for (uint64_t i = 0; i < n; i++) {
        if (hokka_doc_state_op(DOC_IMAGE_FAILED, doc_id, (uint32_t)i, 0, 0) == 0 &&
            hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, doc_id, (uint32_t)i, 0, 0)
                == NONE_U32_WORD &&
            hokka_doc_state_op(DOC_IMAGE_IMG_ID, doc_id, (uint32_t)i, 0, 0) != 0) {
            sum += hokka_doc_state_op(DOC_IMAGE_DEC_W, doc_id, (uint32_t)i, 0, 0) *
                   hokka_doc_state_op(DOC_IMAGE_DEC_H, doc_id, (uint32_t)i, 0, 0) * 4ULL;
        }
    }
    return sum;
}

// Failed background img_id-gated decoded bytes by per-record
// scan - partition twin (op 347 == unfailed twin + this scan).
static uint64_t failed_bg_id_nogate_dec_scan(uint32_t doc_id) {
    uint64_t n = hokka_doc_state_op(DOC_IMAGE_COUNT, doc_id, 0, 0, 0);
    uint64_t sum = 0;
    for (uint64_t i = 0; i < n; i++) {
        if (hokka_doc_state_op(DOC_IMAGE_FAILED, doc_id, (uint32_t)i, 0, 0) != 0 &&
            hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, doc_id, (uint32_t)i, 0, 0)
                == NONE_U32_WORD &&
            hokka_doc_state_op(DOC_IMAGE_IMG_ID, doc_id, (uint32_t)i, 0, 0) != 0) {
            sum += hokka_doc_state_op(DOC_IMAGE_DEC_W, doc_id, (uint32_t)i, 0, 0) *
                   hokka_doc_state_op(DOC_IMAGE_DEC_H, doc_id, (uint32_t)i, 0, 0) * 4ULL;
        }
    }
    return sum;
}

// Owned img_id-gated decoded bytes by per-record scan -
// partition complement of op 347 inside op 245
// (op 245 == op 347 + this scan).
static uint64_t own_id_nogate_dec_scan(uint32_t doc_id) {
    uint64_t n = hokka_doc_state_op(DOC_IMAGE_COUNT, doc_id, 0, 0, 0);
    uint64_t sum = 0;
    for (uint64_t i = 0; i < n; i++) {
        if (hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, doc_id, (uint32_t)i, 0, 0)
                != NONE_U32_WORD &&
            hokka_doc_state_op(DOC_IMAGE_IMG_ID, doc_id, (uint32_t)i, 0, 0) != 0) {
            sum += hokka_doc_state_op(DOC_IMAGE_DEC_W, doc_id, (uint32_t)i, 0, 0) *
                   hokka_doc_state_op(DOC_IMAGE_DEC_H, doc_id, (uint32_t)i, 0, 0) * 4ULL;
        }
    }
    return sum;
}

"""
s = s[:start] + scans + s[end:]

# body remap: target define (values handled in stage 2 below, same script)
hdr_end2 = s.index("#include <stdint.h>")
head, body = s[:hdr_end2], s[hdr_end2:]
body = body.replace("DOC_IMAGE_BG_ID_NAT_BYTES", "DOC_IMAGE_BG_ID_DEC_BYTES")
# inside-parent legs: op289 natural -> op290 decoded
body = body.replace("<=\n                  hokka_doc_state_op(DOC_IMAGE_BG_NAT_BYTES, DOC_PAGE, 0, 0, 0) &&",
                    "<=\n                  hokka_doc_state_op(DOC_IMAGE_BG_DEC_BYTES, DOC_PAGE, 0, 0, 0) &&")
body = body.replace("<=\n                  hokka_doc_state_op(DOC_IMAGE_BG_NAT_BYTES, DOC_CHROME, 0, 0, 0) &&",
                    "<=\n                  hokka_doc_state_op(DOC_IMAGE_BG_DEC_BYTES, DOC_CHROME, 0, 0, 0) &&")
# companion pins that read ==36/==72 on BG_NAT_BYTES now must read those on op246? No:
# lines like DOC_IMAGE_BG_NAT_BYTES == 36 in sec5/6 stay as companion (op289) - correct.
body = body.replace("unfailed_bg_id_nogate_nat_scan", "unfailed_bg_id_nogate_dec_scan")
body = body.replace("failed_bg_id_nogate_nat_scan", "failed_bg_id_nogate_dec_scan")
body = body.replace("bg_id_nogate_nat_scan(DOC_PAGE) ==\n                  hokka_doc_state_op(DOC_IMAGE_ID_NAT_BYTES",
                    "bg_id_nogate_dec_scan(DOC_PAGE) ==\n                  hokka_doc_state_op(DOC_IMAGE_ID_DEC_BYTES")
body = body.replace("own_id_nogate_nat_scan", "own_id_nogate_dec_scan")
body = body.replace("page_bg_id_nogate_nat", "page_bg_id_nogate_dec").replace("chrome_bg_id_nogate_nat", "chrome_bg_id_nogate_dec")
body = body.replace("#define DOC_IMAGE_BG_ID_DEC_BYTES 346u", "#define DOC_IMAGE_BG_ID_NAT_BYTES 346u")
body = body.replace(" op 346", " op 347").replace("op346", "op347")
s = head + body

# ---- stage 2: decoded-bytes target pins per stamp
T = "DOC_IMAGE_BG_ID_DEC_BYTES"
def stamp_fix(stamp_line, oldval, newval, doc="PAGE"):
    global s
    pat = stamp_line + f"\n        check(hokka_doc_state_op({T}, DOC_{doc}, 0, 0, 0) == {oldval} &&"
    assert pat in s, stamp_line + " old=" + str(oldval)
    s = s.replace(pat, stamp_line + f"\n        check(hokka_doc_state_op({T}, DOC_{doc}, 0, 0, 0) == {newval} &&", 1)

stamp_fix("        stamp_image(DOC_PAGE, 2, 0, 77, 9, 1, 2, 3);", 36, 24)     # bg adopted 77
stamp_fix("        stamp_image(DOC_PAGE, 2, 0, 77, 9, 1, 2, 3);", 36, 24)     # bg adopted 77 again
stamp_fix("        stamp_image(DOC_PAGE, 2, 1, 77, 9, 1, 2, 3);", 36, 24)     # bg failed 77
old = f"check(hokka_doc_state_op({T}, DOC_CHROME, 0, 0, 0) == 72 &&"
assert s.count(old) == 2, s.count(old)
s = s.replace(old, f"check(hokka_doc_state_op({T}, DOC_CHROME, 0, 0, 0) == 8 &&")
for a, b in [(f"hokka_doc_state_op({T}, DOC_CHROME, 0, 0, 0) == 72 &&\n              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE, 0, 0, 0) == 0",
              f"hokka_doc_state_op({T}, DOC_CHROME, 0, 0, 0) == 8 &&\n              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE, 0, 0, 0) == 0"),
             (f"hokka_doc_state_op({T}, DOC_CHROME, 0, 0, 0) == 72 &&\n              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1",
              f"hokka_doc_state_op({T}, DOC_CHROME, 0, 0, 0) == 8 &&\n              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1")]:
    assert a in s, a[:110]
    s = s.replace(a, b, 1)
old2 = "check(page_bg_id_nogate_dec == 0 && chrome_bg_id_nogate_dec == 72 &&"
assert old2 in s
s = s.replace(old2, "check(page_bg_id_nogate_dec == 0 && chrome_bg_id_nogate_dec == 8 &&", 1)

subs = [
 ("op 347 page 36 (owner gate weighs the bg record here while op 324 counts 1, op 314 falls to 0, op 326 weighs 24, op 330 holds at 0), partition 36==36+0",
  "op 347 page 24 (owner gate weighs the bg record here while op 324 counts 1, op 314 falls to 0, op 326 weighs 24, op 330 holds at 0), partition 24==24+0"),
 ("op 347 page 36 still (owner gate weighs the bg record here; op 326 weighs 24, op 314 falls to 0, op 330 holds at 0), partition 36==36+0",
  "op 347 page 24 still (owner gate weighs the bg record here; op 326 weighs 24, op 314 falls to 0, op 330 holds at 0), partition 24==24+0"),
 ("op 347 page 36 still (no failed term - the failed bg record with img_id weighs here while op 330 climbs to 1, op 324 falls to 0, op 314 weighs 24, op 229 weighs 108), partition 36==0+36",
  "op 347 page 24 still (no failed term - the failed bg record with img_id weighs here while op 330 climbs to 1, op 324 falls to 0, op 314 weighs 24, op 229 weighs 108), partition 24==0+24"),
 ("op 347 page 0 still (img_id gate drops the bg record here while op 289 still weighs it at 36 and op 314 weighs 24; op 330 holds at 0), op 253 pinned 3, partition 0==0+0",
  "op 347 page 0 still (img_id gate drops the bg record here while op 290 still weighs it at 24 and op 314 weighs 24; op 330 holds at 0), op 253 pinned 3, partition 0==0+0"),
 ("op 347 chrome 72 (failed background record with img_id weighs here with no failed/dims term; op 336 counts 1, op 331 chrome 72 beside it, op 229 chrome 56), op 347 page 0 still, partition 72==0+72 chrome",
  "op 347 chrome 8 (failed background record with img_id weighs here with no failed/dims term; op 336 counts 1, op 331 chrome 72 beside it, op 229 chrome 56), op 347 page 0 still, partition 8==0+8 chrome"),
 ("op 347 chrome 72 still (no failed term - the failed bg record with img_id still weighs here; op 324 counts 1, op 326 weighs 8, op 314 falls to 0), partition 72==72+0 chrome",
  "op 347 chrome 8 still (no failed term - the failed bg record with img_id still weighs here; op 324 counts 1, op 326 weighs 8, op 314 falls to 0), partition 8==8+0 chrome"),
 ("op 347 identical from chrome selection (fresh figures)", "op 347 identical from chrome selection (fresh figures)"),
 ("op 347 <= op 289", "op 347 <= op 290"),
]
for a, b in subs:
    if a in s:
        s = s.replace(a, b, 1)
    else:
        print("SKIP sub:", a[:110])

# ---- rewrite sec9: decoded charge semantics
start = s.index("    // 9. Dims/owner separations past the probe stamps:")
end = s.index("    // 10. Lifecycle:", start)
sec9 = """    // 9. Dims/owner separations past the probe stamps: bg record
    //    restamped img77 at dec_w 0 (op347 charges 0 here - the dec
    //    charge rides the product - while op346 still holds at 36
    //    and op337 falls to 0; op245 falls to 244 = op347 + owned
    //    scan at dec0), bg restored img77 at both dims (op347 back
    //    to 24), owned idx0 at dec_w 0 with img7 (op347 holds at 24
    //    - the owner gate keeps the owned record out while op339
    //    falls to 1), bg img77 at nat_w 0 (op347 holds at 24 here -
    //    no nat dims term - while op346 falls to 0), bg img77 at
    //    nat_h 0 (op347 holds at 24), bg img77 restored nat9x1
    //    (op346 back to 36, op347 still 24).
    {
        stamp_image(DOC_PAGE, 2, 0, 77, 9, 1, 0, 3);
        check(hokka_doc_state_op(DOC_IMAGE_BG_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  bg_id_nogate_dec_scan(DOC_PAGE) &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 244 &&
              hokka_doc_state_op(DOC_IMAGE_BG_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) +
                  own_id_nogate_dec_scan(DOC_PAGE) ==
                  hokka_doc_state_op(DOC_IMAGE_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) &&
              hokka_doc_state_op(DOC_IMAGE_BG_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36,
              "page idx2 bg adopted img77 dec0x3: op 347 page 0 (dec charge rides the product here while op 346 still holds at 36 and op 337 falls to 0; op 245 weighs 244 = op 347 + owned scan)");
        stamp_image(DOC_PAGE, 2, 0, 77, 9, 1, 2, 3);
        check(hokka_doc_state_op(DOC_IMAGE_BG_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 24 &&
              hokka_doc_state_op(DOC_IMAGE_BG_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&
              hokka_doc_state_op(DOC_IMAGE_BG_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  bg_id_nogate_dec_scan(DOC_PAGE) &&
              hokka_doc_state_op(DOC_IMAGE_BG_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  unfailed_bg_id_nogate_dec_scan(DOC_PAGE) + failed_bg_id_nogate_dec_scan(DOC_PAGE),
              "page idx2 bg adopted img77 restored dec2x3: op 347 page 24 (op 337 back to 36; op 346 holds at 36 beside it), partition 24==24+0");
        stamp_image(DOC_PAGE, 0, 0, 7, 20, 10, 0, 8);
        check(hokka_doc_state_op(DOC_IMAGE_BG_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 24 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  bg_id_nogate_dec_scan(DOC_PAGE) &&
              hokka_doc_state_op(DOC_IMAGE_BG_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  unfailed_bg_id_nogate_dec_scan(DOC_PAGE) + failed_bg_id_nogate_dec_scan(DOC_PAGE),
              "page idx0 owned adopted img7 dec0x8: op 347 page 24 still (owner gate keeps the owned record out here while op 339 falls to 1), partition 24==24+0");
        stamp_image(DOC_PAGE, 2, 0, 77, 0, 1, 2, 3);
        check(hokka_doc_state_op(DOC_IMAGE_BG_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 24 &&
              hokka_doc_state_op(DOC_IMAGE_BG_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_ID_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  bg_id_nogate_dec_scan(DOC_PAGE) &&
              hokka_doc_state_op(DOC_IMAGE_BG_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  unfailed_bg_id_nogate_dec_scan(DOC_PAGE) + failed_bg_id_nogate_dec_scan(DOC_PAGE),
              "page idx2 bg adopted img77 nat0x1 dec2x3: op 347 page 24 still (no nat dims term here while op 346 falls to 0 and op 345 holds at 1), partition 24==24+0");
        stamp_image(DOC_PAGE, 2, 0, 77, 9, 0, 2, 3);
        check(hokka_doc_state_op(DOC_IMAGE_BG_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 24 &&
              hokka_doc_state_op(DOC_IMAGE_BG_ID_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  bg_id_nogate_dec_scan(DOC_PAGE),
              "page idx2 bg adopted img77 nat9x0 dec2x3: op 347 page 24 still (nat_h zero moves nothing here while op 345 holds at 1)");
        stamp_image(DOC_PAGE, 2, 0, 77, 9, 1, 2, 3);
        stamp_image(DOC_PAGE, 0, 0, 7, 20, 10, 5, 8);
        check(hokka_doc_state_op(DOC_IMAGE_BG_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 24 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_BG_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&
              hokka_doc_state_op(DOC_IMAGE_BG_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36,
              "page idx0 owned restored dec5x8 + bg restored: op 347 page 24 still (op 339 back to 2, op 337 back to 36, op 346 back to 36)");
    }

"""
s = s[:start] + sec9 + s[end:]
# stale header/comment values
s = s.replace("// 6. Pinning restamps: bg adopted img77 (op 347 climbs to 36 -",
              "// 6. Pinning restamps: bg adopted img77 (op 347 climbs to 24 -")
s = s.replace("//    img77 again (holds at 36; op 347 <= op 289), bg failed\n    //    img77 (holds at 36; op 330 climbs to 1), bg failed img0",
              "//    img77 again (holds at 24; op 347 <= op 290), bg failed\n    //    img77 (holds at 24; op 330 climbs to 1), bg failed img0")
s = s.replace("(op 347 chrome 72 - the failed bg record with img_id weighs here;",
              "(op 347 chrome 8 - the failed bg record with img_id weighs here;")
s = s.replace("//    op 332 weighs 8 beside it), then bg adopted (op 347 holds at 72).",
              "//    op 332 weighs 8 beside it), then bg adopted (op 347 holds at 8).")
s = s.replace("    //    (op 347 page 0 / chrome 72).", "    //    (op 347 page 0 / chrome 8).")
s = s.replace("op 347 ignores arg1/arg2/arg_bytes (0/72)", "op 347 ignores arg1/arg2/arg_bytes (0/8)")
s = s.replace("op 347 <= op 289 still", "op 347 <= op 290 still")
s = s.replace("chrome 72 still; closed-document op 118", "chrome 8 still; closed-document op 118")
s = s.replace("//    fresh (op 347 page 0 -> 0 -> 0; chrome 72).", "//    fresh (op 347 page 0 -> 0 -> 0; chrome 8).")
s = s.replace("bg_id_nogate_scan(", "bg_id_nogate_dec_scan(")
s = s.replace("own_id_nogate_scan(", "own_id_nogate_dec_scan(")
(ROOT / "judges/multidoc/bgiddecb_route_doc_test.c").write_text(s)
print("gen225 done")
print("target page ==24:", s.count(f"{T}, DOC_PAGE, 0, 0, 0) == 24"))
print("target chrome ==8:", s.count(f"{T}, DOC_CHROME, 0, 0, 0) == 8"))
print("target page ==36 leftover:", s.count(f"{T}, DOC_PAGE, 0, 0, 0) == 36"))
print("target ==1 leftover:", s.count(f"{T}, DOC_PAGE, 0, 0, 0) == 1"), s.count(f"{T}, DOC_CHROME, 0, 0, 0) == 1"))
print("target chrome ==72 leftover:", s.count(f"{T}, DOC_CHROME, 0, 0, 0) == 72"))
print("DEC_BYTES 347 define:", "DOC_IMAGE_BG_ID_DEC_BYTES 347u" in s)
print("NAT_BYTES 346 define:", "DOC_IMAGE_BG_ID_NAT_BYTES 346u" in s)
