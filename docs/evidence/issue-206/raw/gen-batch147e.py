#!/usr/bin/env python3
"""Append Batch 147 section to issue-206 README (numbers probe-verified)."""
import pathlib
p = pathlib.Path("docs/evidence/issue-206/README.md")
s = p.read_text()
section = '''

## Batch 147 (#206): op 269 — unfailed img_id-gated decoded bytes

Numeric op 269 on `hokka_doc_state_op` sums `dec_w*dec_h*4` over records
with `failed == 0` AND `img_id != 0` — NO nat/dec-nonzero terms (the
img_id-gated-decoded-bytes twin of batch-123 op 245's with-img_id
decoded bytes on the failed word; the complement twin of
`failed_id_decoded_image_bytes` op 224). Until op 269 a host auditing
image adoption could weigh the unfailed records at natural dims at
decoded dims (op 266 — the same stamps weigh 160 there while weighing
160 here, pinned overlap on every stamp where the unfailed record
carries an img_id at natural dims; separated structurally by the img_id
term here against the natural-dims gate there, and pinned apart on the
img_id-0 FAILED neighbour: op266+op237==160 against op250 at 184
(denial) while op269+op224==160==op245 at 160 (partition holds), and on
the nat-zero restamps: op269+op224==244==op245 stands in full at 244
while op266 stands at 160), weigh the unfailed records with an img_id
at natural dims (op 268 — the charge twin: the same stamps weigh 800
there while weighing 160 here), weigh the FAILED records with an
img_id at decoded dims (op 224 — this sum resolves op 269 + op 224
against op 245 on EVERY stamp, pinned 160+84==244, 160+0==160 at
img_id 0 — the partition HOLDS, NO denial: the img_id-0 failed record
weighs 0 under op 245 too (its 24 decoded bytes weigh under op 236/
op 250 — 24/184 — while standing 0 here) — 160+84==244 at nat_w 0 and
nat_h 0 (NO nat terms — the complement stands in full) — 160+0==160 at
dec_w 0 and dec_h 0 (zero-term stamps, again NO denial) — 0+160==160
with idx 0 restamped failed, and 0+48==48 in chrome), weigh the
with-img_id decoded bytes (op 245 — the adopted idx 0 weighs the same
160 here at once, pinned overlap; the img_id-0 failed record falls out
of op 245 too, so the partition holds where op 266's parent op 250
weighs 184), weigh the unfailed records at decoded dims without an
identity term (op 258 — identical figures on every stamp in this judge
where the unfailed record carries an img_id at natural dims; separated
jointly by the img_id-gated op 224 twin here against the ungated charge
there at the img_id-0 stamps), count the unfailed records at decoded
dims (op 259 — the same stamps count 1 there while weighing 160 here)
yet never how many DECODED bytes the records stand UNFAILED WITH an
img_id weigh under no other term. Pure, keyed by nothing.

Probe-verified (probe-batch147.c/.log, op 224/op 245 pins): fresh 0/0
(op 256 at 2/1); idx0 adopted not-failed: 160 with op 245 pinned 160,
op 224 pinned 0, op 268 pinned 800 (partition 160+0==160); idx1 failed
img9 nat5x5 dec3x7: 160 still with op 224 pinned 84, op 245 pinned 244
(partition 160+84==244); failed img0 nat9x1 dec2x3: 160 still with
op 224 pinned 0, op 245 pinned 160 (partition HOLDS 160+0==160 at
img_id 0 — NO denial, contrast op266+op237==160 against op250 at 184);
failed img4 nat0x5 / nat5x0: 160 still each with op 224 pinned 84,
op 245 pinned 244 (partition holds, NO nat terms — the complement
stands in full); failed img4 dec0x9 / dec3x0: 160 still each with
op 224 pinned 0, op 245 pinned 160 (partition 160+0==160, the dec-zero
charge falls on the complement, not here); idx0 restamp failed: 0 with
ops 224/245 pinned 160/160 (partition 0+160==160); chrome failed img11
nat4x4 dec2x6: 0 with ops 224/245 pinned 48/48 (partition 0+48==48);
OOR stamps move nothing; dom_reset gated 0, reload restores the zero
sum with op 256 back to 2.
Ops 0-268 untouched. No `__hk_*` prim (#19, grep-verified: 0 matches
for hokka_doc_state_op in host/js_prims.c). Wired into multidoc-test.

Verified (Linux, base 41af195 RED): RED pre-fix RESULT FAIL exit 1
(7 legs); unfailediddecb RESULT PASS; multidoc-test PASS (133
RESULT PASS legs, core_snapshot included); prior image-family
judges re-run PASS (54, incl. unfailedidnatb); v8-judge ALL V0
REAL-V8 JUDGES PASSED (own CARGO_TARGET_DIR=build/cargo147);
page-click exit 0; form-input ALL PASS; pointer-selection RESULT
all checks passed; citations 2146 PASS; regression_gate --help
exit 0 + --self-test PASS; WPT url (--hokka-only) 912/915, 3 failed,
0 crashed/timed_out (JSON identical to batch 146 modulo
duration/time keys). Full regression_gate not re-run (pre-existing
m2_net denial failure since batch 51, unrelated). Evidence:
docs/evidence/issue-206/raw/judges-batch147*.log. #206 stays OPEN.
Not pushed to main.

Raw logs: raw/judges-batch147a-red.log,
raw/judges-batch147-unfailediddecb.log (in multidoc log),
raw/judges-batch147-multidoc.log, raw/judges-batch147-v8.log,
raw/judges-batch147-pageclick.log, raw/judges-batch147-forminput.log,
raw/judges-batch147-pointersel.log, raw/judges-batch147-citations.log,
raw/judges-batch147-rg-help.log, raw/judges-batch147-rg-selftest.log,
raw/judges-batch147-wpt.log, raw/judges-batch147-wpt.json,
raw/judges-batch147-wpt.html, raw/cmp-batch147.py/.log,
raw/probe-batch147.c/log, raw/run-batch147.py.
raw/judges-batch147-<family>.log (54 prior-family re-runs).
'''
assert "Batch 147" not in s
p.write_text(s.rstrip("\n") + "\n" + section)
print("appended, len", len(p.read_text()))
