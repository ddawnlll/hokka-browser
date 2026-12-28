import subprocess
body="""Batch 165 (#206): op 287 — with-img_id natural-gated natural image bytes resolve in named document.

New numeric op 287 on `hokka_doc_state_op` sums `nat_w*nat_h*4` over records with `img_id != 0` AND `nat_w != 0` AND `nat_h != 0` (NO failed term, NO dec-nonzero terms) — the ungated twin of op 274 (unfailed) / op 242 (failed), ungated parent of ops 242/274, natural-charge twin of op 286. Partition op 274 + op 242 == op 287 holds on every stamp (fresh 0, adopted 800, failed 900, img0 800, nat0 800, dec0 900, restamp-failed 900, chrome 64).

Commits on integrate/hermes-336h: RED `e336d70`, fix follows (see evidence README batch 165).
Verified (Linux): RED FAIL exit 1 (13 legs); idnatb3 PASS; multidoc-test PASS / 0 FAIL; prior family 73 PASS; v8 ALL V0; page-click/form-input/pointer PASS; citations PASS; regression_gate --help + --self-test PASS; WPT url identical to batch164. #206 stays OPEN. Not pushed to main."""
r=subprocess.run(["gh","issue","comment","206","--body",body],capture_output=True,text=True)
print(r.stdout); print(r.stderr)
