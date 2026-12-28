#!/usr/bin/env python3
"""Append Batch 145 section to issue-206 README (numbers probe-verified)."""
import pathlib
p = pathlib.Path("docs/evidence/issue-206/README.md")
s = p.read_text()
section = '''

## Batch 145 (#206): op 267 — unfailed natural-gated natural bytes

Numeric op 267 on `hokka_doc_state_op` sums `nat_w*nat_h*4` over records
with `failed == 0` AND `nat_w != 0 && nat_h != 0` — NO img_id term, NO
dec-nonzero terms (the natural-gated-natural-bytes twin of batch-138 op
260's unfailed natural count; the complement twin of
`failed_natural_natural_image_bytes` op 241). Until op 267 a host
auditing image adoption could weigh the unfailed records at natural
dims without natural terms (op 257 — a record at nat_w 0 falls here
while weighing a zero term there), count the unfailed records at
natural dims (op 260 — the same stamps count 1 there while weighing
800 here), weigh the unfailed records at both dims at natural dims
(op 262 — the same stamps weigh 800 there while weighing 800 here,
pinned overlap; separated structurally by the nat terms here against
the both-dims gate there), weigh the unfailed records at decoded dims
at natural dims (op 264 — the same stamps weigh 800 there while
weighing 800 here, pinned overlap on every stamp where the unfailed
record stands at both dims; separated jointly by the nat-gated op 241
twin here against the dec-gated op 235 beside it at the dec-zero
stamps), weigh the unfailed records at natural dims at decoded dims
(op 266 — the charge twin: the same stamps weigh 160 there while
weighing 800 here), weigh the FAILED records at natural dims at
natural dims (op 241 — this sum resolves op 267 + op 241 against
op 249 on EVERY stamp, pinned 800+100==900, 800+36==836, 800+0==800
at nat_w 0 and nat_h 0 — the partition HOLDS at a zero term, NO denial
here unlike op 266 + op 237 against op 250 at the same stamps —
800+100==900 at dec_w 0 and dec_h 0, 0+900==900, 0+64==64 in chrome),
weigh the ungated total natural bytes (op 249 — the adopted idx 0
weighs the same 800 here at once, pinned overlap; the nat-zero failed
record charges a zero term there too, so the partition holds), and
weigh the failed-with-img_id natural-gated records (op 242 — the
adopted idx 0 weighs the same 800 here at once, pinned overlap; the
failed img_id-0 record charges 36 under op 241 while it and op 242
stand at 0 — the pinned img_id separation on the failed side) yet
never how many NATURAL bytes the records stand UNFAILED at natural
dims weigh under no other term. Pure, keyed by nothing.

Probe-verified (probe-batch145.c/.log, op 241/op 242/op 249 pins):
fresh 0/0 (op 256 at 2/1); idx0 adopted not-failed: 800 with op 249
pinned 800, op 241/242 pinned 0/0, op 262 pinned 800 (partition
800+0==800); idx1 failed img9 nat5x5 dec3x7: 800 still with op
241/242 pinned 100/100, op 249 pinned 900 (partition 800+100==900);
failed img0 nat9x1 dec2x3: 800 still with op 241 pinned 36, op 242
pinned 0, op 249 pinned 836 (partition 800+36==836, the pinned
img_id separation on the failed side); failed img4 nat0x5 / nat5x0:
800 still each with op 241/242 pinned 0/0, op 249 pinned 800
(partition HOLDS 800+0==800 at a zero term — NO denial, contrast
op266+op237==160 against op250 at 244 at the same stamps); failed
img4 dec0x9 / dec3x0: 800 still each with op 241/242 pinned 100/100,
op 249 pinned 900 (partition 800+100==900, the dec separation
inverted — NO dec terms here); idx0 restamp failed: 0 with ops
241/242/249 pinned 900/900/900 (partition 0+900==900); chrome failed
img11 nat4x4 dec2x6: 0 with ops 241/242/249 pinned 64/64/64
(partition 0+64==64); OOR stamps move nothing; dom_reset gated 0,
reload restores the zero sum with op 256 back to 2.
Ops 0-266 untouched. No `__hk_*` prim (#19, grep-verified: 0 matches
for hokka_doc_state_op in host/js_prims.c). Wired into multidoc-test.

Verified (Linux, base ee4273c RED): RED pre-fix RESULT FAIL exit 1
(7 legs); unfailednatnatb RESULT PASS; multidoc-test PASS (131
RESULT PASS legs, core_snapshot included); prior image-family
judges re-run PASS (52, incl. unfailednatdecb); v8-judge ALL V0
REAL-V8 JUDGES PASSED (own CARGO_TARGET_DIR=build/cargo145);
page-click exit 0; form-input ALL PASS; pointer-selection RESULT
all checks passed; citations 2131 PASS; regression_gate --help
exit 0 + --self-test PASS; WPT url (--hokka-only) 912/915, 3 failed,
0 crashed/timed_out (JSON identical to batch 144 modulo
duration/time keys). Full regression_gate not re-run (pre-existing
m2_net denial failure since batch 51, unrelated). Evidence:
docs/evidence/issue-206/raw/judges-batch145*.log. #206 stays OPEN.
Not pushed to main.

Raw logs: raw/judges-batch145a-red.log,
raw/judges-batch145-unfailednatnatb.log (in multidoc log),
raw/judges-batch145-multidoc.log, raw/judges-batch145-v8.log,
raw/judges-batch145-pageclick.log, raw/judges-batch145-forminput.log,
raw/judges-batch145-pointersel.log, raw/judges-batch145-citations.log,
raw/judges-batch145-rg-help.log, raw/judges-batch145-rg-selftest.log,
raw/judges-batch145-wpt.log, raw/judges-batch145-wpt.json,
raw/judges-batch145-wpt.html, raw/cmp-batch145.py/.log,
raw/probe-batch145.c/log, raw/run-batch145.py.
raw/judges-batch145-<family>.log (52 prior-family re-runs).
'''
assert "Batch 145" not in s
p.write_text(s.rstrip("\n") + "\n" + section)
print("appended, len", len(p.read_text()))
