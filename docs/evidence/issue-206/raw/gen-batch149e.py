#!/usr/bin/env python3
"""Append Batch 149 section to issue-206 README (numbers probe-verified)."""
import pathlib
p = pathlib.Path("docs/evidence/issue-206/README.md")
s = p.read_text()
section = '''

## Batch 149 (#206): op 271 — unfailed img_id+decoded-gated count

Numeric op 271 on `hokka_doc_state_op` counts records with
`failed == 0` AND `img_id != 0` AND `dec_w != 0` AND `dec_h != 0` —
NO nat-nonzero terms (the decoded-gated-count twin of batch-123
op 246's with-img_id-at-decoded count on the failed word; the
complement twin of `failed_id_decoded_image_count` op 223).
Until op 271 a host auditing image adoption could count the unfailed
records without an identity term (op 256 — the same stamps count 2
there while counting 1 here on a fresh load's adopted record;
separated structurally by the img_id+dec terms here against the
ungated count there, and pinned apart on the fresh load: op 256
counts 2/1 at once while this count stands at 0/0), count the
unfailed records at decoded dims (op 259 — identical figures on
every stamp in this judge where the unfailed record carries an
img_id at decoded dims; separated jointly by the img_id+decoded-gated
op 223 twin here against the decoded-gated count there at the
dec-zero stamps of the failed neighbour), count the unfailed records
with an img_id (op 270 — identical figures here where the unfailed
record stands at decoded dims; separated jointly by the
img_id+decoded-gated op 223 twin here against the img_id-gated
count there at the dec-zero stamps: op 270 stands at 1 in full
while op 246 falls to 1 and op 223 stands at 0), weigh the unfailed
records with an img_id at decoded dims (op 269 — the same stamps
weigh 160 there while counting 1 here), count the FAILED records
with an img_id at decoded dims (op 223 — this count resolves
op 271 + op 223 against op 246 on EVERY stamp, pinned 1+1==2 with
one record failed at nat 5x5 dec 3x7 img 9, 1+0==1 at img_id 0 —
the partition HOLDS, NO denial: the img_id-0 failed record counts
0 under op 246 too (its 1 failed count weighs under op 211 while
standing 0 here) — beside op 270 + op 222 == 1 == op 243 and
op 269 + op 224 == 160 == op 245 partitioning at the same stamp —
1+1==2 at nat_w 0 and nat_h 0 (NO nat terms — the complement
stands in full) — 1+0==1 at dec_w 0 and dec_h 0 (the dec-zero
charge falls on BOTH counts alike: op 223 falls to 0 and op 246
falls to 1, zero-term stamps, NO denial — unlike op 270 whose
parent op 243 stands full at 2 at the same stamps) — 0+1==1 with
idx 0 restamped failed (idx 0 failed at dec 5x8 counts under
op 223/op 246 while idx 1 failed at dec_h 0 falls out of both,
beside op 270 + op 222 == 0+2==2 == op 243 at 2), and 0+1==1 in
chrome), and count the with-img_id records at decoded dims
(op 246 — the adopted idx 0 counts the same 1 here at once,
pinned overlap; the img_id-0 failed record falls out of op 246
too, so the partition holds) yet never how many records stand
UNFAILED WITH an img_id AT DECODED DIMS. Pure, keyed by nothing.

Probe-verified (probe-batch149.c/.log, op 223/op 246 pins):
fresh 0/0 (op 256 at 2/1); idx0 adopted not-failed: 1 with
op 246 pinned 1, op 223 pinned 0, op 269 pinned 160 (partition
1+0==1); idx1 failed img9 nat5x5 dec3x7: 1 still with op 223
pinned 1, op 246 pinned 2 (partition 1+1==2); failed img0
nat9x1 dec2x3: 1 still with op 223 pinned 0, op 246 pinned 1,
op 241 pinned 36 (partition HOLDS 1+0==1 at img_id 0 — NO denial,
beside op 269 + op 224 == 160 == op 245 partitioning at 160 at
the same stamp); failed img4 nat0x5 / nat5x0: 1 still each with
op 223 pinned 1, op 246 pinned 2 (partition holds, NO nat terms —
the complement stands in full); failed img4 dec0x9 / dec3x0:
1 still each with op 223 pinned 0, op 246 pinned 1 (partition
1+0==1 — the dec-zero charge falls on BOTH counts alike,
zero-term stamps, NO denial beside op 270 + op 222 == 2 == op 243
standing full at 2); idx0 restamp failed: 0 with ops 223/246
pinned 1/1 — idx 0 failed at dec 5x8 counts under op 223/op 246
while idx 1 failed at dec_h 0 falls out of both (partition
0+1==1 beside op 270 + op 222 == 0+2==2); chrome failed img11
nat4x4 dec2x6: 0 with ops 223/246 pinned 1/1 (partition 0+1==1);
OOR stamps move nothing; dom_reset gated 0, reload restores the
zero count with op 256 back to 2.
Ops 0-270 untouched. No `__hk_*` prim (#19, grep-verified: 0
matches for hokka_doc_state_op in host/js_prims.c). Wired into
multidoc-test.

Verified (Linux, base 79c5b6f RED): RED pre-fix RESULT FAIL
exit 1 (7 legs); unfailediddec RESULT PASS; multidoc-test PASS
(135 RESULT PASS legs, core_snapshot included); prior
image-family judges re-run PASS (56, incl. unfailedidcnt);
v8-judge ALL V0 REAL-V8 JUDGES PASSED (own
CARGO_TARGET_DIR=build/cargo149); page-click exit 0; form-input
ALL PASS; pointer-selection RESULT all checks passed; citations
2160 PASS; regression_gate --help exit 0 + --self-test PASS;
WPT url (--hokka-only) 912/915, 3 failed, 0 crashed/timed_out
(JSON identical to batch 148 modulo duration/time keys). Full
regression_gate not re-run (pre-existing m2_net denial failure
since batch 51, unrelated). Evidence:
docs/evidence/issue-206/raw/judges-batch149*.log. #206 stays OPEN.
Not pushed to main.

Raw logs: raw/judges-batch149a-red.log,
raw/judges-batch149-unfailediddec.log (in multidoc log),
raw/judges-batch149-multidoc.log, raw/judges-batch149-v8.log,
raw/judges-batch149-pageclick.log, raw/judges-batch149-forminput.log,
raw/judges-batch149-pointersel.log, raw/judges-batch149-citations.log,
raw/judges-batch149-rg-help.log, raw/judges-batch149-rg-selftest.log,
raw/judges-batch149-wpt.log, raw/judges-batch149-wpt.json,
raw/judges-batch149-wpt.html, raw/cmp-batch149.py/.log,
raw/probe-batch149.c/log, raw/run-batch149.py.
raw/judges-batch149-<family>.log (56 prior-family re-runs).
'''
assert "Batch 149" not in s.split("## Batch 149")[0][-200:] or "## Batch 149 (#206)" not in s
p.write_text(s.rstrip("\n") + "\n" + section)
print("appended, len", len(p.read_text()))
