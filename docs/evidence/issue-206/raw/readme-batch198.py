#!/usr/bin/env python3
"""Batch198: append README section."""
import pathlib
p = pathlib.Path("docs/evidence/issue-206/README.md")
s = p.read_text()
assert s.rstrip().endswith("#206 stays OPEN.")
section = """

## Batch 198 (#206): op 320 — unfailed owned both-gated decoded bytes

Numeric op 320 on `hokka_doc_state_op` sums dec_w*dec_h*4 over
records with `failed == 0` (op 117 word) AND
`dom_dense != NONE_U32` (owned only, op 118 word) AND
`nat_w != 0` AND `nat_h != 0` AND `dec_w != 0` AND
`dec_h != 0` — the unfailed `<img>` records behind the both
gate weighed by decoded pixels — NO img_id term (the
decoded-bytes twin of `unfailed_owned_both_natural_image_bytes`
op 319 on the charge, exactly as
`failed_owned_both_decoded_image_bytes` op 317 twins
`failed_owned_both_natural_image_bytes` op 316 on the charge;
this sum twins op 317 on the failed word).
Until op 320 a host auditing live element resources could
weigh the owned records at both dims by decoded bytes
(op 311 — weigh 244 there while weighing 160 here at the
owned-failed stamp), weigh the failed owned records at
both dims by decoded bytes (op 317 — weigh 84 there),
weigh the unfailed records at both dims by decoded bytes
(op 263 — weigh 184 there while weighing 160 here at the
background-adopted stamp), weigh the failed records
(op 234), weigh every record at both dims by decoded bytes
(op 255), weigh the unfailed owned records at both dims by
natural bytes (op 319 — weigh 800 there), and read one
record's raw `failed`/`dom_dense` words (ops 117/118 — the
per-record parents) yet never how many DECODED BYTES the
UNFAILED owned records stand AT BOTH DIMS in the document
without an op-117/118 scan. This sum resolves
op 320 + op 317 == op 311 and op 320 +
unfailedBgBothDec == op 263 on EVERY stamp (pinned
160+84==244 / 160+0==160 at the owned-failed stamp img_id
9 nat 5x5 dec 3x7 beside idx0 adopted img 7 nat 20x10 dec
5x8, 160+84==244 / 160+24==184 at the background-adopted
stamp, 0+84==84 / 0+0==0 at the owned idx0 dec_w 0 /
nat_w 0 failed re-stamps — the gates drop the re-stamp,
op 311 falling to 84 — 160+0==160 at the owned idx1 failed
dec_w 0 / nat_w 0 re-stamps — the gates drop the failed
record, which never weighed here — 0+48==48 / 0+8==8 in
chrome with the owned record failed img 11 nat 4x4 dec 2x6
beside the unfailed background record).
Probe-verified (probe-batch198.c/.log, 0 MISMATCH): fresh
page 3 records (idx0/idx1 owned dom_dense 11/12, idx2
ownerless NONE_U32), chrome 2 records (idx0 owned 11,
idx1 ownerless); op 320 answers 0 (fallback) pre-fix and
would answer 0/0 fresh, 160 page / 0 chrome on the pinned
stamps; companion ops pinned per record (112-118) and in
aggregate (309/310/311, 315/316/317, 318/319, 306/307/308,
312/313/314, 253/254/255, 261/262/263, 232/233/234, 211, 256);
reset answers 0 with op 118 at-length 0 (never NONE_U32);
reload re-registers the owned records unstamped at load.
Fresh cores with the bg320 titles: page 1589 / chrome 1494
(probe-batch198).
Note: the fix is built on RED `a8c4d0c`. Op 320 is the
unfailed owned both-gated decoded bytes after batch 197
(op 319 unfailed owned both-gated natural bytes) — this sum
partitioning op 311 with op 317 and op 263 with the
unfailed-ownerless scan; the both-gated owner-split family
(ownerless 306/307/308, owned 309/310/311) is now cut by
the failed word on both sides with the unfailed-owned
complement reads (318 count, 319 natural bytes, 320 decoded
bytes). The judge is the new `uownbothdb` binary and
Makefile rule (batch 195 fixture pattern, transposed from
`fownbothdb` on the failed word) — `make multidoc-test`
wiring included in the RED commit.
Ops 0-319 untouched. No `__hk_*` prim (#19, grep-verified:
0 matches for hokka_doc_state_op in host/js_prims.c).
Wired into multidoc-test via the new rule (RED judge
a8c4d0c).

Verified (Linux, base a8c4d0c RED): RED pre-fix
RESULT FAIL exit 1 (20 legs, judges-batch198a-red.log);
uownbothdb RESULT PASS (targeted);
multidoc-test PASS (181 RESULT PASS legs incl.
uownbothdb + core_snapshot, 0 FAIL);
prior family re-runs PASS (uownbothnb/uownbothc/
fownbothdb/fownbothnb/fownbothc/fbgbothdb/fbgbothnb/
fbgbothc/ownbothdb/ownbothnb/ownbothc/bgbothdb/bgbothnb/
bgbothc/totalbothd/totalbothb/totalbothc/bothdecg/
bothdec/bothnat/bothimg/unfailedbothdb/unfailedbothnb/
unfailedbothc — 24 binaries);
page-click exit 0; form-input ALL PASS;
pointer-selection RESULT: all checks passed;
citations PASS (2482 verified);
regression_gate --help exit 0 + --self-test PASS;
WPT url (--hokka-only) 912/915, 3 failed, 0 crashed/timed_out
(identical to batch197 modulo duration/time).
v8-judge PASS in this worktree this run (all V0 judges
passed).
#206 stays OPEN.
"""
p.write_text(s.rstrip("\n") + "\n" + section)
print("README appended")
