#!/usr/bin/env python3
"""Batch200 README append: op322 section in the batch199 style."""
import pathlib

p = pathlib.Path("docs/evidence/issue-206/README.md")
s = p.read_text()
assert "## Batch 200" not in s
section = """

## Batch 200 (#206): op 322 — unfailed background both-gated natural bytes

Numeric op 322 on `hokka_doc_state_op` sums nat_w*nat_h*4 over
records with `failed == 0` (op 117 word) AND
`dom_dense == NONE_U32` (ownerless only, op 118 word) AND
`nat_w != 0` AND `nat_h != 0` AND `dec_w != 0` AND
`dec_h != 0` — the unfailed CSS background-image records
behind the both gate weighed by natural pixels — NO img_id
term (the unfailed-background natural-bytes twin of
`background_both_natural_image_bytes` op 307 on the failed
word, exactly as `failed_background_both_natural_image_bytes`
op 313 twins op 307 on the failed word; this sum twins
`unfailed_owned_both_natural_image_bytes` op 319 on the
owner gate).
Until op 322 a host auditing live background resources could
weigh the ownerless records at both dims by natural bytes
(op 307 — weigh 36 there while weighing 0 here at the
background-failed stamp), weigh the failed ownerless records
at both dims by natural bytes (op 313 — weigh 36 there
while weighing 0 here), weigh the unfailed owned records at
both dims by natural bytes (op 319 — weigh 800 there while
weighing 0 here at the owned stamps), weigh the unfailed
records at both dims by natural bytes (op 262 — weigh 800
there while weighing 0 here at the background-failed
stamp), weigh the failed records (op 233), count the
unfailed ownerless records at both dims (op 321), and read
one record's raw `failed`/`dom_dense` words (ops 117/118 —
the per-record parents) yet never how many NATURAL BYTES
the UNFAILED ownerless records stand AT BOTH DIMS in the
document without an op-117/118 scan. This sum resolves
op 322 + op 313 == op 307 and op 322 + op 319 == op 262 on
EVERY stamp (pinned 0+0==0 / 0+0==0 fresh, 0+0==0 /
0+800==800 at the owned-failed stamp img_id 9 nat 5x5 dec
3x7 beside idx0 adopted img 7 nat 20x10 dec 5x8, 0+36==36 /
0+800==800 at the background-failed stamp img 0 nat 9x1 dec
2x3, 36+0==36 / 36+800==836 at the background-adopted stamp
img 77, 0+0==0 / 0+800==800 at the bg idx2 dec_w 0 / dec_h
0 / nat_w 0 / nat_h 0 failed re-stamps — the gates drop the
re-stamp, op 307 falling to 0 — 0+36==36 / 0+0==0 at the
owned idx0/idx1 zero restamps — owned stamps move nothing
here — 72+0==72 / 72+0==72 in chrome with the unfailed
background record img 0 nat 6x3 dec 2x1 beside the failed
owned record).
Probe-verified (probe-batch200.c/.log, 0 MISMATCH): fresh
page 3 records (idx0/idx1 owned dom_dense 11/12, idx2
ownerless NONE_U32), chrome 2 records (idx0 owned 11,
idx1 ownerless); op 322 answers 0 (fallback) pre-fix and
would answer 36 page on the adopted background stamp / 72
chrome on the pinned stamps; companion ops pinned per
record (112-118) and in aggregate (306/307/308, 309/310/311,
312/313/314, 315/316/317, 318/319/320, 321, 253/254/255,
261/262/263, 232/233/234, 211, 256); reset answers 0 with
op 118 at-length 0 (never NONE_U32); reload re-registers
the records unstamped at load. Fresh cores with the bg322
titles: page 1589 / chrome 1494 (probe-batch200).
Note: the fix is built on RED `73815de`. Op 322 is the
unfailed background both-gated natural bytes after batch
199 (op 321 unfailed background both-gated count) — this sum
partitioning op 307 with op 313 and op 262 with op 319; the
both-gated owner-split family (ownerless 306/307/308, owned
309/310/311) cut by the failed word on both sides with the
unfailed-owner complement reads now (owned 318/319/320,
background 321/322). The judge is the new `ubgbothnb`
binary and Makefile rule (batch 199 fixture pattern,
transposed from `ubgbothc` on the charge) — `make
multidoc-test` wiring included in the RED commit.
Ops 0-321 untouched. No `__hk_*` prim (#19, grep-verified:
0 matches for hokka_doc_state_op in host/js_prims.c).
Wired into multidoc-test via the new rule (RED judge
73815de).

Verified (Linux, base 73815de RED): RED pre-fix
RESULT FAIL exit 1 (6 legs, judges-batch200a-red.log);
ubgbothnb RESULT PASS (targeted);
multidoc-test PASS (183 RESULT PASS legs incl.
ubgbothnb + core_snapshot, 0 FAIL);
prior family re-runs PASS (ubgbothc/uownbothdb/uownbothnb/
uownbothc/fownbothdb/fownbothnb/fownbothc/fbgbothdb/
fbgbothnb/fbgbothc/ownbothdb/ownbothnb/ownbothc/bgbothdb/
bgbothnb/bgbothc/totalbothd/totalbothb/totalbothc/bothdecg/
bothdec/bothnat/bothimg/unfailedbothdb/unfailedbothnb/
unfailedbothc — 26 binaries);
page-click exit 0; form-input ALL PASS;
pointer-selection RESULT: all checks passed;
citations PASS (2496 verified);
regression_gate --help exit 0 + --self-test PASS;
WPT url (--hokka-only) 912/915, 3 failed, 0 crashed/timed_out
(identical to batch199 modulo duration/time).
v8-judge PASS in this worktree this run (all V0 judges
passed).
#206 stays OPEN.
"""
p.write_text(s + section)
print("README batch 200 appended")
