#!/usr/bin/env python3
"""Batch199: append #206 evidence README section."""
import pathlib
p = pathlib.Path("docs/evidence/issue-206/README.md")
s = p.read_text()
assert s.rstrip().endswith("#206 stays OPEN.")
add = """

## Batch 199 (#206): op 321 — unfailed background both-gated count

Numeric op 321 on `hokka_doc_state_op` counts records with
`failed == 0` (op 117 word) AND `dom_dense == NONE_U32` (ownerless
only, op 118 word) AND `nat_w != 0` AND `nat_h != 0` AND
`dec_w != 0` AND `dec_h != 0` — the unfailed CSS background-image
records behind the both gate counted one by one — NO img_id term
(the unfailed-background twin of `background_both_image_count`
op 306 on the failed word, exactly as
`failed_background_both_image_count` op 312 twins op 306 on the
failed word; this count twins `unfailed_owned_both_image_count`
op 318 on the owner gate).
Until op 321 a host auditing live background resources could
count the ownerless records at both dims (op 306 — count 1
there while counting 0 here at the background-failed stamp),
count the failed ownerless records at both dims (op 312 —
count 1 there while counting 0 here), count the unfailed owned
records at both dims (op 318 — count 1 there while counting 0
here at the owned stamps), count the unfailed records at both
dims (op 261 — count 1 there while counting 0 here at the
background-failed stamp), count the failed records (op 211),
and read one record's raw `failed`/`dom_dense` words (ops
117/118 — the per-record parents) yet never how many UNFAILED
ownerless records stand AT BOTH DIMS in the document without
an op-117/118 scan. This count resolves op 321 + op 312 ==
op 306 and op 321 + op 318 == op 261 on EVERY stamp (pinned
0+0==0 / 0+0==0 fresh, 0+0==0 / 0+1==1 at the owned-failed
stamp img_id 9 nat 5x5 dec 3x7 beside idx0 adopted img 7 nat
20x10 dec 5x8, 0+1==1 / 0+1==1 at the background-failed stamp
img 0 nat 9x1 dec 2x3, 1+0==1 / 1+1==2 at the
background-adopted stamp img 77, 0+0==0 / 0+0==0 at the bg
idx2 dec_w 0 / dec_h 0 / nat_w 0 / nat_h 0 failed re-stamps —
the gates drop the re-stamp, op 306 falling to 0 — 0+0==0 /
0+1==1 at the owned idx0/idx1 zero restamps — owned stamps
move nothing here — 1+0==1 / 1+0==1 in chrome with the
unfailed background record img 0 nat 6x3 dec 2x1 beside the
failed owned record).
Probe-verified (probe-batch199.c/.log, 0 MISMATCH): fresh
page 3 records (idx0/idx1 owned dom_dense 11/12, idx2
ownerless NONE_U32), chrome 2 records (idx0 owned 11,
idx1 ownerless); op 321 answers 0 (fallback) pre-fix and
would answer 0/0 fresh, 1 page on the adopted background
stamp / 1 chrome on the pinned stamps; companion ops pinned
per record (112-118) and in aggregate (306/307/308,
309/310/311, 312/313/314, 315/316/317, 318/319/320, 253/254/255,
261/262/263, 232/233/234, 211, 256); reset answers 0 with op 118
at-length 0 (never NONE_U32); reload re-registers the records
unstamped at load. Fresh cores with the bg321 titles: page
1589 / chrome 1494 (probe-batch199).
Note: the fix is built on RED `f6e9867`. Op 321 is the
unfailed background both-gated count after batch 198 (op 320
unfailed owned both-gated decoded bytes) — this count
partitioning op 306 with op 312 and op 261 with op 318; the
both-gated owner-split family (ownerless 306/307/308, owned
309/310/311) cut by the failed word on both sides with the
unfailed-owner complement reads now (owned 318/319/320,
background 321 count). The judge is the new `ubgbothc` binary
and Makefile rule (batch 196 fixture pattern, transposed from
`uownbothc` on the owner gate) — `make multidoc-test` wiring
included in the RED commit.
Ops 0-320 untouched. No `__hk_*` prim (#19, grep-verified:
0 matches for hokka_doc_state_op in host/js_prims.c).
Wired into multidoc-test via the new rule (RED judge
f6e9867).

Verified (Linux, base f6e9867 RED): RED pre-fix
RESULT FAIL exit 1 (6 legs, judges-batch199a-red.log);
ubgbothc RESULT PASS (targeted);
multidoc-test PASS (182 RESULT PASS legs incl.
ubgbothc + core_snapshot, 0 FAIL);
prior family re-runs PASS (uownbothdb/uownbothnb/uownbothc/
fownbothdb/fownbothnb/fownbothc/fbgbothdb/fbgbothnb/
fbgbothc/ownbothdb/ownbothnb/ownbothc/bgbothdb/bgbothnb/
bgbothc/totalbothd/totalbothb/totalbothc/bothdecg/
bothdec/bothnat/bothimg/unfailedbothdb/unfailedbothnb/
unfailedbothc — 25 binaries);
page-click exit 0; form-input ALL PASS;
pointer-selection RESULT: all checks passed;
citations PASS (2489 verified);
regression_gate --help exit 0 + --self-test PASS;
WPT url (--hokka-only) 912/915, 3 failed, 0 crashed/timed_out
(identical to batch198 modulo duration/time).
v8-judge PASS in this worktree this run (all V0 judges
passed).
#206 stays OPEN.
"""
p.write_text(s.rstrip() + "\n" + add)
print("readme appended")
