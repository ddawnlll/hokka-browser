#!/usr/bin/env python3
"""Surgical prose swaps for generated fbgbothidb judge (batch210 transpose
from batch209). Figures from probe-batch210.log (0 MISMATCH): op332 page
pred = 0 fresh, 0 at owned adopted/failed stamps, 0 at bg failed img0,
0 at bg adopted img77/img0/again, 24 at bg failed img77, 0 at bg failed
img0 again, 0 at bg zero-dim stamps, 0 at bg restored-failed (img0), 0
at owned zero/restore stamps; chrome 0 at bg adopted img5, 8 at bg
failed img5. Partition: op332 + fown_dec_scan == op229. Inside: op332
<= op314. Headline prose updated to decoded figures/twins."""
import pathlib
ROOT = pathlib.Path.cwd()
p = ROOT / "judges/multidoc/fbgbothidb_route_doc_test.c"
s = p.read_text()
orig = s

def rep(old, new, cnt=1):
    global s
    assert s.count(old) == cnt, (old[:100], s.count(old))
    s = s.replace(old, new)

pairs = [
 ('"fresh loads: op 331 page 0 / chrome 0 (no both dims yet), op 228 pinned 0/0, op 321 pinned 0/0, partition 0+0==0"',
  '"fresh loads: op 332 page 0 / chrome 0 (no both dims yet), op 229 pinned 0/0, op 321 pinned 0/0, partition 0+0==0"'),
 ('"op 331 identical from chrome selection (fresh figures)"',
  '"op 332 identical from chrome selection (fresh figures)"'),
 ('"op 331 identical from page selection (selection-independent)"',
  '"op 332 identical from page selection (selection-independent)"'),
 ('"page idx0 owned adopted img7 nat20x10 dec5x8: op 331 page 0 still (owned record never weighs here; op 228 holds at 0), op 253 pinned 1, partition 0+0==0"',
  '"page idx0 owned adopted img7 nat20x10 dec5x8: op 332 page 0 still (owned record never weighs here; op 229 holds at 0), op 253 pinned 1, partition 0+0==0"'),
 ('"page idx1 owned failed img9 nat5x5 dec3x7: op 331 page 0 still (failed owned record never weighs here; op 228 weighs 100, op 275 holds at 800), op 253 pinned 2, op 211 pinned 1, partition 0+100==100"',
  '"page idx1 owned failed img9 nat5x5 dec3x7: op 332 page 0 still (failed owned record never weighs here; op 229 weighs 84, op 275 holds at 800), op 253 pinned 2, op 211 pinned 1, partition 0+84==84"'),
 ('"page idx2 bg failed img0 nat9x1 dec2x3: op 331 page 0 still (img_id gate drops the bg record here while op 313 weighs 36; op 228 holds at 100), op 253 pinned 3, partition 0+100==100"',
  '"page idx2 bg failed img0 nat9x1 dec2x3: op 332 page 0 still (img_id gate drops the bg record here while op 314 weighs 24; op 229 holds at 84), op 253 pinned 3, partition 0+84==84"'),
 ('"page idx2 bg adopted img77 not-failed: op 331 page 0 still (failed gate holds the bg record out here; op 313 falls to 0, op 325 weighs 36), partition 0+100==100"',
  '"page idx2 bg adopted img77 not-failed: op 332 page 0 still (failed gate holds the bg record out here; op 314 falls to 0, op 326 weighs 24), partition 0+84==84"'),
 ('"page idx2 bg adopted img0 not-failed: op 331 page 0 still (failed gate holds the bg record out here while op 321 still counts 1; op 228 holds at 100), partition 0+100==100"',
  '"page idx2 bg adopted img0 not-failed: op 332 page 0 still (failed gate holds the bg record out here while op 321 still counts 1; op 229 holds at 84), partition 0+84==84"'),
 ('"page idx2 bg adopted img77 again: op 331 page 0 still (failed gate holds the bg record out here; op 325 weighs 36, op 313 falls to 0), partition 0+100==100"',
  '"page idx2 bg adopted img77 again: op 332 page 0 still (failed gate holds the bg record out here; op 326 weighs 24, op 314 falls to 0), partition 0+84==84"'),
 ('"page idx2 bg failed img77: op 331 page 36 (failed bg record with img_id weighs here by natural bytes; op 313 weighs 36, op 330 counts 1, op 228 weighs 136), partition 36+100==136"',
  '"page idx2 bg failed img77: op 332 page 24 (failed bg record with img_id weighs here by decoded bytes; op 314 weighs 24, op 331 weighs 36, op 330 counts 1, op 229 weighs 108), partition 24+84==108"'),
 ('"page idx2 bg failed img0 nat9x1 dec2x3 (img_id gate re-pin): op 331 page 0 still (img_id gate drops the bg record here while op 313 still weighs 36; op 228 weighs 100), partition 0+100==100"',
  '"page idx2 bg failed img0 nat9x1 dec2x3 (img_id gate re-pin): op 332 page 0 still (img_id gate drops the bg record here while op 314 still weighs 24; op 229 weighs 84), partition 0+84==84"'),
 ('"page idx2 bg restored-failed nat9x1 dec2x3: op 331 page 0 still (img_id gate holds the bg record out here; op 313 back to 36, op 289 pinned 36), partition 0+100==100"',
  '"page idx2 bg restored-failed nat9x1 dec2x3: op 332 page 0 still (img_id gate holds the bg record out here; op 314 back to 24, op 289 pinned 36), partition 0+84==84"'),
 ('"chrome idx0 failed img11 nat4x4 dec2x6 + idx1 bg failed img5 nat6x3 dec2x1: op 331 chrome 72 (failed bg record with img_id weighs here by natural bytes; op 313 chrome 72, op 330 chrome 1, op 228 chrome 136), op 331 page 0 still, partition 72+64==136 chrome"',
  '"chrome idx0 failed img11 nat4x4 dec2x6 + idx1 bg failed img5 nat6x3 dec2x1: op 332 chrome 8 (failed bg record with img_id weighs here by decoded bytes; op 314 chrome 8, op 331 chrome 72, op 330 chrome 1, op 229 chrome 56), op 332 page 0 still, partition 8+48==56 chrome"'),
 ('"chrome idx1 bg adopted img5 nat6x3 dec2x1: op 331 chrome 0 (failed gate holds the bg record out here; op 325 weighs 72, op 313 falls to 0), op 330 chrome 0, partition 0+64==64 chrome"',
  '"chrome idx1 bg adopted img5 nat6x3 dec2x1: op 332 chrome 0 (failed gate holds the bg record out here; op 326 weighs 8, op 314 falls to 0), op 330 chrome 0, partition 0+48==48 chrome"'),
 ('"out-of-range stamp moves nothing; op 331 ignores arg1/arg2/arg_bytes (0/0); unknown doc answers 0"',
  '"out-of-range stamp moves nothing; op 332 ignores arg1/arg2/arg_bytes (0/0); unknown doc answers 0"'),
 ('"page reset: op 331 page 0 (records cleared outright), chrome 0 still; closed-document op 118 answers 0 not NONE_U32"',
  '"page reset: op 332 page 0 (records cleared outright), chrome 0 still; closed-document op 118 answers 0 not NONE_U32"'),
 ('"page reload: op 331 page 0 restored (records re-registered unstamped at load), partition 0+0==0"',
  '"page reload: op 332 page 0 restored (records re-registered unstamped at load), partition 0+0==0"'),
 ('"pure-read control: repeated op 331 reads move nothing"',
  '"pure-read control: repeated op 332 reads move nothing"'),
]
for a, b in pairs:
    rep(a, b)

s = s.replace("op 331 page 0 still (bg zero-dec stamp", "op 332 page 0 still (bg zero-dec stamp")
s = s.replace("op 331 page 0 still (bg dec_h zero stamp", "op 332 page 0 still (bg dec_h zero stamp")
s = s.replace("op 331 page 0 still (bg nat zero stamp", "op 332 page 0 still (bg nat zero stamp")
s = s.replace("op 331 page 0 still (bg nat_h zero stamp", "op 332 page 0 still (bg nat_h zero stamp")
s = s.replace("op 331 page 0 still (owned stamps move nothing here; op 228 holds at 100 beside it)",
              "op 332 page 0 still (owned stamps move nothing here; op 229 holds at 84 beside it)")
s = s.replace("op 331 page 0 still (owned stamps move nothing here)",
              "op 332 page 0 still (owned stamps move nothing here)")
s = s.replace("op 331 page 0 still (owned restored moves nothing here)",
              "op 332 page 0 still (owned restored moves nothing here)")
s = s.replace("op 331 page 0 still (owned stamps move nothing here; op 228 falls to 0 beside it)",
              "op 332 page 0 still (owned stamps move nothing here; op 229 falls to 0 beside it)")
s = s.replace('"page idx1 owned failed restored nat5x5 dec3x7: op 331 page 0 still, partition 0+100==100"',
              '"page idx1 owned failed restored nat5x5 dec3x7: op 332 page 0 still, partition 0+84==84"')
s = s.replace('"page idx1 owned failed restored2 nat5x5 dec3x7: op 331 page 0 still, partition 0+100==100"',
              '"page idx1 owned failed restored2 nat5x5 dec3x7: op 332 page 0 still, partition 0+84==84"')
s = s.replace("// 1. Fresh loads: op 331 0/0 (no record at both dims), op 228 0/0,",
              "// 1. Fresh loads: op 332 0/0 (no record at both dims), op 229 0/0,")
s = s.replace("// 3. Owned adopted stamp: op 331 holds at 0 (owned),",
              "// 3. Owned adopted stamp: op 332 holds at 0 (owned),")
s = s.replace("//    op 253 to 1, op 228 holds at 0 (no failed adopted",
              "//    op 253 to 1, op 229 holds at 0 (no failed adopted")
s = s.replace("// 4. Owned failed stamp: op 331 holds at 0, op 253 climbs to 2,",
              "// 4. Owned failed stamp: op 332 holds at 0, op 253 climbs to 2,")
s = s.replace("//    op 228 weighs the failed twin at 100.",
              "//    op 229 weighs the failed twin at 84.")
s = s.replace("// 5. Background stamp (failed, img 0): op 331 holds at 0 (failed",
              "// 5. Background stamp (failed, img 0): op 332 holds at 0 (failed")
s = s.replace("//    word AND img_id word both drop it here), op 253 to 3,",
              "//    word AND img_id word both drop it here), op 253 to 3,")
s = s.replace("// 6. Pinning restamps: bg adopted img77 (op 331 holds at 0 —",
              "// 6. Pinning restamps: bg adopted img77 (op 332 holds at 0 —")
s = s.replace("//    (climbs to 1 — the failed bg record with identity\n    //    weighs here; op 312 counts 1, op 227 counts 2), bg",
              "//    (climbs to 24 — the failed bg record with identity\n    //    weighs here by decoded bytes; op 314 weighs 24, op 312 counts 1, op 227 counts 2), bg")
s = s.replace("// 7. Chrome stamps: owned failed + bg adopted with img_id\n    //    (op 331 chrome 72 at bg failed, then 0 adopted; op 325 weighs 72 adopted).",
              "// 7. Chrome stamps: owned failed + bg adopted with img_id\n    //    (op 332 chrome 8 at bg failed, then 0 adopted; op 326 weighs 8 adopted).")
s = s.replace("// 8. Out-of-range stamp moves nothing; far args ignored\n    //    (op 331 page 0 / chrome 0).",
              "// 8. Out-of-range stamp moves nothing; far args ignored\n    //    (op 332 page 0 / chrome 0).")
s = s.replace("// 9. Lifecycle: routed reset clears page only; reload restamps\n    //    fresh (op 331 page 0 -> 0 -> 0).",
              "// 9. Lifecycle: routed reset clears page only; reload restamps\n    //    fresh (op 332 page 0 -> 0 -> 0).")
s = s.replace("// 10. Pure-read control (op 331 reads move nothing).",
              "// 10. Pure-read control (op 332 reads move nothing).")
s = s.replace("// Probe-verified fixtures (raw/probe-batch209.c): page bg idx2,",
              "// Probe-verified fixtures (raw/probe-batch210.c): page bg idx2,")

p.write_text(s)
print("prose fixed; delta", len(s) - len(orig))
print("remaining standalone 'op 331' headline refs (should be only charge twins):", s.count("op 331"))
print("op 332 refs:", s.count("op 332"))
