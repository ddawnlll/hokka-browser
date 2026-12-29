import pathlib
p = pathlib.Path("docs/evidence/issue-206/README.md")
s = p.read_text()
add = """
## Batch 218 — owned img_id+both-gated natural bytes (op 340, #206)

Op 340 sums nat_w*nat_h*4 over owned (dom_dense!=NONE_U32) records with
img_id!=0 and nat/dec all nonzero, NO failed term — the natural-bytes twin
of owned_id_both_image_count op 339 (batch 217) on the charge, exactly as
owned_both_natural_image_bytes op 310 twins owned_both_image_count op 309
on the charge and this sum twins op 310 on the img_id term; twins op
328/op 334 on the failed gate. Partitions ops 328+334 on every stamp
(0==0+0 fresh, 800==800+0 at the owned adopted stamp, 900==800+100 with the
owned record itself stamp-failed at img 9, 900==800+100 with the background
record failed at img 0 / adopted at img 77 / adopted at img 0 / failed at
img 77 / failed at img 0 — the owner gate holds the bg record out — 100==0+100
at the owned zero-dims stamps beside the surviving failed owned record,
900==0+900 with the second owned record stamp-failed at img 7, 100==0+100
with it re-stamped failed at img_id 0 — the img_id gate drops it here while
op 310 still weighs 900 — 64==0+64 in chrome) and sits inside op 310
(800<=800, 900<=900, 100<=900, 0<=0, 64<=64 chrome). Probe-derived from
probe-batch211 per-record words (derive-batch218-natural.py; 70 rows 0 bad;
op310 column cross-checked). Fresh cores page 1593 / chrome 1498 (own218
titles, same length as own217). #206 stays OPEN.
Evidence: raw/judges-batch218{,a-red}.log, -ownidbothnb.log PASS,
-multidoc.log (201 RESULT PASS, exit 0), -family.log (11 PASS),
-page-click/form-input/pointer PASS, -citations.log (2622),
-rg-help/-rg-selftest.log PASS, -wpt.log (url 912/915, identical to batch
217), -v8-judge.log PASS (all V0). Judge-leg corrections in the fix commit
(4 companion pins transposed with the charge: op334 values 900/64 at the
failed-owned stamps; core behavior unchanged).
"""
if "Batch 218" not in s:
    p.write_text(s.rstrip() + "\n" + add)
print("readme updated:", "Batch 218" in p.read_text())
