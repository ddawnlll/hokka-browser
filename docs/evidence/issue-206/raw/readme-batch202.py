#!/usr/bin/env python3
"""Batch202 README append: op324 section in the batch201 style."""
import pathlib

p = pathlib.Path("docs/evidence/issue-206/README.md")
s = p.read_text()
assert "## Batch 202" not in s
section = """

## Batch 202 (#206): op 324 — unfailed background img_id+both-gated count

Numeric op 324 on `hokka_doc_state_op` counts records with
`failed == 0` (op 117 word) AND `dom_dense == NONE_U32`
(ownerless only, op 118 word) AND `img_id != 0` (op 112 word)
AND `nat_w != 0` AND `nat_h != 0` AND `dec_w != 0` AND
`dec_h != 0` — the unfailed CSS background-image records
behind the both gate that ALSO carry an identity — the count
twin of `unfailed_background_both_image_count` op 321
(batch 199) on the img_id term — the first owner x img_id
cell on the both gate (op 321 counts without the img_id term;
`unfailed_id_nat_dec_image_count` op 277 (batch 155) counts
with the img_id term but without the owner gate; this count
twins op 277 on the owner gate).
Until op 324 a host auditing live background resources could
count the unfailed ownerless records at both dims (op 321 —
count 1 there while counting 0 here at the img_id-0 stamp),
count the unfailed adopted records at both dims (op 277 —
count 1 there while counting 0 here at the owned stamps),
count the failed ownerless records at both dims (op 312),
count every record at both dims (op 253), weigh the unfailed
ownerless records at both dims by decoded bytes (op 323),
and read one record's raw `img_id`/`failed`/`dom_dense`
words (ops 112/117/118 — the per-record parents) yet never
how many UNFAILED ownerless records stand ADOPTED AT BOTH
DIMS in the document without an op-112/117/118 scan. This
count resolves op 324 + (unfailed owned img_id+both-gated
scan) == op 277 on EVERY stamp (pinned 0+0==0 fresh,
0+1==1 at the owned stamps, 1+1==2 with the background record
adopted not-failed at img 77, 0+1==1 with the background
record adopted not-failed at img 0 — the img_id gate drops
it here while op 321 still counts it — 1+0==1 in chrome with
the background record adopted not-failed at img 5). The
count also sits inside op 321 on every stamp (pinned 1<=1 at
the background-adopted stamp, 0<=1 at the img_id-0 stamp).
Probe-verified (probe-batch202.c/.log, 0 MISMATCH): fresh
page 3 records (idx0/idx1 owned dom_dense 11/12, idx2
ownerless NONE_U32), chrome 2 records (idx0 owned 11,
idx1 ownerless); op 324 answers 0 (fallback) pre-fix and
would answer 1 page on the adopted background stamp / 1
chrome on the pinned stamps; companion ops pinned per
record (112-118) and in aggregate (306/312/321, 227/229/231,
275/276/277, 253/254/255, 261/263, 232/233/234, 211, 288/289/290,
291); reset answers 0 with op 118 at-length 0 (never NONE_U32);
reload re-registers the records unstamped at load. Fresh
cores with the bg324 titles: page 1589 / chrome 1494
(probe-batch202).
Note: the fix is built on RED `f8f351d`. Op 324 is the first
owner x img_id cell on the both gate (unfailed background
img_id+both-gated count, after batch 201 op 323 unfailed
background both-gated decoded bytes) — this count
partitioning op 277 with the owned scan and sitting inside
op 321; the both-gated owner-split family (ownerless
306/307/308, owned 309/310/311) cut by the failed word on
both sides with the unfailed-owner complement reads now
(owned 318/319/320, background 321/322/323) gains its
identity cut starting here. The judge is the new
`unfailedbgidbothc` binary and Makefile rule (batch 201
fixture pattern, hand-built stamps with the img_id flips on
the background record) — `make multidoc-test` wiring included
in the RED commit.
Ops 0-323 untouched. No `__hk_*` prim (#19, grep-verified:
0 matches for hokka_doc_state_op in host/js_prims.c).
Wired into multidoc-test via the new rule (RED judge
f8f351d).

Verified (Linux, base f8f351d RED): RED pre-fix
RESULT FAIL exit 1 (7 legs, judges-batch202a-red.log);
unfailedbgidbothc RESULT PASS (targeted);
multidoc-test PASS (RESULT PASS legs incl.
unfailedbgidbothc + core_snapshot, 0 FAIL);
prior family re-runs PASS (ubgbothdb/ubgbothnb/ubgbothc/
uownbothdb/uownbothnb/uownbothc/fownbothdb/fownbothnb/
fownbothc/fbgbothdb/fbgbothnb/fbgbothc/ownbothdb/
ownbothnb/ownbothc/bgbothdb/bgbothnb/bgbothc/totalbothd/
totalbothb/totalbothc/bothdecg/bothdec/bothnat/bothimg/
unfailedbothdb/unfailedbothnb/unfailedbothc — 28
binaries);
page-click exit 0; form-input ALL PASS;
pointer-selection RESULT: all checks passed;
citations PASS;
regression_gate --help exit 0 + --self-test PASS;
WPT url (--hokka-only) 912/915, 3 failed, 0 crashed/timed_out
(identical to batch201 modulo duration/time).
v8-judge PASS in this worktree this run (all V0 judges
passed).
#206 stays OPEN.
"""
p.write_text(s + section)
print("README batch202 appended")
