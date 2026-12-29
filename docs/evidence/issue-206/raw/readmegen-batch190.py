#!/usr/bin/env python3
"""Batch190 README section generator + evidence index. Run once; kept as record.
Appends the Batch 190 section to docs/evidence/issue-206/README.md with the
verified figures from probe-batch190.log and judges-batch190-*.log."""
import pathlib
ROOT = pathlib.Path.cwd()
readme = ROOT / "docs/evidence/issue-206/README.md"
section = '''

## Batch 190 (#206): op 312 — failed background both-gated count

Numeric op 312 on `hokka_doc_state_op` counts records with
`failed != 0` (op 117 word) AND `dom_dense == NONE_U32`
(ownerless only, op 118 word) AND `nat_w != 0` AND
`nat_h != 0` AND `dec_w != 0` AND `dec_h != 0` — the failed
`<style>` background records behind the both gate — NO
img_id term (the failed twin of `background_both_image_count`
op 306 on the failed word, exactly as op 261 twins op 253
on the failed word; this count twins op 232 on the
ownerless gate).
Until op 312 a host auditing failed background resources
could count the ownerless records at both dims (op 306 —
count 1 there while counting 0 here at the adopted
not-failed stamp), count the failed records at both dims
(op 232 — count 2 there while counting 1 here), count the
failed records (op 211), count every record at both dims
(op 253), and read one record's raw `failed`/`dom_dense`
words (ops 117/118 — the per-record parents) yet never how
many FAILED ownerless records stand AT BOTH DIMS in the
document without an op-117/118 scan. This count resolves
op 312 + unfailedBgBoth == op 306 and op 312 +
failedOwnedBoth == op 232 on EVERY stamp (pinned 1+0==1 /
1+1==2 at the bg stamp-failed stamp img_id 0 nat 9x1
dec 2x3 (ops 289/306 climb beside it), 0+1==1 / 0+1==1 at
the bg adopted img 77 not-failed stamp beside op 306
holding 1 — the failed separation, 0+0==0 / 0+1==1 at bg
dec_w 0 / dec_h 0 / nat_w 0 / nat_h 0 beside op 253 falling
to 2, 0+1==1 in chrome with the owned record failed img 11
nat 4x4 dec 2x6 and the background record not-failed at
nat 6x3 dec 2x1 beside op 306 holding 1; the ownerless
separation — a failed owned record counts under op 232 at
1 while this count stands at 0).
Probe-verified (probe-batch190.c/.log, 0 MISMATCH): fresh page
3 records (idx0/idx1 owned dom_dense 11/12, idx2 ownerless
NONE_U32), chrome 2 records (idx0 owned 11, idx1 ownerless);
op 312 answers 0 (fallback) pre-fix and would answer 0/0 fresh,
1 page / 0 chrome on the pinned stamps; companion ops
pinned per record (112-118) and in aggregate (306=0/0/1/1/0/0/1/1,
232=0/1/2/1/1/2/2, 253=0/1/2/3/3/2/2/3,
261=0/1/1/2/1/0/0/1, 233=0/0/100/136/100/100/136/136,
234=0/0/84/108/84/84/108/108, 288=1/1, 289=0/0/36/36/36/0/0/36,
291=2/2/1, 227=0/1/1/0/0/0/0/0, 228=0/100/100/0/0/0/0/0,
211=0/1/2/1/1/2/2, 256=3/2/1/2);
reset answers 0 with op 118 at-length 0 (never NONE_U32);
reload re-registers the background records unstamped at load.
Fresh cores with the bg312 titles: page 1589 /
chrome 1494 (probe-batch190).
Note: the fix is built on RED `deb281e`. Op 312 is the
failed-ownerless both-gated count after batch 189 (op 311
owned both-gated decoded bytes) — this count partitioning
op 306 with the unfailed-ownerless scan and op 232 with the
failed-owned scan; the both-gated owner-split family
(ownerless 306/307/308, owned 309/310/311) is now cut by the
failed word on the ownerless side (312). The judge is the
new `fbgbothc` binary and Makefile rule (batch 184 fixture
pattern, transposed from `bgbothc` on the failed word) —
`make multidoc-test` wiring included in the RED commit.
Ops 0-311 untouched. No `__hk_*` prim (#19, grep-verified:
0 matches for hokka_doc_state_op in host/js_prims.c).
Wired into multidoc-test via the new rule (RED judge
deb281e).

Verified (Linux, base deb281e RED): RED pre-fix
RESULT FAIL exit 1 (11 legs, judges-batch190a-red.log);
fbgbothc RESULT PASS (targeted);
multidoc-test PASS (173 RESULT PASS legs incl.
fbgbothc + core_snapshot, 0 FAIL);
prior family re-runs PASS (bgbothc/bgbothdb/bgbothnb/bgdecb/
bgdecc/bgdecdec/bgdecnat/bgimgcnt/bgnatb/bgnatc/ownbothc/
ownbothdb/ownbothnb/owndecb/owndecc/owndecdec/owndecnat/
ownimgcnt/ownnatb/ownnatb2/ownnatc/ownnatdecb/totaldecb/
totaldecc/totaldecnatb/totalnatnatb);
v8-judge ALL V0 REAL-V8 JUDGES PASSED;
page-click exit 0; form-input ALL PASS;
pointer-selection RESULT: all checks passed;
citations PASS (2426 verified);
regression_gate --help exit 0 + --self-test PASS;
WPT url (--hokka-only) 912/915, 3 failed, 0 crashed/timed_out
(identical to batch189 modulo duration/time).

Evidence files: raw/probe-batch190.c/log, raw/run-family-batch190.py,
raw/gen-batch190.py, raw/buildprobe-batch190.py, raw/gh-comment190.py.
raw/judges-batch190-<family>.log (26 prior-family re-runs).
'''
readme.write_text(readme.read_text() + section)
print("README appended, lines:", len(readme.read_text().splitlines()))
