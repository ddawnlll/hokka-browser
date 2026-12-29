#!/usr/bin/env python3
"""Stage 2 batch219: target dec-value pins + strings.
Map (page): fresh 0; idx0 adopted 160; idx1 failed 244; bg stamps 244;
idx0 zero-dims 84; idx1 zero-dims 160; idx0 failed img7 244; idx0 failed
img0 84; chrome 48. Inside parent op311 pins follow same values.
218-body companion pins that stage1 renamed (partition parents now DEC):
 standalone pins ==800/100/900/64 on UNFAILED/FAILED_..._NAT -> in DEC
 charge they are 160/84/244/48 at same stamps. Handle via value contexts:
 - UNFAILED_OWNED_ID_BOTH_DEC_BYTES ==800 pins (sec3/sec4/sec6) -> 160
 - FAILED_OWNED_ID_BOTH_DEC_BYTES ==100 pins -> 84; ==900 -> 244; ==64 -> 48
 - OWNED_BOTH_DEC_BYTES (311) ==900 -> 244; ==64 -> 48; sec5 ==900 -> 244
Target pins: ==800->160, ==900->244, ==100->84 (idx0-zero stamps use 800-map
 for idx1: 800->160), ==64 chrome -> 48."""
import pathlib
ROOT = pathlib.Path.cwd()
p = ROOT / "judges/multidoc/ownidbothdb_route_doc_test.c"
s = p.read_text()
T = "DOC_IMAGE_OWNED_ID_BOTH_DEC_BYTES"
def sub(old, new, cnt=1):
    global s
    assert old in s, old[:110]
    s = s.replace(old, new, cnt)

# --- section comments ---
s = s.replace("""    // 3. Owned adopted stamp: op 341 climbs to 800 (owned record
    //    with img_id weighs here by natural bytes, no failed term),""",
"""    // 3. Owned adopted stamp: op 341 climbs to 160 (owned record
    //    with img_id weighs here by decoded bytes, no failed term),""")
s = s.replace("""    // 4. Owned failed stamp: op 341 climbs to 900 (no failed term -
    //    the failed owned record with img_id weighs here too),""",
"""    // 4. Owned failed stamp: op 341 climbs to 244 (no failed term -
    //    the failed owned record with img_id weighs here too),""")
s = s.replace("    // 5. Background stamp (failed, img 0): op 341 holds at 900 (owner",
              "    // 5. Background stamp (failed, img 0): op 341 holds at 244 (owner")

# --- sec3: target 800->160 anchored ---
sub(f"""        stamp_image(DOC_PAGE, 0, 0, 7, 20, 10, 5, 8);
        check(hokka_doc_state_op({T}, DOC_PAGE, 0, 0, 0) == 800 &&""",
f"""        stamp_image(DOC_PAGE, 0, 0, 7, 20, 10, 5, 8);
        check(hokka_doc_state_op({T}, DOC_PAGE, 0, 0, 0) == 160 &&""")
s = s.replace('"page idx0 owned adopted img7 nat20x10 dec5x8: op 341 page 800 (owned adopted record with img_id weighs here by natural bytes with no failed term; op 339 counts 1, op 328 weighs 800, op 229 holds at 0), op 253 pinned 1, partition 800==800+0"',
              '"page idx0 owned adopted img7 nat20x10 dec5x8: op 341 page 160 (owned adopted record with img_id weighs here by decoded bytes with no failed term; op 339 counts 1, op 340 weighs 800, op 329 weighs 160, op 229 holds at 0), op 253 pinned 1, partition 160==160+0"')
# sec4 target 900->244
sub(f"""        stamp_image(DOC_PAGE, 1, 1, 9, 5, 5, 3, 7);
        check(hokka_doc_state_op({T}, DOC_PAGE, 0, 0, 0) == 900 &&""",
f"""        stamp_image(DOC_PAGE, 1, 1, 9, 5, 5, 3, 7);
        check(hokka_doc_state_op({T}, DOC_PAGE, 0, 0, 0) == 244 &&""")
s = s.replace('"page idx1 owned failed img9 nat5x5 dec3x7: op 341 page 900 (no failed term - the failed owned record with img_id weighs here too while op 335 weighs 84, op 334 weighs 100, op 339 counts 2, op 229 weighs 84, op 276 holds at 160), op 253 pinned 2, op 211 pinned 1, partition 900==800+100"',
              '"page idx1 owned failed img9 nat5x5 dec3x7: op 341 page 244 (no failed term - the failed owned record with img_id weighs here too while op 335 weighs 84, op 334 weighs 100, op 339 counts 2, op 229 weighs 84, op 275 holds at 800), op 253 pinned 2, op 211 pinned 1, partition 244==160+84"')
# sec5 target 900->244
sub(f"""        stamp_image(DOC_PAGE, 2, 1, 0, 9, 1, 2, 3);
        check(hokka_doc_state_op({T}, DOC_PAGE, 0, 0, 0) == 900 &&""",
f"""        stamp_image(DOC_PAGE, 2, 1, 0, 9, 1, 2, 3);
        check(hokka_doc_state_op({T}, DOC_PAGE, 0, 0, 0) == 244 &&""")
s = s.replace('"page idx2 bg failed img0 nat9x1 dec2x3: op 341 page 900 still (owner gate drops the bg record here while op 306 counts it and op 314 weighs 24; op 330 holds at 0), op 253 pinned 3, partition 900==800+100"',
              '"page idx2 bg failed img0 nat9x1 dec2x3: op 341 page 244 still (owner gate drops the bg record here while op 306 counts it and op 314 weighs 24; op 330 holds at 0), op 253 pinned 3, partition 244==160+84"')

# --- sec6 sequential target fixes ---
def stamp_fix(stamp_line, oldval, newval):
    global s
    pat = stamp_line + f"\n        check(hokka_doc_state_op({T}, DOC_PAGE, 0, 0, 0) == {oldval} &&"
    assert pat in s, stamp_line
    s = s.replace(pat, stamp_line + f"\n        check(hokka_doc_state_op({T}, DOC_PAGE, 0, 0, 0) == {newval} &&", 1)

stamp_fix("        stamp_image(DOC_PAGE, 2, 0, 77, 9, 1, 2, 3);", 900, 244)
stamp_fix("        stamp_image(DOC_PAGE, 2, 0, 0, 9, 1, 2, 3);", 900, 244)
sub(f"""        stamp_image(DOC_PAGE, 2, 0, 77, 9, 1, 2, 3);
        check(hokka_doc_state_op({T}, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op({T}, DOC_PAGE, 0, 0, 0) <=""",
f"""        stamp_image(DOC_PAGE, 2, 0, 77, 9, 1, 2, 3);
        check(hokka_doc_state_op({T}, DOC_PAGE, 0, 0, 0) == 244 &&
              hokka_doc_state_op({T}, DOC_PAGE, 0, 0, 0) <=""")
stamp_fix("        stamp_image(DOC_PAGE, 2, 1, 77, 9, 1, 2, 3);", 900, 244)
sub(f"""        stamp_image(DOC_PAGE, 2, 1, 0, 9, 1, 2, 3);
        check(hokka_doc_state_op({T}, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 3 &&""",
f"""        stamp_image(DOC_PAGE, 2, 1, 0, 9, 1, 2, 3);
        check(hokka_doc_state_op({T}, DOC_PAGE, 0, 0, 0) == 244 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 3 &&""")
stamp_fix("        stamp_image(DOC_PAGE, 2, 1, 0, 9, 1, 0, 3);", 900, 244)
stamp_fix("        stamp_image(DOC_PAGE, 2, 1, 0, 9, 1, 2, 0);", 900, 244)
stamp_fix("        stamp_image(DOC_PAGE, 2, 1, 0, 0, 1, 2, 3);", 900, 244)
stamp_fix("        stamp_image(DOC_PAGE, 2, 1, 0, 9, 0, 2, 3);", 900, 244)
stamp_fix("        stamp_image(DOC_PAGE, 2, 1, 0, 9, 1, 2, 3);", 900, 244)
stamp_fix("        stamp_image(DOC_PAGE, 0, 1, 7, 20, 10, 0, 8);", 100, 84)
stamp_fix("        stamp_image(DOC_PAGE, 0, 0, 7, 20, 10, 5, 0);", 100, 84)
stamp_fix("        stamp_image(DOC_PAGE, 0, 0, 7, 20, 10, 5, 8);", 900, 244)
stamp_fix("        stamp_image(DOC_PAGE, 0, 1, 7, 0, 10, 5, 8);", 100, 84)
stamp_fix("        stamp_image(DOC_PAGE, 0, 0, 7, 20, 0, 5, 8);", 100, 84)
stamp_fix("        stamp_image(DOC_PAGE, 0, 0, 7, 20, 10, 5, 8);", 900, 244)
stamp_fix("        stamp_image(DOC_PAGE, 1, 1, 9, 5, 5, 0, 7);", 800, 160)
stamp_fix("        stamp_image(DOC_PAGE, 1, 1, 9, 5, 5, 3, 7);", 900, 244)
stamp_fix("        stamp_image(DOC_PAGE, 1, 1, 9, 0, 5, 3, 7);", 800, 160)
stamp_fix("        stamp_image(DOC_PAGE, 1, 1, 9, 5, 5, 3, 7);", 900, 244)
stamp_fix("        stamp_image(DOC_PAGE, 1, 1, 9, 5, 0, 3, 7);", 800, 160)
stamp_fix("        stamp_image(DOC_PAGE, 1, 1, 9, 5, 5, 3, 7);", 900, 244)
stamp_fix("        stamp_image(DOC_PAGE, 1, 1, 9, 5, 5, 3, 0);", 800, 160)
stamp_fix("        stamp_image(DOC_PAGE, 1, 1, 9, 5, 5, 3, 7);", 900, 244)
stamp_fix("        stamp_image(DOC_PAGE, 0, 1, 7, 20, 10, 5, 8);", 900, 244)
stamp_fix("        stamp_image(DOC_PAGE, 0, 1, 0, 20, 10, 5, 8);", 100, 84)
stamp_fix("        stamp_image(DOC_PAGE, 0, 0, 7, 20, 10, 5, 8);", 900, 244)

# --- companion partition-parent standalone pins (renamed to DEC) ---
# UNFAILED_..._DEC ==800 -> 160 (all occurrences are the 328->329 slots)
s = s.replace("DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 800",
              "DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160")
# FAILED_..._DEC ==100 -> 84 ; ==900 -> 244 ; ==64 -> 48 (DOC_PAGE/DOC_CHROME)
s = s.replace("DOC_IMAGE_FAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 100",
              "DOC_IMAGE_FAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84")
s = s.replace("DOC_IMAGE_FAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 900",
              "DOC_IMAGE_FAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 244")
s = s.replace("DOC_IMAGE_FAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 64",
              "DOC_IMAGE_FAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48")
s = s.replace("DOC_IMAGE_FAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 1",
              "DOC_IMAGE_FAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48")
# inside parent op311 pins ==900 -> 244, chrome ==64 -> 48
s = s.replace("DOC_IMAGE_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 900",
              "DOC_IMAGE_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 244")
s = s.replace("DOC_IMAGE_OWNED_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 64",
              "DOC_IMAGE_OWNED_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48")

# --- sec7 chrome target 64->48 + page 900->244 ---
s = s.replace(f"hokka_doc_state_op({T}, DOC_CHROME, 0, 0, 0) == 64 &&",
              f"hokka_doc_state_op({T}, DOC_CHROME, 0, 0, 0) == 48 &&")
s = s.replace(f"hokka_doc_state_op({T}, DOC_PAGE, 0, 0, 0) == 900 &&\n              hokka_doc_state_op(DOC_IMAGE_IMG_ID, DOC_CHROME",
              f"hokka_doc_state_op({T}, DOC_PAGE, 0, 0, 0) == 244 &&\n              hokka_doc_state_op(DOC_IMAGE_IMG_ID, DOC_CHROME")
# sec8 far locals
s = s.replace("check(page_own_id_both_dec == 900 && chrome_own_id_both_dec == 64 &&",
              "check(page_own_id_both_dec == 244 && chrome_own_id_both_dec == 48 &&")
s = s.replace('"out-of-range stamp moves nothing; op 341 ignores arg1/arg2/arg_bytes (900/64); unknown doc answers 0"',
              '"out-of-range stamp moves nothing; op 341 ignores arg1/arg2/arg_bytes (244/48); unknown doc answers 0"')
s = s.replace("""    // 8. Out-of-range stamp moves nothing; far args ignored
    //    (op 341 page 900 / chrome 64).""",
"""    // 8. Out-of-range stamp moves nothing; far args ignored
    //    (op 341 page 244 / chrome 48).""")
# sec7/sec9 strings + comments
s = s.replace('"chrome idx0 failed img11 nat4x4 dec2x6 + idx1 bg failed img5 nat6x3 dec2x1: op 341 chrome 64 (failed owned record with img_id weighs here by natural bytes with no failed term; op 339 counts 1, op 335 chrome 48 beside it, op 229 chrome 56), op 341 page 900 still, partition 64==0+64 chrome"',
              '"chrome idx0 failed img11 nat4x4 dec2x6 + idx1 bg failed img5 nat6x3 dec2x1: op 341 chrome 48 (failed owned record with img_id weighs here by decoded bytes with no failed term; op 339 counts 1, op 334 chrome 64 beside it, op 229 chrome 56), op 341 page 244 still, partition 48==0+48 chrome"')
s = s.replace('"chrome idx1 bg adopted img5 nat6x3 dec2x1: op 341 chrome 64 still (no failed term - the failed owned record with img_id still weighs here; op 324 counts 1, op 326 weighs 8, op 314 falls to 0), partition 64==0+64 chrome"',
              '"chrome idx1 bg adopted img5 nat6x3 dec2x1: op 341 chrome 48 still (no failed term - the failed owned record with img_id still weighs here; op 324 counts 1, op 326 weighs 8, op 314 falls to 0), partition 48==0+48 chrome"')
s = s.replace('chrome 64 still; closed-document', 'chrome 48 still; closed-document')
s = s.replace(f"hokka_doc_state_op({T}, DOC_CHROME, 0, 0, 0) == 64 &&\n              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE",
              f"hokka_doc_state_op({T}, DOC_CHROME, 0, 0, 0) == 48 &&\n              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE")
s = s.replace(f"hokka_doc_state_op({T}, DOC_CHROME, 0, 0, 0) == 64 &&\n              hokka_doc_state_op(DOC_IMAGE_BG_COUNT",
              f"hokka_doc_state_op({T}, DOC_CHROME, 0, 0, 0) == 48 &&\n              hokka_doc_state_op(DOC_IMAGE_BG_COUNT")
# sec6 strings value words (best-effort; asserts guard)
repl = [
 ('op 341 page 900 still (owner gate holds the bg record out here while op 324 counts 1, op 314 falls to 0, op 326 weighs 24, op 330 holds at 0), partition 900==800+100"',
  'op 341 page 244 still (owner gate holds the bg record out here while op 324 counts 1, op 314 falls to 0, op 326 weighs 24, op 330 holds at 0), partition 244==160+84"'),
 ('op 341 page 900 still (owner gate holds the bg record out here while op 306 still counts it and op 323 weighs 24; op 324 falls to 0), partition 900==800+100"',
  'op 341 page 244 still (owner gate holds the bg record out here while op 306 still counts it and op 323 weighs 24; op 324 falls to 0), partition 244==160+84"'),
 ('op 341 page 900 still (owner gate holds the bg record out here; op 326 weighs 24, op 314 falls to 0, op 330 holds at 0), partition 900==800+100"',
  'op 341 page 244 still (owner gate holds the bg record out here; op 326 weighs 24, op 314 falls to 0, op 330 holds at 0), partition 244==160+84"'),
 ('op 341 page 900 still (owner gate holds the bg record out here; op 330 climbs to 1, op 324 falls to 0, op 314 weighs 24, op 229 weighs 108), partition 900==800+100"',
  'op 341 page 244 still (owner gate holds the bg record out here; op 330 climbs to 1, op 324 falls to 0, op 314 weighs 24, op 229 weighs 108), partition 244==160+84"'),
 ('partition 900==800+100"', 'partition 244==160+84"'),
 ('op 341 page 900 still (bg zero-dec stamp moves nothing here; op 306 falls to 0)"',
  'op 341 page 244 still (bg zero-dec stamp moves nothing here; op 306 falls to 0)"'),
 ('op 341 page 900 still (bg dec_h zero stamp moves nothing here)"',
  'op 341 page 244 still (bg dec_h zero stamp moves nothing here)"'),
 ('op 341 page 900 still (bg nat zero stamp moves nothing here)"',
  'op 341 page 244 still (bg nat zero stamp moves nothing here)"'),
 ('op 341 page 900 still (bg nat_h zero stamp moves nothing here)"',
  'op 341 page 244 still (bg nat_h zero stamp moves nothing here)"'),
 ('"page idx0 owned img7 nat20x10 dec0x8: op 341 page 100 (dec gate drops the owned record here; op 335 holds at 84 beside it), partition 100==0+100"',
  '"page idx0 owned img7 nat20x10 dec0x8: op 341 page 84 (dec gate drops the owned record here; op 335 holds at 84 beside it), partition 84==0+84"'),
 ('"page idx0 owned img7 nat20x10 dec5x0: op 341 page 100 (dec_h zero stamp drops the owned record here)"',
  '"page idx0 owned img7 nat20x10 dec5x0: op 341 page 84 (dec_h zero stamp drops the owned record here)"'),
 ('"page idx0 owned restored nat20x10 dec5x8: op 341 page 900 (owned restored adopted record weighs here again), op 253 pinned 3"',
  '"page idx0 owned restored nat20x10 dec5x8: op 341 page 244 (owned restored adopted record weighs here again), op 253 pinned 3"'),
 ('"page idx0 owned img7 nat0x10 dec5x8: op 341 page 100 (nat zero stamp drops the owned record here)"',
  '"page idx0 owned img7 nat0x10 dec5x8: op 341 page 84 (nat zero stamp drops the owned record here)"'),
 ('"page idx0 owned img7 nat20x0 dec5x8: op 341 page 100 (nat_h zero stamp drops the owned record here)"',
  '"page idx0 owned img7 nat20x0 dec5x8: op 341 page 84 (nat_h zero stamp drops the owned record here)"'),
 ('"page idx0 owned restored2 nat20x10 dec5x8: op 341 page 900 (owned restored weighs here again), op 253 pinned 3"',
  '"page idx0 owned restored2 nat20x10 dec5x8: op 341 page 244 (owned restored weighs here again), op 253 pinned 3"'),
 ('"page idx1 owned failed img9 nat5x5 dec0x7: op 341 page 800 (dec zero stamp drops this owned record here)"',
  '"page idx1 owned failed img9 nat5x5 dec0x7: op 341 page 160 (dec zero stamp drops this owned record here)"'),
 ('"page idx1 owned failed restored nat5x5 dec3x7: op 341 page 900 (failed owned record with img_id weighs here again), partition 244==160+84"',
  '"page idx1 owned failed restored nat5x5 dec3x7: op 341 page 244 (failed owned record with img_id weighs here again), partition 244==160+84"'),
 ('"page idx1 owned failed img9 nat0x5 dec3x7: op 341 page 800 (nat zero stamp drops this owned record here)"',
  '"page idx1 owned failed img9 nat0x5 dec3x7: op 341 page 160 (nat zero stamp drops this owned record here)"'),
 ('"page idx1 owned failed restored2 nat5x5 dec3x7: op 341 page 900 still, partition 244==160+84"',
  '"page idx1 owned failed restored2 nat5x5 dec3x7: op 341 page 244 still, partition 244==160+84"'),
 ('"page idx1 owned failed img9 nat5x0 dec3x7: op 341 page 800 (nat_h zero stamp drops this owned record here; op 341 <= op 310 still)"',
  '"page idx1 owned failed img9 nat5x0 dec3x7: op 341 page 160 (nat_h zero stamp drops this owned record here; op 341 <= op 311 still)"'),
 ('"page idx1 owned failed restored3 nat5x5 dec3x7: op 341 page 900 still, op 253 pinned 3, partition 244==160+84"',
  '"page idx1 owned failed restored3 nat5x5 dec3x7: op 341 page 244 still, op 253 pinned 3, partition 244==160+84"'),
 ('"page idx1 owned failed img9 nat5x5 dec3x0: op 341 page 800 (dec_h zero stamp drops this owned record here)"',
  '"page idx1 owned failed img9 nat5x5 dec3x0: op 341 page 160 (dec_h zero stamp drops this owned record here)"'),
 ('"page idx1 owned failed restored4 nat5x5 dec3x7: op 341 page 900 still, op 253 pinned 3, partition 244==160+84"',
  '"page idx1 owned failed restored4 nat5x5 dec3x7: op 341 page 244 still, op 253 pinned 3, partition 244==160+84"'),
 ('"page idx0 owned failed img7 nat20x10 dec5x8: op 341 page 900 still (no failed term - both owned records with img_id weigh here while op 335 weighs 244, op 334 weighs 900, op 339 counts 2, op 317 weighs 244, op 229 weighs 244), partition 900==0+900"',
  '"page idx0 owned failed img7 nat20x10 dec5x8: op 341 page 244 still (no failed term - both owned records with img_id weigh here while op 335 weighs 244, op 340 weighs 900, op 339 counts 2, op 317 weighs 244, op 229 weighs 244), partition 244==0+244"'),
 ('"page idx0 owned failed img0 nat20x10 dec5x8: op 341 page 100 (img_id gate drops rec0 here while op 310 still weighs 900 and op 317 still weighs 244; op 229 weighs 84), partition 100==0+100"',
  '"page idx0 owned failed img0 nat20x10 dec5x8: op 341 page 84 (img_id gate drops rec0 here while op 311 still weighs 244 and op 317 still weighs 244; op 229 weighs 84), partition 84==0+84"'),
 ('"page idx0 owned restored3 adopted nat20x10 dec5x8: op 341 page 900 (owned record weighs here again; op 329 weighs 160, op 317 holds at 84), op 253 pinned 3, partition 244==160+84"',
  '"page idx0 owned restored3 adopted nat20x10 dec5x8: op 341 page 244 (owned record weighs here again; op 329 weighs 160, op 317 holds at 84), op 253 pinned 3, partition 244==160+84"'),
]
for a, b in repl:
    if a not in s:
        print("SKIP string:", a[:70])
        continue
    s = s.replace(a, b)
# remaining generic value words in strings: op341 page 900 -> 244 etc. (only target contexts)
s = s.replace("op 341 page 900", "op 341 page 244")
s = s.replace("op 341 page 800", "op 341 page 160")
s = s.replace("op 341 page 100", "op 341 page 84")
s = s.replace("op 341 chrome 64", "op 341 chrome 48")
s = s.replace("op 341 <= op 310", "op 341 <= op 311")
# sec6 comment block values (informational)
s = s.replace("// 6. Pinning restamps: bg adopted img77 (op 341 holds at 900 -",
              "// 6. Pinning restamps: bg adopted img77 (op 341 holds at 244 -")
s = s.replace("//    img77 again (holds at 2; op 341 <= op 309), bg failed",
              "//    img77 again (holds at 244; op 341 <= op 311), bg failed")
p.write_text(s)
print("stage2 done")
print("target page ==0/84/160/244:", [s.count(f"{T}, DOC_PAGE, 0, 0, 0) == {v}") for v in (0,84,160,244)])
print("target chrome ==0/48:", [s.count(f"{T}, DOC_CHROME, 0, 0, 0) == {v}") for v in (0,48)])
print("leftover target ==800/900/100/64 page:", [s.count(f"{T}, DOC_PAGE, 0, 0, 0) == {v}") for v in (800,900,100,64)])
print("leftover unfailed-dec ==800:", s.count("UNFAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 800"),
      "failed-dec ==100/900:", s.count("FAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 100"),
      s.count("FAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 900"))
