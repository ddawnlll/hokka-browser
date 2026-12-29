#!/usr/bin/env python3
"""Batch226 judge: transpose batch223 bgidcnt (plain background img_id-gated
count op345) -> fbgidcnt (FAILED background img_id-gated count op348, no dims
term). Same stamp sequence; fixture tokens bgx223->bgx226 (same length, fresh
cores 1593/1498 hold).
Target values from derive-batch226-failedcount.py (70 rows 0 bad; op345
computed from same words, op288/op330 columns cross-checked):
fresh 0/0; owned stamps 0; bg failed img0 0; bg adopted img77 0;
bg adopted img0 0; bg adopted img77 again 0; bg failed img77 1;
bg failed img0 b 0; bg rec2 zero-dims stamps all at img0 -> 0;
rec0/rec1 owned stamps 0; chrome bg failed img5 1, chrome bg adopted img5 0.
Partition: op345 == unfailed_bg_id_nogate_scan + op348 (failed scan) on every
stamp (0==0+0 everywhere except bg-failed-img77 1==0+1 and chrome-failed-img5
1==0+1). Inside parents: op345 (1<=1, 0<=1), op288 (1<=1, 0<=1).
Sec9 (past probe, bg img77 adopted unless noted): dec0x3 adopted -> 0,
restored adopted -> 0, owned idx0 dec0x8 adopted -> 0, nat0x1 adopted -> 0,
nat9x0 adopted -> 0, restored adopted -> 0; plus failed separations:
bg img77 dec0x3 FAILED -> 1 (dims separation vs op330), bg img77 nat0x1
FAILED -> 1, bg img77 restored FAILED -> 1, then adopted -> 0.
"""
import pathlib
ROOT = pathlib.Path.cwd()
s = (ROOT / "judges/multidoc/bgidcnt_route_doc_test.c").read_text()

hdr_end = s.index("#include <stdint.h>")
header = """// ============================================================================
// fbgidcnt_route_doc_test.c - the per-document FAILED BACKGROUND
//            image IMG_ID-GATED COUNT resolves in the named
//            document (batch 226)
// ============================================================================
//
// WHY
//   Op 345 (batch 223) counts the background records with a
//   nonzero img_id with NO failed term and NO dims gate,
//   op 330 (batch 208) counts the failed background records
//   at BOTH dims that ALSO carry a nonzero img_id, op 312
//   (batch 190) counts the failed background records at BOTH
//   dims without the img_id split, op 288 (batch 166) counts
//   the ownerless records with NO img_id split and NO dims
//   gate, op 222 counts the failed adopted records with an
//   img_id without the owner split, but no aggregate counts
//   the FAILED BACKGROUND records that carry a nonzero
//   img_id with NO dims gate - the failed twin of
//   `background_id_image_count` op 345 (batch 223) on the
//   failed term, exactly as `failed_background_id_both_image_count`
//   op 330 (batch 208) twins `unfailed_background_id_both_image_count`
//   op 324 (batch 202) on the failed term and this count
//   twins op 345 on the failed term - the failed background
//   img_id-gated family member; it partitions op 345's failed
//   slice (with the unfailed scan complement) and sits inside
//   op 288. A host auditing failed background resources could
//   not count how many failed background records stand with
//   an identity without per-record op-112/117/118 scans. This
//   count resolves op 345 == unfailed-background-id scan +
//   op 348 on EVERY stamp (pinned 0==0+0 fresh, 0==0+0 at the
//   owned adopted stamp, 0==0+0 with the owned record itself
//   stamp-failed at img 9, 0==0+0 with the background record
//   failed at img 0 - the img_id gate drops the background
//   record here while op 312 still counts it, 1==1+0 with the
//   background record adopted not-failed at img 77 - the
//   failed gate drops it here while op 324 counts it,
//   0==0+0 with the background record adopted at img 0 - the
//   img_id gate drops it here while op 306 still counts it,
//   1==0+1 with the background record failed at img 77,
//   0==0+0 at every bg zero-dims stamp - the bg stamps there
//   all stand at img_id 0, 0==0+0 with the second owned
//   record stamp-failed at img 7, 0==0+0 with that record
//   re-stamped failed at img_id 0, 1==0+1 in chrome with the
//   failed owned record beside the background record failed
//   at img 5, 1==1+0 in chrome with the background record
//   adopted at img 5). Op 348 also sits inside op 345 (every
//   counted record carries an img_id and is a background
//   record): pinned 1<=1 at the bg-failed-img77 stamps,
//   0<=1 at the adopted stamps, 0<=0 fresh, 1<=1 in chrome;
//   and inside op 288 (every counted record is a background
//   record): pinned 1<=1 at the bg-failed-img77 stamps,
//   0<=1 at the bg-img0 stamps, 0<=1 fresh, 1<=1 in chrome.
//   Pure, keyed by nothing.
//
// WHAT
//   The figure rides the batch-16 numeric document-state
//   multiplex as one new op (no new export, no widening of any
//   pinned op, no signature change), keyed by nothing
//   (arg1/arg2/arg_bytes unused - the op-92/op-190 precedent):
//       numeric op 348 -> the FAILED BACKGROUND img_id-gated
//                         COUNT of the document `doc_id` names
//                         (records with
//                         dom_dense == NONE_U32 AND img_id != 0
//                         AND failed != 0
//                         - NO nat/dec terms -
//                         the failed twin of
//                         `background_id_image_count`
//                         op 345 (batch 223) on the failed term,
//                         exactly as
//                         `failed_background_id_both_image_count`
//                         op 330 (batch 208) twins
//                         `unfailed_background_id_both_image_count`
//                         op 324 (batch 202) on the failed term
//                         and this count twins op 345 on the
//                         failed term; this count partitions
//                         op 345's failed slice with its
//                         unfailed complement)
//   Numeric op 348 is the next free slot after numeric op 347
//   (background img_id-gated decoded bytes, batch 225); numeric
//   ops 0-347 keep their exact semantics.
//   Loads disjoint fixtures side by side (page: <style> bg +
//   two <img> - three records, the last ownerless; chrome:
//   <style> bg + one <img> - two records, the last ownerless),
//   then requires, from EITHER selection, on every stamp:
//   op 345 read as the plain background parent, per-record op
//   112 pinning the img_id word on the background record,
//   per-record op 117 pinning the failed word, per-record op
//   118 pinning the ownerless word on the background record
//   only, companion aggregates pinned (op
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
//   img_id-gated decoded bytes, op 243 with-img_id count,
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
s = header + s[hdr_end:]
for a, b in [("bgx223", "bgx226"), ("page223.png", "page226.png"),
             ("page2-223.png", "page2-226.png"), ("chrome223.png", "chrome226.png")]:
    assert a in s, a
    s = s.replace(a, b)

# defines: add 348 target + 345 parent; keep others
old_def = """// Batch-223 BACKGROUND img_id-gated COUNT (plain, NO failed/dims term).
#define DOC_IMAGE_BG_ID_COUNT 345u
"""
new_def = """// Batch-223 background img_id-gated count (plain parent).
#define DOC_IMAGE_BG_ID_COUNT 345u
// Batch-226 FAILED BACKGROUND img_id-gated COUNT (no dims term).
#define DOC_IMAGE_FAILED_BG_ID_COUNT 348u
"""
assert old_def in s
s = s.replace(old_def, new_def)

# scans: wholesale replace between bg scan comment and int main
start = s.index("// Background img_id-gated count by per-record scan -")
end = s.index("int main(int argc, char **argv) {", start)
scans = """// Failed background img_id-gated count by per-record scan -
// cross-check of op 348. (partition: op 345 ==
// unfailed_bg_id_nogate_scan + op 348).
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

// Unfailed background img_id-gated count by per-record
// scan - partition complement (op 345 == this scan + op 348).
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

// Background img_id-gated count by per-record scan -
// plain parent cross-check (op 345 == op 348 + unfailed twin).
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

# body remap: target define (values handled per-stamp below)
hdr_end2 = s.index("#include <stdint.h>")
head, body = s[:hdr_end2], s[hdr_end2:]
body = body.replace("DOC_IMAGE_BG_ID_COUNT", "DOC_IMAGE_FAILED_BG_ID_COUNT")
body = body.replace(" op 345", " op 348").replace("op345", "op348")
s = head + body

T = "DOC_IMAGE_FAILED_BG_ID_COUNT"
# Per-stamp target pins: op348 is 1 only where bg record is failed AND img!=0:
# page bg failed img77 (one stamp), chrome bg failed img5 (one stamp).
# All other stamps (incl. adopted img77/img5, img0, owned, zero-dims at img0)
# stay 0. In the transposed bgidcnt body, target ==1 occurs at: bg adopted 77,
# bg adopted 77 again, bg failed 77, chrome failed img5, chrome adopted img5,
# sec9 adopted stamps (5 legs), lifecycle chrome ==1 (x2 in sec10 + far-args
# page/chrome vars already read op348 directly so their ==0/==1 pins follow
# the chrome adopted state ==0 after sec7).
# Strategy: first flip the specific adopted legs to 0 by stamp anchor, then
# flip sec9 wholesale, then lifecycle/far-args chrome pins.

def fix_after(stamp_line, doc="PAGE"):
    global s
    pat = stamp_line + f"\n        check(hokka_doc_state_op({T}, DOC_{doc}, 0, 0, 0) == 1 &&"
    assert pat in s, stamp_line
    s = s.replace(pat, stamp_line + f"\n        check(hokka_doc_state_op({T}, DOC_{doc}, 0, 0, 0) == 0 &&", 1)

fix_after("        stamp_image(DOC_PAGE, 2, 0, 77, 9, 1, 2, 3);")   # bg adopted 77
fix_after("        stamp_image(DOC_PAGE, 2, 0, 77, 9, 1, 2, 3);")   # bg adopted 77 again
# bg failed 77 keeps ==1 (no fix)
fix_after("        stamp_image(DOC_CHROME, 1, 0, 5, 6, 3, 2, 1);", "CHROME")  # chrome adopted img5 -> 0
# chrome failed img5 keeps ==1

subs = [
 ("op 348 page 1 (owner gate counts the bg record here while op 324 counts 1, op 314 falls to 0, op 326 weighs 24, op 330 holds at 0), partition 1==1+0",
  "op 348 page 0 (failed gate drops the adopted bg record here while op 345 counts 1, op 324 counts 1, op 314 falls to 0, op 326 weighs 24, op 330 holds at 0), partition 1==1+0"),
 ("op 348 page 1 still (owner gate counts the bg record here; op 326 weighs 24, op 314 falls to 0, op 330 holds at 0), partition 1==1+0",
  "op 348 page 0 still (failed gate drops the adopted bg record here; op 345 counts 1, op 326 weighs 24, op 314 falls to 0, op 330 holds at 0), partition 1==1+0"),
 ("op 348 page 1 still (no failed term - the failed bg record with img_id counts here while op 330 climbs to 1, op 324 falls to 0, op 314 weighs 24, op 229 weighs 108), partition 1==0+1",
  "op 348 page 1 (failed bg record with img_id counts here while op 345 counts 1, op 330 climbs to 1, op 324 falls to 0, op 314 weighs 24, op 229 weighs 108), partition 1==0+1"),
 ("op 348 page 0 still (img_id gate drops the bg record here while op 306 still counts it and op 314 still weighs 24), partition 0==0+0",
  "op 348 page 0 still (img_id gate drops the failed bg record here while op 306 still counts it and op 314 still weighs 24), partition 0==0+0"),
 ("op 348 chrome 1 (failed background record with img_id counts here with no failed/dims term; op 336 counts 1, op 331 chrome 72 beside it, op 229 chrome 56), op 348 page 0 still, partition 1==0+1 chrome",
  "op 348 chrome 1 (failed background record with img_id counts here with no dims term; op 345 chrome counts 1, op 336 counts 1, op 331 chrome 72 beside it, op 229 chrome 56), op 348 page 0 still, partition 1==0+1 chrome"),
 ("op 348 chrome 1 still (no failed term - the failed bg record with img_id still counts here; op 324 counts 1, op 326 weighs 8, op 314 falls to 0), partition 1==1+0 chrome",
  "op 348 chrome 0 still (failed gate drops the adopted bg record here; op 345 chrome counts 1, op 324 counts 1, op 326 weighs 8, op 314 falls to 0), partition 1==1+0 chrome"),
 ("op 348 <= op 288", "op 348 <= op 288"),
]
for a, b in subs:
    if a in s:
        s = s.replace(a, b, 1)
    else:
        print("SKIP sub:", a[:110])

# Sec5 text: failed bg at img0 - already 0, fine. Sec3/Sec4 owned texts mention
# "never counted here" - still true for op348; leave.

# ---- rewrite sec9: failed-count semantics (adopted legs 0, failed legs 1)
start = s.index("    // 9. Dims/owner separations past the probe stamps:")
end = s.index("    // 10. Lifecycle:", start)
sec9 = """    // 9. Dims/owner separations past the probe stamps: bg record
    //    restamped img77 adopted at dec_w 0 (op348 holds at 0 - the
    //    failed gate drops the adopted record here while op345
    //    still counts 1 and op306 falls to 0; op243 counts 3 =
    //    op345 + owned scan), bg adopted restored (op348 still 0,
    //    op306 back to 1), owned idx0 adopted at dec_w 0 with img7
    //    (op348 holds at 0 - the failed+owner gates keep the owned
    //    adopted record out while op339 falls to 1; op345 counts
    //    the bg record at 1), bg img77 adopted at nat_w 0 (op348
    //    still 0 - no nat dims term needed - while op336 falls to
    //    0; op345 counts 1), bg img77 adopted at nat_h 0 (op348
    //    still 0), bg img77 adopted restored (op348 still 0,
    //    op336 back to 1), then the failed separations: bg img77
    //    failed at dec_w 0 (op348 climbs to 1 here - no dims term
    //    - while op330 falls to 0 and op345 counts 1), bg img77
    //    failed at nat_w 0 (op348 holds at 1 while op345 counts
    //    1), bg img77 failed restored at both dims (op348 holds
    //    at 1, op330 back to 1), bg img77 adopted again (op348
    //    falls to 0).
    {
        stamp_image(DOC_PAGE, 2, 0, 77, 9, 1, 0, 3);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_COUNT, DOC_PAGE, 0, 0, 0) ==
                  failed_bg_id_nogate_scan(DOC_PAGE) &&
              hokka_doc_state_op(DOC_IMAGE_BG_ID_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_ID_COUNT, DOC_PAGE, 0, 0, 0) == 3 &&
              hokka_doc_state_op(DOC_IMAGE_BG_ID_COUNT, DOC_PAGE, 0, 0, 0) +
                  own_id_nogate_scan(DOC_PAGE) ==
                  hokka_doc_state_op(DOC_IMAGE_ID_COUNT, DOC_PAGE, 0, 0, 0) &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_COUNT, DOC_PAGE, 0, 0, 0) <=
                  hokka_doc_state_op(DOC_IMAGE_BG_ID_COUNT, DOC_PAGE, 0, 0, 0),
              "page idx2 bg adopted img77 dec0x3: op 348 page 0 (failed gate drops the adopted bg record here while op 345 counts 1 and op 306 falls to 0; op 243 counts 3 = op 345 + owned scan)");
        stamp_image(DOC_PAGE, 2, 0, 77, 9, 1, 2, 3);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_COUNT, DOC_PAGE, 0, 0, 0) ==
                  failed_bg_id_nogate_scan(DOC_PAGE) &&
              hokka_doc_state_op(DOC_IMAGE_BG_ID_COUNT, DOC_PAGE, 0, 0, 0) ==
                  unfailed_bg_id_nogate_scan(DOC_PAGE) + failed_bg_id_nogate_scan(DOC_PAGE),
              "page idx2 bg adopted img77 restored dec2x3: op 348 page 0 still (op 306 back to 1; op 345 counts 1 = unfailed scan + op 348 scan)");
        stamp_image(DOC_PAGE, 0, 0, 7, 20, 10, 0, 8);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_COUNT, DOC_PAGE, 0, 0, 0) ==
                  failed_bg_id_nogate_scan(DOC_PAGE) &&
              hokka_doc_state_op(DOC_IMAGE_BG_ID_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_COUNT, DOC_PAGE, 0, 0, 0) ==
                  unfailed_bg_id_nogate_scan(DOC_PAGE) + hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_COUNT, DOC_PAGE, 0, 0, 0) - unfailed_bg_id_nogate_scan(DOC_PAGE),
              "page idx0 owned adopted img7 dec0x8: op 348 page 0 still (failed+owner gates keep the owned adopted record out here while op 339 falls to 1; op 345 counts the bg record at 1)");
        stamp_image(DOC_PAGE, 2, 0, 77, 0, 1, 2, 3);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_COUNT, DOC_PAGE, 0, 0, 0) ==
                  failed_bg_id_nogate_scan(DOC_PAGE) &&
              hokka_doc_state_op(DOC_IMAGE_BG_ID_COUNT, DOC_PAGE, 0, 0, 0) ==
                  unfailed_bg_id_nogate_scan(DOC_PAGE) + failed_bg_id_nogate_scan(DOC_PAGE),
              "page idx2 bg adopted img77 nat0x1 dec2x3: op 348 page 0 still (failed gate drops the adopted bg record here while op 345 counts 1 and op 336 falls to 0), partition 1==1+0");
        stamp_image(DOC_PAGE, 2, 0, 77, 9, 0, 2, 3);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_ID_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_COUNT, DOC_PAGE, 0, 0, 0) ==
                  failed_bg_id_nogate_scan(DOC_PAGE),
              "page idx2 bg adopted img77 nat9x0 dec2x3: op 348 page 0 still (nat_h zero moves nothing here while op 345 holds at 1)");
        stamp_image(DOC_PAGE, 2, 0, 77, 9, 1, 2, 3);
        stamp_image(DOC_PAGE, 0, 0, 7, 20, 10, 5, 8);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_BG_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1,
              "page idx0 owned restored dec5x8 + bg restored: op 348 page 0 still (op 339 back to 2, op 336 back to 1)");
        stamp_image(DOC_PAGE, 2, 1, 77, 9, 1, 0, 3);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_ID_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_COUNT, DOC_PAGE, 0, 0, 0) ==
                  failed_bg_id_nogate_scan(DOC_PAGE) &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_COUNT, DOC_PAGE, 0, 0, 0) <=
                  hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0),
              "page idx2 bg failed img77 dec0x3: op 348 page 1 (no dims term here while op 330 falls to 0; op 345 counts 1, op 348 <= op 288)");
        stamp_image(DOC_PAGE, 2, 1, 77, 0, 1, 2, 3);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_ID_COUNT, DOC_PAGE, 0, 0, 0) ==
                  unfailed_bg_id_nogate_scan(DOC_PAGE) + failed_bg_id_nogate_scan(DOC_PAGE),
              "page idx2 bg failed img77 nat0x1 dec2x3: op 348 page 1 still (no dims term here while op 330 falls to 0), partition 1==0+1");
        stamp_image(DOC_PAGE, 2, 1, 77, 9, 1, 2, 3);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_ID_COUNT, DOC_PAGE, 0, 0, 0) ==
                  unfailed_bg_id_nogate_scan(DOC_PAGE) + hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_COUNT, DOC_PAGE, 0, 0, 0),
              "page idx2 bg failed img77 restored: op 348 page 1 still (op 330 back to 1; op 345 == unfailed scan + op 348)");
        stamp_image(DOC_PAGE, 2, 0, 77, 9, 1, 2, 3);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_ID_COUNT, DOC_PAGE, 0, 0, 0) ==
                  unfailed_bg_id_nogate_scan(DOC_PAGE) + failed_bg_id_nogate_scan(DOC_PAGE),
              "page idx2 bg adopted img77 again: op 348 page 0 (failed gate drops it here while op 324 counts 1), partition 1==1+0");
    }

"""
s = s[:start] + sec9 + s[end:]

# lifecycle + far-args chrome pins: chrome bg is ADOPTED img5 at that point -> 0
s = s.replace(
 "check(hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&\n              hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&\n              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE, 0, 0, 0) == 0",
 "check(hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&\n              hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&\n              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE, 0, 0, 0) == 0")
s = s.replace(
 "check(hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&\n              hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&\n              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1",
 "check(hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&\n              hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&\n              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1")
# far-args vars in sec8: page var ==0 chrome var ==1 in bgidcnt body became
# page_bg_id_nogate == 0 && chrome_bg_id_nogate == 1 under op348 rename?
# Variables were named page_bg_id_nogate; values pinned in check. Fix explicitly:
s = s.replace("chrome_bg_id_nogate == 1", "chrome_bg_id_nogate == 0")
s = s.replace("op 348 ignores arg1/arg2/arg_bytes (0/1)", "op 348 ignores arg1/arg2/arg_bytes (0/0)")
s = s.replace("(op 348 page 0 / chrome 1)", "(op 348 page 0 / chrome 0)")
s = s.replace("chrome 1 still; closed-document op 118", "chrome 0 still; closed-document op 118")
s = s.replace("fresh (op 348 page 0 -> 0 -> 0; chrome 1)", "fresh (op 348 page 0 -> 0 -> 0; chrome 0)")
s = s.replace("// 6. Pinning restamps: bg adopted img77 (op 348 climbs to 1 -",
              "// 6. Pinning restamps: bg adopted img77 (op 348 holds at 0 -")
s = s.replace("(op 348 chrome 1 - the failed bg record with img_id counts here;",
              "(op 348 chrome 1 - the failed bg record with img_id counts here;")
s = s.replace("bg_id_nogate_scan(", "bg_id_nogate_scan(")

(ROOT / "judges/multidoc/fbgidcnt_route_doc_test.c").write_text(s)
print("gen226 done")
print("target ==348 define:", "DOC_IMAGE_FAILED_BG_ID_COUNT 348u" in s)
print("target page ==1 (expect bg-failed77 + sec9 failed legs):", s.count(f"{T}, DOC_PAGE, 0, 0, 0) == 1"))
print("target chrome ==1 (expect chrome failed img5 only):", s.count(f"{T}, DOC_CHROME, 0, 0, 0) == 1"))
print("bgx226:", "bgx226" in s, "bgx223 leftover:", "bgx223" in s)
print("op345 leftover in body checks (parent pins OK):", s.count("DOC_IMAGE_BG_ID_COUNT"))
