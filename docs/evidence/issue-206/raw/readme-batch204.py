#!/usr/bin/env python3
"""Append batch204 section to issue-206 evidence README."""
import pathlib
p = pathlib.Path("docs/evidence/issue-206/README.md")
s = p.read_text()
assert "batch 204" not in s
section = """

## Batch 204 — unfailed background img_id+both-gated decoded bytes (op 326)

Op 326 sums dec_w*dec_h*4 over records with failed==0 AND
dom_dense==NONE_U32 AND img_id!=0 AND nat_w/nat_h AND
dec_w/dec_h nonzero — the decoded-bytes twin of
unfailed_background_id_both_natural_image_bytes op 325
(batch 203) on the charge, exactly as
unfailed_background_both_decoded_image_bytes op 323
(batch 201) twins op 322 on the charge and this sum twins
op 323 on the img_id term. This sum twins
unfailed_id_nat_dec_decoded_image_bytes op 276 (batch 154)
on the owner gate. This sum and the unfailed owned
img_id+both-gated decoded scan partition op 276 on every
stamp (pinned 0+0==0 fresh, 0+160==160 at the owned stamps,
24+160==184 with the background record adopted not-failed
at img 77, 0+160==160 with the background record adopted
not-failed at img 0 — the img_id gate drops it here while
op 323 still weighs it at 24 — 8+0==8 in chrome with the
background record adopted not-failed at img 5). The sum
also sits inside op 323 on every stamp (pinned 24<=24 at
the background-adopted stamp, 0<=24 at the img_id-0 stamp,
8<=8 in chrome).
Probe-verified (probe-batch204.c/.log, 0 MISMATCH): fresh
page 3 records (idx0/idx1 owned dom_dense 11/12, idx2
ownerless NONE_U32), chrome 2 records (idx0 owned 11,
idx1 ownerless); op 326 answers 0 (fallback) pre-fix and
would answer 24 page on the adopted background stamp / 8
chrome on the pinned stamps; companion ops pinned per
record (112-118) and in aggregate (306/312/313/314/321/322/
323/324/325, 227/229/231, 275/276/277, 253/254/255, 261/263,
232/233/234, 211, 288/289/290, 291); reset answers 0 with
op 118 at-length 0 (never NONE_U32); reload re-registers
the records unstamped at load. Fresh cores with the bg326
titles: page 1589 / chrome 1494 (probe-batch204).
Note: the fix is built on RED `156b3c6`. Op 326 completes
the unfailed background img_id+both family on the both
gate (324 count, 325 natural, 326 decoded) — this sum
partitioning op 276 with the owned decoded scan and
sitting inside op 323.
The judge is the new `ubgidbothdb` binary and Makefile
rule (batch 203 fixture pattern, transposed on the charge
to decoded bytes) — `make multidoc-test` wiring included
in the RED commit.
Ops 0-325 untouched. No `__hk_*` prim (#19).
Wired into multidoc-test via the new rule (RED judge
156b3c6).

Verified (Linux, base 156b3c6 RED): RED pre-fix
RESULT FAIL exit 1 (7 legs, judges-batch204a-red.log);
ubgidbothdb RESULT PASS (targeted);
multidoc-test PASS (187 RESULT PASS legs incl.
ubgidbothdb + core_snapshot, 0 FAIL);
prior family re-runs PASS (ubgbothdb/ubgbothnb/ubgbothc/
uownbothdb/uownbothnb/uownbothc/fownbothdb/fownbothnb/
fownbothc/fbgbothdb/fbgbothnb/fbgbothc/ownbothdb/
ownbothnb/ownbothc/bgbothdb/bgbothnb/bgbothc/totalbothd/
totalbothb/totalbothc/bothdecg/bothdec/bothnat/bothimg/
unfailedbothdb/unfailedbothnb/unfailedbothc/
unfailedbgidbothc/ubgidbothnb — 30 binaries);
page-click exit 0; form-input ALL PASS;
pointer-selection RESULT: all checks passed;
citations PASS (2524 verified);
regression_gate --help exit 0 + --self-test PASS;
WPT url (--hokka-only) 912/915, 3 failed, 0 crashed/timed_out
(identical to batch203 modulo duration/time;
execution_summary equal).
v8-judge PASS in this worktree this run (all V0 judges
passed).
#206 stays OPEN.
"""
p.write_text(s.rstrip() + "\n" + section)
print("appended batch204 section")
