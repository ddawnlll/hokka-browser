#!/usr/bin/env python3
"""Stage 2 for batch218 judge: fix target nat-value pins + strings.
Map from derive-batch218 (page): fresh 0; idx0 adopted 800; idx1 failed 900;
bg stamps hold 900; idx0 zero-dims ->100; idx1 zero-dims ->800; rec0 failed
img7 900; rec0 failed img0 100; chrome 64 (both chrome stamps).
Companion pins unchanged (counts 327/333 etc. already in body were renamed
to NAT partition parents by stage1 -- verify: UNFAILED_OWNED_ID_BOTH_NAT_BYTES
=328, FAILED_..._NAT=334 correct). Inside-parent pins renamed to
OWNED_BOTH_NAT_BYTES=310: values there were counts (1/2) in 339 judge --
must become nat values (800/900/100/64) at the same stamps."""
import pathlib, re
ROOT = pathlib.Path.cwd()
p = ROOT / "judges/multidoc/ownidbothnb_route_doc_test.c"
s = p.read_text()
T = "DOC_IMAGE_OWNED_ID_BOTH_NAT_BYTES"
P = "DOC_IMAGE_OWNED_BOTH_NAT_BYTES"
def sub(old, new, cnt=1):
    global s
    assert old in s, old[:110]
    s = s.replace(old, new, cnt)

# section comments sec3/4/5/6/7/8 value words
sub("""    // 3. Owned adopted stamp: op 340 climbs to 1 (owned record
    //    with img_id counts here with no failed term),""",
"""    // 3. Owned adopted stamp: op 340 climbs to 800 (owned record
    //    with img_id weighs here by natural bytes, no failed term),""")
sub("""    // 4. Owned failed stamp: op 340 climbs to 2 (no failed term -
    //    the failed owned record with img_id counts here too),""",
"""    // 4. Owned failed stamp: op 340 climbs to 900 (no failed term -
    //    the failed owned record with img_id weighs here too),""")
sub("""    // 5. Background stamp (failed, img 0): op 340 holds at 2 (owner""",
"""    // 5. Background stamp (failed, img 0): op 340 holds at 900 (owner""")

# sec3 target 0->800 (first target pin after stamp idx0) -- anchor on stamp+check start
sub(f"""        stamp_image(DOC_PAGE, 0, 0, 7, 20, 10, 5, 8);
        check(hokka_doc_state_op({T}, DOC_PAGE, 0, 0, 0) == 1 &&""",
f"""        stamp_image(DOC_PAGE, 0, 0, 7, 20, 10, 5, 8);
        check(hokka_doc_state_op({T}, DOC_PAGE, 0, 0, 0) == 800 &&""")
sub('"page idx0 owned adopted img7 nat20x10 dec5x8: op 340 page 1 (owned adopted record with img_id counts here with no failed term; op 327 counts 1, op 329 weighs 160, op 229 holds at 0), op 253 pinned 1, partition 1==1+0"',
    '"page idx0 owned adopted img7 nat20x10 dec5x8: op 340 page 800 (owned adopted record with img_id weighs here by natural bytes with no failed term; op 339 counts 1, op 328 weighs 800, op 229 holds at 0), op 253 pinned 1, partition 800==800+0"')

# sec4 target 1? actually ==2 in 339 judge at idx1 stamp (page==2) -> 900. Anchor:
sub(f"""        stamp_image(DOC_PAGE, 1, 1, 9, 5, 5, 3, 7);
        check(hokka_doc_state_op({T}, DOC_PAGE, 0, 0, 0) == 2 &&""",
f"""        stamp_image(DOC_PAGE, 1, 1, 9, 5, 5, 3, 7);
        check(hokka_doc_state_op({T}, DOC_PAGE, 0, 0, 0) == 900 &&""")
sub('"page idx1 owned failed img9 nat5x5 dec3x7: op 340 page 2 (no failed term - the failed owned record with img_id counts here too while op 335 weighs 84, op 334 weighs 100, op 333 counts 1, op 229 weighs 84, op 276 holds at 160), op 253 pinned 2, op 211 pinned 1, partition 2==1+1"',
    '"page idx1 owned failed img9 nat5x5 dec3x7: op 340 page 900 (no failed term - the failed owned record with img_id weighs here too while op 335 weighs 84, op 334 weighs 100, op 339 counts 2, op 229 weighs 84, op 276 holds at 160), op 253 pinned 2, op 211 pinned 1, partition 900==800+100"')

# sec5 target 2->900 + inside parent OWNED_BOTH_NAT ==2 -> 900
sub(f"""        stamp_image(DOC_PAGE, 2, 1, 0, 9, 1, 2, 3);
        check(hokka_doc_state_op({T}, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op({T}, DOC_CHROME, 0, 0, 0) == 0 &&""",
f"""        stamp_image(DOC_PAGE, 2, 1, 0, 9, 1, 2, 3);
        check(hokka_doc_state_op({T}, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op({T}, DOC_CHROME, 0, 0, 0) == 0 &&""")
sub(f"hokka_doc_state_op({P}, DOC_PAGE, 0, 0, 0) == 2 &&",
    f"hokka_doc_state_op({P}, DOC_PAGE, 0, 0, 0) == 900 &&")
sub('"page idx2 bg failed img0 nat9x1 dec2x3: op 340 page 2 still (owner gate drops the bg record here while op 306 counts it and op 314 weighs 24; op 330 holds at 0), op 253 pinned 3, partition 2==1+1"',
    '"page idx2 bg failed img0 nat9x1 dec2x3: op 340 page 900 still (owner gate drops the bg record here while op 306 counts it and op 314 weighs 24; op 330 holds at 0), op 253 pinned 3, partition 900==800+100"')

# sec6: sequential stamp_fix for target pins (count values -> nat values)
def stamp_fix(stamp_line, oldval, newval):
    global s
    pat = stamp_line + f"\n        check(hokka_doc_state_op({T}, DOC_PAGE, 0, 0, 0) == {oldval} &&"
    assert pat in s, stamp_line
    s = s.replace(pat, stamp_line + f"\n        check(hokka_doc_state_op({T}, DOC_PAGE, 0, 0, 0) == {newval} &&", 1)

stamp_fix("        stamp_image(DOC_PAGE, 2, 0, 77, 9, 1, 2, 3);", 2, 900)   # bg adopted 77
stamp_fix("        stamp_image(DOC_PAGE, 2, 0, 0, 9, 1, 2, 3);", 2, 900)    # bg adopted 0
# bg adopted 77 again: ==2 with <= parent next conjunct
sub(f"""        stamp_image(DOC_PAGE, 2, 0, 77, 9, 1, 2, 3);
        check(hokka_doc_state_op({T}, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op({T}, DOC_PAGE, 0, 0, 0) <=""",
f"""        stamp_image(DOC_PAGE, 2, 0, 77, 9, 1, 2, 3);
        check(hokka_doc_state_op({T}, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op({T}, DOC_PAGE, 0, 0, 0) <=""")
stamp_fix("        stamp_image(DOC_PAGE, 2, 1, 77, 9, 1, 2, 3);", 2, 900)   # bg failed 77
# bg failed img0 re-pin: anchor on TOTAL==3 conjunct
sub(f"""        stamp_image(DOC_PAGE, 2, 1, 0, 9, 1, 2, 3);
        check(hokka_doc_state_op({T}, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 3 &&""",
f"""        stamp_image(DOC_PAGE, 2, 1, 0, 9, 1, 2, 3);
        check(hokka_doc_state_op({T}, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 3 &&""")
stamp_fix("        stamp_image(DOC_PAGE, 2, 1, 0, 9, 1, 0, 3);", 2, 900)
stamp_fix("        stamp_image(DOC_PAGE, 2, 1, 0, 9, 1, 2, 0);", 2, 900)
stamp_fix("        stamp_image(DOC_PAGE, 2, 1, 0, 0, 1, 2, 3);", 2, 900)
stamp_fix("        stamp_image(DOC_PAGE, 2, 1, 0, 9, 0, 2, 3);", 2, 900)
stamp_fix("        stamp_image(DOC_PAGE, 2, 1, 0, 9, 1, 2, 3);", 2, 900)    # restored-failed
stamp_fix("        stamp_image(DOC_PAGE, 0, 1, 7, 20, 10, 0, 8);", 1, 100)  # idx0 decw0
stamp_fix("        stamp_image(DOC_PAGE, 0, 0, 7, 20, 10, 5, 0);", 1, 100)  # idx0 dech0
stamp_fix("        stamp_image(DOC_PAGE, 0, 0, 7, 20, 10, 5, 8);", 2, 900)  # idx0 restored
stamp_fix("        stamp_image(DOC_PAGE, 0, 1, 7, 0, 10, 5, 8);", 1, 100)   # idx0 natw0
stamp_fix("        stamp_image(DOC_PAGE, 0, 0, 7, 20, 0, 5, 8);", 1, 100)   # idx0 nath0
stamp_fix("        stamp_image(DOC_PAGE, 0, 0, 7, 20, 10, 5, 8);", 2, 900)  # idx0 restored2
stamp_fix("        stamp_image(DOC_PAGE, 1, 1, 9, 5, 5, 0, 7);", 1, 800)    # idx1 decw0
stamp_fix("        stamp_image(DOC_PAGE, 1, 1, 9, 5, 5, 3, 7);", 2, 900)    # idx1 restored
stamp_fix("        stamp_image(DOC_PAGE, 1, 1, 9, 0, 5, 3, 7);", 1, 800)    # idx1 natw0
stamp_fix("        stamp_image(DOC_PAGE, 1, 1, 9, 5, 5, 3, 7);", 2, 900)    # idx1 restored2
stamp_fix("        stamp_image(DOC_PAGE, 1, 1, 9, 5, 0, 3, 7);", 1, 800)    # idx1 nath0
stamp_fix("        stamp_image(DOC_PAGE, 1, 1, 9, 5, 5, 3, 7);", 2, 900)    # idx1 restored3
stamp_fix("        stamp_image(DOC_PAGE, 1, 1, 9, 5, 5, 3, 0);", 1, 800)    # idx1 dech0
stamp_fix("        stamp_image(DOC_PAGE, 1, 1, 9, 5, 5, 3, 7);", 2, 900)    # idx1 restored4
stamp_fix("        stamp_image(DOC_PAGE, 0, 1, 7, 20, 10, 5, 8);", 2, 900)  # idx0 failed img7
stamp_fix("        stamp_image(DOC_PAGE, 0, 1, 0, 20, 10, 5, 8);", 1, 100)  # idx0 failed img0
stamp_fix("        stamp_image(DOC_PAGE, 0, 0, 7, 20, 10, 5, 8);", 2, 900)  # idx0 restored3

# inside-parent (op310) pins inside those checks were count-valued; fix the
# remaining ==1/==2/==0 pins on OWNED_BOTH_NAT_BYTES in body order:
# sec5 fixed above (==2->900). sec6: two `==0` OWNED_BOTH_NAT pins at bg-zero
# stamps are really bg parent (op306) in 339 judge? In 339 judge they were
# OWNED_BOTH_COUNT==0?? No -- stage1 renamed only target's parent occurrences;
# body had DOC_IMAGE_OWNED_BOTH_COUNT pins ==0 at dec0 stamps (meaning op309
# count 0?) Hmm: in 339 judge sec6 bg-decw0 check pins OWNED_BOTH_COUNT==2
# (we fixed to 2 in fix commit). After stage1 rename that became
# OWNED_BOTH_NAT_BYTES==2 -> must be 900. Handle all remaining:
s = s.replace(f"hokka_doc_state_op({P}, DOC_PAGE, 0, 0, 0) == 2 &&",
              f"hokka_doc_state_op({P}, DOC_PAGE, 0, 0, 0) == 900 &&")
# chrome parent pin ==1 (OWNED_BOTH_COUNT chrome) -> nat 64
s = s.replace(f"hokka_doc_state_op({P}, DOC_CHROME, 0, 0, 0) == 1 &&",
              f"hokka_doc_state_op({P}, DOC_CHROME, 0, 0, 0) == 64 &&")

# sec6 strings: value words
repl = [
 ('"page idx2 bg adopted img77 not-failed: op 340 page 2 still', '"page idx2 bg adopted img77 not-failed: op 340 page 900 still'),
 ('"page idx2 bg adopted img0 not-failed: op 340 page 2 still', '"page idx2 bg adopted img0 not-failed: op 340 page 900 still'),
 ('"page idx2 bg adopted img77 again: op 340 page 2 still', '"page idx2 bg adopted img77 again: op 340 page 900 still'),
 ('"page idx2 bg failed img77: op 340 page 2 still', '"page idx2 bg failed img77: op 340 page 900 still'),
 ('op 340 page 2 still (owner gate holds the bg record out here while op 306 still counts it and op 314 still weighs 24), partition 2==1+1"',
  'op 340 page 900 still (owner gate holds the bg record out here while op 306 still counts it and op 314 still weighs 24), partition 900==800+100"'),
 ('"page idx2 bg failed img0 nat9x1 dec0x3: op 340 page 2 still', '"page idx2 bg failed img0 nat9x1 dec0x3: op 340 page 900 still'),
 ('"page idx2 bg failed img0 nat9x1 dec2x0: op 340 page 2 still', '"page idx2 bg failed img0 nat9x1 dec2x0: op 340 page 900 still'),
 ('"page idx2 bg failed img0 nat0x1 dec2x3: op 340 page 2 still', '"page idx2 bg failed img0 nat0x1 dec2x3: op 340 page 900 still'),
 ('"page idx2 bg failed img0 nat9x0 dec2x3: op 340 page 2 still', '"page idx2 bg failed img0 nat9x0 dec2x3: op 340 page 900 still'),
 ('"page idx2 bg restored-failed nat9x1 dec2x3: op 340 page 2 still', '"page idx2 bg restored-failed nat9x1 dec2x3: op 340 page 900 still'),
 ('partition 2==1+1"', 'partition 900==800+100"'),  # remaining sec6 partitions (restored etc.)
 ('"page idx0 owned img7 nat20x10 dec0x8: op 340 page 1 (dec gate drops the owned record here; op 335 holds at 84 beside it), partition 1==0+1"',
  '"page idx0 owned img7 nat20x10 dec0x8: op 340 page 100 (dec gate drops the owned record here; op 335 holds at 84 beside it), partition 100==0+100"'),
 ('"page idx0 owned img7 nat20x10 dec5x0: op 340 page 1 (dec_h zero stamp drops the owned record here)"',
  '"page idx0 owned img7 nat20x10 dec5x0: op 340 page 100 (dec_h zero stamp drops the owned record here)"'),
 ('"page idx0 owned restored nat20x10 dec5x8: op 340 page 2 (owned restored adopted record counts here again), op 253 pinned 3"',
  '"page idx0 owned restored nat20x10 dec5x8: op 340 page 900 (owned restored adopted record weighs here again), op 253 pinned 3"'),
 ('"page idx0 owned img7 nat0x10 dec5x8: op 340 page 1 (nat zero stamp drops the owned record here)"',
  '"page idx0 owned img7 nat0x10 dec5x8: op 340 page 100 (nat zero stamp drops the owned record here)"'),
 ('"page idx0 owned img7 nat20x0 dec5x8: op 340 page 1 (nat_h zero stamp drops the owned record here)"',
  '"page idx0 owned img7 nat20x0 dec5x8: op 340 page 100 (nat_h zero stamp drops the owned record here)"'),
 ('"page idx0 owned restored2 nat20x10 dec5x8: op 340 page 2 (owned restored counts here again), op 253 pinned 3"',
  '"page idx0 owned restored2 nat20x10 dec5x8: op 340 page 900 (owned restored weighs here again), op 253 pinned 3"'),
 ('"page idx1 owned failed img9 nat5x5 dec0x7: op 340 page 1 (dec zero stamp drops this owned record here)"',
  '"page idx1 owned failed img9 nat5x5 dec0x7: op 340 page 800 (dec zero stamp drops this owned record here)"'),
 ('"page idx1 owned failed restored nat5x5 dec3x7: op 340 page 2 (failed owned record with img_id counts here again), partition 900==800+100"',
  '"page idx1 owned failed restored nat5x5 dec3x7: op 340 page 900 (failed owned record with img_id weighs here again), partition 900==800+100"'),
 ('"page idx1 owned failed img9 nat0x5 dec3x7: op 340 page 1 (nat zero stamp drops this owned record here)"',
  '"page idx1 owned failed img9 nat0x5 dec3x7: op 340 page 800 (nat zero stamp drops this owned record here)"'),
 ('"page idx1 owned failed restored2 nat5x5 dec3x7: op 340 page 2 still, partition 900==800+100"',
  '"page idx1 owned failed restored2 nat5x5 dec3x7: op 340 page 900 still, partition 900==800+100"'),
 ('"page idx1 owned failed img9 nat5x0 dec3x7: op 340 page 1 (nat_h zero stamp drops this owned record here; op 340 <= op 309 still)"',
  '"page idx1 owned failed img9 nat5x0 dec3x7: op 340 page 800 (nat_h zero stamp drops this owned record here; op 340 <= op 310 still)"'),
 ('"page idx1 owned failed restored3 nat5x5 dec3x7: op 340 page 2 still, op 253 pinned 3, partition 900==800+100"',
  '"page idx1 owned failed restored3 nat5x5 dec3x7: op 340 page 900 still, op 253 pinned 3, partition 900==800+100"'),
 ('"page idx1 owned failed img9 nat5x5 dec3x0: op 340 page 1 (dec_h zero stamp drops this owned record here)"',
  '"page idx1 owned failed img9 nat5x5 dec3x0: op 340 page 800 (dec_h zero stamp drops this owned record here)"'),
 ('"page idx1 owned failed restored4 nat5x5 dec3x7: op 340 page 2 still, op 253 pinned 3, partition 900==800+100"',
  '"page idx1 owned failed restored4 nat5x5 dec3x7: op 340 page 900 still, op 253 pinned 3, partition 900==800+100"'),
 ('"page idx0 owned failed img7 nat20x10 dec5x8: op 340 page 2 still (no failed term - both owned records with img_id count here while op 335 weighs 244, op 334 weighs 900, op 333 counts 2, op 317 weighs 244, op 229 weighs 244), partition 2==0+2"',
  '"page idx0 owned failed img7 nat20x10 dec5x8: op 340 page 900 still (no failed term - both owned records with img_id weigh here while op 335 weighs 244, op 334 weighs 900, op 339 counts 2, op 317 weighs 244, op 229 weighs 244), partition 900==0+900"'),
 ('"page idx0 owned failed img0 nat20x10 dec5x8: op 340 page 1 (img_id gate drops rec0 here while op 309 still counts 2 and op 317 still weighs 244; op 229 weighs 84), partition 1==0+1"',
  '"page idx0 owned failed img0 nat20x10 dec5x8: op 340 page 100 (img_id gate drops rec0 here while op 310 still weighs 900 and op 317 still weighs 244; op 229 weighs 84), partition 100==0+100"'),
 ('"page idx0 owned restored3 adopted nat20x10 dec5x8: op 340 page 2 (owned record counts here again; op 329 weighs 160, op 317 holds at 84), op 253 pinned 3, partition 900==800+100"',
  '"page idx0 owned restored3 adopted nat20x10 dec5x8: op 340 page 900 (owned record weighs here again; op 329 weighs 160, op 317 holds at 84), op 253 pinned 3, partition 900==800+100"'),
]
for a, b in repl:
    assert a in s, a[:90]
    s = s.replace(a, b)

# sec7 chrome target ==1 -> 64 (two checks) + page ==2 -> 900 in first chrome check
s = s.replace(f"hokka_doc_state_op({T}, DOC_CHROME, 0, 0, 0) == 1 &&",
              f"hokka_doc_state_op({T}, DOC_CHROME, 0, 0, 0) == 64 &&")
sub(f"""              hokka_doc_state_op({T}, DOC_CHROME, 0, 0, 0) <=
                  hokka_doc_state_op({P}, DOC_CHROME, 0, 0, 0) &&
              hokka_doc_state_op({T}, DOC_PAGE, 0, 0, 0) == 2 &&""",
f"""              hokka_doc_state_op({T}, DOC_CHROME, 0, 0, 0) <=
                  hokka_doc_state_op({P}, DOC_CHROME, 0, 0, 0) &&
              hokka_doc_state_op({T}, DOC_PAGE, 0, 0, 0) == 900 &&""")
s = s.replace('"chrome idx0 failed img11 nat4x4 dec2x6 + idx1 bg failed img5 nat6x3 dec2x1: op 340 chrome 1 (failed owned record with img_id counts here with no failed term; op 333 counts 1, op 335 chrome 48 beside it, op 229 chrome 56), op 340 page 2 still, partition 1==0+1 chrome"',
              '"chrome idx0 failed img11 nat4x4 dec2x6 + idx1 bg failed img5 nat6x3 dec2x1: op 340 chrome 64 (failed owned record with img_id weighs here by natural bytes with no failed term; op 339 counts 1, op 335 chrome 48 beside it, op 229 chrome 56), op 340 page 900 still, partition 64==0+64 chrome"')
s = s.replace('"chrome idx1 bg adopted img5 nat6x3 dec2x1: op 340 chrome 1 still (no failed term - the failed owned record with img_id still counts here; op 324 counts 1, op 326 weighs 8, op 314 falls to 0), partition 1==0+1 chrome"',
              '"chrome idx1 bg adopted img5 nat6x3 dec2x1: op 340 chrome 64 still (no failed term - the failed owned record with img_id still weighs here; op 324 counts 1, op 326 weighs 8, op 314 falls to 0), partition 64==0+64 chrome"')
# sec7 comment value words
s = s.replace("""    //    (op 340 chrome 1 - the failed bg record with img_id counts here;
    //    op 332 weighs 8 beside it, partition 48+8==56), then bg
    //    adopted (op 340 holds at 1; op 324 counts 1, op 326 weighs 8).""",
"""    //    (op 340 chrome 64 - the failed owned record with img_id weighs here;
    //    op 332 weighs 8 beside it), then bg adopted (op 340 holds at 64).""")
# sec8
s = s.replace("""    // 8. Out-of-range stamp moves nothing; far args ignored
    //    (op 340 page 2 / chrome 1).""",
"""    // 8. Out-of-range stamp moves nothing; far args ignored
    //    (op 340 page 900 / chrome 64).""")
s = s.replace("check(page_own_id_both_nat == 2 && chrome_own_id_both_nat == 1 &&",
              "check(page_own_id_both_nat == 900 && chrome_own_id_both_nat == 64 &&")
s = s.replace('"out-of-range stamp moves nothing; op 340 ignores arg1/arg2/arg_bytes (2/1); unknown doc answers 0"',
              '"out-of-range stamp moves nothing; op 340 ignores arg1/arg2/arg_bytes (900/64); unknown doc answers 0"')
# sec9 lifecycle strings: chrome 1 still -> 64 still (target), page 0 keep
s = s.replace('"page reset: op 340 page 0 (records cleared outright), chrome 1 still; closed-document op 118 answers 0 not NONE_U32"',
              '"page reset: op 340 page 0 (records cleared outright), chrome 64 still; closed-document op 118 answers 0 not NONE_U32"')
s = s.replace("hokka_doc_state_op(DOC_IMAGE_OWNED_ID_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 1 &&\n              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE",
              "hokka_doc_state_op(DOC_IMAGE_OWNED_ID_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64 &&\n              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE")
s = s.replace("hokka_doc_state_op(DOC_IMAGE_OWNED_ID_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 1 &&\n              hokka_doc_state_op(DOC_IMAGE_BG_COUNT",
              "hokka_doc_state_op(DOC_IMAGE_OWNED_ID_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64 &&\n              hokka_doc_state_op(DOC_IMAGE_BG_COUNT")
# sec1 comment + strings mentioning op324/op330 (now stale for nat judge; harmless but fix the fresh pin string)
s = s.replace("// 1. Fresh loads: op 340 0/0 (no record at both dims), op 324/op 330 0/0,",
              "// 1. Fresh loads: op 340 0/0 (no record at both dims), op 328/op 334 0/0,")
s = s.replace('"fresh loads: op 340 page 0 / chrome 0 (no both dims yet), op 324/op 330 pinned 0/0, partition 0==0+0"',
              '"fresh loads: op 340 page 0 / chrome 0 (no both dims yet), op 328/op 334 pinned 0/0, partition 0==0+0"')

p.write_text(s)
print("stage2 done")
print("target page ==0/100/800/900:", [s.count(f"{T}, DOC_PAGE, 0, 0, 0) == {v}") for v in (0,100,800,900)])
print("target chrome ==0/64:", [s.count(f"{T}, DOC_CHROME, 0, 0, 0) == {v}") for v in (0,64)])
print("parent310 page ==900:", s.count(f"{P}, DOC_PAGE, 0, 0, 0) == 900"),
      "chrome ==64:", s.count(f"{P}, DOC_CHROME, 0, 0, 0) == 64"))
print("remaining target ==1/==2 page:", s.count(f"{T}, DOC_PAGE, 0, 0, 0) == 1"), s.count(f"{T}, DOC_PAGE, 0, 0, 0) == 2"))
print("remaining target chrome ==1:", s.count(f"{T}, DOC_CHROME, 0, 0, 0) == 1"))
