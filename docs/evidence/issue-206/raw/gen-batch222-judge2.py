#!/usr/bin/env python3
"""Batch222 judge stage 2: target decoded-byte pins per stamp + strings + sec9.
Values from derive-batch222-decoded.py (70 rows 0 bad):
fresh 0/0; idx0adopt 160; idx1failed 244; bg stamps 244 (op245=268 at img77);
idx0 decw0/dech0 84; idx0 natw0/nath0 244; idx1 decw0/dech0 160; idx1 natw0/nath0 244;
rec0failedimg7 244; rec0failedimg0 84; chrome 48.
Part in stage1 body: partitions are 160==160+0, 244==160+84, 84==0+84, 160==160+0(failed-side 0? idx1 dec0: unfailed160+failed0), 244==0+244, 84==0+84, 48==0+48.
"""
import pathlib
ROOT = pathlib.Path.cwd()
p = ROOT / "judges/multidoc/owniddecb_route_doc_test.c"
s = p.read_text()
T = "DOC_IMAGE_OWNED_ID_DEC_BYTES"

def stamp_fix(stamp_line, oldval, newval):
    global s
    pat = stamp_line + f"\n        check(hokka_doc_state_op({T}, DOC_PAGE, 0, 0, 0) == {oldval} &&"
    assert pat in s, stamp_line + " old=" + str(oldval)
    s = s.replace(pat, stamp_line + f"\n        check(hokka_doc_state_op({T}, DOC_PAGE, 0, 0, 0) == {newval} &&", 1)

# Ordered as in file (stamp lines repeat; sequential replace(…,1) handles order)
stamp_fix("        stamp_image(DOC_PAGE, 0, 0, 7, 20, 10, 5, 8);", 800, 160)      # adopted
stamp_fix("        stamp_image(DOC_PAGE, 1, 1, 9, 5, 5, 3, 7);", 900, 244)      # idx1 failed
stamp_fix("        stamp_image(DOC_PAGE, 2, 1, 0, 9, 1, 2, 3);", 900, 244)      # bg failed img0
stamp_fix("        stamp_image(DOC_PAGE, 2, 0, 77, 9, 1, 2, 3);", 900, 244)     # bg adopted 77
stamp_fix("        stamp_image(DOC_PAGE, 2, 0, 0, 9, 1, 2, 3);", 900, 244)      # bg adopted 0
stamp_fix("        stamp_image(DOC_PAGE, 2, 0, 77, 9, 1, 2, 3);", 900, 244)     # bg adopted 77 again
stamp_fix("        stamp_image(DOC_PAGE, 2, 1, 77, 9, 1, 2, 3);", 900, 244)     # bg failed 77
stamp_fix("        stamp_image(DOC_PAGE, 2, 1, 0, 9, 1, 2, 3);", 900, 244)      # bg failed 0 b
stamp_fix("        stamp_image(DOC_PAGE, 2, 1, 0, 9, 1, 0, 3);", 900, 244)      # bg decw0
stamp_fix("        stamp_image(DOC_PAGE, 2, 1, 0, 9, 1, 2, 0);", 900, 244)      # bg dech0
stamp_fix("        stamp_image(DOC_PAGE, 2, 1, 0, 0, 1, 2, 3);", 900, 244)      # bg natw0
stamp_fix("        stamp_image(DOC_PAGE, 2, 1, 0, 9, 0, 2, 3);", 900, 244)      # bg nath0
stamp_fix("        stamp_image(DOC_PAGE, 2, 1, 0, 9, 1, 2, 3);", 900, 244)      # bg restored
stamp_fix("        stamp_image(DOC_PAGE, 0, 1, 7, 20, 10, 0, 8);", 900, 84)     # idx0 decw0
stamp_fix("        stamp_image(DOC_PAGE, 0, 0, 7, 20, 10, 5, 0);", 900, 84)     # idx0 dech0
stamp_fix("        stamp_image(DOC_PAGE, 0, 0, 7, 20, 10, 5, 8);", 900, 244)    # idx0 restored
stamp_fix("        stamp_image(DOC_PAGE, 0, 1, 7, 0, 10, 5, 8);", 100, 244)     # idx0 natw0
stamp_fix("        stamp_image(DOC_PAGE, 0, 0, 7, 20, 0, 5, 8);", 100, 244)     # idx0 nath0
stamp_fix("        stamp_image(DOC_PAGE, 0, 0, 7, 20, 10, 5, 8);", 900, 244)    # idx0 restored2
stamp_fix("        stamp_image(DOC_PAGE, 1, 1, 9, 5, 5, 0, 7);", 900, 160)      # idx1 decw0
stamp_fix("        stamp_image(DOC_PAGE, 1, 1, 9, 5, 5, 3, 7);", 900, 244)      # idx1 restored
stamp_fix("        stamp_image(DOC_PAGE, 1, 1, 9, 0, 5, 3, 7);", 800, 244)      # idx1 natw0
stamp_fix("        stamp_image(DOC_PAGE, 1, 1, 9, 5, 5, 3, 7);", 900, 244)      # idx1 restored2
stamp_fix("        stamp_image(DOC_PAGE, 1, 1, 9, 5, 0, 3, 7);", 800, 244)      # idx1 nath0
stamp_fix("        stamp_image(DOC_PAGE, 1, 1, 9, 5, 5, 3, 7);", 900, 244)      # idx1 restored3
stamp_fix("        stamp_image(DOC_PAGE, 1, 1, 9, 5, 5, 3, 0);", 900, 160)      # idx1 dech0
stamp_fix("        stamp_image(DOC_PAGE, 1, 1, 9, 5, 5, 3, 7);", 900, 244)      # idx1 restored4
stamp_fix("        stamp_image(DOC_PAGE, 0, 1, 7, 20, 10, 5, 8);", 900, 244)    # rec0 failed img7
stamp_fix("        stamp_image(DOC_PAGE, 0, 1, 0, 20, 10, 5, 8);", 100, 84)     # rec0 failed img0
stamp_fix("        stamp_image(DOC_PAGE, 0, 0, 7, 20, 10, 5, 8);", 900, 244)    # rec0 restored3
# chrome 64 -> 48 (all target chrome pins)
s = s.replace(f"hokka_doc_state_op({T}, DOC_CHROME, 0, 0, 0) == 64 &&",
              f"hokka_doc_state_op({T}, DOC_CHROME, 0, 0, 0) == 48 &&")
s = s.replace("check(page_own_id_dec == 900 && chrome_own_id_dec == 64 &&",
              "check(page_own_id_dec == 244 && chrome_own_id_dec == 48 &&")
# sec7 page pin inside chrome check: ==900 -> ==244 (first occurrence context: DOC_IMAGE_IMG_ID CHROME 1)
old = f"hokka_doc_state_op({T}, DOC_PAGE, 0, 0, 0) == 900 &&\n              hokka_doc_state_op(DOC_IMAGE_IMG_ID, DOC_CHROME, 1, 0, 0) == 5"
assert old in s
s = s.replace(old, f"hokka_doc_state_op({T}, DOC_PAGE, 0, 0, 0) == 244 &&\n              hokka_doc_state_op(DOC_IMAGE_IMG_ID, DOC_CHROME, 1, 0, 0) == 5", 1)

# ---- strings
repl = [
 ("op 344 page 900 still", "op 344 page 244 still"),
 ("op 344 page 900 (", "op 344 page 244 ("),
 ("op 344 page 900,", "op 344 page 244,"),
 ("op 344 page 100 (", "op 344 page 84 ("),
 ("op 344 page 800 (", "op 344 page 160 ("),
 ("op 344 chrome 64 (", "op 344 chrome 48 ("),
 ("op 344 chrome 64 still", "op 344 chrome 48 still"),
 ("op 344 page 900 / chrome 64", "op 344 page 244 / chrome 48"),
 ("(900/64)", "(244/48)"),
 ("partition 900==800+100", "partition 244==160+84"),
 ("partition 900==0+900", "partition 244==0+244"),
 ("partition 100==0+100", "partition 84==0+84"),
 ("partition 64==0+64 chrome", "partition 48==0+48 chrome"),
 ("op 344 <= op 293", "op 344 <= op 293"),
 ("op 345", "op 344"),  # safety: any stray
]
for a,b in repl: s = s.replace(a,b)
s = s.replace("op 344 page 900", "op 344 page 244")
s = s.replace("op 344 chrome 64", "op 344 chrome 48")
s = s.replace("op 344 page 800", "op 344 page 160")
# specific meaningful strings (post generic)
sfix = [
 ('"page idx0 owned adopted img7 nat20x10 dec5x8: op 344 page 160 (owned adopted record with img_id weighs here by natural bytes with no failed/dims term; op 342 counts 1, op 340 weighs 800, op 341 weighs 160, op 229 holds at 0), op 253 pinned 1, partition 800==800+0"',
  '"page idx0 owned adopted img7 nat20x10 dec5x8: op 344 page 160 (owned adopted record with img_id weighs here by decoded bytes with no failed/dims term; op 343 weighs 800, op 340 weighs 800, op 341 weighs 160, op 229 holds at 0), op 253 pinned 1, partition 160==160+0"'),
 ('"page idx1 owned failed img9 nat5x5 dec3x7: op 344 page 244 (no failed term - the failed owned record with img_id weighs here too while op 335 weighs 84, op 334 weighs 100, op 339 counts 2, op 229 weighs 84, op 275 holds at 800), op 253 pinned 2, op 211 pinned 1, partition 244==160+84"',
  '"page idx1 owned failed img9 nat5x5 dec3x7: op 344 page 244 (no failed term - the failed owned record with img_id weighs here too while op 335 weighs 84, op 334 weighs 100, op 339 counts 2, op 229 weighs 84, op 275 holds at 800), op 253 pinned 2, op 211 pinned 1, partition 244==160+84"'),
]
for a,b in sfix:
    if a in s: s = s.replace(a,b)
    else: print("SKIP sfix:", a[:90])
# dec/nat zero string semantics
sub = [
 ('"page idx0 owned img7 nat20x10 dec0x8: op 344 page 84 (no dims gate here - the dec-zero stamp charges nothing; op 335 holds at 84 beside it), partition 244==160+84"',
  '"page idx0 owned img7 nat20x10 dec0x8: op 344 page 84 (dec_w zero charges a zero term here - the charge rides the product; op 335 holds at 84 beside it), partition 84==0+84"'),
 ('"page idx0 owned img7 nat20x10 dec5x0: op 344 page 244 (dec_h zero stamp drops the owned record here)"',
  '"page idx0 owned img7 nat20x10 dec5x0: op 344 page 84 (dec_h zero charges a zero term here)"'),
 ('"page idx0 owned img7 nat0x10 dec5x8: op 344 page 84 (nat_w zero charges a zero term here - the charge rides the product)"',
  '"page idx0 owned img7 nat0x10 dec5x8: op 344 page 244 (nat_w zero moves nothing here - no nat dims term; op 340 falls to 100)"'),
 ('"page idx0 owned img7 nat20x0 dec5x8: op 344 page 84 (nat_h zero charges a zero term here)"',
  '"page idx0 owned img7 nat20x0 dec5x8: op 344 page 244 (nat_h zero moves nothing here; op 340 falls to 100)"'),
 ('"page idx1 owned failed img9 nat5x5 dec0x7: op 344 page 244 (dec zero stamp drops this owned record here)"',
  '"page idx1 owned failed img9 nat5x5 dec0x7: op 344 page 160 (dec_w zero charges a zero term here)"'),
 ('"page idx1 owned failed img9 nat0x5 dec3x7: op 344 page 244 (nat_w zero charges a zero term here)"',
  '"page idx1 owned failed img9 nat0x5 dec3x7: op 344 page 244 (nat_w zero moves nothing here)"'),
 ('"page idx1 owned failed img9 nat5x0 dec3x7: op 344 page 244 (nat_h zero charges a zero term here; op 344 <= op 292/op 245 still)"',
  '"page idx1 owned failed img9 nat5x0 dec3x7: op 344 page 244 (nat_h zero moves nothing here; op 344 <= op 293/op 245 still)"'),
 ('"page idx1 owned failed img9 nat5x5 dec3x0: op 344 page 244 (dec_h zero stamp drops this owned record here)"',
  '"page idx1 owned failed img9 nat5x5 dec3x0: op 344 page 160 (dec_h zero charges a zero term here)"'),
 ('"page idx0 owned failed img7 nat20x10 dec5x8: op 344 page 244 still (no failed term - both owned records with img_id weigh here while op 335 weighs 244, op 340 weighs 900, op 339 counts 2, op 317 weighs 244, op 229 weighs 244), partition 244==0+244"',
  '"page idx0 owned failed img7 nat20x10 dec5x8: op 344 page 244 still (no failed term - both owned records with img_id weigh here while op 335 weighs 244, op 343 weighs 900, op 340 weighs 900, op 339 counts 2, op 317 weighs 244, op 229 weighs 244), partition 244==0+244"'),
 ('"page idx0 owned failed img0 nat20x10 dec5x8: op 344 page 84 (img_id gate drops rec0 here while op 292 still weighs 900 and op 317 still weighs 244; op 229 weighs 84), partition 84==0+84"',
  '"page idx0 owned failed img0 nat20x10 dec5x8: op 344 page 84 (img_id gate drops rec0 here while op 293 still weighs 244 and op 317 still weighs 244; op 229 weighs 84), partition 84==0+84"'),
 ('"chrome idx0 failed img11 nat4x4 dec2x6 + idx1 bg failed img5 nat6x3 dec2x1: op 344 chrome 48 (failed owned record with img_id weighs here by natural bytes with no failed/dims term; op 342 counts 1, op 340 chrome 64 beside it, op 229 chrome 56), op 344 page 244 still, partition 48==0+48 chrome"',
  '"chrome idx0 failed img11 nat4x4 dec2x6 + idx1 bg failed img5 nat6x3 dec2x1: op 344 chrome 48 (failed owned record with img_id weighs here by decoded bytes with no failed/dims term; op 343 chrome 64 beside it, op 342 counts 1, op 340 chrome 64 beside it, op 229 chrome 56), op 344 page 244 still, partition 48==0+48 chrome"'),
 ('"chrome idx1 bg adopted img5 nat6x3 dec2x1: op 344 chrome 48 still (no failed term - the failed owned record with img_id still weighs here;',
  '"chrome idx1 bg adopted img5 nat6x3 dec2x1: op 344 chrome 48 still (no failed term - the failed owned record with img_id still weighs here;'),
 ("op 344 <= op 292/op 245", "op 344 <= op 293/op 245"),
 ("op 292 still weighs", "op 293 still weighs"),
 ("op 244 weighs 936", "op 245 weighs 268"),
 ("op 244 climbs to 936", "op 245 climbs to 268"),
 ("op 340 falls to 100 while op 344 holds at 244", "op 341 falls to 84 while op 344 falls to 84"),
]
for a,b in sub:
    if a in s: s = s.replace(a,b,1)
    else: print("SKIP sub:", a[:100])

# ---- rewrite sec9
start = s.index("    // 9. Gate separations past the probe stamps:")
end = s.index("    // 10. Lifecycle:", start)
sec9 = """    // 9. Gate separations past the probe stamps: bg record
    //    restamped img77 at dec_w 0 (op306 falls to 0 while op344
    //    holds at 244 - the bg dec zero charges nothing here;
    //    op245 holds at 244 = op344 + bg scan at dec0),
    //    bg restored img77 at both dims (op306 back to 1; op245
    //    climbs to 268), owned idx0 at dec_w 0 with img7 (op344
    //    falls to 84 with the charge - the dec separation rides
    //    the product; op343 still weighs 900), owned idx0 at
    //    nat_w 0 (op344 holds at 244 - no nat dims term here;
    //    op343 falls to 100), bg img77 at dec_w 0 (op245 falls
    //    to 244 while op344 holds - the owner gate keeps the
    //    bg record out either way).
    {
        stamp_image(DOC_PAGE, 2, 0, 77, 9, 1, 0, 3);
        check(hokka_doc_state_op(DOC_IMAGE_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 244 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  own_id_dec_scan(DOC_PAGE) &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 244 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) +
                  bg_id_dec_scan(DOC_PAGE) ==
                  hokka_doc_state_op(DOC_IMAGE_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0),
              "page idx2 bg adopted img77 dec0x3: op 344 page 244 still (bg dec zero charges nothing here while op 306 falls to 0; op 245 weighs 244 = op 344 + bg scan)");
        stamp_image(DOC_PAGE, 2, 0, 77, 9, 1, 2, 3);
        check(hokka_doc_state_op(DOC_IMAGE_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 244 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  own_id_dec_scan(DOC_PAGE) &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) +
                  bg_id_dec_scan(DOC_PAGE) ==
                  hokka_doc_state_op(DOC_IMAGE_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0),
              "page idx2 bg adopted img77 restored dec2x3: op 344 page 244 still (op 306 back to 1; op 245 = op 344 + bg scan)");
        stamp_image(DOC_PAGE, 0, 0, 7, 20, 10, 0, 8);
        check(hokka_doc_state_op(DOC_IMAGE_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  own_id_dec_scan(DOC_PAGE) &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  unfailed_own_id_dec_scan(DOC_PAGE) + failed_own_id_dec_scan(DOC_PAGE),
              "page idx0 owned adopted img7 dec0x8: op 344 page 84 (dec charge rides the product here; op 343 still weighs 900), partition 84==0+84");
        stamp_image(DOC_PAGE, 0, 0, 7, 0, 10, 5, 8);
        check(hokka_doc_state_op(DOC_IMAGE_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  own_id_dec_scan(DOC_PAGE) &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  unfailed_own_id_dec_scan(DOC_PAGE) + failed_own_id_dec_scan(DOC_PAGE),
              "page idx0 owned adopted img7 nat0x10 dec0x8: op 344 page 84 still (no nat dims term here while op 343 falls to 100), partition 84==0+84");
        stamp_image(DOC_PAGE, 2, 0, 77, 0, 1, 2, 3);
        check(hokka_doc_state_op(DOC_IMAGE_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 244 &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 268 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  own_id_dec_scan(DOC_PAGE),
              "page idx2 bg adopted img77 nat0x1 dec2x3: op 344 page 244 (owner gate keeps the bg record out; op 245 weighs 268)");
        stamp_image(DOC_PAGE, 2, 0, 77, 9, 1, 2, 3);
        stamp_image(DOC_PAGE, 0, 0, 7, 20, 10, 5, 8);
        check(hokka_doc_state_op(DOC_IMAGE_OWNED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 244 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 244 &&
              hokka_doc_state_op(DOC_IMAGE_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 268,
              "page idx0 owned restored nat20x10 + bg img77 restored: op 344 page 244 (op 341 back to 244; op 245 back to 268)");
    }

"""
s = s[:start] + sec9 + s[end:]
p.write_text(s)
print("stage2 done")
print("target page ==0/84/160/244:", [s.count(f"{T}, DOC_PAGE, 0, 0, 0) == {v}") for v in (0,84,160,244)])
print("leftover page ==100/800/900:", [s.count(f"{T}, DOC_PAGE, 0, 0, 0) == {v}") for v in (100,800,900)])
print("target chrome ==0/48:", [s.count(f"{T}, DOC_CHROME, 0, 0, 0) == {v}") for v in (0,48)], "leftover 64:", s.count(f"{T}, DOC_CHROME, 0, 0, 0) == 64"))
print("inside 293/245:", s.count("DOC_IMAGE_OWNED_DEC_BYTES, DOC_PAGE"), s.count("DOC_IMAGE_ID_DEC_BYTES, DOC_PAGE"))
