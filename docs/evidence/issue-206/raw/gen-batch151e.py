#!/usr/bin/env python3
"""Append Batch 151 section to issue-206 README (numbers probe-verified)."""
import pathlib, sys
p = pathlib.Path("docs/evidence/issue-206/README.md")
s = p.read_text()
if "## Batch 151 (#206)" in s:
    print("already appended"); sys.exit(0)
section = '''

## Batch 151 (#206): op 273 — unfailed img_id+decoded-gated decoded bytes

Numeric op 273 on `hokka_doc_state_op` sums `dec_w*dec_h*4` over
records with `failed == 0` AND `img_id != 0` AND `dec_w != 0` AND
`dec_h != 0` — NO nat-nonzero terms (the decoded-bytes twin of
batch-150 op 272's unfailed img_id+decoded natural bytes on the
charge; the complement twin of
`failed_id_decoded_decoded_image_bytes` op 239).
Until op 273 a host auditing image adoption could weigh the
unfailed records without an identity/decoded term (op 258 — the
same stamps weigh 160 there while weighing 160 here on the
adopted record; separated structurally by the img_id+dec terms
here), weigh the unfailed records with an img_id without a
decoded term (op 269 — identical figures here where the unfailed
record stands at decoded dims; separated jointly by the op 239
twin here at the dec-zero stamps), weigh the unfailed
img_id+decoded records at natural dims (op 272 — the same stamps
weigh 800 there while weighing 160 here), count the unfailed
records with an img_id at decoded dims (op 271 — the same stamps
count 1 there while weighing 160 here), weigh the FAILED records
with an img_id at decoded dims at decoded dims (op 239 — this sum
resolves op 273 + op 239 against op 248 on EVERY stamp, pinned
160+84==244 with one record failed at nat 5x5 dec 3x7 img 9,
160+0==160 at img_id 0 — the partition HOLDS, NO denial: the
img_id-0 failed record weighing 0 decoded bytes under op 248 too
falls both sums alike (its 24 decoded bytes weigh under
op 236/op 250) — beside op 272 + op 238 == 800 == op 247 and
op 269 + op 224 == 160 == op 245 partitioning at the same stamps —
160+84==244 at nat_w 0 and nat_h 0 (the failed record still
charges its decoded bytes in full under op 239/op 248 — NO
nat-nonzero term here, both records stand) — 160+0==160 at
dec_w 0 and dec_h 0 (the dec-zero charge falls on BOTH sums
alike: op 239 falls to 0 and op 248 falls to 160, zero-term
stamps, NO denial) — 0+160==160 with idx 0 restamped failed
(idx 0 failed at dec 5x8 weighs under op 239/op 248, idx 1
failed at dec_h 0 falls out of both, beside op 272 + op 238 ==
0+800==800 == op 247 at 800), and 0+48==48 in chrome), and weigh
the with-img_id records at decoded dims at decoded dims
(op 248 — the adopted idx 0 weighs the same 160 here at once,
pinned overlap; the img_id-0 failed record falls out of op 248
too, so the partition holds) yet never how many DECODED bytes
stand UNFAILED WITH an img_id AT DECODED DIMS.
Pure, keyed by nothing.

Probe-verified (probe-batch151.c/.log, op 239/op 248 pins):
fresh 0/0 (op 256 at 2/1); idx0 adopted not-failed: 160 with
op 248 pinned 160, op 239 pinned 0, op 272 pinned 800 (partition
160+0==160); idx1 failed img9 nat5x5 dec3x7: 160 still with
op 239 pinned 84, op 248 pinned 244 (partition 160+84==244);
failed img0 nat9x1 dec2x3: 160 still with op 239 pinned 0,
op 248 pinned 160, op 241 pinned 36 (partition HOLDS 160+0==160
at img_id 0 — NO denial, beside op 272 + op 238 == 800 == op 247
partitioning at 800 at the same stamp); failed img4 nat0x5 /
nat5x0: 160 still each with op 239 pinned 84, op 248 pinned 244
(partition holds in full — the failed record still charges its
decoded bytes under both sums, NO nat-nonzero term here);
failed img4 dec0x9 / dec3x0: 160 still each with op 239 pinned
0, op 248 pinned 160 (partition 160+0==160 — the dec-zero charge
falls on BOTH sums alike, zero-term stamps, NO denial beside
op 272 + op 238 == 800 == op 247 and op 269 standing full at
160); idx0 restamp failed: 0 with ops 239/248 pinned 160/160 —
idx 0 failed at dec 5x8 weighs under op 239/op 248 while idx 1
failed at dec_h 0 falls out of both (partition 0+160==160 beside
op 272 + op 238 == 0+800==800); chrome failed img11 nat4x4
dec2x6: 0 with ops 239/248 pinned 48/48 (partition 0+48==48);
OOR stamps move nothing; dom_reset gated 0, reload restores the
zero sum with op 256 back to 2. Fresh cores with the
unfailediddecdecb titles: page 1381 / chrome 1283
(probe-batch151).
Ops 0-272 untouched. No `__hk_*` prim (#19, grep-verified: 0
matches for hokka_doc_state_op in host/js_prims.c). Wired into
multidoc-test.

Verified (Linux, base dd3dacf RED): RED pre-fix
RESULT FAIL exit 1 (7 legs); unfailediddecdecb RESULT PASS;
multidoc-test PASS (RESULT PASS legs incl. core_snapshot);
prior image-family judges re-run PASS (58, incl. unfailedidnatdecb);
v8-judge ALL V0 REAL-V8 JUDGES PASSED (own
CARGO_TARGET_DIR=build/cargo151); page-click exit 0; form-input
ALL PASS; pointer-selection RESULT all checks passed; citations
PASS; regression_gate --help exit 0 + --self-test PASS;
WPT url (--hokka-only) 912/915, 3 failed, 0 crashed/timed_out.
Full regression_gate not re-run (pre-existing m2_net denial
failure since batch 51, unrelated). Evidence:
docs/evidence/issue-206/raw/judges-batch151*.log. #206 stays OPEN.
Not pushed to main.

Raw logs: raw/judges-batch151a-red.log,
raw/judges-batch151-unfailediddecdecb.log (in multidoc log),
raw/judges-batch151-multidoc.log, raw/judges-batch151-v8.log,
raw/judges-batch151-pageclick.log, raw/judges-batch151-forminput.log,
raw/judges-batch151-pointersel.log, raw/judges-batch151-citations.log,
raw/judges-batch151-rg-help.log, raw/judges-batch151-rg-selftest.log,
raw/judges-batch151-wpt.log, raw/judges-batch151-wpt.json,
raw/judges-batch151-wpt.html, raw/cmp-batch151.py/.log,
raw/probe-batch151.c/log, raw/run-batch151.py.
raw/judges-batch151-<family>.log (58 prior-family re-runs).
'''
p.write_text(s.rstrip("\n") + "\n" + section)
print("appended, len", len(p.read_text()))
