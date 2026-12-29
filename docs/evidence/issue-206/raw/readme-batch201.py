#!/usr/bin/env python3
"""Batch201 README append: op323 section in the batch200 style."""
import pathlib

p = pathlib.Path("docs/evidence/issue-206/README.md")
s = p.read_text()
assert "## Batch 201" not in s
section = """

## Batch 201 (#206): op 323 — unfailed background both-gated decoded bytes

Numeric op 323 on `hokka_doc_state_op` sums dec_w*dec_h*4 over
records with `failed == 0` (op 117 word) AND
`dom_dense == NONE_U32` (ownerless only, op 118 word) AND
`nat_w != 0` AND `nat_h != 0` AND `dec_w != 0` AND
`dec_h != 0` — the unfailed CSS background-image records
behind the both gate weighed by decoded pixels — NO img_id
term (the decoded-bytes twin of
`unfailed_background_both_natural_image_bytes` op 322 on the
charge, exactly as `failed_background_both_decoded_image_bytes`
op 314 twins `failed_background_both_natural_image_bytes`
op 313 on the charge; this sum twins op 314 on the failed
word — the unfailed-background twin of op 308; this sum
twins `unfailed_owned_both_decoded_image_bytes` op 320 on
the owner gate).
Until op 323 a host auditing live background resources could
weigh the ownerless records at both dims by decoded bytes
(op 308 — weigh 24 there while weighing 0 here at the
background-failed stamp), weigh the failed ownerless records
at both dims by decoded bytes (op 314 — weigh 24 there
while weighing 0 here), weigh the unfailed owned records at
both dims by decoded bytes (op 320 — weigh 160 there while
weighing 0 here at the owned stamps), weigh the unfailed
records at both dims by decoded bytes (op 263 — weigh 160
there while weighing 0 here at the background-failed
stamp), weigh the failed records (op 234), weigh the
unfailed ownerless records at both dims by natural bytes
(op 322), and read one record's raw `failed`/`dom_dense`
words (ops 117/118 — the per-record parents) yet never how
many DECODED BYTES the UNFAILED ownerless records stand AT
BOTH DIMS in the document without an op-117/118 scan. This
sum resolves op 323 + op 314 == op 308 and
op 323 + op 320 == op 263 on EVERY stamp (pinned 0+0==0 /
0+0==0 fresh, 0+0==0 / 0+160==160 at the owned-failed stamp
img_id 9 nat 5x5 dec 3x7 beside idx0 adopted img 7 nat
20x10 dec 5x8, 0+24==24 / 0+160==160 at the
background-failed stamp img 0 nat 9x1 dec 2x3, 24+0==24 /
24+160==184 at the background-adopted stamp img 77,
0+0==0 / 0+160==160 at the bg idx2 dec_w 0 / dec_h 0 /
nat_w 0 / nat_h 0 failed re-stamps — the gates drop the
re-stamp, op 308 falling to 0 — 0+24==24 / 0+0==0 at the
owned idx0/idx1 zero restamps — owned stamps move nothing
here — 8+0==8 / 8+0==8 in chrome with the unfailed
background record img 0 nat 6x3 dec 2x1 beside the failed
owned record).
Probe-verified (probe-batch201.c/.log, 0 MISMATCH): fresh
page 3 records (idx0/idx1 owned dom_dense 11/12, idx2
ownerless NONE_U32), chrome 2 records (idx0 owned 11,
idx1 ownerless); op 323 answers 0 (fallback) pre-fix and
would answer 24 page on the adopted background stamp / 8
chrome on the pinned stamps; companion ops pinned per
record (112-118) and in aggregate (306/307/308, 309/310/311,
312/313/314, 315/316/317, 318/319/320, 321, 322, 253/254/255,
261/262/263, 232/233/234, 211, 256); reset answers 0 with
op 118 at-length 0 (never NONE_U32); reload re-registers
the records unstamped at load. Fresh cores with the bg323
titles: page 1589 / chrome 1494 (probe-batch201).
Note: the fix is built on RED `cd797d4`. Op 323 is the
unfailed background both-gated decoded bytes after batch
200 (op 322 unfailed background both-gated natural bytes) —
this sum partitioning op 308 with op 314 and op 263 with
op 320; the both-gated owner-split family (ownerless
306/307/308, owned 309/310/311) cut by the failed word on
both sides with the unfailed-owner complement reads now
(owned 318/319/320, background 321/322/323). The judge is
the new `ubgbothdb` binary and Makefile rule (batch 200
fixture pattern, transposed from `ubgbothnb` on the
charge) — `make multidoc-test` wiring included in the RED
commit.
Ops 0-322 untouched. No `__hk_*` prim (#19, grep-verified:
0 matches for hokka_doc_state_op in host/js_prims.c).
Wired into multidoc-test via the new rule (RED judge
cd797d4).

Verified (Linux, base cd797d4 RED): RED pre-fix
RESULT FAIL exit 1 (6 legs, judges-batch201a-red.log);
ubgbothdb RESULT PASS (targeted);
multidoc-test PASS (184 RESULT PASS legs incl.
ubgbothdb + core_snapshot, 0 FAIL);
prior family re-runs PASS (ubgbothnb/ubgbothc/uownbothdb/
uownbothnb/uownbothc/fownbothdb/fownbothnb/fownbothc/
fbgbothdb/fbgbothnb/fbgbothc/ownbothdb/ownbothnb/ownbothc/
bgbothdb/bgbothnb/bgbothc/totalbothd/totalbothb/
totalbothc/bothdecg/bothdec/bothnat/bothimg/
unfailedbothdb/unfailedbothnb/unfailedbothc — 27
binaries);
page-click exit 0; form-input ALL PASS;
pointer-selection RESULT: all checks passed;
citations PASS (2503 verified);
regression_gate --help exit 0 + --self-test PASS;
WPT url (--hokka-only) 912/915, 3 failed, 0 crashed/timed_out
(identical to batch200 modulo duration/time).
v8-judge PASS in this worktree this run (all V0 judges
passed).
#206 stays OPEN.
"""
p.write_text(s + section)
print("README batch 201 appended")
