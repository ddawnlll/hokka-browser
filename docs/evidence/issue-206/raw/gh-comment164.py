import subprocess
body="""Batch 164 (#206): op 286 — with-img_id natural-gated decoded image bytes resolve in named document.

New numeric op 286 on `hokka_doc_state_op` sums `dec_w*dec_h*4` over records with `img_id != 0` AND `nat_w != 0` AND `nat_h != 0` (NO failed term, NO dec-nonzero terms) — the ungated twin of op 278 (unfailed) / op 240 (failed), ungated parent of ops 240/278, decoded-charge twin of op 244. Partition op 278 + op 240 == op 286 holds on every stamp (fresh 0, adopted 160, failed 244, img0 160, nat0 160, dec0 160, restamp-failed 160, chrome 48).

Commits on integrate/hermes-336h: RED `befe6a3`, fix follows (see evidence README batch 164).
Verified (Linux): RED FAIL exit 1 (13 legs); idnatb2 PASS; multidoc-test PASS / 0 FAIL; prior family 72 PASS; v8 ALL V0; page-click/form-input/pointer PASS; citations PASS; regression_gate --help + --self-test PASS; WPT url identical to batch163. #206 stays OPEN. Not pushed to main."""
r=subprocess.run(["gh","issue","comment","206","--body",body],capture_output=True,text=True)
print(r.stdout); print(r.stderr)
