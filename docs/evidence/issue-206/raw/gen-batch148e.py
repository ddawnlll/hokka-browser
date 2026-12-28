#!/usr/bin/env python3
"""Append Batch 148 section to issue-206 README (numbers probe-verified)."""
import pathlib
p = pathlib.Path("docs/evidence/issue-206/README.md")
s = p.read_text()
section = '''

## Batch 148 (#206): op 270 — unfailed img_id-gated count

Numeric op 270 on `hokka_doc_state_op` counts records with
`failed == 0` AND `img_id != 0` — NO nat/dec-nonzero terms (the
img_id-gated-count twin of batch-121 op 243's with-img_id count on the
failed word; the complement twin of `failed_id_image_count` op 222).
Until op 270 a host auditing image adoption could count the unfailed
records without an identity term (op 256 — the same stamps count 2
there while counting 1 here on a fresh load's adopted record;
separated structurally by the img_id term here against the ungated
count there, and pinned apart on the fresh load: op 256 counts 2/1 at
once while this count stands at 0/0), weigh the unfailed records with
an img_id at natural dims (op 268 — the charge twin: the same stamps
weigh 800 there while counting 1 here), weigh the unfailed records
with an img_id at decoded dims (op 269 — the decoded-charge twin: the
same stamps weigh 160 there while counting 1 here), count the FAILED
records with an img_id (op 222 — this count resolves
op 270 + op 222 against op 243 on EVERY stamp, pinned 1+1==2,
1+0==1 at img_id 0 — the partition HOLDS, NO denial: the img_id-0
failed record counts 0 under op 243 too (its 1 failed count weighs
under op 211 while standing 0 here) — 1+1==2 at nat_w 0 and nat_h 0
(NO nat terms — the complement stands in full) — 1+1==2 at dec_w 0
and dec_h 0 (NO dec terms here — the dec-zero charge falls on the
decoded-charge twins: op 224 falls to 0 while this partition stands
at 2) — 0+2==2 with idx 0 restamped failed, and 0+1==1 in chrome),
count the with-img_id records (op 243 — the adopted idx 0 counts the
same 1 here at once, pinned overlap; the img_id-0 failed record falls
out of op 243 too, so the partition holds), count the unfailed
records at decoded dims (op 259 — identical figures on every stamp in
this judge where the unfailed record carries an img_id at decoded
dims; separated jointly by the img_id-gated op 222 twin here against
the decoded-gated count there at the dec-zero stamps), and count the
unfailed records at natural dims (op 260 — identical figures where
the unfailed record carries an img_id at natural dims) yet never how
many records stand UNFAILED WITH an img_id under no other term.
Pure, keyed by nothing.

Probe-verified (probe-batch148.c/.log, op 222/op 243 pins): fresh 0/0
(op 256 at 2/1); idx0 adopted not-failed: 1 with op 243 pinned 1,
op 222 pinned 0, op 269 pinned 160 (partition 1+0==1); idx1 failed
img9 nat5x5 dec3x7: 1 still with op 222 pinned 1, op 243 pinned 2
(partition 1+1==2); failed img0 nat9x1 dec2x3: 1 still with
op 222 pinned 0, op 243 pinned 1 (partition HOLDS 1+0==1 at
img_id 0 — NO denial, contrast op269+op224==160 against op245 at
160 whose img_id-0 failed record's 24 decoded bytes weigh under
op236/op250); failed img4 nat0x5 / nat5x0: 1 still each with
op 222 pinned 1, op 243 pinned 2 (partition holds, NO nat terms —
the complement stands in full); failed img4 dec0x9 / dec3x0: 1 still
each with op 222 pinned 1, op 243 pinned 2 (partition 1+1==2 in
full — NO dec terms here, the dec-zero charge falls on the
decoded-charge twins, not here); idx0 restamp failed: 0 with
ops 222/243 pinned 2/2 (partition 0+2==2); chrome failed img11
nat4x4 dec2x6: 0 with ops 222/243 pinned 1/1 (partition 0+1==1);
OOR stamps move nothing; dom_reset gated 0, reload restores the zero
count with op 256 back to 2.
Ops 0-269 untouched. No `__hk_*` prim (#19, grep-verified: 0 matches
for hokka_doc_state_op in host/js_prims.c). Wired into multidoc-test.

Verified (Linux, base 477d0fb RED): RED pre-fix RESULT FAIL exit 1
(7 legs); unfailedidcnt RESULT PASS; multidoc-test PASS (134
RESULT PASS legs, core_snapshot included); prior image-family
judges re-run PASS (55, incl. unfailediddecb); v8-judge ALL V0
REAL-V8 JUDGES PASSED (own CARGO_TARGET_DIR=build/cargo148);
page-click exit 0; form-input ALL PASS; pointer-selection RESULT
all checks passed; citations PASS; regression_gate --help
exit 0 + --self-test PASS; WPT url (--hokka-only) 912/915, 3 failed,
0 crashed/timed_out (JSON identical to batch 147 modulo
duration/time keys). Full regression_gate not re-run (pre-existing
m2_net denial failure since batch 51, unrelated). Evidence:
docs/evidence/issue-206/raw/judges-batch148*.log. #206 stays OPEN.
Not pushed to main.

Raw logs: raw/judges-batch148a-red.log,
raw/judges-batch148-unfailedidcnt.log (in multidoc log),
raw/judges-batch148-multidoc.log, raw/judges-batch148-v8.log,
raw/judges-batch148-pageclick.log, raw/judges-batch148-forminput.log,
raw/judges-batch148-pointersel.log, raw/judges-batch148-citations.log,
raw/judges-batch148-rg-help.log, raw/judges-batch148-rg-selftest.log,
raw/judges-batch148-wpt.log, raw/judges-batch148-wpt.json,
raw/judges-batch148-wpt.html, raw/cmp-batch148.py/.log,
raw/probe-batch148.c/log, raw/run-batch148.py.
raw/judges-batch148-<family>.log (55 prior-family re-runs).
'''
assert "Batch 148" not in s
p.write_text(s.rstrip("\n") + "\n" + section)
print("appended, len", len(p.read_text()))
