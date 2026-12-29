#!/usr/bin/env python3
"""Stage 2d of gen-batch215: rewrite comments/messages op336->op337
with correct stamp truths (target values: bg img77 stamps weigh
36, all other page stamps 0, chrome bg img5 stamps weigh 72,
reset/reload 0/72). Companion op336 mentions stay accurate where
they describe op336 itself. Partition phrasing -> '36==36+0' /
'36==0+36' / '72==0+72' / '72==72+0' / '0==0+0' forms."""
import pathlib

P = pathlib.Path("judges/multidoc/bgidbothnb_route_doc_test.c")
s = P.read_text()

def rep(old, new, cnt=1):
    global s
    assert s.count(old) == cnt, (old[:100], s.count(old))
    s = s.replace(old, new)

# --- sec1 ---
rep("    // 1. Fresh loads: op 336 0/0 (no record at both dims), op 324/op 330 0/0,",
    "    // 1. Fresh loads: op 337 0/0 (no record at both dims), op 325/op 331 0/0,")
rep('"fresh loads: op 336 page 0 / chrome 0 (no both dims yet), op 324/op 330 pinned 0/0, partition 0==0+0"',
    '"fresh loads: op 337 page 0 / chrome 0 (no both dims yet), op 325/op 331 pinned 0/0, partition 0==0+0"')
rep('"op 336 identical from chrome selection (fresh figures)"',
    '"op 337 identical from chrome selection (fresh figures)"')
rep('"op 336 identical from page selection (selection-independent)"',
    '"op 337 identical from page selection (selection-independent)"')
# --- sec3 owned adopted: op337 holds 0 (owner gate drops owned here) ---
rep("    // 3. Owned adopted stamp: op 336 holds at 0 (owned record),",
    "    // 3. Owned adopted stamp: op 337 holds at 0 (owned record),")
rep('"page idx0 owned adopted img7 nat20x10 dec5x8: op 336 page 0 still (owned adopted record never counts here; op 329 weighs 160, op 229 holds at 0), op 253 pinned 1, partition 0==0+0"',
    '"page idx0 owned adopted img7 nat20x10 dec5x8: op 337 page 0 still (owned adopted record never weighs here; op 329 weighs 160, op 229 holds at 0), op 253 pinned 1, partition 0==0+0"')
# --- sec4 owned failed: op337 holds 0 (owner gate); op336 holds 0 too ---
rep("    // 4. Owned failed stamp: op 336 holds at 0 (owner gate drops\n    //    the owned record here), op 253 climbs to 2, op 229 weighs 84.",
    "    // 4. Owned failed stamp: op 337 holds at 0 (owner gate drops\n    //    the owned record here), op 253 climbs to 2, op 229 weighs 84.")
rep('"page idx1 owned failed img9 nat5x5 dec3x7: op 336 page 0 still (owner gate drops the failed owned record here while op 335 weighs 84; op 334 weighs 100, op 333 counts 1, op 229 weighs 84, op 276 holds at 160), op 253 pinned 2, op 211 pinned 1, partition 0==0+0"',
    '"page idx1 owned failed img9 nat5x5 dec3x7: op 337 page 0 still (owner gate drops the failed owned record here while op 336 counts 0 and op 335 weighs 84; op 334 weighs 100, op 333 counts 1, op 229 weighs 84, op 276 holds at 160), op 253 pinned 2, op 211 pinned 1, partition 0==0+0"')
# --- sec5 bg failed img0: op337 holds 0 (img_id gate) ---
rep("    // 5. Background stamp (failed, img 0): op 336 holds at 0 (img_id",
    "    // 5. Background stamp (failed, img 0): op 337 holds at 0 (img_id")
rep('"page idx2 bg failed img0 nat9x1 dec2x3: op 336 page 0 still (img_id gate drops the failed bg record here while op 306 counts it and op 314 weighs 24; op 330 holds at 0), op 253 pinned 3, partition 0==0+0"',
    '"page idx2 bg failed img0 nat9x1 dec2x3: op 337 page 0 still (img_id gate drops the failed bg record here while op 307 weighs it at 36 and op 314 weighs 24; op 331 holds at 0), op 253 pinned 3, partition 0==0+0"')
# --- sec6 intro comment wholesale ---
cstart = s.index("    // 6. Pinning restamps:")
cend = s.index("    {\n        stamp_image(DOC_PAGE, 2, 0, 77, 9, 1, 2, 3);", cstart)
new_comment = """    // 6. Pinning restamps: bg adopted img77 (op 337 climbs to 36 -
    //    the background record with an img_id weighs here by its
    //    natural bytes with no failed term; op 325 weighs 36,
    //    op 331 holds at 0, op 314 falls to 0), bg adopted img0
    //    (falls to 0 - the img_id gate; op 307 still weighs it),
    //    bg adopted img77 again (back to 36; op 337 <= op 307),
    //    bg failed img77 (holds at 36 - the failed gate drops
    //    nothing here; op 325 falls to 0, op 331 climbs to 36),
    //    bg failed img0 again (falls to 0 - the img_id gate;
    //    op 331 falls to 0 while op 314 still weighs 24), bg
    //    dec_w 0 / dec_h 0 / nat_w 0 / nat_h 0 failed restamps
    //    (hold at 0), bg restored-failed (holds at 0 - img_id
    //    still 0), owned idx0 dec/nat zero restamps + restores
    //    (hold at 0), owned idx1 dec/nat zero restamps +
    //    restores (hold at 0), rec0 failed img7 pin (holds at
    //    0 - owner gate), rec0 failed img0 pin (holds at 0),
    //    rec0 restored adopted (holds at 0)).
"""
s = s[:cstart] + new_comment + s[cend:]
# --- sec6 messages ---
rep('"page idx2 bg adopted img77 not-failed: op 336 page 1 (background record with img_id counts here with no failed term; op 324 counts 1, op 314 falls to 0, op 326 weighs 24, op 330 holds at 0), partition 1==1+0"',
    '"page idx2 bg adopted img77 not-failed: op 337 page 36 (background record with img_id weighs here by natural bytes with no failed term; op 325 weighs 36, op 318 falls to 0, op 326 weighs 24, op 331 holds at 0), partition 36==36+0"')
rep('"page idx2 bg adopted img0 not-failed: op 336 page 0 (img_id gate drops the bg record here while op 306 still counts it and op 323 weighs 24; op 324 falls to 0), partition 0==0+0"',
    '"page idx2 bg adopted img0 not-failed: op 337 page 0 (img_id gate drops the bg record here while op 307 still weighs it at 36 and op 323 weighs 24; op 325 falls to 0), partition 0==0+0"')
rep('"page idx2 bg adopted img77 again: op 336 page 1 (background record with img_id counts here; op 326 weighs 24, op 314 falls to 0, op 330 holds at 0), partition 1==1+0"',
    '"page idx2 bg adopted img77 again: op 337 page 36 (background record with img_id weighs here; op 326 weighs 24, op 314 falls to 0, op 331 holds at 0), partition 36==36+0"')
rep('"page idx2 bg failed img77: op 336 page 1 still (no failed term - the failed bg record with img_id counts here; op 330 climbs to 1, op 324 falls to 0, op 314 weighs 24, op 229 weighs 108), partition 1==0+1"',
    '"page idx2 bg failed img77: op 337 page 36 still (no failed term - the failed bg record with img_id weighs here by natural bytes; op 331 climbs to 36, op 325 falls to 0, op 314 weighs 24, op 229 weighs 108), partition 36==0+36"')
rep('"page idx2 bg failed img0 nat9x1 dec2x3 (bg img_id gate re-pin): op 336 page 0 (img_id gate drops the bg record here while op 306 still counts it and op 314 still weighs 24), partition 0==0+0"',
    '"page idx2 bg failed img0 nat9x1 dec2x3 (bg img_id gate re-pin): op 337 page 0 (img_id gate drops the bg record here while op 307 weighs it at 36 and op 314 still weighs 24), partition 0==0+0"')
rep('"page idx2 bg failed img0 nat9x1 dec0x3: op 336 page 0 still (bg zero-dec stamp moves nothing here; op 306 falls to 0)"',
    '"page idx2 bg failed img0 nat9x1 dec0x3: op 337 page 0 still (bg zero-dec stamp moves nothing here; op 306 falls to 0)"')
rep('"page idx2 bg failed img0 nat9x1 dec2x0: op 336 page 0 still (bg dec_h zero stamp moves nothing here)"',
    '"page idx2 bg failed img0 nat9x1 dec2x0: op 337 page 0 still (bg dec_h zero stamp moves nothing here)"')
rep('"page idx2 bg failed img0 nat0x1 dec2x3: op 336 page 0 still (bg nat zero stamp moves nothing here)"',
    '"page idx2 bg failed img0 nat0x1 dec2x3: op 337 page 0 still (bg nat zero stamp moves nothing here)"')
rep('"page idx2 bg failed img0 nat9x0 dec2x3: op 336 page 0 still (bg nat_h zero stamp moves nothing here)"',
    '"page idx2 bg failed img0 nat9x0 dec2x3: op 337 page 0 still (bg nat_h zero stamp moves nothing here)"')
rep('"page idx2 bg restored-failed nat9x1 dec2x3: op 336 page 0 still (img_id gate drops the bg record here while op 330 holds at 0; op 314 back to 24, op 289 pinned 36), partition 0==0+0"',
    '"page idx2 bg restored-failed nat9x1 dec2x3: op 337 page 0 still (img_id gate drops the bg record here while op 331 holds at 0; op 314 back to 24, op 289 pinned 36), partition 0==0+0"')
rep('"page idx0 owned img7 nat20x10 dec0x8: op 336 page 0 still (owned record never counts here; op 335 holds at 84 beside it)"',
    '"page idx0 owned img7 nat20x10 dec0x8: op 337 page 0 still (owned record never weighs here; op 336 holds at 0 beside it)"')
rep('"page idx0 owned img7 nat20x10 dec5x0: op 336 page 0 still (owned dec_h zero stamp moves nothing here)"',
    '"page idx0 owned img7 nat20x10 dec5x0: op 337 page 0 still (owned dec_h zero stamp moves nothing here)"')
rep('"page idx0 owned restored nat20x10 dec5x8: op 336 page 0 still (owned restored adopted record never counts here), op 253 pinned 3"',
    '"page idx0 owned restored nat20x10 dec5x8: op 337 page 0 still (owned restored adopted record never weighs here), op 253 pinned 3"')
rep('"page idx0 owned img7 nat0x10 dec5x8: op 336 page 0 still (owned nat zero stamp moves nothing here)"',
    '"page idx0 owned img7 nat0x10 dec5x8: op 337 page 0 still (owned nat zero stamp moves nothing here)"')
rep('"page idx0 owned img7 nat20x0 dec5x8: op 336 page 0 still (owned nat_h zero stamp moves nothing here)"',
    '"page idx0 owned img7 nat20x0 dec5x8: op 337 page 0 still (owned nat_h zero stamp moves nothing here)"')
rep('"page idx0 owned restored2 nat20x10 dec5x8: op 336 page 0 still (owned restored moves nothing here), op 253 pinned 3"',
    '"page idx0 owned restored2 nat20x10 dec5x8: op 337 page 0 still (owned restored moves nothing here), op 253 pinned 3"')
rep('"page idx1 owned failed img9 nat5x5 dec0x7: op 336 page 0 still (owned record never counts here)"',
    '"page idx1 owned failed img9 nat5x5 dec0x7: op 337 page 0 still (owned record never weighs here)"')
rep('"page idx1 owned failed restored nat5x5 dec3x7: op 336 page 0 still (owner gate drops the owned record here), partition 0==0+0"',
    '"page idx1 owned failed restored nat5x5 dec3x7: op 337 page 0 still (owner gate drops the owned record here), partition 0==0+0"')
rep('"page idx1 owned failed img9 nat0x5 dec3x7: op 336 page 0 still (owned record never counts here)"',
    '"page idx1 owned failed img9 nat0x5 dec3x7: op 337 page 0 still (owned record never weighs here)"')
rep('"page idx1 owned failed restored2 nat5x5 dec3x7: op 336 page 0 still, partition 0==0+0"',
    '"page idx1 owned failed restored2 nat5x5 dec3x7: op 337 page 0 still, partition 0==0+0"')
rep('"page idx1 owned failed img9 nat5x0 dec3x7: op 336 page 0 (owned record never counts here; op 336 <= op 306 still)"',
    '"page idx1 owned failed img9 nat5x0 dec3x7: op 337 page 0 (owned record never weighs here; op 337 <= op 307 still)"')
rep('"page idx1 owned failed restored3 nat5x5 dec3x7: op 336 page 0 still, op 253 pinned 3, partition 0==0+0"',
    '"page idx1 owned failed restored3 nat5x5 dec3x7: op 337 page 0 still, op 253 pinned 3, partition 0==0+0"')
rep('"page idx1 owned failed img9 nat5x5 dec3x0: op 336 page 0 (owned record never counts here)"',
    '"page idx1 owned failed img9 nat5x5 dec3x0: op 337 page 0 (owned record never weighs here)"')
rep('"page idx1 owned failed restored4 nat5x5 dec3x7: op 336 page 0 still, op 253 pinned 3, partition 0==0+0"',
    '"page idx1 owned failed restored4 nat5x5 dec3x7: op 337 page 0 still, op 253 pinned 3, partition 0==0+0"')
rep('"page idx0 owned failed img7 nat20x10 dec5x8: op 336 page 0 still (owner gate drops the owned records here while op 335 weighs 244; op 334 weighs 900, op 333 counts 2, op 317 weighs 244, op 229 weighs 244), partition 0==0+0"',
    '"page idx0 owned failed img7 nat20x10 dec5x8: op 337 page 0 still (owner gate drops the owned records here while op 336 counts 0 and op 335 weighs 244; op 334 weighs 900, op 333 counts 2, op 317 weighs 244, op 229 weighs 244), partition 0==0+0"')
rep('"page idx0 owned failed img0 nat20x10 dec5x8: op 336 page 0 still (owner gate drops the owned records here while op 317 still weighs 244; op 229 weighs 84), partition 0==0+0"',
    '"page idx0 owned failed img0 nat20x10 dec5x8: op 337 page 0 still (owner gate drops the owned records here while op 317 still weighs 244; op 229 weighs 84), partition 0==0+0"')
rep('"page idx0 owned restored3 adopted nat20x10 dec5x8: op 336 page 0 still (owned record never counts here; op 329 weighs 160, op 317 holds at 84), op 253 pinned 3, partition 0==0+0"',
    '"page idx0 owned restored3 adopted nat20x10 dec5x8: op 337 page 0 still (owned record never weighs here; op 329 weighs 160, op 317 holds at 84), op 253 pinned 3, partition 0==0+0"')
# --- sec7 chrome ---
rep('"chrome idx0 failed img11 nat4x4 dec2x6 + idx1 bg failed img5 nat6x3 dec2x1: op 336 chrome 1 (failed bg record with img_id counts here with no failed term; op 330 counts 1, op 335 chrome 48 beside it, op 229 chrome 56), op 336 page 0 still, partition 1==0+1 chrome"',
    '"chrome idx0 failed img11 nat4x4 dec2x6 + idx1 bg failed img5 nat6x3 dec2x1: op 337 chrome 72 (failed bg record with img_id weighs here by natural bytes with no failed term; op 331 weighs 72, op 335 chrome 48 beside it, op 229 chrome 56), op 337 page 0 still, partition 72==0+72 chrome"')
rep('"chrome idx1 bg adopted img5 nat6x3 dec2x1: op 336 chrome 1 still (no failed term - the adopted bg record with img_id counts here; op 324 counts 1, op 326 weighs 8, op 314 falls to 0), partition 1==1+0 chrome"',
    '"chrome idx1 bg adopted img5 nat6x3 dec2x1: op 337 chrome 72 still (no failed term - the adopted bg record with img_id weighs here by natural bytes; op 325 weighs 72, op 326 weighs 8, op 314 falls to 0), partition 72==72+0 chrome"')
# --- sec8/sec9/sec10 ---
rep('"out-of-range stamp moves nothing; op 336 ignores arg1/arg2/arg_bytes (0/1); unknown doc answers 0"',
    '"out-of-range stamp moves nothing; op 337 ignores arg1/arg2/arg_bytes (0/72); unknown doc answers 0"')
rep('"page reset: op 336 page 0 (records cleared outright), chrome 1 still; closed-document op 118 answers 0 not NONE_U32"',
    '"page reset: op 337 page 0 (records cleared outright), chrome 72 still; closed-document op 118 answers 0 not NONE_U32"')
rep('"page reload: op 336 page 0 restored (records re-registered unstamped at load), partition 0==0+0"',
    '"page reload: op 337 page 0 restored (records re-registered unstamped at load), partition 0==0+0"')
rep('"pure-read control: repeated op 336 reads move nothing"',
    '"pure-read control: repeated op 337 reads move nothing"')
# Section intro comments with op336 values
rep("    //    (op 336 chrome 1 - the failed bg record with img_id counts here;",
    "    //    (op 337 chrome 72 - the failed bg record with img_id weighs here;")
rep("    //    adopted (op 336 holds at 1; op 324 counts 1, op 326 weighs 8).",
    "    //    adopted (op 337 holds at 72; op 325 weighs 72, op 326 weighs 8).")
rep("    //    (op 336 page 0 / chrome 1).",
    "    //    (op 337 page 0 / chrome 72).")
rep("    //    fresh (op 336 page 0 -> 0 -> 0; chrome 1).",
    "    //    fresh (op 337 page 0 -> 0 -> 0; chrome 72).")
rep("    // 10. Pure-read control (op 336 reads move nothing).",
    "    // 10. Pure-read control (op 337 reads move nothing).")

P.write_text(s)
print("stage2d done; op336 mentions:", s.count("op 336"), "op337 mentions:", s.count("op 337"))
