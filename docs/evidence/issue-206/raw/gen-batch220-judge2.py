#!/usr/bin/env python3
"""Batch220 judge stage 2: target count pins + partition rewiring + strings.
Target op342 values per stamp (derive-batch220-count.py): fresh 0/0;
idx0 adopted 1; idx1 failed 2; bg stamps 2; ALL zero-dims stamps 2
(no dims term); rec0 failed img7 2; rec0 failed img0 1; chrome 1.
Partitions become scan-level (unfailed/failed owned-id scans; no plain
failed/unfailed owned-id nogate ops exist). Inside parent: op291 owned
count (op342 <= op291). Companion DEC-byte pins (329/335/311 etc.) restored
to byte values where stage 1 renamed them into count slots.
Appends sec9 separation legs (bg zero-dims with img77; owned zero-dims
op339==1 vs op342==2) before RESULT; renumbers old sec9/10 to 10/11.
"""
import pathlib, re
ROOT = pathlib.Path.cwd()
p = ROOT / "judges/multidoc/ownidcnt_route_doc_test.c"
s = p.read_text()
T = "DOC_IMAGE_OWNED_ID_COUNT"

def rep(old, new, cnt=None):
    global s
    assert old in s, "MISSING: " + old[:120]
    if cnt is None:
        s = s.replace(old, new)
    else:
        s = s.replace(old, new, cnt)

# ---- 1. Partition expressions: op342 == scanU + scanF (page 17, chrome 2)
rep("""hokka_doc_state_op(DOC_IMAGE_OWNED_ID_COUNT, DOC_PAGE, 0, 0, 0) ==
                  hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) +
                      hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) &&""",
"""hokka_doc_state_op(DOC_IMAGE_OWNED_ID_COUNT, DOC_PAGE, 0, 0, 0) ==
                  unfailed_own_id_nogate_scan(DOC_PAGE) +
                      failed_own_id_nogate_scan(DOC_PAGE) &&""")
rep("""hokka_doc_state_op(DOC_IMAGE_OWNED_ID_COUNT, DOC_CHROME, 0, 0, 0) ==
                  hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) +
                      hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) &&""",
"""hokka_doc_state_op(DOC_IMAGE_OWNED_ID_COUNT, DOC_CHROME, 0, 0, 0) ==
                  unfailed_own_id_nogate_scan(DOC_CHROME) +
                      failed_own_id_nogate_scan(DOC_CHROME) &&""")
# ---- 2. Scan-eq legs: DEC-byte ops(329/335) == byte scans -> count scans
rep("""hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==
                  unfailed_own_id_nogate_scan(DOC_PAGE)""",
"""hokka_doc_state_op(DOC_IMAGE_OWNED_ID_COUNT, DOC_PAGE, 0, 0, 0) ==
                  unfailed_own_id_nogate_scan(DOC_PAGE) + failed_own_id_nogate_scan(DOC_PAGE)""")
rep("""hokka_doc_state_op(DOC_IMAGE_UNFAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) ==
                  unfailed_own_id_nogate_scan(DOC_CHROME)""",
"""hokka_doc_state_op(DOC_IMAGE_OWNED_ID_COUNT, DOC_CHROME, 0, 0, 0) ==
                  unfailed_own_id_nogate_scan(DOC_CHROME) + failed_own_id_nogate_scan(DOC_CHROME)""")
# The failed half of those pairs is now redundant but harmless (still asserts
# op335 == failed count scan) -- WRONG value class. Remove failed-eq legs:
s = re.sub(r" &&\n                hokka_doc_state_op\(DOC_IMAGE_FAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_(PAGE|CHROME), 0, 0, 0\) ==\n                  failed_own_id_nogate_scan\(DOC_(PAGE|CHROME)\)", "", s)
assert "DOC_IMAGE_FAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) ==\n                  failed_own_id_nogate_scan" not in s

# ---- 3. Inside-parent legs: op342 <= op311 -> op342 <= op291 (owned count)
s = s.replace("DOC_IMAGE_OWNED_BOTH_DEC_BYTES", "DOC_IMAGE_OWNED_COUNT_TMP311")
# only inside-comparison occurrences reference TMP311; restore defines/pins:
s = s.replace("#define DOC_IMAGE_OWNED_COUNT_TMP311 311u", "#define DOC_IMAGE_OWNED_BOTH_DEC_BYTES 311u")
# pins == 244/48/160 on TMP311 that were byte charges of op311: keep as op311 DEC pins
s = s.replace("DOC_IMAGE_OWNED_COUNT_TMP311, DOC_PAGE, 0, 0, 0) == 244", "DOC_IMAGE_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 244")
s = s.replace("DOC_IMAGE_OWNED_COUNT_TMP311, DOC_CHROME, 0, 0, 0) == 48", "DOC_IMAGE_OWNED_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48")
s = s.replace("DOC_IMAGE_OWNED_COUNT_TMP311, DOC_CHROME, 0, 0, 0) == 160", "DOC_IMAGE_OWNED_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 160")
# remaining TMP311 are inside comparisons (<=) -> point at op291 owned count
s = s.replace("DOC_IMAGE_OWNED_COUNT_TMP311", "DOC_IMAGE_OWNED_COUNT")

# ---- 4. Target value pins per stamp (DOC_PAGE/DOC_CHROME == oldvals)
def stamp_fix(stamp_line, oldval, newval):
    global s
    pat = stamp_line + f"\n        check(hokka_doc_state_op({T}, DOC_PAGE, 0, 0, 0) == {oldval} &&"
    assert pat in s, stamp_line
    s = s.replace(pat, stamp_line + f"\n        check(hokka_doc_state_op({T}, DOC_PAGE, 0, 0, 0) == {newval} &&", 1)

stamp_fix("        stamp_image(DOC_PAGE, 0, 0, 7, 20, 10, 5, 8);", 160, 1)
stamp_fix("        stamp_image(DOC_PAGE, 1, 1, 9, 5, 5, 3, 7);", 244, 2)
stamp_fix("        stamp_image(DOC_PAGE, 2, 1, 0, 9, 1, 2, 3);", 244, 2)
stamp_fix("        stamp_image(DOC_PAGE, 2, 0, 77, 9, 1, 2, 3);", 244, 2)
stamp_fix("        stamp_image(DOC_PAGE, 2, 0, 0, 9, 1, 2, 3);", 244, 2)
stamp_fix("        stamp_image(DOC_PAGE, 2, 1, 77, 9, 1, 2, 3);", 244, 2)
stamp_fix("        stamp_image(DOC_PAGE, 2, 1, 0, 9, 1, 2, 3);", 244, 2)
stamp_fix("        stamp_image(DOC_PAGE, 2, 1, 0, 9, 1, 0, 3);", 244, 2)
stamp_fix("        stamp_image(DOC_PAGE, 2, 1, 0, 9, 1, 2, 0);", 244, 2)
stamp_fix("        stamp_image(DOC_PAGE, 2, 1, 0, 0, 1, 2, 3);", 244, 2)
stamp_fix("        stamp_image(DOC_PAGE, 2, 1, 0, 9, 0, 2, 3);", 244, 2)
stamp_fix("        stamp_image(DOC_PAGE, 2, 1, 0, 9, 1, 2, 3);", 244, 2)
stamp_fix("        stamp_image(DOC_PAGE, 0, 1, 7, 20, 10, 0, 8);", 84, 2)
stamp_fix("        stamp_image(DOC_PAGE, 0, 0, 7, 20, 10, 5, 0);", 84, 2)
stamp_fix("        stamp_image(DOC_PAGE, 0, 0, 7, 20, 10, 5, 8);", 244, 2)
stamp_fix("        stamp_image(DOC_PAGE, 0, 1, 7, 0, 10, 5, 8);", 84, 2)
stamp_fix("        stamp_image(DOC_PAGE, 0, 0, 7, 20, 0, 5, 8);", 84, 2)
stamp_fix("        stamp_image(DOC_PAGE, 0, 0, 7, 20, 10, 5, 8);", 244, 2)
stamp_fix("        stamp_image(DOC_PAGE, 1, 1, 9, 5, 5, 0, 7);", 160, 2)
stamp_fix("        stamp_image(DOC_PAGE, 1, 1, 9, 5, 5, 3, 7);", 244, 2)
stamp_fix("        stamp_image(DOC_PAGE, 1, 1, 9, 0, 5, 3, 7);", 160, 2)
stamp_fix("        stamp_image(DOC_PAGE, 1, 1, 9, 5, 5, 3, 7);", 244, 2)
stamp_fix("        stamp_image(DOC_PAGE, 1, 1, 9, 5, 0, 3, 7);", 160, 2)
stamp_fix("        stamp_image(DOC_PAGE, 1, 1, 9, 5, 5, 3, 7);", 244, 2)
stamp_fix("        stamp_image(DOC_PAGE, 1, 1, 9, 5, 5, 3, 0);", 160, 2)
stamp_fix("        stamp_image(DOC_PAGE, 1, 1, 9, 5, 5, 3, 7);", 244, 2)
stamp_fix("        stamp_image(DOC_PAGE, 0, 1, 7, 20, 10, 5, 8);", 244, 2)
stamp_fix("        stamp_image(DOC_PAGE, 0, 1, 0, 20, 10, 5, 8);", 84, 1)
stamp_fix("        stamp_image(DOC_PAGE, 0, 0, 7, 20, 10, 5, 8);", 244, 2)
# chrome target 48 -> 1 (sec7 first + far-args locals)
s = s.replace(f"hokka_doc_state_op({T}, DOC_CHROME, 0, 0, 0) == 48 &&",
              f"hokka_doc_state_op({T}, DOC_CHROME, 0, 0, 0) == 1 &&")
s = s.replace("check(page_own_id_nogate == 244 && chrome_own_id_nogate == 48 &&",
              "check(page_own_id_nogate == 2 && chrome_own_id_nogate == 1 &&")
# lifecycle chrome pins == 48 still on target (post-stamp sections 9)
s = s.replace(f"{T}, DOC_CHROME, 0, 0, 0) == 48 &&\n              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE",
              f"{T}, DOC_CHROME, 0, 0, 0) == 1 &&\n              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE")
s = s.replace(f"{T}, DOC_CHROME, 0, 0, 0) == 48 &&\n              hokka_doc_state_op(DOC_IMAGE_BG_COUNT",
              f"{T}, DOC_CHROME, 0, 0, 0) == 1 &&\n              hokka_doc_state_op(DOC_IMAGE_BG_COUNT")

# ---- 5. Restore companion byte pins stage1 renamed (329/335 byte values)
# standalone FAILED_OWNED_ID_BOTH_DEC == 48 (was ==1 pre-219? in 219 body: ==48 chrome) keep.
# UNFAILED_OWNED_ID_BOTH_DEC == 160 pins (sec6 restored stamps) keep as bytes.
# FAILED_OWNED_ID_BOTH_DEC == 84/244 pins keep as bytes.
# OWNED_BOTH_DEC (311) pins already restored above.

# ---- 6. Strings + section comments (target value words)
s = s.replace('"op 342 identical from chrome selection', '"op 342 identical from chrome selection')
strings = [
 ('"fresh loads: op 342 page 0 / chrome 0 (no both dims yet), op 328/op 334 pinned 0/0, partition 0==0+0"',
  '"fresh loads: op 342 page 0 / chrome 0 (no adopted owned record yet), op 328/op 334 pinned 0/0, partition 0==0+0"'),
 ('"page idx0 owned adopted img7 nat20x10 dec5x8: op 342 page 160 (owned adopted record with img_id weighs here by decoded bytes with no failed term; op 339 counts 1, op 340 weighs 800, op 329 weighs 160, op 229 holds at 0), op 253 pinned 1, partition 160==160+0"',
  '"page idx0 owned adopted img7 nat20x10 dec5x8: op 342 page 1 (owned adopted record with img_id counts here with no failed/dims term; op 339 counts 1, op 340 weighs 800, op 341 weighs 160, op 229 holds at 0), op 253 pinned 1, partition 1==1+0"'),
 ('"page idx1 owned failed img9 nat5x5 dec3x7: op 342 page 244 (no failed term - the failed owned record with img_id weighs here too while op 335 weighs 84, op 334 weighs 100, op 339 counts 2, op 229 weighs 84, op 275 holds at 800), op 253 pinned 2, op 211 pinned 1, partition 244==160+84"',
  '"page idx1 owned failed img9 nat5x5 dec3x7: op 342 page 2 (no failed term - the failed owned record with img_id counts here too while op 335 weighs 84, op 334 weighs 100, op 339 counts 2, op 229 weighs 84, op 275 holds at 800), op 253 pinned 2, op 211 pinned 1, partition 2==1+1"'),
 ('"page idx2 bg failed img0 nat9x1 dec2x3: op 342 page 244 still (owner gate drops the bg record here while op 306 counts it and op 314 weighs 24; op 330 holds at 0), op 253 pinned 3, partition 244==160+84"',
  '"page idx2 bg failed img0 nat9x1 dec2x3: op 342 page 2 still (owner gate drops the bg record here while op 306 counts it and op 314 weighs 24; op 330 holds at 0), op 253 pinned 3, partition 2==1+1"'),
 ('"out-of-range stamp moves nothing; op 342 ignores arg1/arg2/arg_bytes (244/48); unknown doc answers 0"',
  '"out-of-range stamp moves nothing; op 342 ignores arg1/arg2/arg_bytes (2/1); unknown doc answers 0"'),
 ('"chrome idx0 failed img11 nat4x4 dec2x6 + idx1 bg failed img5 nat6x3 dec2x1: op 342 chrome 48 (failed owned record with img_id weighs here by decoded bytes with no failed term; op 339 counts 1, op 334 chrome 64 beside it, op 229 chrome 56), op 342 page 244 still, partition 48==0+48 chrome"',
  '"chrome idx0 failed img11 nat4x4 dec2x6 + idx1 bg failed img5 nat6x3 dec2x1: op 342 chrome 1 (failed owned record with img_id counts here with no failed/dims term; op 339 counts 1, op 334 chrome 64 beside it, op 229 chrome 56), op 342 page 2 still, partition 1==0+1 chrome"'),
 ('"chrome idx1 bg adopted img5 nat6x3 dec2x1: op 342 chrome 48 still (no failed term - the failed owned record with img_id still weighs here; op 324 counts 1, op 326 weighs 8, op 314 falls to 0), partition 48==0+48 chrome"',
  '"chrome idx1 bg adopted img5 nat6x3 dec2x1: op 342 chrome 1 still (no failed term - the failed owned record with img_id still counts here; op 324 counts 1, op 326 weighs 8, op 314 falls to 0), partition 1==0+1 chrome"'),
 ('"page reset: op 342 page 0 (records cleared outright), chrome 48 still; closed-document op 118 answers 0 not NONE_U32"',
  '"page reset: op 342 page 0 (records cleared outright), chrome 1 still; closed-document op 118 answers 0 not NONE_U32"'),
]
for a, b in strings:
    if a not in s: print("SKIP string:", a[:80])
    s = s.replace(a, b)
# generic target words inside remaining strings
s = s.replace("op 342 page 244", "op 342 page 2")
s = s.replace("op 342 page 160", "op 342 page 2")
s = s.replace("op 342 page 84", "op 342 page 2")
s = s.replace("op 342 chrome 48", "op 342 chrome 1")
s = s.replace("partition 244==160+84", "partition 2==1+1")
s = s.replace("partition 244==0+244", "partition 2==0+2")
s = s.replace("partition 84==0+84", "partition 2==1+1")
s = s.replace("partition 160==160+0", "partition 1==1+0")
s = s.replace("partition 48==0+48", "partition 1==0+1")
s = s.replace("op 342 <= op 311", "op 342 <= op 291")
# section comments
s = s.replace("// 3. Owned adopted stamp: op 342 climbs to 160 (owned record\n    //    with img_id weighs here by decoded bytes, no failed term),",
              "// 3. Owned adopted stamp: op 342 climbs to 1 (owned record\n    //    with img_id counts here with no failed/dims term),")
s = s.replace("// 4. Owned failed stamp: op 342 climbs to 244 (no failed term -",
              "// 4. Owned failed stamp: op 342 climbs to 2 (no failed term -")
s = s.replace("// 5. Background stamp (failed, img 0): op 342 holds at 244 (owner",
              "// 5. Background stamp (failed, img 0): op 342 holds at 2 (owner")
s = s.replace("//    (op 342 page 244 / chrome 48).", "//    (op 342 page 2 / chrome 1).")
s = s.replace("//    (op 342 chrome 48 - the failed owned record with img_id weighs here;",
              "//    (op 342 chrome 1 - the failed owned record with img_id counts here;")
s = s.replace("//    fresh (op 342 page 0 -> 0 -> 0; chrome 1).", "//    fresh (op 342 page 0 -> 0 -> 0; chrome 1).")
s = s.replace("(op 342 page 0 -> 0 -> 0; chrome 1)", "(op 342 page 0 -> 0 -> 0; chrome 1)")

# ---- 7. Append sec9 separation legs; renumber old 9/10 -> 10/11
s = s.replace("    // 9. Lifecycle: routed reset clears page only; reload restamps",
              "    // 10. Lifecycle: routed reset clears page only; reload restamps")
s = s.replace("    // 10. Pure-read control (op 342 reads move nothing).",
              "    // 11. Pure-read control (op 342 reads move nothing).")
sec9 = """    // 9. Dims-gate separations past the probe stamps: bg record
    //    restamped img77 at dec_w 0 (op306 falls to 0 while op342
    //    holds at 2 - no dims term), bg restored img77 at both
    //    dims (op306 back to 1), owned idx0 at dec_w 0 with img7
    //    (op339 falls to 1 while op342 holds at 2).
    {
        stamp_image(DOC_PAGE, 2, 0, 77, 9, 1, 0, 3);
        check(hokka_doc_state_op(DOC_IMAGE_OWNED_ID_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_ID_COUNT, DOC_PAGE, 0, 0, 0) ==
                  own_id_nogate_scan(DOC_PAGE) &&
              hokka_doc_state_op(DOC_IMAGE_ID_COUNT, DOC_PAGE, 0, 0, 0) == 3 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_ID_COUNT, DOC_PAGE, 0, 0, 0) +
                  bg_id_nogate_scan(DOC_PAGE) ==
                  hokka_doc_state_op(DOC_IMAGE_ID_COUNT, DOC_PAGE, 0, 0, 0),
              "page idx2 bg adopted img77 dec0x3: op 342 page 2 still (no dims term here while op 306 falls to 0; op 243 counts 3 = op 342 + bg scan)");
        stamp_image(DOC_PAGE, 2, 0, 77, 9, 1, 2, 3);
        check(hokka_doc_state_op(DOC_IMAGE_OWNED_ID_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_ID_COUNT, DOC_PAGE, 0, 0, 0) ==
                  own_id_nogate_scan(DOC_PAGE),
              "page idx2 bg adopted img77 restored dec2x3: op 342 page 2 still (op 306 back to 1)");
        stamp_image(DOC_PAGE, 0, 0, 7, 20, 10, 0, 8);
        check(hokka_doc_state_op(DOC_IMAGE_OWNED_ID_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_ID_COUNT, DOC_PAGE, 0, 0, 0) ==
                  own_id_nogate_scan(DOC_PAGE) &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_ID_COUNT, DOC_PAGE, 0, 0, 0) ==
                  unfailed_own_id_nogate_scan(DOC_PAGE) + failed_own_id_nogate_scan(DOC_PAGE),
              "page idx0 owned adopted img7 dec0x8: op 342 page 2 still (no dims term here while op 339 falls to 1), partition 2==1+1");
        stamp_image(DOC_PAGE, 0, 0, 7, 20, 10, 5, 8);
        check(hokka_doc_state_op(DOC_IMAGE_OWNED_ID_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2,
              "page idx0 owned restored dec5x8: op 342 page 2 still (op 339 back to 2)");
    }

"""
anchor = "    // 10. Lifecycle: routed reset clears page only; reload restamps"
assert anchor in s
s = s.replace(anchor, sec9 + anchor, 1)

p.write_text(s)
print("stage2 done")
print("target page ==0/1/2:", [s.count(f"{T}, DOC_PAGE, 0, 0, 0) == {v}") for v in (0,1,2)])
print("target chrome ==0/1:", [s.count(f"{T}, DOC_CHROME, 0, 0, 0) == {v}") for v in (0,1)])
print("leftover target ==84/160/244/48 page:", [s.count(f"{T}, DOC_PAGE, 0, 0, 0) == {v}") for v in (84,160,244,48)])
print("leftover target ==48 chrome:", s.count(f"{T}, DOC_CHROME, 0, 0, 0) == 48"))
print("failed-eq-scan leftovers:", s.count("failed_own_id_nogate_scan(DOC_PAGE) &&\n                hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_BOTH_DEC_BYTES"))
