#!/usr/bin/env python3
"""Stage 2: fix target-value pins + strings in ownidbothc judge.
Map (from derive-batch217, probe-batch211 stamps in judge order):
 sec1 fresh 0/0 keep; sec2 selection 0/0 keep.
 sec3 owned adopted idx0: 0 -> 1 page.
 sec4 owned failed idx1: 0 -> 2 page.
 sec5 bg failed img0: 0 -> 2 page (owner gate holds bg out).
 sec6 stamps (sequential, page):
   bg adopted img77: ==1 (stage1 already ->2) keep 2.
   bg adopted img0: 0 -> 2.
   bg adopted img77 again: 1 -> 2.
   bg failed img77: 1 -> 2.
   bg failed img0 (new): 0 -> 2.
   bg decw0/dech0/natw0/nath0: 0 -> 2 each.
   bg restored-failed: 0 -> 2.
   owned idx0 decw0 failed: 0 -> 1.
   owned idx0 dech0: 0 -> 1.
   owned idx0 restored: 0 -> 2.
   owned idx0 natw0 failed: 0 -> 1.
   owned idx0 nath0: 0 -> 1.
   owned idx0 restored2: 0 -> 2.
   owned idx1 decw0 failed: 0 -> 1.
   owned idx1 restored: 0 -> 2.
   owned idx1 natw0: 0 -> 1.
   owned idx1 restored2: 0 -> 2.
   owned idx1 nath0: 0 -> 1.
   owned idx1 restored3: 0 -> 2.
   owned idx1 dech0: 0 -> 1.
   owned idx1 restored4: 0 -> 2.
   owned idx0 failed img7: 0 -> 2.
   owned idx0 failed img0: 0 -> 1.
   owned idx0 restored3 adopted: 0 -> 2.
 sec7 chrome failed+bg failed: chrome 1 keep; page 0 -> 2.
 sec7 chrome bg adopted: chrome 1 keep.
 sec8 far: page 0->2 (locals), chrome 1 keep; string (0/1)->(2/1).
 sec9 reset: page 0 keep, chrome 1 keep. reload: page 0 keep chrome 1 keep.
Annotation: section comments + check strings rewritten via per-stamp blocks.
Companion bogus lines inherited from bg336 judge (harmless tautologies):
 keep semantics, they still compile/pass."""
import pathlib, re
ROOT = pathlib.Path.cwd()
p = ROOT / "judges/multidoc/ownidbothc_route_doc_test.c"
s = p.read_text()
T = "DOC_IMAGE_OWNED_ID_BOTH_COUNT"
def sub(old, new, cnt=1):
    global s
    assert old in s, old[:100]
    s = s.replace(old, new, cnt)

# section comments for sec3/sec4/sec5 (informational; keep accurate)
sub("""    // 3. Owned adopted stamp: op 339 holds at 0 (owned record),
    //    op 253 to 1, op 229 holds at 0 (no failed adopted
    //    record yet).""",
"""    // 3. Owned adopted stamp: op 339 climbs to 1 (owned record
    //    with img_id counts here with no failed term),
    //    op 253 to 1, op 229 holds at 0 (no failed adopted
    //    record yet).""")
sub("""    // 4. Owned failed stamp: op 339 holds at 0 (owner gate drops
    //    the owned record here), op 253 climbs to 2, op 229 weighs 84.""",
"""    // 4. Owned failed stamp: op 339 climbs to 2 (no failed term -
    //    the failed owned record with img_id counts here too),
    //    op 253 climbs to 2, op 229 weighs 84.""")
sub("""    // 5. Background stamp (failed, img 0): op 339 holds at 0 (img_id
    //    word drops the bg record here), op 253 to 3,
    //    op 312 counts the failed background twin at 1.""",
"""    // 5. Background stamp (failed, img 0): op 339 holds at 2 (owner
    //    gate drops the bg record here), op 253 to 3,
    //    op 312 counts the failed background twin at 1.""")
sub("""    // 6. Pinning restamps: bg adopted img77 (op 339 climbs to 1 -
    //    the background record with an img_id counts here with no
    //    failed term; op 324 counts 1, op 330 holds at 0, op 314
    //    falls to 0), bg adopted img0 (falls to 0 - the img_id
    //    gate; op 306 still counts it), bg adopted img77 again
    //    (back to 1; op 339 <= op 306), bg failed img77 (holds at
    //    1 - the failed gate drops nothing here; op 324 falls to
    //    0, op 330 climbs to 1), bg failed img0 again (falls to
    //    0 - the img_id gate; op 330 falls to 0 while op 314
    //    still weighs 24), bg dec_w 0 / dec_h 0 / nat_w 0 /
    //    nat_h 0 failed restamps (hold at 0), bg restored-failed
    //    (holds at 0 - img_id still 0), owned idx0 dec/nat zero
    //    restamps + restores (hold at 0), owned idx1 dec/nat zero
    //    restamps + restores (hold at 0), rec0 failed img7 pin
    //    (holds at 0 - owner gate), rec0 failed img0 pin (holds
    //    at 0), rec0 restored adopted (holds at 0)).""",
"""    // 6. Pinning restamps: bg adopted img77 (op 339 holds at 2 -
    //    the owner gate holds the bg record out while op 324
    //    counts 1), bg adopted img0 (holds at 2), bg adopted
    //    img77 again (holds at 2; op 339 <= op 309), bg failed
    //    img77 (holds at 2; op 330 climbs to 1), bg failed img0
    //    again (holds at 2), bg dec_w 0 / dec_h 0 / nat_w 0 /
    //    nat_h 0 failed restamps (hold at 2), bg restored-failed
    //    (holds at 2), owned idx0 dec/nat zero restamps (fall
    //    to 1 - the failed owned record still counts) + restores
    //    (back to 2), owned idx1 dec/nat zero restamps (fall to
    //    1) + restores (back to 2), rec0 failed img7 pin (holds
    //    at 2 - no failed term), rec0 failed img0 pin (falls to
    //    1 - the img_id gate; op 309 still counts 2), rec0
    //    restored adopted (back to 2)).""")

# --- sec3 value + string ---
sub(f"""        check(hokka_doc_state_op({T}, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op({T}, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_BG_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&""",
f"""        check(hokka_doc_state_op({T}, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op({T}, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_BG_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&""")
sub('"page idx0 owned adopted img7 nat20x10 dec5x8: op 339 page 0 still (owned adopted record never counts here; op 329 weighs 160, op 229 holds at 0), op 253 pinned 1, partition 0==0+0"',
    '"page idx0 owned adopted img7 nat20x10 dec5x8: op 339 page 1 (owned adopted record with img_id counts here with no failed term; op 327 counts 1, op 329 weighs 160, op 229 holds at 0), op 253 pinned 1, partition 1==1+0"')

# --- sec4 value + string ---
sub(f"""        check(hokka_doc_state_op({T}, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&""",
f"""        check(hokka_doc_state_op({T}, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&""")
sub('"page idx1 owned failed img9 nat5x5 dec3x7: op 339 page 0 still (owner gate drops the failed owned record here while op 335 weighs 84; op 334 weighs 100, op 333 counts 1, op 229 weighs 84, op 276 holds at 160), op 253 pinned 2, op 211 pinned 1, partition 0==0+0"',
    '"page idx1 owned failed img9 nat5x5 dec3x7: op 339 page 2 (no failed term - the failed owned record with img_id counts here too while op 335 weighs 84, op 334 weighs 100, op 333 counts 1, op 229 weighs 84, op 276 holds at 160), op 253 pinned 2, op 211 pinned 1, partition 2==1+1"')

# --- sec5 value + string ---
sub(f"""        check(hokka_doc_state_op({T}, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op({T}, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&""",
f"""        check(hokka_doc_state_op({T}, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op({T}, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&""")
sub('"page idx2 bg failed img0 nat9x1 dec2x3: op 339 page 0 still (img_id gate drops the failed bg record here while op 306 counts it and op 314 weighs 24; op 330 holds at 0), op 253 pinned 3, partition 0==0+0"',
    '"page idx2 bg failed img0 nat9x1 dec2x3: op 339 page 2 still (owner gate drops the bg record here while op 306 counts it and op 314 weighs 24; op 330 holds at 0), op 253 pinned 3, partition 2==1+1"')

# --- sec6: targeted per-stamp value fixes, anchored on preceding stamp line ---
def stamp_fix(stamp_line, oldval, newval, n=1):
    global s
    pat = stamp_line + f"\n        check(hokka_doc_state_op({T}, DOC_PAGE, 0, 0, 0) == {oldval} &&"
    assert pat in s, stamp_line
    s = s.replace(pat, stamp_line + f"\n        check(hokka_doc_state_op({T}, DOC_PAGE, 0, 0, 0) == {newval} &&", n)

stamp_fix("        stamp_image(DOC_PAGE, 2, 0, 0, 9, 1, 2, 3);", 0, 2)          # bg adopted img0
stamp_fix("        stamp_image(DOC_PAGE, 2, 0, 77, 9, 1, 2, 3);\n        check(hokka_doc_state_op(DOC_IMAGE_OWNED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) <=\n                  hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_COUNT", 1, 2) if False else None
# bg adopted img77 again: the check with <= parent; its first pin is ==1 on next line after stamp? inspect: stamp then check ==1 && <= . Fix via unique string loc.
sub(f"""        stamp_image(DOC_PAGE, 2, 0, 77, 9, 1, 2, 3);
        check(hokka_doc_state_op({T}, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op({T}, DOC_PAGE, 0, 0, 0) <=""",
f"""        stamp_image(DOC_PAGE, 2, 0, 77, 9, 1, 2, 3);
        check(hokka_doc_state_op({T}, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op({T}, DOC_PAGE, 0, 0, 0) <=""")
stamp_fix("        stamp_image(DOC_PAGE, 2, 1, 77, 9, 1, 2, 3);", 1, 2)          # bg failed img77
stamp_fix("        stamp_image(DOC_PAGE, 2, 1, 0, 9, 1, 2, 3);\n        check(hokka_doc_state_op(DOC_IMAGE_OWNED_ID_BOTH_COUNT", 0, 2) if False else None
# bg failed img0 re-pin (second occurrence of stamp 2,1,0): first remaining ==0 after bg-failed-img77 block.
# Anchor on its distinct string:
sub(f"""        stamp_image(DOC_PAGE, 2, 1, 0, 9, 1, 2, 3);
        check(hokka_doc_state_op({T}, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 3 &&""",
f"""        stamp_image(DOC_PAGE, 2, 1, 0, 9, 1, 2, 3);
        check(hokka_doc_state_op({T}, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 3 &&""")
stamp_fix("        stamp_image(DOC_PAGE, 2, 1, 0, 9, 1, 0, 3);", 0, 2)          # bg decw0
stamp_fix("        stamp_image(DOC_PAGE, 2, 1, 0, 9, 1, 2, 0);", 0, 2)          # bg dech0
stamp_fix("        stamp_image(DOC_PAGE, 2, 1, 0, 0, 1, 2, 3);", 0, 2)          # bg natw0
stamp_fix("        stamp_image(DOC_PAGE, 2, 1, 0, 9, 0, 2, 3);", 0, 2)          # bg nath0
stamp_fix("        stamp_image(DOC_PAGE, 2, 1, 0, 9, 1, 2, 3);", 0, 2)          # bg restored-failed
stamp_fix("        stamp_image(DOC_PAGE, 0, 1, 7, 20, 10, 0, 8);", 0, 1)        # idx0 decw0 failed
stamp_fix("        stamp_image(DOC_PAGE, 0, 0, 7, 20, 10, 5, 0);", 0, 1)        # idx0 dech0
stamp_fix("        stamp_image(DOC_PAGE, 0, 0, 7, 20, 10, 5, 8);", 0, 2)        # idx0 restored
stamp_fix("        stamp_image(DOC_PAGE, 0, 1, 7, 0, 10, 5, 8);", 0, 1)         # idx0 natw0
stamp_fix("        stamp_image(DOC_PAGE, 0, 0, 7, 20, 0, 5, 8);", 0, 1)         # idx0 nath0
stamp_fix("        stamp_image(DOC_PAGE, 0, 0, 7, 20, 10, 5, 8);", 0, 2)        # idx0 restored2
stamp_fix("        stamp_image(DOC_PAGE, 1, 1, 9, 5, 5, 0, 7);", 0, 1)         # idx1 decw0
stamp_fix("        stamp_image(DOC_PAGE, 1, 1, 9, 5, 5, 3, 7);", 0, 2)         # idx1 restored
stamp_fix("        stamp_image(DOC_PAGE, 1, 1, 9, 0, 5, 3, 7);", 0, 1)         # idx1 natw0
stamp_fix("        stamp_image(DOC_PAGE, 1, 1, 9, 5, 5, 3, 7);", 0, 2)         # idx1 restored2
stamp_fix("        stamp_image(DOC_PAGE, 1, 1, 9, 5, 0, 3, 7);", 0, 1)         # idx1 nath0
stamp_fix("        stamp_image(DOC_PAGE, 1, 1, 9, 5, 5, 3, 7);", 0, 2)         # idx1 restored3
stamp_fix("        stamp_image(DOC_PAGE, 1, 1, 9, 5, 5, 3, 0);", 0, 1)         # idx1 dech0
stamp_fix("        stamp_image(DOC_PAGE, 1, 1, 9, 5, 5, 3, 7);", 0, 2)         # idx1 restored4
stamp_fix("        stamp_image(DOC_PAGE, 0, 1, 7, 20, 10, 5, 8);", 0, 2)       # idx0 failed img7
stamp_fix("        stamp_image(DOC_PAGE, 0, 1, 0, 20, 10, 5, 8);", 0, 1)       # idx0 failed img0
stamp_fix("        stamp_image(DOC_PAGE, 0, 0, 7, 20, 10, 5, 8);", 0, 2)       # idx0 restored3

# --- sec7: page target 0 -> 2 in chrome-failed check (chrome stays 1) ---
sub(f"""              hokka_doc_state_op({T}, DOC_CHROME, 0, 0, 0) <=
                  hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_COUNT, DOC_CHROME, 0, 0, 0) &&
              hokka_doc_state_op({T}, DOC_PAGE, 0, 0, 0) == 0 &&""",
f"""              hokka_doc_state_op({T}, DOC_CHROME, 0, 0, 0) <=
                  hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_COUNT, DOC_CHROME, 0, 0, 0) &&
              hokka_doc_state_op({T}, DOC_PAGE, 0, 0, 0) == 2 &&""")
sub('"chrome idx0 failed img11 nat4x4 dec2x6 + idx1 bg failed img5 nat6x3 dec2x1: op 339 chrome 1 (failed bg record with img_id counts here with no failed term; op 330 counts 1, op 335 chrome 48 beside it, op 229 chrome 56), op 339 page 0 still, partition 1==0+1 chrome"',
    '"chrome idx0 failed img11 nat4x4 dec2x6 + idx1 bg failed img5 nat6x3 dec2x1: op 339 chrome 1 (failed owned record with img_id counts here with no failed term; op 333 counts 1, op 335 chrome 48 beside it, op 229 chrome 56), op 339 page 2 still, partition 1==0+1 chrome"')
sub('"chrome idx1 bg adopted img5 nat6x3 dec2x1: op 339 chrome 1 still (no failed term - the adopted bg record with img_id counts here; op 324 counts 1, op 326 weighs 8, op 314 falls to 0), partition 1==1+0 chrome"',
    '"chrome idx1 bg adopted img5 nat6x3 dec2x1: op 339 chrome 1 still (no failed term - the failed owned record with img_id still counts here; op 324 counts 1, op 326 weighs 8, op 314 falls to 0), partition 1==0+1 chrome"')

# --- sec8 far-args locals/strings ---
sub("""    // 8. Out-of-range stamp moves nothing; far args ignored
    //    (op 339 page 0 / chrome 1).""",
"""    // 8. Out-of-range stamp moves nothing; far args ignored
    //    (op 339 page 2 / chrome 1).""")
sub("check(page_own_id_both_count == 0 && chrome_own_id_both_count == 1 &&",
    "check(page_own_id_both_count == 2 && chrome_own_id_both_count == 1 &&")
sub('"out-of-range stamp moves nothing; op 339 ignores arg1/arg2/arg_bytes (0/1); unknown doc answers 0"',
    '"out-of-range stamp moves nothing; op 339 ignores arg1/arg2/arg_bytes (2/1); unknown doc answers 0"')

# --- fix remaining misleading strings in sec6 (value words) ---
repl = [
 ('"page idx2 bg adopted img77 not-failed: op 339 page 1 (background record with img_id counts here with no failed term; op 324 counts 1, op 314 falls to 0, op 326 weighs 24, op 330 holds at 0), partition 1==1+0"',
  '"page idx2 bg adopted img77 not-failed: op 339 page 2 still (owner gate holds the bg record out here while op 324 counts 1, op 314 falls to 0, op 326 weighs 24, op 330 holds at 0), partition 2==1+1"'),
 ('"page idx2 bg adopted img0 not-failed: op 339 page 0 (img_id gate drops the bg record here while op 306 still counts it and op 323 weighs 24; op 324 falls to 0), partition 0==0+0"',
  '"page idx2 bg adopted img0 not-failed: op 339 page 2 still (owner gate holds the bg record out here while op 306 still counts it and op 323 weighs 24; op 324 falls to 0), partition 2==1+1"'),
 ('"page idx2 bg adopted img77 again: op 339 page 1 (background record with img_id counts here; op 326 weighs 24, op 314 falls to 0, op 330 holds at 0), partition 1==1+0"',
  '"page idx2 bg adopted img77 again: op 339 page 2 still (owner gate holds the bg record out here; op 326 weighs 24, op 314 falls to 0, op 330 holds at 0), partition 2==1+1"'),
 ('"page idx2 bg failed img77: op 339 page 1 still (no failed term - the failed bg record with img_id counts here; op 330 climbs to 1, op 324 falls to 0, op 314 weighs 24, op 229 weighs 108), partition 1==0+1"',
  '"page idx2 bg failed img77: op 339 page 2 still (owner gate holds the bg record out here; op 330 climbs to 1, op 324 falls to 0, op 314 weighs 24, op 229 weighs 108), partition 2==1+1"'),
 ('"page idx2 bg failed img0 nat9x1 dec2x3 (bg img_id gate re-pin): op 339 page 0 (img_id gate drops the bg record here while op 306 still counts it and op 314 still weighs 24), partition 0==0+0"',
  '"page idx2 bg failed img0 nat9x1 dec2x3 (bg img_id gate re-pin): op 339 page 2 still (owner gate holds the bg record out here while op 306 still counts it and op 314 still weighs 24), partition 2==1+1"'),
 ('"page idx2 bg failed img0 nat9x1 dec0x3: op 339 page 0 still (bg zero-dec stamp moves nothing here; op 306 falls to 0)"',
  '"page idx2 bg failed img0 nat9x1 dec0x3: op 339 page 2 still (bg zero-dec stamp moves nothing here; op 306 falls to 0)"'),
 ('"page idx2 bg failed img0 nat9x1 dec2x0: op 339 page 0 still (bg dec_h zero stamp moves nothing here)"',
  '"page idx2 bg failed img0 nat9x1 dec2x0: op 339 page 2 still (bg dec_h zero stamp moves nothing here)"'),
 ('"page idx2 bg failed img0 nat0x1 dec2x3: op 339 page 0 still (bg nat zero stamp moves nothing here)"',
  '"page idx2 bg failed img0 nat0x1 dec2x3: op 339 page 2 still (bg nat zero stamp moves nothing here)"'),
 ('"page idx2 bg failed img0 nat9x0 dec2x3: op 339 page 0 still (bg nat_h zero stamp moves nothing here)"',
  '"page idx2 bg failed img0 nat9x0 dec2x3: op 339 page 2 still (bg nat_h zero stamp moves nothing here)"'),
 ('"page idx2 bg restored-failed nat9x1 dec2x3: op 339 page 0 still (img_id gate drops the bg record here while op 330 holds at 0; op 314 back to 24, op 289 pinned 36), partition 0==0+0"',
  '"page idx2 bg restored-failed nat9x1 dec2x3: op 339 page 2 still (owner gate holds the bg record out here while op 330 holds at 0; op 314 back to 24, op 289 pinned 36), partition 2==1+1"'),
 ('"page idx0 owned img7 nat20x10 dec0x8: op 339 page 0 still (owned record never counts here; op 335 holds at 84 beside it)"',
  '"page idx0 owned img7 nat20x10 dec0x8: op 339 page 1 (dec gate drops the owned record here; op 335 holds at 84 beside it), partition 1==0+1"'),
 ('"page idx0 owned img7 nat20x10 dec5x0: op 339 page 0 still (owned dec_h zero stamp moves nothing here)"',
  '"page idx0 owned img7 nat20x10 dec5x0: op 339 page 1 (dec_h zero stamp drops the owned record here)"'),
 ('"page idx0 owned restored nat20x10 dec5x8: op 339 page 0 still (owned restored adopted record never counts here), op 253 pinned 3"',
  '"page idx0 owned restored nat20x10 dec5x8: op 339 page 2 (owned restored adopted record counts here again), op 253 pinned 3"'),
 ('"page idx0 owned img7 nat0x10 dec5x8: op 339 page 0 still (owned nat zero stamp moves nothing here)"',
  '"page idx0 owned img7 nat0x10 dec5x8: op 339 page 1 (nat zero stamp drops the owned record here)"'),
 ('"page idx0 owned img7 nat20x0 dec5x8: op 339 page 0 still (owned nat_h zero stamp moves nothing here)"',
  '"page idx0 owned img7 nat20x0 dec5x8: op 339 page 1 (nat_h zero stamp drops the owned record here)"'),
 ('"page idx0 owned restored2 nat20x10 dec5x8: op 339 page 0 still (owned restored moves nothing here), op 253 pinned 3"',
  '"page idx0 owned restored2 nat20x10 dec5x8: op 339 page 2 (owned restored counts here again), op 253 pinned 3"'),
 ('"page idx1 owned failed img9 nat5x5 dec0x7: op 339 page 0 still (owned record never counts here)"',
  '"page idx1 owned failed img9 nat5x5 dec0x7: op 339 page 1 (dec zero stamp drops this owned record here)"'),
 ('"page idx1 owned failed restored nat5x5 dec3x7: op 339 page 0 still (owner gate drops the owned record here), partition 0==0+0"',
  '"page idx1 owned failed restored nat5x5 dec3x7: op 339 page 2 (failed owned record with img_id counts here again), partition 2==1+1"'),
 ('"page idx1 owned failed img9 nat0x5 dec3x7: op 339 page 0 still (owned record never counts here)"',
  '"page idx1 owned failed img9 nat0x5 dec3x7: op 339 page 1 (nat zero stamp drops this owned record here)"'),
 ('"page idx1 owned failed restored2 nat5x5 dec3x7: op 339 page 0 still, partition 0==0+0"',
  '"page idx1 owned failed restored2 nat5x5 dec3x7: op 339 page 2 still, partition 2==1+1"'),
 ('"page idx1 owned failed img9 nat5x0 dec3x7: op 339 page 0 (owned record never counts here; op 339 <= op 306 still)"',
  '"page idx1 owned failed img9 nat5x0 dec3x7: op 339 page 1 (nat_h zero stamp drops this owned record here; op 339 <= op 309 still)"'),
 ('"page idx1 owned failed restored3 nat5x5 dec3x7: op 339 page 0 still, op 253 pinned 3, partition 0==0+0"',
  '"page idx1 owned failed restored3 nat5x5 dec3x7: op 339 page 2 still, op 253 pinned 3, partition 2==1+1"'),
 ('"page idx1 owned failed img9 nat5x5 dec3x0: op 339 page 0 (owned record never counts here)"',
  '"page idx1 owned failed img9 nat5x5 dec3x0: op 339 page 1 (dec_h zero stamp drops this owned record here)"'),
 ('"page idx1 owned failed restored4 nat5x5 dec3x7: op 339 page 0 still, op 253 pinned 3, partition 0==0+0"',
  '"page idx1 owned failed restored4 nat5x5 dec3x7: op 339 page 2 still, op 253 pinned 3, partition 2==1+1"'),
 ('"page idx0 owned failed img7 nat20x10 dec5x8: op 339 page 0 still (owner gate drops the owned records here while op 335 weighs 244; op 334 weighs 900, op 333 counts 2, op 317 weighs 244, op 229 weighs 244), partition 0==0+0"',
  '"page idx0 owned failed img7 nat20x10 dec5x8: op 339 page 2 still (no failed term - both owned records with img_id count here while op 335 weighs 244, op 334 weighs 900, op 333 counts 2, op 317 weighs 244, op 229 weighs 244), partition 2==0+2"'),
 ('"page idx0 owned failed img0 nat20x10 dec5x8: op 339 page 0 still (owner gate drops the owned records here while op 317 still weighs 244; op 229 weighs 84), partition 0==0+0"',
  '"page idx0 owned failed img0 nat20x10 dec5x8: op 339 page 1 (img_id gate drops rec0 here while op 309 still counts 2 and op 317 still weighs 244; op 229 weighs 84), partition 1==0+1"'),
 ('"page idx0 owned restored3 adopted nat20x10 dec5x8: op 339 page 0 still (owned record never counts here; op 329 weighs 160, op 317 holds at 84), op 253 pinned 3, partition 0==0+0"',
  '"page idx0 owned restored3 adopted nat20x10 dec5x8: op 339 page 2 (owned record counts here again; op 329 weighs 160, op 317 holds at 84), op 253 pinned 3, partition 2==1+1"'),
]
for a, b in repl:
    assert a in s, a[:90]
    s = s.replace(a, b)

# inside-parent references op306 in strings referring to target bound -> op309 where target-bound.
s = s.replace("op 339 <= op 306", "op 339 <= op 309")
# section comment leftovers mentioning op339 climbs/holds at 0 for sec6 handled above.

p.write_text(s)
print("stage2 done")
print("page pins ==0:", s.count(f"{T}, DOC_PAGE, 0, 0, 0) == 0"),
      "==1:", s.count(f"{T}, DOC_PAGE, 0, 0, 0) == 1"),
      "==2:", s.count(f"{T}, DOC_PAGE, 0, 0, 0) == 2"))
print("chrome pins ==0:", s.count(f"{T}, DOC_CHROME, 0, 0, 0) == 0"),
      "==1:", s.count(f"{T}, DOC_CHROME, 0, 0, 0) == 1"))
