#!/usr/bin/env python3
"""Batch223 judge stage 2: target count pins per stamp + strings + sec9.
Values from derive-batch223-count.py (70 rows 0 bad):
fresh 0; idx0adopt 0; idx1failed 0; bg failed img0 0; bg adopted img77 1;
bg adopted img0 0; bg adopted img77 again 1; bg failed img77 1;
bg failed img0 b 0; bg decw0/dech0/natw0/nath0 (img0) 0; bg restored 0;
idx0 decw0/dech0/restored/natw0/nath0/restored2 0; idx1 decw0/restored/
natw0/restored2/nath0/restored3/dech0/restored4 0; rec0 failed img7 0;
rec0 failed img0 0; rec0 restored3 0; chrome bg img5 1 (failed+adopted).
Partitions: 0==0+0 everywhere except bg-img77 (1==1+0 adopted, 1==0+1 failed)
and chrome (1==0+1 failed, 1==1+0 adopted).
Inside legs: <= op288 (BG_COUNT) everywhere transposed; the rec0-img0,
idx1-nath0 and chrome legs also get <= op243 (ID_COUNT).
"""
import pathlib
ROOT = pathlib.Path.cwd()
p = ROOT / "judges/multidoc/bgidcnt_route_doc_test.c"
s = p.read_text()
T = "DOC_IMAGE_BG_ID_COUNT"

# inside legs: retarget parent to BG_COUNT (288); add ID_COUNT second leg on 3 stamps
n_before = s.count("DOC_IMAGE_OWNED_COUNT, DOC_PAGE, 0, 0, 0) &&\n              hokka_doc_state_op(DOC_IMAGE_BG_ID_COUNT")
s = s.replace("hokka_doc_state_op(DOC_IMAGE_BG_ID_COUNT, DOC_PAGE, 0, 0, 0) <=\n                  hokka_doc_state_op(DOC_IMAGE_OWNED_COUNT, DOC_PAGE, 0, 0, 0) &&",
              "hokka_doc_state_op(DOC_IMAGE_BG_ID_COUNT, DOC_PAGE, 0, 0, 0) <=\n                  hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) &&")
s = s.replace("hokka_doc_state_op(DOC_IMAGE_BG_ID_COUNT, DOC_CHROME, 0, 0, 0) <=\n                  hokka_doc_state_op(DOC_IMAGE_OWNED_COUNT, DOC_CHROME, 0, 0, 0) &&",
              "hokka_doc_state_op(DOC_IMAGE_BG_ID_COUNT, DOC_CHROME, 0, 0, 0) <=\n                  hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_CHROME, 0, 0, 0) &&")
print("inside retargeted, leftover OWNED_COUNT in <= legs:", "DOC_IMAGE_OWNED_COUNT, DOC_PAGE, 0, 0, 0) &&\n              hokka_doc_state_op(DOC_IMAGE_BG_ID_COUNT" in s)

def stamp_fix(stamp_line, oldval, newval):
    global s
    pat = stamp_line + f"\n        check(hokka_doc_state_op({T}, DOC_PAGE, 0, 0, 0) == {oldval} &&"
    assert pat in s, stamp_line + " old=" + str(oldval)
    s = s.replace(pat, stamp_line + f"\n        check(hokka_doc_state_op({T}, DOC_PAGE, 0, 0, 0) == {newval} &&", 1)

stamp_fix("        stamp_image(DOC_PAGE, 0, 0, 7, 20, 10, 5, 8);", 1, 0)      # adopted
stamp_fix("        stamp_image(DOC_PAGE, 1, 1, 9, 5, 5, 3, 7);", 2, 0)      # idx1 failed
stamp_fix("        stamp_image(DOC_PAGE, 2, 1, 0, 9, 1, 2, 3);", 2, 0)      # bg failed img0
stamp_fix("        stamp_image(DOC_PAGE, 2, 0, 77, 9, 1, 2, 3);", 2, 1)     # bg adopted 77
stamp_fix("        stamp_image(DOC_PAGE, 2, 0, 0, 9, 1, 2, 3);", 2, 0)      # bg adopted 0
stamp_fix("        stamp_image(DOC_PAGE, 2, 0, 77, 9, 1, 2, 3);", 2, 1)     # bg adopted 77 again
stamp_fix("        stamp_image(DOC_PAGE, 2, 1, 77, 9, 1, 2, 3);", 2, 1)     # bg failed 77
stamp_fix("        stamp_image(DOC_PAGE, 2, 1, 0, 9, 1, 2, 3);", 2, 0)      # bg failed 0 b
stamp_fix("        stamp_image(DOC_PAGE, 2, 1, 0, 9, 1, 0, 3);", 2, 0)      # bg decw0
stamp_fix("        stamp_image(DOC_PAGE, 2, 1, 0, 9, 1, 2, 0);", 2, 0)      # bg dech0
stamp_fix("        stamp_image(DOC_PAGE, 2, 1, 0, 0, 1, 2, 3);", 2, 0)      # bg natw0
stamp_fix("        stamp_image(DOC_PAGE, 2, 1, 0, 9, 0, 2, 3);", 2, 0)      # bg nath0
stamp_fix("        stamp_image(DOC_PAGE, 2, 1, 0, 9, 1, 2, 3);", 2, 0)      # bg restored
stamp_fix("        stamp_image(DOC_PAGE, 0, 1, 7, 20, 10, 0, 8);", 2, 0)     # idx0 decw0
stamp_fix("        stamp_image(DOC_PAGE, 0, 0, 7, 20, 10, 5, 0);", 2, 0)     # idx0 dech0
stamp_fix("        stamp_image(DOC_PAGE, 0, 0, 7, 20, 10, 5, 8);", 2, 0)    # idx0 restored
stamp_fix("        stamp_image(DOC_PAGE, 0, 1, 7, 0, 10, 5, 8);", 2, 0)     # idx0 natw0
stamp_fix("        stamp_image(DOC_PAGE, 0, 0, 7, 20, 0, 5, 8);", 2, 0)     # idx0 nath0
stamp_fix("        stamp_image(DOC_PAGE, 0, 0, 7, 20, 10, 5, 8);", 2, 0)    # idx0 restored2
stamp_fix("        stamp_image(DOC_PAGE, 1, 1, 9, 5, 5, 0, 7);", 2, 0)      # idx1 decw0
stamp_fix("        stamp_image(DOC_PAGE, 1, 1, 9, 5, 5, 3, 7);", 2, 0)      # idx1 restored
stamp_fix("        stamp_image(DOC_PAGE, 1, 1, 9, 0, 5, 3, 7);", 2, 0)      # idx1 natw0
stamp_fix("        stamp_image(DOC_PAGE, 1, 1, 9, 5, 5, 3, 7);", 2, 0)      # idx1 restored2
stamp_fix("        stamp_image(DOC_PAGE, 1, 1, 9, 5, 0, 3, 7);", 2, 0)      # idx1 nath0
stamp_fix("        stamp_image(DOC_PAGE, 1, 1, 9, 5, 5, 3, 7);", 2, 0)      # idx1 restored3
stamp_fix("        stamp_image(DOC_PAGE, 1, 1, 9, 5, 5, 3, 0);", 2, 0)      # idx1 dech0
stamp_fix("        stamp_image(DOC_PAGE, 1, 1, 9, 5, 5, 3, 7);", 2, 0)      # idx1 restored4
stamp_fix("        stamp_image(DOC_PAGE, 0, 1, 7, 20, 10, 5, 8);", 2, 0)    # rec0 failed img7
stamp_fix("        stamp_image(DOC_PAGE, 0, 1, 0, 20, 10, 5, 8);", 1, 0)     # rec0 failed img0
stamp_fix("        stamp_image(DOC_PAGE, 0, 0, 7, 20, 10, 5, 8);", 2, 0)    # rec0 restored3
# chrome page pin inside sec7 check: ==2 -> ==0
old = f"hokka_doc_state_op({T}, DOC_PAGE, 0, 0, 0) == 2 &&\n              hokka_doc_state_op(DOC_IMAGE_IMG_ID, DOC_CHROME, 1, 0, 0) == 5"
assert old in s
s = s.replace(old, f"hokka_doc_state_op({T}, DOC_PAGE, 0, 0, 0) == 0 &&\n              hokka_doc_state_op(DOC_IMAGE_IMG_ID, DOC_CHROME, 1, 0, 0) == 5", 1)
# lifecycle chrome pin: ==1 stays 1 (bg img5 adopted) - no change; page 0 stays.
# sec8 page pin: page_bg_id_nogate == 2 -> 0 (value captured at that point is page target 0)
for a, b in [("check(page_bg_id_nogate == 2 && chrome_bg_id_nogate == 1 &&",
              "check(page_bg_id_nogate == 0 && chrome_bg_id_nogate == 1 &&"),
             ("const uint64_t page_bg_id_nogate =", "const uint64_t page_bg_id_nogate =")]:
    if a in s: s = s.replace(a, b, 1)

# ---- strings: rewrite the meaningful ones wholesale where simple string fixes suffice
subs = [
 ("op 345 page 2 still (owner gate holds the bg record out here while op 324 counts 1, op 314 falls to 0, op 326 weighs 24, op 330 holds at 0), partition 2==1+1",
  "op 345 page 1 (owner gate counts the bg record here while op 324 counts 1, op 314 falls to 0, op 326 weighs 24, op 330 holds at 0), partition 1==1+0"),
 ("op 345 page 2 still (owner gate holds the bg record out here while op 306 still counts it and op 323 weighs 24; op 324 falls to 0), partition 2==1+1",
  "op 345 page 0 (img_id gate drops the bg record here while op 306 still counts it and op 323 weighs 24; op 324 falls to 0), partition 0==0+0"),
 ("op 345 page 2 still (owner gate holds the bg record out here; op 326 weighs 24, op 314 falls to 0, op 330 holds at 0), partition 2==1+1",
  "op 345 page 1 still (owner gate counts the bg record here; op 326 weighs 24, op 314 falls to 0, op 330 holds at 0), partition 1==1+0"),
 ("op 345 page 2 still (owner gate holds the bg record out here; op 330 climbs to 1, op 324 falls to 0, op 314 weighs 24, op 229 weighs 108), partition 2==1+1",
  "op 345 page 1 still (no failed term - the failed bg record with img_id counts here while op 330 climbs to 1, op 324 falls to 0, op 314 weighs 24, op 229 weighs 108), partition 1==0+1"),
 ("op 345 page 2 still (owner gate holds the bg record out here while op 306 still counts it and op 314 still weighs 24), partition 2==1+1",
  "op 345 page 0 still (img_id gate drops the bg record here while op 306 still counts it and op 314 still weighs 24), partition 0==0+0"),
 ("op 345 page 2 still (bg zero-dec stamp moves nothing here; op 306 falls to 0)",
  "op 345 page 0 still (bg img_id-0 dec-zero stamp moves nothing here; op 306 falls to 0)"),
 ("op 345 page 2 still (bg dec_h zero stamp moves nothing here)",
  "op 345 page 0 still (bg img_id-0 dec_h zero stamp moves nothing here)"),
 ("op 345 page 2 still (bg nat zero stamp moves nothing here)",
  "op 345 page 0 still (bg img_id-0 nat zero stamp moves nothing here)"),
 ("op 345 page 2 still (bg nat_h zero stamp moves nothing here)",
  "op 345 page 0 still (bg img_id-0 nat_h zero stamp moves nothing here)"),
 ("op 345 page 2 still (owner gate holds the bg record out here while op 330 holds at 0; op 314 back to 24, op 289 pinned 36), partition 2==1+1",
  "op 345 page 0 still (img_id gate holds the bg record out here while op 330 holds at 0; op 314 back to 24, op 289 pinned 36), partition 0==0+0"),
 ("op 345 page 2 (dec gate drops the owned record here; op 335 holds at 84 beside it), partition 2==1+1",
  "op 345 page 0 (dec-zero stamp on the owned record moves nothing here; op 335 holds at 84 beside it), partition 0==0+0"),
 ("op 345 page 2 (dec_h zero stamp drops the owned record here)",
  "op 345 page 0 (dec_h zero stamp on the owned record moves nothing here)"),
 ("op 345 page 2 (owned restored adopted record weighs here again), op 253 pinned 3",
  "op 345 page 0 still (owned record restored moves nothing here), op 253 pinned 3"),
 ("op 345 page 2 (nat zero stamp drops the owned record here)",
  "op 345 page 0 (nat-zero stamp on the owned record moves nothing here)"),
 ("op 345 page 2 (nat_h zero stamp drops the owned record here)",
  "op 345 page 0 (nat_h zero stamp on the owned record moves nothing here)"),
 ("op 345 page 2 (owned restored weighs here again), op 253 pinned 3",
  "op 345 page 0 still (owned record restored moves nothing here), op 253 pinned 3"),
 ("op 345 page 2 (dec zero stamp drops this owned record here)",
  "op 345 page 0 (dec-zero stamp on the failed owned record moves nothing here)"),
 ("op 345 page 2 (failed owned record with img_id weighs here again), partition 2==1+1",
  "op 345 page 0 still (failed owned record with img_id never weighed here), partition 0==0+0"),
 ("op 345 page 2 (nat zero stamp drops this owned record here)",
  "op 345 page 0 (nat-zero stamp on the failed owned record moves nothing here)"),
 ("op 345 page 2 still, partition 2==1+1",
  "op 345 page 0 still, partition 0==0+0"),
 ("op 345 page 2 (nat_h zero stamp drops this owned record here; op 345 <= op 291 still)",
  "op 345 page 0 (nat_h zero stamp on the failed owned record moves nothing here; op 345 <= op 288 still)"),
 ("op 345 page 2 still, op 253 pinned 3, partition 2==1+1",
  "op 345 page 0 still, op 253 pinned 3, partition 0==0+0"),
 ("op 345 page 2 (dec_h zero stamp drops this owned record here)",
  "op 345 page 0 (dec_h zero stamp on the failed owned record moves nothing here)"),
 ("op 345 page 2 still (no failed term - both owned records with img_id weigh here while op 335 weighs 244, op 340 weighs 900, op 339 counts 2, op 317 weighs 244, op 229 weighs 244), partition 2==0+2",
  "op 345 page 0 still (no failed term - both owned records with img_id never weighed here while op 335 weighs 244, op 340 weighs 900, op 339 counts 2, op 317 weighs 244, op 229 weighs 244), partition 0==0+0"),
 ("op 345 page 2 (img_id gate drops rec0 here while op 311 still weighs 244 and op 317 still weighs 244; op 229 weighs 84), partition 2==1+1",
  "op 345 page 0 still (owned img_id-0 restamp moves nothing here while op 311 still weighs 244 and op 317 still weighs 244; op 229 weighs 84), partition 0==0+0"),
 ("op 345 page 2 (owned record weighs here again; op 329 weighs 160, op 317 holds at 84), op 253 pinned 3, partition 2==1+1",
  "op 345 page 0 still (owned record restored moves nothing here; op 329 weighs 160, op 317 holds at 84), op 253 pinned 3, partition 0==0+0"),
 ("op 345 page 1 (owned adopted record with img_id counts here with no failed/dims term; op 339 counts 1, op 340 weighs 800, op 341 weighs 160, op 229 holds at 0), op 253 pinned 1, partition 1==1+0",
  "op 345 page 0 (owned adopted record with img_id never counted here; op 339 counts 1, op 340 weighs 800, op 341 weighs 160, op 229 holds at 0), op 253 pinned 1, partition 0==0+0"),
 ("op 345 page 2 (no failed term - the failed owned record with img_id counts here too while op 335 weighs 84, op 334 weighs 100, op 339 counts 2, op 229 weighs 84, op 275 holds at 800), op 253 pinned 2, op 211 pinned 1, partition 2==1+1",
  "op 345 page 0 still (no failed term - the failed owned record with img_id never counted here while op 335 weighs 84, op 334 weighs 100, op 339 counts 2, op 229 weighs 84, op 275 holds at 800), op 253 pinned 2, op 211 pinned 1, partition 0==0+0"),
 ("op 345 page 2 still (owner gate drops the bg record here while op 306 counts it and op 314 weighs 24; op 330 holds at 0), op 253 pinned 3, partition 2==1+1",
  "op 345 page 0 still (img_id gate drops the bg record here while op 306 counts it and op 314 weighs 24; op 330 holds at 0), op 253 pinned 3, partition 0==0+0"),
 ("op 345 chrome 1 (failed owned record with img_id counts here with no failed/dims term; op 339 counts 1, op 334 chrome 64 beside it, op 229 chrome 56), op 345 page 2 still, partition 1==0+1 chrome",
  "op 345 chrome 1 (failed background record with img_id counts here with no failed/dims term; op 336 counts 1, op 331 chrome 72 beside it, op 229 chrome 56), op 345 page 0 still, partition 1==0+1 chrome"),
 ("op 345 chrome 1 still (no failed term - the failed owned record with img_id still counts here; op 324 counts 1, op 326 weighs 8, op 314 falls to 0), partition 1==0+1 chrome",
  "op 345 chrome 1 still (no failed term - the failed bg record with img_id still counts here; op 324 counts 1, op 326 weighs 8, op 314 falls to 0), partition 1==1+0 chrome"),
 ("fresh loads: op 345 page 0 / chrome 0 (no adopted owned record yet), op 328/op 334 pinned 0/0, partition 0==0+0",
  "fresh loads: op 345 page 0 / chrome 0 (no adopted background record yet), op 328/op 334 pinned 0/0, partition 0==0+0"),
 ("op 345 <= op 291", "op 345 <= op 288"),
]
for a, b in subs:
    if a in s:
        s = s.replace(a, b, 1)
    else:
        print("SKIP sub:", a[:110])

# ---- rewrite sec9
start = s.index("    // 9. Dims-gate separations past the probe stamps:")
end = s.index("    // 10. Lifecycle:", start)
sec9 = """    // 9. Dims/owner separations past the probe stamps: bg record
    //    restamped img77 at dec_w 0 (op306 falls to 0 while op345
    //    holds at 1 - no dims term; op243 counts 3 = op345 + owned
    //    scan), bg restored img77 at both dims (op306 back to 1),
    //    owned idx0 at dec_w 0 with img7 (op339 falls to 1 while
    //    op345 holds at 0 - the owner gate keeps the owned record
    //    out), bg img77 at nat_w 0 (op345 holds at 1 while op336
    //    falls to 0 - no nat dims term here).
    {
        stamp_image(DOC_PAGE, 2, 0, 77, 9, 1, 0, 3);
        check(hokka_doc_state_op(DOC_IMAGE_BG_ID_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_ID_COUNT, DOC_PAGE, 0, 0, 0) ==
                  bg_id_nogate_scan(DOC_PAGE) &&
              hokka_doc_state_op(DOC_IMAGE_ID_COUNT, DOC_PAGE, 0, 0, 0) == 3 &&
              hokka_doc_state_op(DOC_IMAGE_BG_ID_COUNT, DOC_PAGE, 0, 0, 0) +
                  own_id_nogate_scan(DOC_PAGE) ==
                  hokka_doc_state_op(DOC_IMAGE_ID_COUNT, DOC_PAGE, 0, 0, 0),
              "page idx2 bg adopted img77 dec0x3: op 345 page 1 still (no dims term here while op 306 falls to 0; op 243 counts 3 = op 345 + owned scan)");
        stamp_image(DOC_PAGE, 2, 0, 77, 9, 1, 2, 3);
        check(hokka_doc_state_op(DOC_IMAGE_BG_ID_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_ID_COUNT, DOC_PAGE, 0, 0, 0) ==
                  bg_id_nogate_scan(DOC_PAGE),
              "page idx2 bg adopted img77 restored dec2x3: op 345 page 1 still (op 306 back to 1)");
        stamp_image(DOC_PAGE, 0, 0, 7, 20, 10, 0, 8);
        check(hokka_doc_state_op(DOC_IMAGE_BG_ID_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_ID_COUNT, DOC_PAGE, 0, 0, 0) ==
                  bg_id_nogate_scan(DOC_PAGE) &&
              hokka_doc_state_op(DOC_IMAGE_BG_ID_COUNT, DOC_PAGE, 0, 0, 0) ==
                  unfailed_bg_id_nogate_scan(DOC_PAGE) + failed_bg_id_nogate_scan(DOC_PAGE),
              "page idx0 owned adopted img7 dec0x8: op 345 page 1 still (no dims term here while op 339 falls to 1), partition 1==1+0");
        stamp_image(DOC_PAGE, 2, 0, 77, 0, 1, 2, 3);
        check(hokka_doc_state_op(DOC_IMAGE_BG_ID_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_ID_COUNT, DOC_PAGE, 0, 0, 0) ==
                  bg_id_nogate_scan(DOC_PAGE) &&
              hokka_doc_state_op(DOC_IMAGE_BG_ID_COUNT, DOC_PAGE, 0, 0, 0) ==
                  unfailed_bg_id_nogate_scan(DOC_PAGE) + failed_bg_id_nogate_scan(DOC_PAGE),
              "page idx2 bg adopted img77 nat0x1 dec2x3: op 345 page 1 still (no nat dims term here while op 336 falls to 0), partition 1==1+0");
        stamp_image(DOC_PAGE, 2, 0, 77, 9, 1, 2, 3);
        stamp_image(DOC_PAGE, 0, 0, 7, 20, 10, 5, 8);
        check(hokka_doc_state_op(DOC_IMAGE_BG_ID_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_BG_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1,
              "page idx0 owned restored dec5x8 + bg restored: op 345 page 1 still (op 339 back to 2, op 336 back to 1)");
    }

"""
s = s[:start] + sec9 + s[end:]
# fix stale comment values in sec6/7/8 headers
s = s.replace("// 6. Pinning restamps: bg adopted img77 (op 345 holds at 2 -",
              "// 6. Pinning restamps: bg adopted img77 (op 345 climbs to 1 -")
s = s.replace("//    img77 again (holds at 244; op 345 <= op 288), bg failed\n    //    img77 (holds at 2; op 330 climbs to 1), bg failed img0\n    //    again (holds at 2), bg dec_w 0 / dec_h 0 / nat_w 0 /\n    //    nat_h 0 failed restamps (hold at 2), bg restored-failed\n    //    (holds at 2), owned idx0 dec/nat zero restamps (fall\n    //    to 1 - the failed owned record still counts) + restores\n    //    (back to 2), owned idx1 dec/nat zero restamps (fall to\n    //    1) + restores (back to 2), rec0 failed img7 pin (holds\n    //    at 2 - no failed term), rec0 failed img0 pin (falls to\n    //    1 - the img_id gate; op 309 still counts 2), rec0\n    //    restored adopted (back to 2)).",
              "//    img77 again (holds at 1; op 345 <= op 288), bg failed\n    //    img77 (holds at 1; op 330 climbs to 1), bg failed img0\n    //    again (falls to 0 - the img_id gate), bg dec_w 0 /\n    //    dec_h 0 / nat_w 0 / nat_h 0 failed restamps at img 0\n    //    (hold at 0 - no dims term), bg restored-failed at img 0\n    //    (holds at 0), owned idx0 dec/nat zero restamps (hold\n    //    at 0) + restores (hold at 0), owned idx1 dec/nat zero\n    //    restamps (hold at 0) + restores (hold at 0), rec0\n    //    failed img7 pin (holds at 0 - the owner gate), rec0\n    //    failed img0 pin (holds at 0), rec0 restored adopted\n    //    (holds at 0)).")
s = s.replace("(op 345 chrome 1 - the failed owned record with img_id weighs here;",
              "(op 345 chrome 1 - the failed bg record with img_id counts here;")
s = s.replace("//    op 332 weighs 8 beside it), then bg adopted (op 345 holds at 64).",
              "//    op 332 weighs 8 beside it), then bg adopted (op 345 holds at 1).")
s = s.replace("    //    (op 345 page 2 / chrome 48).", "    //    (op 345 page 0 / chrome 1).")
s = s.replace("op 345 ignores arg1/arg2/arg_bytes (2/1)", "op 345 ignores arg1/arg2/arg_bytes (0/1)")
s = s.replace("// 3. Owned adopted stamp: op 345 climbs to 1 (owned record\n    //    with img_id counts here with no failed/dims term),",
              "// 3. Owned adopted stamp: op 345 holds at 0 (the owned\n    //    record with img_id never counts here),")
s = s.replace("// 4. Owned failed stamp: op 345 climbs to 2 (no failed term -\n    //    the failed owned record with img_id weighs here too),",
              "// 4. Owned failed stamp: op 345 holds at 0 (no failed term -\n    //    the failed owned record with img_id never counts here),")
s = s.replace("// 5. Background stamp (failed, img 0): op 345 holds at 2 (owner\n    //    gate drops the bg record here), op 253 to 3,",
              "// 5. Background stamp (failed, img 0): op 345 holds at 0\n    //    (the img_id gate drops the bg record here), op 253 to 3,")
p.write_text(s)
print("stage2 done")
print("target page ==0:", s.count(f"{T}, DOC_PAGE, 0, 0, 0) == 0"))
print("chrome ==1:", s.count(f"{T}, DOC_CHROME, 0, 0, 0) == 1"))
print("inside BG_COUNT legs:", s.count("DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) &&\n              hokka_doc_state_op(DOC_IMAGE_BG_ID_COUNT") + s.count("DOC_IMAGE_BG_ID_COUNT, DOC_PAGE, 0, 0, 0) <="))
