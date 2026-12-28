#!/usr/bin/env python3
"""Append Batch 146 section to issue-206 README (numbers probe-verified)."""
import pathlib
p = pathlib.Path("docs/evidence/issue-206/README.md")
s = p.read_text()
section = '''

## Batch 146 (#206): op 268 — unfailed img_id-gated natural bytes

Numeric op 268 on `hokka_doc_state_op` sums `nat_w*nat_h*4` over records
with `failed == 0` AND `img_id != 0` — NO nat/dec-nonzero terms (the
img_id-gated-natural-bytes twin of batch-123 op 244's with-img_id natural
bytes on the failed word; the complement twin of
`failed_id_natural_image_bytes` op 225). Until op 268 a host auditing
image adoption could weigh the unfailed records at natural dims without
any identity term (op 267 — the same stamps weigh 800 there while
weighing 800 here, pinned overlap on every stamp where the unfailed
record carries an img_id at natural dims; separated structurally by the
img_id term here against the natural-dims gate there, and pinned apart
on the img_id-0 FAILED neighbour: op267+op241==836==op249 while
op268+op225==800==op244 at the same stamp), weigh the FAILED records
with an img_id at natural dims (op 225 — this sum resolves
op 268 + op 225 against op 244 on EVERY stamp, pinned 800+100==900,
800+0==800 at img_id 0 — the partition HOLDS, NO denial: the img_id-0
failed record weighs 0 under op 244 too — 800+0==800 at nat_w 0 and
nat_h 0 (zero-term stamps, again NO denial) — 800+100==900 at dec_w 0
and dec_h 0, 0+900==900, 0+64==64 in chrome), weigh the with-img_id
natural bytes (op 244 — the adopted idx 0 weighs the same 800 here at
once, pinned overlap; the img_id-0 failed record falls out of op 244
too, so the partition holds where op 267's parent op 249 weighs 836),
weigh the unfailed records at natural dims without an identity term
(op 257 — identical figures on every stamp in this judge where the
unfailed record carries an img_id at natural dims; separated jointly by
the img_id-gated op 225 twin here against the ungated charge there at
the img_id-0 stamps), count the unfailed records at natural dims
(op 260 — the same stamps count 1 there while weighing 800 here), and
weigh the unfailed records at natural dims at decoded dims (op 266 —
the charge twin: the same stamps weigh 160 there while weighing 800
here) yet never how many NATURAL bytes the records stand UNFAILED WITH
an img_id weigh under no other term. Pure, keyed by nothing.

Probe-verified (probe-batch146.c/.log, op 225/op 244 pins): fresh 0/0
(op 256 at 2/1); idx0 adopted not-failed: 800 with op 244 pinned 800,
op 225 pinned 0, op 267 pinned 800 (partition 800+0==800); idx1 failed
img9 nat5x5 dec3x7: 800 still with op 225 pinned 100, op 244 pinned 900
(partition 800+100==900); failed img0 nat9x1 dec2x3: 800 still with
op 225 pinned 0, op 244 pinned 800 (partition HOLDS 800+0==800 at
img_id 0 — NO denial, contrast op267+op241==836==op249 at the same
stamp); failed img4 nat0x5 / nat5x0: 800 still each with op 225 pinned
0, op 244 pinned 800 (partition holds at a zero term — NO denial);
failed img4 dec0x9 / dec3x0: 800 still each with op 225 pinned 100,
op 244 pinned 900 (partition 800+100==900, the dec separation inverted
— NO dec terms here); idx0 restamp failed: 0 with ops 225/244 pinned
900/900 (partition 0+900==900); chrome failed img11 nat4x4 dec2x6: 0
with ops 225/244 pinned 64/64 (partition 0+64==64); OOR stamps move
nothing; dom_reset gated 0, reload restores the zero sum with op 256
back to 2.
Ops 0-267 untouched. No `__hk_*` prim (#19, grep-verified: 0 matches
for hokka_doc_state_op in host/js_prims.c). Wired into multidoc-test.

Verified (Linux, base 066b6cf RED): RED pre-fix RESULT FAIL exit 1
(7 legs); unfailedidnatb RESULT PASS; multidoc-test PASS (132
RESULT PASS legs, core_snapshot included); prior image-family
judges re-run PASS (53, incl. unfailednatnatb); v8-judge ALL V0
REAL-V8 JUDGES PASSED (own CARGO_TARGET_DIR=build/cargo146);
page-click exit 0; form-input ALL PASS; pointer-selection RESULT
all checks passed; citations 2139 PASS; regression_gate --help
exit 0 + --self-test PASS; WPT url (--hokka-only) 912/915, 3 failed,
0 crashed/timed_out (JSON identical to batch 145 modulo
duration/time keys). Full regression_gate not re-run (pre-existing
m2_net denial failure since batch 51, unrelated). Evidence:
docs/evidence/issue-206/raw/judges-batch146*.log. #206 stays OPEN.
Not pushed to main.

Raw logs: raw/judges-batch146a-red.log,
raw/judges-batch146-unfailedidnatb.log (in multidoc log),
raw/judges-batch146-multidoc.log, raw/judges-batch146-v8.log,
raw/judges-batch146-pageclick.log, raw/judges-batch146-forminput.log,
raw/judges-batch146-pointersel.log, raw/judges-batch146-citations.log,
raw/judges-batch146-rg-help.log, raw/judges-batch146-rg-selftest.log,
raw/judges-batch146-wpt.log, raw/judges-batch146-wpt.json,
raw/judges-batch146-wpt.html, raw/cmp-batch146.py/.log,
raw/probe-batch146.c/log, raw/run-batch146.py.
raw/judges-batch146-<family>.log (53 prior-family re-runs).
'''
assert "Batch 146" not in s
p.write_text(s.rstrip("\n") + "\n" + section)
print("appended, len", len(p.read_text()))
