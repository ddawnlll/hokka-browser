import json,subprocess
body="""Batch 163 (#206): op 285 — with-img_id natural-dims image count resolve in named document.

New numeric op 285 on `hokka_doc_state_op` counts records with `img_id != 0` AND `nat_w != 0` AND `nat_h != 0` (NO failed term, NO dec terms) — the ungated twin of op 279 (unfailed) / op 226 (failed), ungated parent of ops 226/279, natural-count twin of op 243. Partition op 279 + op 226 == op 285 holds on every stamp (fresh 0, adopted 1, failed 2, img0 1, nat0 1, dec0 2, restamp-failed 2, chrome 1).

Commits on integrate/hermes-336h: RED `59f1170`, fix follows (see evidence README batch 163).
Verified (Linux): RED FAIL exit 1 (13 legs); idnatcntb PASS; multidoc-test 148 PASS legs / 0 FAIL; prior family 71 PASS; v8 ALL V0; page-click/form-input/pointer PASS; citations 2251; regression_gate --help + --self-test PASS; WPT url 912/915 identical to batch162. #206 stays OPEN. Not pushed to main."""
r=subprocess.run(["gh","issue","comment","206","--body",body],capture_output=True,text=True)
print(r.stdout); print(r.stderr)
