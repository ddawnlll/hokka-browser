#!/usr/bin/env python3
"""Batch221 judge stage 2b: fix leftover pins/strings missed by stage 2
(the ==2 page pin inside the chrome sec7 check; idx0-adopted string;
nat-zero/img_id-zero string values)."""
import pathlib
ROOT = pathlib.Path.cwd()
p = ROOT / "judges/multidoc/ownidnatb_route_doc_test.c"
s = p.read_text()
T = "DOC_IMAGE_OWNED_ID_NAT_BYTES"
old = f"hokka_doc_state_op({T}, DOC_PAGE, 0, 0, 0) == 2 &&\n              hokka_doc_state_op(DOC_IMAGE_IMG_ID, DOC_CHROME, 1, 0, 0) == 5"
assert old in s
s = s.replace(old, f"hokka_doc_state_op({T}, DOC_PAGE, 0, 0, 0) == 900 &&\n              hokka_doc_state_op(DOC_IMAGE_IMG_ID, DOC_CHROME, 1, 0, 0) == 5", 1)
fixes = [
 ('"page idx0 owned adopted img7 nat20x10 dec5x8: op 343 page 100 (owned adopted record with img_id counts here with no failed/dims term; op 339 counts 1, op 340 weighs 800, op 341 weighs 160, op 229 holds at 0), op 253 pinned 1, partition 1==1+0"',
  '"page idx0 owned adopted img7 nat20x10 dec5x8: op 343 page 800 (owned adopted record with img_id weighs here by natural bytes with no failed/dims term; op 342 counts 1, op 340 weighs 800, op 341 weighs 160, op 229 holds at 0), op 253 pinned 1, partition 800==800+0"'),
 ('"page idx0 owned img7 nat20x10 dec0x8: op 343 page 900 (dec gate drops the owned record here; op 335 holds at 84 beside it), partition 900==800+100"',
  '"page idx0 owned img7 nat20x10 dec0x8: op 343 page 900 (no dims gate here - the dec-zero stamp charges nothing; op 335 holds at 84 beside it), partition 900==800+100"'),
 ('"page idx0 owned img7 nat0x10 dec5x8: op 343 page 900 (nat zero stamp drops the owned record here)"',
  '"page idx0 owned img7 nat0x10 dec5x8: op 343 page 100 (nat_w zero charges a zero term here - the charge rides the product)"'),
 ('"page idx0 owned img7 nat20x0 dec5x8: op 343 page 900 (nat_h zero stamp drops the owned record here)"',
  '"page idx0 owned img7 nat20x0 dec5x8: op 343 page 100 (nat_h zero charges a zero term here)"'),
 ('"page idx1 owned failed img9 nat0x5 dec3x7: op 343 page 900 (nat zero stamp drops this owned record here)"',
  '"page idx1 owned failed img9 nat0x5 dec3x7: op 343 page 800 (nat_w zero charges a zero term here)"'),
 ('"page idx1 owned failed img9 nat5x0 dec3x7: op 343 page 900 (nat_h zero stamp drops this owned record here; op 343 <= op 292/op 244 still)"',
  '"page idx1 owned failed img9 nat5x0 dec3x7: op 343 page 800 (nat_h zero charges a zero term here; op 343 <= op 292/op 244 still)"'),
 ('"page idx0 owned failed img0 nat20x10 dec5x8: op 343 page 900 (img_id gate drops rec0 here while op 311 still weighs 244 and op 317 still weighs 244; op 229 weighs 84), partition 900==800+100"',
  '"page idx0 owned failed img0 nat20x10 dec5x8: op 343 page 100 (img_id gate drops rec0 here while op 292 still weighs 900 and op 317 still weighs 244; op 229 weighs 84), partition 100==0+100"'),
 ('"chrome idx0 failed img11 nat4x4 dec2x6 + idx1 bg failed img5 nat6x3 dec2x1: op 343 chrome 64 (failed owned record with img_id counts here with no failed/dims term; op 339 counts 1, op 334 chrome 64 beside it, op 229 chrome 56), op 343 page 900 still, partition 64==0+64 chrome"',
  '"chrome idx0 failed img11 nat4x4 dec2x6 + idx1 bg failed img5 nat6x3 dec2x1: op 343 chrome 64 (failed owned record with img_id weighs here by natural bytes with no failed/dims term; op 342 counts 1, op 340 chrome 64 beside it, op 229 chrome 56), op 343 page 900 still, partition 64==0+64 chrome"'),
 ('chrome idx1 bg adopted img5 nat6x3 dec2x1: op 343 chrome 64 still (no failed term - the failed owned record with img_id still counts here;',
  'chrome idx1 bg adopted img5 nat6x3 dec2x1: op 343 chrome 64 still (no failed term - the failed owned record with img_id still weighs here;'),
]
for a, b in fixes:
    assert a in s, "MISSING: " + a[:100]
    s = s.replace(a, b, 1)
p.write_text(s)
print("stage2b done")
print("target page ==1/2:", [s.count(f"{T}, DOC_PAGE, 0, 0, 0) == {v}") for v in (1, 2)],
      "==100/800/900:", [s.count(f"{T}, DOC_PAGE, 0, 0, 0) == {v}") for v in (100, 800, 900)])
