import pathlib
p = pathlib.Path("docs/evidence/issue-206/README.md")
s = p.read_text()
add = """
## Batch 217 — owned img_id+both-gated count (op 339, #206)

Op 339 counts owned (dom_dense!=NONE_U32) records with img_id!=0 and nat/dec
all nonzero, NO failed term — the plain-count twin of
unfailed_owned_id_both_image_count op 327 (batch 205) and
failed_owned_id_both_image_count op 333 (batch 211) on the failed gate,
exactly as owned_both_image_count op 309 twins op 318/op 315 on the failed
gate; opens the plain owned img_id+both family (count op 339; natural/
decoded charges follow; the owned mirror of the plain background family
336/337/338). Partitions ops 327+333 on every stamp (0==0+0 fresh,
1==1+0 at the owned adopted stamp, 2==1+1 with the owned record itself
stamp-failed at img 9, 2==1+1 with the background record failed at img 0 —
the owner gate drops it here while op 330 still holds at 0 and op 312
counts it — 2==1+1 with the background record adopted at img 77 / img 0 /
failed at img 77 / failed at img 0 — 1==0+1 at the owned zero-dims stamps
beside the surviving failed owned record — 2==1+1 at the owned restored
stamps — 2==0+2 with the second owned record stamp-failed at img 7 —
1==0+1 with that record re-stamped failed at img_id 0 — the img_id gate
drops it here while op 309 still counts 2 — 1==0+1 in chrome with the
failed owned record beside the background record failed/adopted at img 5)
and sits inside op 309 (1<=1, 2<=2, 1<=2, 0<=0 fresh, 1<=1 chrome).
Probe-derived from probe-batch211 per-record words (derive-batch217-count.py;
70 rows 0 bad; op309 column cross-checked). Fresh cores page 1593 / chrome
1498 (own217 titles, measured). #206 stays OPEN.
Evidence: raw/judges-batch217{,a-red}.log, -ownidbothc.log PASS,
-multidoc.log (200 RESULT PASS, exit 0), -family.log (10 PASS),
-page-click/form-input/pointer PASS, -citations.log (2615),
-rg-help/-rg-selftest.log PASS, -wpt.log (url 912/915, identical to batch
216), -v8-judge.log PASS (all V0). Judge-leg corrections in the fix commit
(3 companion pins transposed with the owner gate: op309 values at the
bg-failed stamps + op333 chrome-adopted pin; core behavior unchanged).
"""
if "Batch 217" not in s:
    p.write_text(s.rstrip() + "\n" + add)
print("readme updated:", "Batch 217" in p.read_text())
