#!/usr/bin/env python3
"""Append batch205 section to issue-206 evidence README."""
import pathlib
p = pathlib.Path("docs/evidence/issue-206/README.md")
s = p.read_text()
assert "batch 205" not in s
section = """

## Batch 205 — unfailed owned img_id+both-gated count (op 327)

Op 327 counts records with failed==0 AND dom_dense!=NONE_U32
AND img_id!=0 AND nat_w/nat_h AND dec_w/dec_h nonzero — the
count twin of unfailed_owned_both_image_count op 318
(batch 196) on the img_id term, exactly as
unfailed_background_id_both_image_count op 324 (batch 202)
twins op 321 on the img_id term and this count twins op 324
on the owner gate — the first cell of the owned mirror of
the unfailed background family (324/325/326). This count
twins unfailed_id_nat_dec_image_count op 277 (batch 155) on
the owner gate. This count and op 324 partition op 277 on
every stamp (pinned 0+0==0 fresh, 1+0==1 at the owned stamps,
1+1==2 with the background record adopted not-failed at img
77, 1+0==1 with the background record adopted not-failed at
img 0 — the img_id gate drops the background record from op
324 while op 321 still counts it and this count holds at 1 —
0+1==1 in chrome with the background record adopted
not-failed at img 5 and no owned record at both dims). The
count also sits inside op 318 on every stamp (pinned 1<=1 at
the owned stamps, 0<=0 in chrome).
Probe-verified (probe-batch205.c/.log, 0 MISMATCH): fresh
page 3 records (idx0/idx1 owned dom_dense 11/12, idx2
ownerless NONE_U32), chrome 2 records (idx0 owned 11,
idx1 ownerless); op 327 answers 0 (fallback) pre-fix and
would answer 1 page at the owned stamps / 0 chrome on the
pinned stamps; companion ops pinned per record (112-118)
and in aggregate (306/312/318/319/320/321/322/323/324/325/
326, 227/229/231, 275/276/277, 253/254/255, 261/263,
232/233/234, 211, 288/289/290, 291); reset answers 0 with
op 118 at-length 0 (never NONE_U32); reload re-registers
the records unstamped at load. Fresh cores with the bg327
titles: page 1589 / chrome 1494 (probe-batch205).
Note: the fix is built on RED `004427b`. Op 327 opens the
unfailed owned img_id+both family on the both gate (327
count, then natural and decoded charges) — this count
partitioning op 277 with op 324 and sitting inside op 318.
The judge is the new `uownidbothc` binary and Makefile
rule (batch 204 fixture pattern, transposed on the owner
gate and the charge to count) — `make multidoc-test`
wiring included in the RED commit.
Ops 0-326 untouched. No `__hk_*` prim (#19,
grep-verified: 0 matches for hokka_doc_state_op in
host/js_prims.c).
Wired into multidoc-test via the new rule (RED judge
004427b).

Verified (Linux, base 004427b RED): RED pre-fix
RESULT FAIL exit 1 (20 legs, judges-batch205a-red.log);
uownidbothc RESULT PASS (targeted);
multidoc-test PASS (188 RESULT PASS legs incl.
uownidbothc + core_snapshot, 0 FAIL);
prior family re-runs PASS (ubgbothdb/ubgbothnb/ubgbothc/
uownbothdb/uownbothnb/uownbothc/fownbothdb/fownbothnb/
fownbothc/fbgbothdb/fbgbothnb/fbgbothc/ownbothdb/
ownbothnb/ownbothc/bgbothdb/bgbothnb/bgbothc/totalbothd/
totalbothb/totalbothc/bothdecg/bothdec/bothnat/bothimg/
unfailedbothdb/unfailedbothnb/unfailedbothc/
unfailedbgidbothc/ubgidbothnb/ubgidbothdb — 31 binaries);
page-click exit 0; form-input ALL PASS;
pointer-selection RESULT: all checks passed;
citations PASS (2531 verified);
regression_gate --help exit 0 + --self-test PASS;
WPT url (--hokka-only) 912/915, 3 failed, 0 crashed/timed_out
(identical to batch204 modulo duration/time;
execution_summary equal).
v8-judge PASS in this worktree this run (all V0 judges
passed).
#206 stays OPEN.
"""
p.write_text(s.rstrip() + "\n" + section)
print("appended batch205 section")
