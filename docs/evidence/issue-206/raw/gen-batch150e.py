#!/usr/bin/env python3
"""Append Batch 150 section to issue-206 README (numbers probe-verified).
SHA placeholders SHA-RED / SHA-FIX are replaced by gen-batch150e after
the fix commit exists; until then the section stays unappended."""
import pathlib, sys
p = pathlib.Path("docs/evidence/issue-206/README.md")
s = p.read_text()
if "## Batch 150 (#206)" in s:
    print("already appended"); sys.exit(0)
section = '''

## Batch 150 (#206): op 272 — unfailed img_id+decoded-gated natural bytes

Numeric op 272 on `hokka_doc_state_op` sums `nat_w*nat_h*4` over
records with `failed == 0` AND `img_id != 0` AND `dec_w != 0` AND
`dec_h != 0` — NO nat-nonzero terms (the natural-bytes twin of
batch-149 op 271's unfailed img_id+decoded count on the charge; the
complement twin of `failed_id_decoded_natural_image_bytes` op 238).
Until op 272 a host auditing image adoption could weigh the
unfailed records without an identity/decoded term (op 257 — the
same stamps weigh 800 there while weighing 800 here on the adopted
record; separated structurally by the img_id+dec terms here),
weigh the unfailed records at decoded dims at natural dims
(op 264 — identical figures here where the unfailed record carries
an img_id at decoded dims; separated jointly by the
img_id+decoded-gated op 238 twin here), weigh the unfailed records
with an img_id at natural dims (op 268 — identical figures here
where the unfailed record stands at decoded dims; separated
jointly by the op 238 twin here at the dec-zero stamps), count the
unfailed records with an img_id at decoded dims (op 271 — the same
stamps count 1 there while weighing 800 here), weigh the unfailed
records with an img_id at decoded dims (op 269 — the same stamps
weigh 160 there while weighing 800 here), weigh the FAILED records
with an img_id at decoded dims at natural dims (op 238 — this sum
resolves op 272 + op 238 against op 247 on EVERY stamp, pinned
800+100==900 with one record failed at nat 5x5 dec 3x7 img 9,
800+0==800 at img_id 0 — the partition HOLDS, NO denial: the
img_id-0 failed record weighing 0 natural bytes under op 247 too
falls both sums alike (its 36 natural bytes weigh under
op 241/op 249) — beside op 271 + op 223 == 1 == op 246 and
op 269 + op 224 == 160 == op 245 partitioning at the same stamps —
800+0==800 at nat_w 0 and nat_h 0 (the failed record charges a
zero natural term under op 238 and falls op 247 too — NO
nat-nonzero term here, idx 0 alone stands) — 800+0==800 at dec_w 0
and dec_h 0 (the dec-zero charge falls on BOTH sums alike: op 238
falls to 0 and op 247 falls to 800, zero-term stamps, NO denial —
unlike op 268 whose parent op 244 stands full at 900 at the same
stamps) — 0+800==800 with idx 0 restamped failed (idx 0 failed at
dec 5x8 weighs under op 238/op 247, idx 1 failed at dec_h 0 falls
out of both, beside op 271 + op 223 == 0+1==1 == op 246 at 1), and
0+64==64 in chrome), and weigh the with-img_id records at decoded
dims at natural dims (op 247 — the adopted idx 0 weighs the same
800 here at once, pinned overlap; the img_id-0 failed record falls
out of op 247 too, so the partition holds) yet never how many
NATURAL bytes stand UNFAILED WITH an img_id AT DECODED DIMS.
Pure, keyed by nothing.

Probe-verified (probe-batch150.c/.log, op 238/op 247 pins):
fresh 0/0 (op 256 at 2/1); idx0 adopted not-failed: 800 with
op 247 pinned 800, op 238 pinned 0, op 271 pinned 1 (partition
800+0==800); idx1 failed img9 nat5x5 dec3x7: 800 still with
op 238 pinned 100, op 247 pinned 900 (partition 800+100==900);
failed img0 nat9x1 dec2x3: 800 still with op 238 pinned 0,
op 247 pinned 800, op 241 pinned 36 (partition HOLDS 800+0==800
at img_id 0 — NO denial, beside op 271 + op 223 == 1 == op 246
partitioning at 1 at the same stamp); failed img4 nat0x5 / nat5x0:
800 still each with op 238 pinned 0, op 247 pinned 800 (the
failed record charges a zero natural term under op 238, NO
nat-nonzero term here, idx 0 alone stands); failed img4 dec0x9 /
dec3x0: 800 still each with op 238 pinned 0, op 247 pinned 800
(partition 800+0==800 — the dec-zero charge falls on BOTH sums
alike, zero-term stamps, NO denial beside op 271 + op 223 == 1
== op 246 and op 268 standing full at 800); idx0 restamp failed:
0 with ops 238/247 pinned 800/800 — idx 0 failed at dec 5x8
weighs under op 238/op 247 while idx 1 failed at dec_h 0 falls
out of both (partition 0+800==800 beside op 271 + op 223 ==
0+1==1); chrome failed img11 nat4x4 dec2x6: 0 with ops 238/247
pinned 64/64 (partition 0+64==64); OOR stamps move nothing;
dom_reset gated 0, reload restores the zero sum with op 256
back to 2. Fresh cores with the unfailedidnatdecb titles:
page 1381 / chrome 1283 (probe-batch150).
Ops 0-271 untouched. No `__hk_*` prim (#19, grep-verified: 0
matches for hokka_doc_state_op in host/js_prims.c). Wired into
multidoc-test.

Verified (Linux, bases SHA-RED RED / SHA-FIX): RED pre-fix
RESULT FAIL exit 1 (7 legs); unfailedidnatdecb RESULT PASS;
multidoc-test PASS (RESULT PASS legs incl. core_snapshot);
prior image-family judges re-run PASS (57, incl. unfailediddec);
v8-judge ALL V0 REAL-V8 JUDGES PASSED (own
CARGO_TARGET_DIR=build/cargo150); page-click exit 0; form-input
ALL PASS; pointer-selection RESULT all checks passed; citations
PASS; regression_gate --help exit 0 + --self-test PASS;
WPT url (--hokka-only) 912/915, 3 failed, 0 crashed/timed_out.
Full regression_gate not re-run (pre-existing m2_net denial
failure since batch 51, unrelated). Evidence:
docs/evidence/issue-206/raw/judges-batch150*.log. #206 stays OPEN.
Not pushed to main.

Raw logs: raw/judges-batch150a-red.log,
raw/judges-batch150-unfailedidnatdecb.log (in multidoc log),
raw/judges-batch150-multidoc.log, raw/judges-batch150-v8.log,
raw/judges-batch150-pageclick.log, raw/judges-batch150-forminput.log,
raw/judges-batch150-pointersel.log, raw/judges-batch150-citations.log,
raw/judges-batch150-rg-help.log, raw/judges-batch150-rg-selftest.log,
raw/judges-batch150-wpt.log, raw/judges-batch150-wpt.json,
raw/judges-batch150-wpt.html, raw/cmp-batch150.py/.log,
raw/probe-batch150.c/log, raw/run-batch150.py.
raw/judges-batch150-<family>.log (57 prior-family re-runs).
'''
p.write_text(s.rstrip("\n") + "\n" + section)
print("appended, len", len(p.read_text()))
