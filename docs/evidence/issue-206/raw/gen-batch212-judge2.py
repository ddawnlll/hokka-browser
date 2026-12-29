#!/usr/bin/env python3
"""Stage 2 of gen-batch212: fix messages/comments/pins in generated judge."""
import pathlib
P = pathlib.Path("judges/multidoc/fownbothidnb_route_doc_test.c")
s = P.read_text()

def rep(old, new, cnt=1):
    global s
    assert s.count(old) == cnt, (old[:90], s.count(old))
    s = s.replace(old, new)

# --- sec1 comment + messages ---
rep("    // 1. Fresh loads: op 333 0/0 (no record at both dims), op 227 0/0,\n    //    op 330 0/0, op 253 0/0, op 288 1/1, op 291 2/1, op 118 NONE on",
    "    // 1. Fresh loads: op 334 0/0 (no record at both dims), op 228 0/0,\n    //    op 331 0/0, op 253 0/0, op 288 1/1, op 291 2/1, op 118 NONE on")
rep('"fresh loads: op 333 page 0 / chrome 0 (no both dims yet), op 227 pinned 0/0, op 330 pinned 0/0, partition 0+0==0"',
    '"fresh loads: op 334 page 0 / chrome 0 (no both dims yet), op 228 pinned 0/0, op 331 pinned 0/0, partition 0+0==0"')
rep('"op 333 identical from chrome selection (fresh figures)"', '"op 334 identical from chrome selection (fresh figures)"')
rep('"op 333 identical from page selection (selection-independent)"', '"op 334 identical from page selection (selection-independent)"')
# --- sec3 ---
rep("    // 3. Owned adopted stamp: op 333 holds at 0 (unfailed owned),\n    //    op 253 to 1, op 227 holds at 0 (no failed adopted",
    "    // 3. Owned adopted stamp: op 334 holds at 0 (unfailed owned),\n    //    op 253 to 1, op 228 holds at 0 (no failed adopted")
rep('"page idx0 owned adopted img7 nat20x10 dec5x8: op 333 page 0 still (unfailed owned record never counts here; op 327 counts 1, op 227 holds at 0), op 253 pinned 1, partition 0+0==0"',
    '"page idx0 owned adopted img7 nat20x10 dec5x8: op 334 page 0 still (unfailed owned record never weighs here; op 328 weighs 800, op 228 holds at 0), op 253 pinned 1, partition 0+0==0"')
# --- sec4 ---
rep("    // 4. Owned failed stamp: op 333 climbs to 1, op 253 climbs to 2,\n    //    op 227 counts the failed twin at 1.",
    "    // 4. Owned failed stamp: op 334 climbs to 100, op 253 climbs to 2,\n    //    op 228 weighs the failed twin at 100.")
rep('"page idx1 owned failed img9 nat5x5 dec3x7: op 333 page 1 (failed owned record with img_id counts here; op 330 holds at 0, op 227 counts 1, op 275 holds at 800), op 253 pinned 2, op 211 pinned 1, partition 1+0==1"',
    '"page idx1 owned failed img9 nat5x5 dec3x7: op 334 page 100 (failed owned record with img_id weighs here by natural bytes; op 331 holds at 0, op 333 counts 1, op 228 weighs 100, op 275 holds at 800), op 253 pinned 2, op 211 pinned 1, partition 100+0==100"')
# --- sec5 ---
rep("    // 5. Background stamp (failed, img 0): op 333 holds at 1 (owner",
    "    // 5. Background stamp (failed, img 0): op 334 holds at 100 (owner")
rep('"page idx2 bg failed img0 nat9x1 dec2x3: op 333 page 1 still (owner gate drops the failed bg record here while op 330 holds at 0 and op 312 counts 1; op 227 holds at 1), op 253 pinned 3, partition 1+0==1"',
    '"page idx2 bg failed img0 nat9x1 dec2x3: op 334 page 100 still (owner gate drops the failed bg record here while op 331 holds at 0 and op 313 weighs 36; op 228 holds at 100), op 253 pinned 3, partition 100+0==100"')
# --- sec6 intro comment (wholesale) ---
cstart = s.index("    // 6. Pinning restamps:")
cend = s.index("    {\n        stamp_image(DOC_PAGE, 2, 0, 77, 9, 1, 2, 3);", cstart)
new_comment = """    // 6. Pinning restamps: bg adopted img77 (op 334 holds at 100 -
    //    the owner gate holds the bg record out here; op 313
    //    falls to 0, op 325 weighs 36, op 331 holds at 0), bg
    //    adopted img0 (holds at 100), bg adopted img77 again
    //    (holds at 100; op 334 <= op 316), bg failed img77 (holds
    //    at 100 - the failed bg stamp moves nothing here; op 331
    //    weighs 36, op 228 weighs 136), bg failed img0 again (holds
    //    at 100 - the owner gate; op 331 falls to 0 while op 313
    //    still weighs 36), bg dec_w 0 / dec_h 0 / nat_w 0 / nat_h 0
    //    failed restamps (hold at 100), bg restored-failed (holds
    //    at 100), owned idx0 dec/nat zero restamps + restores
    //    (hold at 100 - the surviving failed owned record still
    //    weighs), owned idx1 dec/nat zero restamps (fall to 0 -
    //    the both gate drops the failed owned record here) +
    //    restores (back to 100; nat_h 0 / dec_h 0 pins, rec0 failed
    //    img7 pin (climbs to 900 - second failed owned record),
    //    rec0 failed img0 pin (falls to 100 - the img_id gate;
    //    op 316 still weighs 900), rec0 restored adopted (holds
    //    at 100)).
"""
s = s[:cstart] + new_comment + s[cend:]

msgs = [
('"page idx2 bg adopted img77 not-failed: op 333 page 1 still (owner gate holds the bg record out here; op 312 falls to 0, op 324 counts 1, op 330 holds at 0), partition 1+0==1"',
 '"page idx2 bg adopted img77 not-failed: op 334 page 100 still (owner gate holds the bg record out here; op 313 falls to 0, op 325 weighs 36, op 331 holds at 0), partition 100+0==100"'),
('"page idx2 bg adopted img0 not-failed: op 333 page 1 still (owner gate holds the bg record out here while op 321 still counts 1; op 227 holds at 1), partition 1+0==1"',
 '"page idx2 bg adopted img0 not-failed: op 334 page 100 still (owner gate holds the bg record out here while op 322 still weighs 36; op 228 holds at 100), partition 100+0==100"'),
('"page idx2 bg adopted img77 again: op 333 page 1 still (owner gate holds the bg record out here; op 324 counts 1, op 312 falls to 0, op 330 holds at 0), partition 1+0==1"',
 '"page idx2 bg adopted img77 again: op 334 page 100 still (owner gate holds the bg record out here; op 325 weighs 36, op 313 falls to 0, op 331 holds at 0), partition 100+0==100"'),
('"page idx2 bg failed img77: op 333 page 1 still (owner gate holds the failed bg record out here; op 330 counts 1, op 312 counts 1, op 227 counts 2), partition 1+1==2"',
 '"page idx2 bg failed img77: op 334 page 100 still (owner gate holds the failed bg record out here; op 331 weighs 36, op 313 weighs 36, op 228 weighs 136), partition 100+36==136"'),
('"page idx2 bg failed img0 nat9x1 dec2x3 (bg img_id gate re-pin): op 333 page 1 still (owner gate holds the bg record out here while op 330 falls to 0 and op 312 still counts 1; op 227 counts 1), partition 1+0==1"',
 '"page idx2 bg failed img0 nat9x1 dec2x3 (bg img_id gate re-pin): op 334 page 100 still (owner gate holds the bg record out here while op 331 falls to 0 and op 313 still weighs 36; op 228 weighs 100), partition 100+0==100"'),
('"page idx2 bg failed img0 nat9x1 dec0x3: op 333 page 1 still (bg zero-dec stamp moves nothing here; op 306 falls to 0)"',
 '"page idx2 bg failed img0 nat9x1 dec0x3: op 334 page 100 still (bg zero-dec stamp moves nothing here; op 306 falls to 0)"'),
('"page idx2 bg failed img0 nat9x1 dec2x0: op 333 page 1 still (bg dec_h zero stamp moves nothing here)"',
 '"page idx2 bg failed img0 nat9x1 dec2x0: op 334 page 100 still (bg dec_h zero stamp moves nothing here)"'),
('"page idx2 bg failed img0 nat0x1 dec2x3: op 333 page 1 still (bg nat zero stamp moves nothing here)"',
 '"page idx2 bg failed img0 nat0x1 dec2x3: op 334 page 100 still (bg nat zero stamp moves nothing here)"'),
('"page idx2 bg failed img0 nat9x0 dec2x3: op 333 page 1 still (bg nat_h zero stamp moves nothing here)"',
 '"page idx2 bg failed img0 nat9x0 dec2x3: op 334 page 100 still (bg nat_h zero stamp moves nothing here)"'),
('"page idx2 bg restored-failed nat9x1 dec2x3: op 333 page 1 still (owner gate holds the bg record out here while op 330 holds at 0; op 312 back to 1, op 289 pinned 36), partition 1+0==1"',
 '"page idx2 bg restored-failed nat9x1 dec2x3: op 334 page 100 still (owner gate holds the bg record out here while op 331 holds at 0; op 313 back to 36, op 289 pinned 36), partition 100+0==100"'),
('"page idx0 owned img7 nat20x10 dec0x8: op 333 page 1 still (dec gate drops the owned failed record here while the surviving failed owned record still counts; op 227 holds at 1 beside it)"',
 '"page idx0 owned img7 nat20x10 dec0x8: op 334 page 100 still (dec gate drops the owned failed record here while the surviving failed owned record still weighs; op 228 holds at 100 beside it)"'),
('"page idx0 owned img7 nat20x10 dec5x0: op 333 page 1 still (owned dec_h zero stamp moves nothing here; surviving failed owned record still counts)"',
 '"page idx0 owned img7 nat20x10 dec5x0: op 334 page 100 still (owned dec_h zero stamp moves nothing here; surviving failed owned record still weighs)"'),
('"page idx0 owned restored nat20x10 dec5x8: op 333 page 1 still (owned restored adopted record never counts here), op 253 pinned 3"',
 '"page idx0 owned restored nat20x10 dec5x8: op 334 page 100 still (owned restored adopted record never weighs here), op 253 pinned 3"'),
('"page idx0 owned img7 nat0x10 dec5x8: op 333 page 1 still (owned nat zero stamp moves nothing here; surviving failed owned record still counts)"',
 '"page idx0 owned img7 nat0x10 dec5x8: op 334 page 100 still (owned nat zero stamp moves nothing here; surviving failed owned record still weighs)"'),
('"page idx0 owned img7 nat20x0 dec5x8: op 333 page 1 still (owned nat_h zero stamp moves nothing here; surviving failed owned record still counts)"',
 '"page idx0 owned img7 nat20x0 dec5x8: op 334 page 100 still (owned nat_h zero stamp moves nothing here; surviving failed owned record still weighs)"'),
('"page idx0 owned restored2 nat20x10 dec5x8: op 333 page 1 still (owned restored moves nothing here), op 253 pinned 3"',
 '"page idx0 owned restored2 nat20x10 dec5x8: op 334 page 100 still (owned restored moves nothing here), op 253 pinned 3"'),
('"page idx1 owned failed img9 nat5x5 dec0x7: op 333 page 0 (dec gate drops the failed owned record here; op 315 falls to 0, op 227 falls to 0 beside it)"',
 '"page idx1 owned failed img9 nat5x5 dec0x7: op 334 page 0 (dec gate drops the failed owned record here; op 316 falls to 0, op 228 falls to 0 beside it)"'),
('"page idx1 owned failed restored nat5x5 dec3x7: op 333 page 1 (failed owned record restored counts here), partition 1+0==1"',
 '"page idx1 owned failed restored nat5x5 dec3x7: op 334 page 100 (failed owned record restored weighs here), partition 100+0==100"'),
('"page idx1 owned failed img9 nat0x5 dec3x7: op 333 page 0 (nat gate drops the failed owned record here; op 315 falls to 0, op 227 falls to 0 beside it)"',
 '"page idx1 owned failed img9 nat0x5 dec3x7: op 334 page 0 (nat gate drops the failed owned record here; op 316 falls to 0, op 228 falls to 0 beside it)"'),
('"page idx1 owned failed restored2 nat5x5 dec3x7: op 333 page 1 still, partition 1+0==1"',
 '"page idx1 owned failed restored2 nat5x5 dec3x7: op 334 page 100 still, partition 100+0==100"'),
('"page idx1 owned failed img9 nat5x0 dec3x7: op 333 page 0 (nat_h gate drops the failed owned record here; op 315 falls to 0, op 227 falls to 0 beside it)"',
 '"page idx1 owned failed img9 nat5x0 dec3x7: op 334 page 0 (nat_h gate drops the failed owned record here; op 316 falls to 0, op 228 falls to 0 beside it)"'),
('"page idx1 owned failed restored3 nat5x5 dec3x7: op 333 page 1 (nat_h restored counts here again), op 253 pinned 3, partition 1+0==1"',
 '"page idx1 owned failed restored3 nat5x5 dec3x7: op 334 page 100 (nat_h restored weighs here again), op 253 pinned 3, partition 100+0==100"'),
('"page idx1 owned failed img9 nat5x5 dec3x0: op 333 page 0 (dec_h gate drops the failed owned record here; op 315 falls to 0, op 227 falls to 0 beside it)"',
 '"page idx1 owned failed img9 nat5x5 dec3x0: op 334 page 0 (dec_h gate drops the failed owned record here; op 316 falls to 0, op 228 falls to 0 beside it)"'),
('"page idx1 owned failed restored4 nat5x5 dec3x7: op 333 page 1 still (dec_h restored counts here again), op 253 pinned 3, partition 1+0==1"',
 '"page idx1 owned failed restored4 nat5x5 dec3x7: op 334 page 100 still (dec_h restored weighs here again), op 253 pinned 3, partition 100+0==100"'),
('"page idx0 owned failed img7 nat20x10 dec5x8: op 333 page 2 (second failed owned record with img_id counts here beside the surviving one; op 330 holds at 0, op 315 counts 2, op 227 counts 2), partition 2+0==2"',
 '"page idx0 owned failed img7 nat20x10 dec5x8: op 334 page 900 (second failed owned record with img_id weighs here beside the surviving one; op 331 holds at 0, op 333 counts 2, op 316 weighs 900, op 228 weighs 900), partition 900+0==900"'),
('"page idx0 owned failed img0 nat20x10 dec5x8: op 333 page 1 still (img_id gate drops the rec0 record here while op 315 still counts 2; op 227 counts 1), partition 1+0==1"',
 '"page idx0 owned failed img0 nat20x10 dec5x8: op 334 page 100 still (img_id gate drops the rec0 record here while op 316 still weighs 900; op 228 weighs 100), partition 100+0==100"'),
('"page idx0 owned restored3 adopted nat20x10 dec5x8: op 333 page 1 still (unfailed owned record never counts here; op 327 counts 1, op 315 holds at 1), op 253 pinned 3, partition 1+0==1"',
 '"page idx0 owned restored3 adopted nat20x10 dec5x8: op 334 page 100 still (unfailed owned record never weighs here; op 328 weighs 800, op 316 holds at 100), op 253 pinned 3, partition 100+0==100"'),
]
for a, b in msgs:
    rep(a, b)

# --- sec7 message ---
rep('"chrome idx0 failed img11 nat4x4 dec2x6 + idx1 bg failed img5 nat6x3 dec2x1: op 333 chrome 1 (failed owned record counts here; op 330 counts 1 beside it, op 227 chrome 2), op 333 page 1 still, partition 1+1==2 chrome"',
    '"chrome idx0 failed img11 nat4x4 dec2x6 + idx1 bg failed img5 nat6x3 dec2x1: op 334 chrome 64 (failed owned record weighs here by natural bytes; op 331 weighs 72 beside it, op 228 chrome 136), op 334 page 100 still, partition 64+72==136 chrome"')
# sec7 comment
rep("    // 7. Chrome stamps: owned failed + bg failed with img_id\n    //    (op 333 chrome 1 - the failed owned record counts here;\n    //    op 330 counts 1 beside it, partition 1+1==2).",
    "    // 7. Chrome stamps: owned failed + bg failed with img_id\n    //    (op 334 chrome 64 - the failed owned record weighs here;\n    //    op 331 weighs 72 beside it, partition 64+72==136).")
# sec7 inside-parent RHS already op316-nat via stage1? verify + add op333 chrome pin beside headline
assert "DOC_IMAGE_FAILED_OWNED_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) &&" in s
rep("check(hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64 &&\n"
    "              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) <=",
    "check(hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64 &&\n"
    "              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&\n"
    "              hokka_doc_state_op(DOC_IMAGE_FAILED_OWNED_ID_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) <=")
# --- sec8 ---
rep("    //    (op 333 page 1 / chrome 1).",
    "    //    (op 334 page 100 / chrome 64).")
rep('"out-of-range stamp moves nothing; op 333 ignores arg1/arg2/arg_bytes (1/1); unknown doc answers 0"',
    '"out-of-range stamp moves nothing; op 334 ignores arg1/arg2/arg_bytes (100/64); unknown doc answers 0"')
# --- sec9 ---
rep("    //    fresh (op 333 page 0 -> 0 -> 0).",
    "    //    fresh (op 334 page 0 -> 0 -> 0).")
rep('"page reset: op 333 page 0 (records cleared outright), chrome 1 still; closed-document op 118 answers 0 not NONE_U32"',
    '"page reset: op 334 page 0 (records cleared outright), chrome 64 still; closed-document op 118 answers 0 not NONE_U32"')
rep('"page reload: op 333 page 0 restored (records re-registered unstamped at load), partition 0+0==0"',
    '"page reload: op 334 page 0 restored (records re-registered unstamped at load), partition 0+0==0"')
# --- sec10 ---
rep("    // 10. Pure-read control (op 333 reads move nothing).",
    "    // 10. Pure-read control (op 334 reads move nothing).")
rep('"pure-read control: repeated op 333 reads move nothing"',
    '"pure-read control: repeated op 334 reads move nothing"')
# fixture comment
rep("// Probe-verified fixtures (raw/probe-batch211.c): page bg idx2,",
    "// Probe-verified fixtures (raw/probe-batch211.c): page bg idx2,")

P.write_text(s)
print("stage2 ok; op333 msgs left:", s.count("op 333 page"), "op334 msgs:", s.count("op 334 page"))
print("residual fownbothidc:", s.count("fownbothidc"), "count-scan:", s.count("both_count_scan"))
