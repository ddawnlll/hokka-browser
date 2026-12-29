#!/usr/bin/env python3
"""Batch191 README section generator + evidence index. Run once; kept as record.
Appends the Batch 191 section to docs/evidence/issue-206/README.md with the
verified figures from probe-batch191.log and judges-batch191-*.log."""
import pathlib
ROOT = pathlib.Path.cwd()
readme = ROOT / "docs/evidence/issue-206/README.md"
section = '''

## Batch 191 (#206): op 313 — failed background both-gated natural bytes

Numeric op 313 on `hokka_doc_state_op` sums nat_w*nat_h*4 over
records with `failed != 0` (op 117 word) AND
`dom_dense == NONE_U32` (ownerless only, op 118 word) AND
`nat_w != 0` AND `nat_h != 0` AND `dec_w != 0` AND
`dec_h != 0` — the failed `<style>` background records behind
the both gate weighed by natural pixels — NO img_id term (the
natural-bytes twin of `failed_background_both_image_count`
op 312 on the charge, exactly as op 307 twins op 306 on the
charge; this sum twins op 233 on the ownerless gate).
Until op 313 a host auditing failed background resources
could weigh the ownerless records at both dims by natural
bytes (op 307 — weigh 36 there while weighing 0 here at the
adopted not-failed stamp), weigh the failed records at both
dims by natural bytes (op 233 — weigh 136 there while
weighing 36 here), weigh the failed records (op 211), weigh
every record at both dims (op 254), count the failed
ownerless records at both dims (op 312), and read one
record's raw `failed`/`dom_dense` words (ops 117/118 — the
per-record parents) yet never how many NATURAL BYTES the
FAILED ownerless records stand at BOTH DIMS in the document
without an op-117/118 scan. This sum resolves
op 313 + unfailedBgBothNat == op 307 and op 313 +
failedOwnedBothNat == op 233 on EVERY stamp (pinned
36+0==36 / 36+100==136 at the bg stamp-failed stamp img_id 0
nat 9x1 dec 2x3, 0+36==36 / 0+100==100 at the bg adopted
img 77 not-failed stamp beside op 307 holding 36 — the
failed separation, 0+0==0 / 0+100==100 at bg dec_w 0 /
dec_h 0 / nat_w 0 / nat_h 0 beside op 301 holding 36,
0+72==72 / 0+64==64 in chrome with the owned record failed
img 11 nat 4x4 dec 2x6 and the background record not-failed
at nat 6x3 dec 2x1 beside op 307 holding 72; the ownerless
separation — a failed owned record weighs under op 233 at
100 while this sum stands at 0).
Probe-verified (probe-batch191.c/.log, 0 MISMATCH): fresh page
3 records (idx0/idx1 owned dom_dense 11/12, idx2 ownerless
NONE_U32), chrome 2 records (idx0 owned 11, idx1 ownerless);
op 313 answers 0 (fallback) pre-fix and would answer 0/0 fresh,
36 page / 0 chrome on the pinned stamps; companion ops
pinned per record (112-118) and in aggregate (307=0/36/36/0/0/0/36/72,
233=0/100/136/100/100/100/136/64, 306=0/0/1/1/0/0/1/1,
312=0/0/1/1/0/0/1/0, 254=0/800/900/936/936/900/900/936,
253=0/1/2/3/3/2/2/3, 301=36/36/36/36/0/0/36,
289=0/0/36/36/36/0/0/36, 288=1/1, 291=2/2/1,
211=0/1/2/1/2/3/2, 256=3/2/1/2/1/0/1);
reset answers 0 with op 118 at-length 0 (never NONE_U32);
reload re-registers the background records unstamped at load.
Fresh cores with the bg313 titles: page 1589 /
chrome 1494 (probe-batch191).
Note: the fix is built on RED `d25e6fd`. Op 313 is the
failed-ownerless both-gated natural-bytes sum after batch 190
(op 312 failed background both-gated count) — this sum
partitioning op 307 with the unfailed-ownerless scan and
op 233 with the failed-owned scan; the both-gated owner-split
family (ownerless 306/307/308, owned 309/310/311) is now cut
by the failed word on the ownerless side (312 count, 313
natural bytes). The judge is the new `fbgbothnb` binary and
Makefile rule (batch 190 fixture pattern, transposed from
`fbgbothc` on the charge) — `make multidoc-test` wiring
included in the RED commit.
Ops 0-312 untouched. No `__hk_*` prim (#19, grep-verified:
0 matches for hokka_doc_state_op in host/js_prims.c).
Wired into multidoc-test via the new rule (RED judge
d25e6fd).

Verified (Linux, base d25e6fd RED): RED pre-fix
RESULT FAIL exit 1 (12 legs, judges-batch191a-red.log);
fbgbothnb RESULT PASS (targeted);
multidoc-test PASS (174 RESULT PASS legs incl.
fbgbothnb + core_snapshot, 0 FAIL);
prior family re-runs PASS (bgbothc/bgbothdb/bgbothnb/bgdecb/
bgdecc/bgdecdec/bgdecnat/bgimgcnt/bgnatb/bgnatc/ownbothc/
ownbothdb/ownbothnb/owndecb/owndecc/owndecdec/owndecnat/
ownimgcnt/ownnatb/ownnatb2/ownnatc/ownnatdecb/totaldecb/
totaldecc/totaldecnatb/totalnatnatb/fbgbothc);
v8-judge ALL V0 REAL-V8 JUDGES PASSED;
page-click exit 0; form-input ALL PASS;
pointer-selection RESULT: all checks passed;
citations PASS (2433 verified);
regression_gate --help exit 0 + --self-test PASS;
WPT url (--hokka-only) 912/915, 3 failed, 0 crashed/timed_out
(identical to batch190 modulo duration/time).

Evidence files: raw/probe-batch191.c/log, raw/run-family-batch191.py,
raw/gen-batch191.py, raw/buildprobe-batch191.py.
raw/judges-batch191-<family>.log (27 prior-family re-runs).
'''
readme.write_text(readme.read_text() + section)
print("README appended, lines:", len(readme.read_text().splitlines()))
