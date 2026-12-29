#!/usr/bin/env python3
import pathlib
p = pathlib.Path("docs/evidence/issue-206/README.md")
s = p.read_text()
assert s.rstrip().endswith("#206 stays OPEN."), s[-120:]
section = """

## Batch 212 — failed owned img_id+both-gated natural bytes (op 334)

Op 334 sums nat_w*nat_h*4 over records with failed!=0 AND
dom_dense!=NONE_U32 AND img_id!=0 AND nat_w/nat_h AND
dec_w/dec_h nonzero — the natural-bytes twin of
failed_owned_id_both_image_count op 333 (batch 211) on the
charge, exactly as failed_background_id_both_natural_image_
bytes op 331 (batch 209) twins failed_background_id_both_
image_count op 330 (batch 208) on the charge, continuing
the failed owned img_id+both family on the both gate
(count op 333 / natural op 334 / decoded follows; the
failed mirror of the unfailed owned family 327/328/329).
This sum twins failed_id_nat_dec_natural_image_bytes
op 228 (batch 107) on the owner gate and
unfailed_owned_id_both_natural_image_bytes op 328
(batch 206) on the failed gate. This sum and op 331
partition op 228 on every stamp (pinned 0+0==0 fresh,
0+0==0 at the owned adopted stamp, 100+0==100 with the
owned record itself stamp-failed at img 9, 100+0==100
with the background record failed at img 0 — the owner
gate holds it out here while op 331 still holds at 0 and
op 313 weighs it at 36 — 100+0==100 with the background
record adopted not-failed at img 77 — the owner gate
holds it out here while op 325 weighs it at 36 —
100+0==100 with the background record adopted not-failed
at img 0 — 100+36==136 with the background record failed
at img 77 — 100+0==100 with the background record failed
at img 0 again — 900+0==900 with the second owned record
stamp-failed at img 7 beside the surviving failed owned
record — 100+0==100 with that record re-stamped failed at
img_id 0 — the img_id gate drops it here while op 316
still weighs 900 — 64+72==136 in chrome with the
background record failed at img 5 beside the failed owned
record — 64+0==64 in chrome with the background record
adopted not-failed at img 5). The sum also sits inside
op 316 on every stamp (pinned 100<=100 at the
owned-failed stamps, 900<=900 at the second-failed-owned
stamp, 100<=900 at the owned img_id-0 stamp, 0<=0 at the
owned zero-dims stamps, 64<=64 in chrome).
Probe-derived (derive-batch212.py from probe-batch211
per-record words, 70 stamp/doc rows 0 MISMATCH): fresh
page 3 records (idx0/idx1 owned dom_dense 11/12, idx2
ownerless NONE_U32), chrome 2 records (idx0 owned 11,
idx1 ownerless); op 334 answers 0 (fallback) pre-fix and
would answer 100 page at the owned-failed stamps / 900
page at the second-failed-owned stamp / 100 page at the
img_id-0 stamp / 64 chrome at the owned-failed stamp / 0
on the pinned stamps; companion ops pinned per record
(112-118) and in aggregate (306/309/310/311/312/313/314/
315/316/317/318/319/320/321/322/323/324/325/326/327/328/
329/330/331/332/333, 227/228/229/231, 275/276/277,
253/254/255, 261/263, 232/233/234, 211, 288/289/290, 291);
reset answers 0 with op 118 at-length 0 (never NONE_U32);
reload re-registers the records unstamped at load. Fresh
cores with the own334 titles: page 1590 / chrome 1495
(probe-batch211).
Note: the fix is built on RED `81794e1`. Op 334 continues
the failed owned img_id+both family on the both gate
(count op 333 / natural op 334 / decoded follows) — this
sum partitioning op 228 with op 331 and sitting inside
op 316. The judge is the new `fownbothidnb` binary and
Makefile rule (batch 210/211 fixture pattern, transposed
on the charge) — `make multidoc-test` wiring included in
the RED commit. Judge-leg corrections in the fix commit
(op227-count pins restored beside the new op228 byte pins
at the partition stamps; a debug probe confirms op334 ==
scan at every failing stamp pre-correction). Ops 0-333
untouched. No `__hk_*` prim (#19, grep-verified: 0 matches
for hokka_doc_state_op in host/js_prims.c).
Wired into multidoc-test via the new rule (RED judge
81794e1).

Verified (Linux, base 81794e1 RED): RED pre-fix
RESULT FAIL exit 1 (29 legs, judges-batch212a-red.log);
fownbothidnb RESULT PASS (targeted);
multidoc-test PASS (195 RESULT PASS legs incl.
fownbothidnb + core_snapshot, 0 FAIL);
prior family re-runs PASS (ubgbothdb/ubgbothnb/ubgbothc/
uownbothdb/uownbothnb/uownbothc/fownbothdb/fownbothnb/
fownbothc/fbgbothdb/fbgbothnb/fbgbothc/ownbothdb/
ownbothnb/ownbothc/bgbothdb/bgbothnb/bgbothc/totalbothd/
totalbothb/totalbothc/bothdecg/bothdec/bothnat/bothimg/
unfailedbothdb/unfailedbothnb/unfailedbothc/
unfailedbgidbothc/ubgidbothnb/ubgidbothdb/uownidbothc/
uownidbothnb/uownidbothdb/fbgbothidc/fbgbothidnb/
fbgbothidb/fownbothidc — 38 binaries);
page-click exit 0; form-input ALL PASS;
pointer-selection RESULT: all checks passed;
citations PASS (2580 verified);
regression_gate --help exit 0 + --self-test PASS;
WPT url (--hokka-only) 912/915, 3 failed, 0 crashed/timed_out
(identical to batch211 modulo duration/time;
execution_summary equal).
v8-judge PASS in this worktree this run (all V0 judges
passed).
#206 stays OPEN.
"""
p.write_text(s.rstrip() + "\n" + section)
print("README appended")
