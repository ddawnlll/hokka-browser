#!/usr/bin/env python3
"""Stage 2 of gen-batch213: companion pins + messages/comments in judge.
Companion transposes (from batch212 judge): partition-parent explicit
pins op228->op229 (values 100->84/136->108/900->244), inside-parent
explicit pins op316->op317 (values 100->84/900->244 with img_id-0
op316 pin kept at 900, chrome 64->48), and restores op228/op316
companion pins at the partition stamps (batch212 fixgen pattern).
Chrome adopted pin appended (batch210 fbgbothidb pattern, transposed):
after the chrome failed stamps, adopted img5 leaves op335 at 48."""
import pathlib
P = pathlib.Path("judges/multidoc/fownbothidb_route_doc_test.c")
s = P.read_text()

def rep(old, new, cnt=1):
    global s
    assert s.count(old) == cnt, (old[:90], s.count(old))
    s = s.replace(old, new)

# ---- explicit partition-parent pins: op228 values -> op229 ----
# sec4 (owned failed): op228 pin 100 -> op229 84; restore op228 pin beside it
rep("hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84 &&\n"
    "              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&\n"
    "              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&\n"
    "              hokka_doc_state_op(DOC_IMAGE_UNFAILED_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&\n"
    "              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&\n"
    "              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&",
    "hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84 &&\n"
    "              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&\n"
    "              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&\n"
    "              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&\n"
    "              hokka_doc_state_op(DOC_IMAGE_UNFAILED_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&\n"
    "              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84 &&\n"
    "              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&\n"
    "              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&")
# sec6 bg-failed img77: op228 pin 136 -> op229 108; restore op228 pin
rep("hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 136 &&",
    "hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 108 &&\n"
    "              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 136 &&")
# sec6 bg-failed img0 re-pin + restores: op229 pins 100 -> 84 (op228 already pinned 100 in batch212 judge? no - those became op229; restore)
pg = s.count("DOC_IMAGE_FAILED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&")
s = s.replace("hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&\n"
              "              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&",
              "hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84 &&\n"
              "              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&\n"
              "              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&")
print("restored op228 pins (count-adjacent):", pg)
# second-failed-owned: op229 pin 900 -> 244; restore op228 pin 900
rep("hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&",
    "hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 244 &&\n"
    "              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&")
# remaining op229 pins ==100 (zero-nat/dec restores etc.): 100 -> 84, no count-adjacent restore needed there (batch212 pattern restored only at partition stamps with count pins; restore op228 beside any remaining explicit dec pin whose value was 100 in the batch212 judge)
# After above, remaining ==100 dec pins: check count
print("remaining op229 ==100 pins:", s.count("DOC_IMAGE_FAILED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 100"))
# sec1/selection partition equalities became op229 comparisons via stage1 (fine).
# chrome sec7 explicit pins
rep("hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 136 &&\n"
    "              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 2 &&\n"
    "              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 136 &&",
    "hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 56 &&\n"
    "              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 136 &&\n"
    "              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 2 &&\n"
    "              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 56 &&")

# ---- explicit inside-parent pins: op316 values -> op317 ----
# second-failed-owned stamp: op316 pin 900 -> op317 244 (op316 pin restored in msg only; add explicit op316 pin beside)
rep("hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&",
    "hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 244 &&\n"
    "              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&")
# chrome: op316 pin 64 -> op317 48, restore op316 pin
rep("hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64 &&",
    "hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48 &&\n"
    "              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64 &&")

# --- sec1 comment + messages ---
def rep(old, new, cnt=1):
    global s
    assert s.count(old) == cnt, (old[:90], s.count(old))
    s = s.replace(old, new)
rep("    // 1. Fresh loads: op 334 0/0 (no record at both dims), op 228 0/0,\n    //    op 331 0/0, op 253 0/0, op 288 1/1, op 291 2/1, op 118 NONE on",
    "    // 1. Fresh loads: op 335 0/0 (no record at both dims), op 229 0/0,\n    //    op 332 0/0, op 253 0/0, op 288 1/1, op 291 2/1, op 118 NONE on")
rep('"fresh loads: op 334 page 0 / chrome 0 (no both dims yet), op 228 pinned 0/0, op 331 pinned 0/0, partition 0+0==0"',
    '"fresh loads: op 335 page 0 / chrome 0 (no both dims yet), op 229 pinned 0/0, op 332 pinned 0/0, partition 0+0==0"')
rep('"op 334 identical from chrome selection (fresh figures)"', '"op 335 identical from chrome selection (fresh figures)"')
rep('"op 334 identical from page selection (selection-independent)"', '"op 335 identical from page selection (selection-independent)"')
# --- sec3 ---
rep("    // 3. Owned adopted stamp: op 334 holds at 0 (unfailed owned),\n    //    op 253 to 1, op 228 holds at 0 (no failed adopted",
    "    // 3. Owned adopted stamp: op 335 holds at 0 (unfailed owned),\n    //    op 253 to 1, op 229 holds at 0 (no failed adopted")
rep('"page idx0 owned adopted img7 nat20x10 dec5x8: op 334 page 0 still (unfailed owned record never weighs here; op 328 weighs 800, op 228 holds at 0), op 253 pinned 1, partition 0+0==0"',
    '"page idx0 owned adopted img7 nat20x10 dec5x8: op 335 page 0 still (unfailed owned record never weighs here; op 329 weighs 160, op 229 holds at 0), op 253 pinned 1, partition 0+0==0"')
# --- sec4 ---
rep("    // 4. Owned failed stamp: op 334 climbs to 100, op 253 climbs to 2,\n    //    op 228 weighs the failed twin at 100.",
    "    // 4. Owned failed stamp: op 335 climbs to 84, op 253 climbs to 2,\n    //    op 229 weighs the failed twin at 84.")
rep('"page idx1 owned failed img9 nat5x5 dec3x7: op 334 page 100 (failed owned record with img_id weighs here by natural bytes; op 331 holds at 0, op 333 counts 1, op 228 weighs 100, op 275 holds at 800), op 253 pinned 2, op 211 pinned 1, partition 100+0==100"',
    '"page idx1 owned failed img9 nat5x5 dec3x7: op 335 page 84 (failed owned record with img_id weighs here by decoded bytes; op 332 holds at 0, op 334 weighs 100, op 333 counts 1, op 229 weighs 84, op 276 holds at 160), op 253 pinned 2, op 211 pinned 1, partition 84+0==84"')
# --- sec5 ---
rep("    // 5. Background stamp (failed, img 0): op 334 holds at 100 (owner",
    "    // 5. Background stamp (failed, img 0): op 335 holds at 84 (owner")
rep('"page idx2 bg failed img0 nat9x1 dec2x3: op 334 page 100 still (owner gate drops the failed bg record here while op 331 holds at 0 and op 313 weighs 36; op 228 holds at 100), op 253 pinned 3, partition 100+0==100"',
    '"page idx2 bg failed img0 nat9x1 dec2x3: op 335 page 84 still (owner gate drops the failed bg record here while op 332 holds at 0 and op 314 weighs 24; op 229 holds at 84), op 253 pinned 3, partition 84+0==84"')
# --- sec6 intro comment (wholesale) ---
cstart = s.index("    // 6. Pinning restamps:")
cend = s.index("    {\n        stamp_image(DOC_PAGE, 2, 0, 77, 9, 1, 2, 3);", cstart)
new_comment = """    // 6. Pinning restamps: bg adopted img77 (op 335 holds at 84 -
    //    the owner gate holds the bg record out here; op 314
    //    falls to 0, op 326 weighs 24, op 332 holds at 0), bg
    //    adopted img0 (holds at 84), bg adopted img77 again
    //    (holds at 84; op 335 <= op 317), bg failed img77 (holds
    //    at 84 - the failed bg stamp moves nothing here; op 332
    //    weighs 24, op 229 weighs 108), bg failed img0 again (holds
    //    at 84 - the owner gate; op 332 falls to 0 while op 314
    //    still weighs 24), bg dec_w 0 / dec_h 0 / nat_w 0 / nat_h 0
    //    failed restamps (hold at 84), bg restored-failed (holds
    //    at 84), owned idx0 dec/nat zero restamps + restores
    //    (hold at 84 - the surviving failed owned record still
    //    weighs), owned idx1 dec/nat zero restamps (fall to 0 -
    //    the both gate drops the failed owned record here) +
    //    restores (back to 84; nat_h 0 / dec_h 0 pins, rec0 failed
    //    img7 pin (climbs to 244 - second failed owned record),
    //    rec0 failed img0 pin (falls to 84 - the img_id gate;
    //    op 317 still weighs 244), rec0 restored adopted (holds
    //    at 84)).
"""
s = s[:cstart] + new_comment + s[cend:]

msgs = [
('"page idx2 bg adopted img77 not-failed: op 334 page 100 still (owner gate holds the bg record out here; op 313 falls to 0, op 325 weighs 36, op 331 holds at 0), partition 100+0==100"',
 '"page idx2 bg adopted img77 not-failed: op 335 page 84 still (owner gate holds the bg record out here; op 314 falls to 0, op 326 weighs 24, op 332 holds at 0), partition 84+0==84"'),
('"page idx2 bg adopted img0 not-failed: op 334 page 100 still (owner gate holds the bg record out here while op 322 still weighs 36; op 228 holds at 100), partition 100+0==100"',
 '"page idx2 bg adopted img0 not-failed: op 335 page 84 still (owner gate holds the bg record out here while op 323 still weighs 24; op 229 holds at 84), partition 84+0==84"'),
('"page idx2 bg adopted img77 again: op 334 page 100 still (owner gate holds the bg record out here; op 325 weighs 36, op 313 falls to 0, op 331 holds at 0), partition 100+0==100"',
 '"page idx2 bg adopted img77 again: op 335 page 84 still (owner gate holds the bg record out here; op 326 weighs 24, op 314 falls to 0, op 332 holds at 0), partition 84+0==84"'),
('"page idx2 bg failed img77: op 334 page 100 still (owner gate holds the failed bg record out here; op 331 weighs 36, op 313 weighs 36, op 228 weighs 136), partition 100+36==136"',
 '"page idx2 bg failed img77: op 335 page 84 still (owner gate holds the failed bg record out here; op 332 weighs 24, op 314 weighs 24, op 229 weighs 108), partition 84+24==108"'),
('"page idx2 bg failed img0 nat9x1 dec2x3 (bg img_id gate re-pin): op 334 page 100 still (owner gate holds the bg record out here while op 331 falls to 0 and op 313 still weighs 36; op 228 weighs 100), partition 100+0==100"',
 '"page idx2 bg failed img0 nat9x1 dec2x3 (bg img_id gate re-pin): op 335 page 84 still (owner gate holds the bg record out here while op 332 falls to 0 and op 314 still weighs 24; op 229 weighs 84), partition 84+0==84"'),
('"page idx2 bg failed img0 nat9x1 dec0x3: op 334 page 100 still (bg zero-dec stamp moves nothing here; op 306 falls to 0)"',
 '"page idx2 bg failed img0 nat9x1 dec0x3: op 335 page 84 still (bg zero-dec stamp moves nothing here; op 306 falls to 0)"'),
('"page idx2 bg failed img0 nat9x1 dec2x0: op 334 page 100 still (bg dec_h zero stamp moves nothing here)"',
 '"page idx2 bg failed img0 nat9x1 dec2x0: op 335 page 84 still (bg dec_h zero stamp moves nothing here)"'),
('"page idx2 bg failed img0 nat0x1 dec2x3: op 334 page 100 still (bg nat zero stamp moves nothing here)"',
 '"page idx2 bg failed img0 nat0x1 dec2x3: op 335 page 84 still (bg nat zero stamp moves nothing here)"'),
('"page idx2 bg failed img0 nat9x0 dec2x3: op 334 page 100 still (bg nat_h zero stamp moves nothing here)"',
 '"page idx2 bg failed img0 nat9x0 dec2x3: op 335 page 84 still (bg nat_h zero stamp moves nothing here)"'),
('"page idx2 bg restored-failed nat9x1 dec2x3: op 334 page 100 still (owner gate holds the bg record out here while op 331 holds at 0; op 313 back to 36, op 289 pinned 36), partition 100+0==100"',
 '"page idx2 bg restored-failed nat9x1 dec2x3: op 335 page 84 still (owner gate holds the bg record out here while op 332 holds at 0; op 314 back to 24, op 289 pinned 36), partition 84+0==84"'),
('"page idx0 owned img7 nat20x10 dec0x8: op 334 page 100 still (dec gate drops the owned failed record here while the surviving failed owned record still weighs; op 228 holds at 100 beside it)"',
 '"page idx0 owned img7 nat20x10 dec0x8: op 335 page 84 still (dec gate drops the owned failed record here while the surviving failed owned record still weighs; op 229 holds at 84 beside it)"'),
('"page idx0 owned img7 nat20x10 dec5x0: op 334 page 100 still (owned dec_h zero stamp moves nothing here; surviving failed owned record still weighs)"',
 '"page idx0 owned img7 nat20x10 dec5x0: op 335 page 84 still (owned dec_h zero stamp moves nothing here; surviving failed owned record still weighs)"'),
('"page idx0 owned restored nat20x10 dec5x8: op 334 page 100 still (owned restored adopted record never weighs here), op 253 pinned 3"',
 '"page idx0 owned restored nat20x10 dec5x8: op 335 page 84 still (owned restored adopted record never weighs here), op 253 pinned 3"'),
('"page idx0 owned img7 nat0x10 dec5x8: op 334 page 100 still (owned nat zero stamp moves nothing here; surviving failed owned record still weighs)"',
 '"page idx0 owned img7 nat0x10 dec5x8: op 335 page 84 still (owned nat zero stamp moves nothing here; surviving failed owned record still weighs)"'),
('"page idx0 owned img7 nat20x0 dec5x8: op 334 page 100 still (owned nat_h zero stamp moves nothing here; surviving failed owned record still weighs)"',
 '"page idx0 owned img7 nat20x0 dec5x8: op 335 page 84 still (owned nat_h zero stamp moves nothing here; surviving failed owned record still weighs)"'),
('"page idx0 owned restored2 nat20x10 dec5x8: op 334 page 100 still (owned restored moves nothing here), op 253 pinned 3"',
 '"page idx0 owned restored2 nat20x10 dec5x8: op 335 page 84 still (owned restored moves nothing here), op 253 pinned 3"'),
('"page idx1 owned failed img9 nat5x5 dec0x7: op 334 page 0 (dec gate drops the failed owned record here; op 316 falls to 0, op 228 falls to 0 beside it)"',
 '"page idx1 owned failed img9 nat5x5 dec0x7: op 335 page 0 (dec gate drops the failed owned record here; op 317 falls to 0, op 229 falls to 0 beside it)"'),
('"page idx1 owned failed restored nat5x5 dec3x7: op 334 page 100 (failed owned record restored weighs here), partition 100+0==100"',
 '"page idx1 owned failed restored nat5x5 dec3x7: op 335 page 84 (failed owned record restored weighs here), partition 84+0==84"'),
('"page idx1 owned failed img9 nat0x5 dec3x7: op 334 page 0 (nat gate drops the failed owned record here; op 316 falls to 0, op 228 falls to 0 beside it)"',
 '"page idx1 owned failed img9 nat0x5 dec3x7: op 335 page 0 (nat gate drops the failed owned record here; op 317 falls to 0, op 229 falls to 0 beside it)"'),
('"page idx1 owned failed restored2 nat5x5 dec3x7: op 334 page 100 still, partition 100+0==100"',
 '"page idx1 owned failed restored2 nat5x5 dec3x7: op 335 page 84 still, partition 84+0==84"'),
('"page idx1 owned failed img9 nat5x0 dec3x7: op 334 page 0 (nat_h gate drops the failed owned record here; op 316 falls to 0, op 228 falls to 0 beside it)"',
 '"page idx1 owned failed img9 nat5x0 dec3x7: op 335 page 0 (nat_h gate drops the failed owned record here; op 317 falls to 0, op 229 falls to 0 beside it)"'),
('"page idx1 owned failed restored3 nat5x5 dec3x7: op 334 page 100 (nat_h restored weighs here again), op 253 pinned 3, partition 100+0==100"',
 '"page idx1 owned failed restored3 nat5x5 dec3x7: op 335 page 84 (nat_h restored weighs here again), op 253 pinned 3, partition 84+0==84"'),
('"page idx1 owned failed img9 nat5x5 dec3x0: op 334 page 0 (dec_h gate drops the failed owned record here; op 316 falls to 0, op 228 falls to 0 beside it)"',
 '"page idx1 owned failed img9 nat5x5 dec3x0: op 335 page 0 (dec_h gate drops the failed owned record here; op 317 falls to 0, op 229 falls to 0 beside it)"'),
('"page idx1 owned failed restored4 nat5x5 dec3x7: op 334 page 100 still (dec_h restored weighs here again), op 253 pinned 3, partition 100+0==100"',
 '"page idx1 owned failed restored4 nat5x5 dec3x7: op 335 page 84 still (dec_h restored weighs here again), op 253 pinned 3, partition 84+0==84"'),
('"page idx0 owned failed img7 nat20x10 dec5x8: op 334 page 900 (second failed owned record with img_id weighs here beside the surviving one; op 331 holds at 0, op 333 counts 2, op 316 weighs 900, op 228 weighs 900), partition 900+0==900"',
 '"page idx0 owned failed img7 nat20x10 dec5x8: op 335 page 244 (second failed owned record with img_id weighs here beside the surviving one; op 332 holds at 0, op 334 weighs 900, op 333 counts 2, op 317 weighs 244, op 229 weighs 244), partition 244+0==244"'),
('"page idx0 owned failed img0 nat20x10 dec5x8: op 334 page 100 still (img_id gate drops the rec0 record here while op 316 still weighs 900; op 228 weighs 100), partition 100+0==100"',
 '"page idx0 owned failed img0 nat20x10 dec5x8: op 335 page 84 still (img_id gate drops the rec0 record here while op 317 still weighs 244; op 229 weighs 84), partition 84+0==84"'),
('"page idx0 owned restored3 adopted nat20x10 dec5x8: op 334 page 100 still (unfailed owned record never weighs here; op 328 weighs 800, op 316 holds at 100), op 253 pinned 3, partition 100+0==100"',
 '"page idx0 owned restored3 adopted nat20x10 dec5x8: op 335 page 84 still (unfailed owned record never weighs here; op 329 weighs 160, op 317 holds at 84), op 253 pinned 3, partition 84+0==84"'),
]
for a, b in msgs:
    rep(a, b)

# --- sec7 message + comment ---
rep('"chrome idx0 failed img11 nat4x4 dec2x6 + idx1 bg failed img5 nat6x3 dec2x1: op 334 chrome 64 (failed owned record weighs here by natural bytes; op 331 weighs 72 beside it, op 228 chrome 136), op 334 page 100 still, partition 64+72==136 chrome"',
    '"chrome idx0 failed img11 nat4x4 dec2x6 + idx1 bg failed img5 nat6x3 dec2x1: op 335 chrome 48 (failed owned record weighs here by decoded bytes; op 332 weighs 8 beside it, op 229 chrome 56), op 335 page 84 still, partition 48+8==56 chrome"')
rep("    // 7. Chrome stamps: owned failed + bg failed with img_id\n    //    (op 334 chrome 64 - the failed owned record weighs here;\n    //    op 331 weighs 72 beside it, partition 64+72==136).",
    "    // 7. Chrome stamps: owned failed + bg failed with img_id\n    //    (op 335 chrome 48 - the failed owned record weighs here;\n    //    op 332 weighs 8 beside it, partition 48+8==56), then bg\n    //    adopted (op 335 holds at 48; op 326 weighs 8).")
rep("hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48 &&\n"
    "              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&",
    "hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48 &&\n"
    "              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64 &&\n"
    "              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&")

# --- chrome adopted pin (batch210 pattern, transposed) ---
rep('''              "chrome stamps: op 253 pinned 2, op 118 NONE_U32 on chrome idx1 still");
    }''',
'''              "chrome stamps: op 253 pinned 2, op 118 NONE_U32 on chrome idx1 still");
        stamp_image(DOC_CHROME, 1, 0, 5, 6, 3, 2, 1);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BG_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_BG_ID_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 8 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_BG_ID_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 72 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) +
                  failed_bg_id_both_dec_scan(DOC_CHROME) ==
                  hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) ==
                  failed_owned_id_both_dec_scan(DOC_CHROME),
              "chrome idx1 bg adopted img5 nat6x3 dec2x1: op 335 chrome 48 still (failed gate holds the bg record out here; op 326 weighs 8, op 314 falls to 0), partition 48+0==48 chrome");
    }''')

# --- sec8 ---
rep("    //    (op 334 page 100 / chrome 64).",
    "    //    (op 335 page 84 / chrome 48).")
rep('"out-of-range stamp moves nothing; op 334 ignores arg1/arg2/arg_bytes (100/64); unknown doc answers 0"',
    '"out-of-range stamp moves nothing; op 335 ignores arg1/arg2/arg_bytes (84/48); unknown doc answers 0"')
# --- sec9 ---
rep("    //    fresh (op 334 page 0 -> 0 -> 0).",
    "    //    fresh (op 335 page 0 -> 0 -> 0).")
rep('"page reset: op 334 page 0 (records cleared outright), chrome 64 still; closed-document op 118 answers 0 not NONE_U32"',
    '"page reset: op 335 page 0 (records cleared outright), chrome 48 still; closed-document op 118 answers 0 not NONE_U32"')
rep('"page reload: op 334 page 0 restored (records re-registered unstamped at load), partition 0+0==0"',
    '"page reload: op 335 page 0 restored (records re-registered unstamped at load), partition 0+0==0"')
# --- sec10 ---
rep("    // 10. Pure-read control (op 334 reads move nothing).",
    "    // 10. Pure-read control (op 335 reads move nothing).")
rep('"pure-read control: repeated op 334 reads move nothing"',
    '"pure-read control: repeated op 335 reads move nothing"')
# reset pin: chrome 64 -> 48 (reset check uses headline op, already transposed value? verify below)
print("chrome ==64 headline pins left:", s.count("DOC_IMAGE_FAILED_OWNED_ID_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 64"))
print("op228 pins in body (FAILED_ID_BOTH_NAT):", s.count("DOC_IMAGE_FAILED_ID_BOTH_NAT_BYTES, DOC_"))
print("op229 pins in body:", s.count("DOC_IMAGE_FAILED_ID_BOTH_DEC_BYTES, DOC_"))

P.write_text(s)
print("stage2 ok; op334-page msgs left:", s.count("op 334 page"), "op335-page msgs:", s.count("op 335 page"))
print("residual fownbothidnb:", s.count("fownbothidnb"), "nat_scan:", s.count("both_nat_scan"))
