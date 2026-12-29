#!/usr/bin/env python3
"""Batch189: append README evidence section for batch 189 (op 311)."""
import pathlib

p = pathlib.Path("docs/evidence/issue-206/README.md")
s = p.read_text()
assert "Batch 189" not in s, "batch 189 section already present"

section = """

## Batch 189 (#206): op 311 — owned both-gated decoded bytes

Numeric op 311 on `hokka_doc_state_op` sums dec_w*dec_h*4 over
records with `dom_dense != NONE_U32` (owned only) AND
`nat_w != 0` AND `nat_h != 0` AND `dec_w != 0` AND
`dec_h != 0` — the `<img>`-owned records behind the both gate,
by decoded pixels — NO failed term, NO img_id term (the
both-gated decoded-bytes twin of `total_both_decoded_image_bytes`
op 255 on the owned gate, exactly as op 308 twins op 255 on the
ownerless gate; this sum twins op 310 on the charge).
Until op 311 a host auditing owned resources could count the
owned records at both dims (op 309 — count 2 there while
weighing 244 here), weigh the owned records at both dims by
natural pixels (op 310 — weigh 900 there while weighing 244
here), weigh the owned records at natural dims by decoded
pixels (op 305 — weigh 244 there while weighing 84 here at an
owned dec_w 0), weigh the owned records at decoded dims by
decoded pixels (op 299 — weigh 244 there while weighing 84
here at nat_w 0), weigh the ownerless records at both dims by
decoded pixels (op 308 — weigh 24 there while weighing 244
here), weigh every record at both dims by decoded pixels
(op 255 — weigh 268 there while weighing 244 here), count the
failed records (op 211 — a failed owned record raises it while
this sum stands at 244 with no failed term), and read one
record's raw `dom_dense` word (op 118 — the per-record parent)
yet never how many OWNED decoded bytes stand AT BOTH DIMS in
the document without an op-118 scan. This sum resolves
op 311 + op 308 == op 255 on EVERY stamp (pinned 160+0==160 on
the adopted-owned stamp, 244+24==268 with the background record
itself stamp-failed at img_id 0 nat 9x1 dec 2x3 (ops 289/290/
294/300/301/302/306/307/310 climb beside it), restamped img 0,
adopted img 77 not-failed, at bg dec_w 0 / dec_h 0 / nat_w 0 /
nat_h 0 (op 311 holds at 244 beside op 255 falling to 244 while
op 308 falls to 0), 84+24==108 with an owned record restamped
at dec_w 0 / dec_h 0 / nat_w 0 / nat_h 0 (op 311 falls beside
op 255 falling to 108: op 308 holds at 24, op 305 falls to 84
at dec stamps, op 299 holds at 244 at nat stamps, op 309 falls
to 1); and 48+8==56 in chrome
with the owned record failed img 11 nat 4x4 dec 2x6 and the
background record at nat 6x3 dec 2x1; the failed separation —
a failed owned record still weighs here at 244 while op 211
climbs to 2; the img_id separation — restamping img 0 /
adopting img 77 moves nothing here; the gate separation —
op 308 weighs 24 there on the ownerless gate while weighing
244 here on the owned gate).
Probe-verified (probe-batch189.c/.log, 0 MISMATCH): fresh page
3 records (idx0/idx1 owned dom_dense 11/12, idx2 ownerless
NONE_U32), chrome 2 records (idx0 owned 11, idx1 ownerless);
op 311 answers 0 (fallback) pre-fix and would answer 0/0 fresh,
160/244 page and 48 chrome on the pinned stamps; companion ops
pinned per record (112-118) and in aggregate (255=0/160/244/
268/244/244/108/108/56, 254=0/800/900/936/900/900/136/136/136,
289=0/36/36/0/72, 290=0/24/24/0/8, 294=0/0/1/0/1,
295=0/36/36/0/72, 296=0/24/24/24/8, 300=0/0/1/1/0/1,
301=0/36/36/36/72, 302=0/24/24/0/8,
303=0/1/2/2/2/1/2, 306=0/0/1/1/0/1,
307=0/36/36/0/72, 308=0/24/24/0/8,
310=0/800/900/900/100/900, 309=0/1/2/2/1/2,
305=0/160/244/244/84/84, 299=0/160/244/244/84/244,
293=0/160/244/244/84/244, 211=0/1/2/1, 256=3/2/1/2);
reset answers 0 with op 118 at-length 0 (never NONE_U32);
reload re-registers the owned records unstamped at load.
Fresh cores with the bg311 titles: page 1589 /
chrome 1494 (probe-batch189).
Note: the fix is built on RED `7577027`. Op 311 is the
owned-gate both-gated decoded bytes after batch 188 (op 310
owned both-gated natural bytes) — this sum partitioning op 255
with op 308; the both-gated family (count 309, natural bytes
310, decoded bytes 311 × ownerless 306/307/308 × total
253/254/255) is now complete on the owned/ownerless/total
split. The judge is the new `ownbothdb` binary and Makefile rule
(batch 188 fixture pattern, transposed from `ownbothnb`
charge) — `make multidoc-test` wiring included in the RED
commit. One transposition pin in leg 5 (partition parent
op 254) was corrected to op 255 in the fix commit after the
probe values were re-read; the RED failure mode (21 legs) is
preserved in judges-batch189a-red.log.
Ops 0-310 untouched. No `__hk_*` prim (#19, grep-verified:
0 matches for hokka_doc_state_op in host/js_prims.c).
Wired into multidoc-test via the new rule (RED judge
7577027).

Verified (Linux, base 7577027 RED): RED pre-fix
RESULT FAIL exit 1 (21 legs, judges-batch189a-red.log);
ownbothdb RESULT PASS (targeted);
multidoc-test PASS (172 RESULT PASS legs incl.
ownbothdb + core_snapshot, 0 FAIL);
prior family re-runs PASS (ownbothnb/ownbothc/bgbothdb/
bgbothnb/bgbothc/ownnatdecb/ownnatb2/bgnatb/bgnatc/bgdecb/
bgdecnat/bgdecdec/bgdecc/ownnatc/owndecdec/owndecnat/
owndecc/owndecb/ownnatb/ownimgcnt/bgimgcnt/totaldecc/
totaldecb/totaldecnatb/totalnatnatb);
v8-judge ALL V0 REAL-V8 JUDGES PASSED (worktree-local
CARGO_TARGET_DIR=build/cargo-local rebuild);
page-click exit 0 (CLICKED OK); form-input ALL PASS;
pointer-selection RESULT: all checks passed;
citations PASS (2419 verified);
regression_gate --help exit 0 + --self-test PASS;
WPT url (--hokka-only) 912/915, 3 failed, 0 crashed/timed_out
(identical to batch188 modulo duration/time).
Full regression_gate not re-run (pre-existing m2_net denial
on this host, noted in batch188; --help + --self-test PASS).

Evidence files: raw/probe-batch189.c/log, raw/run-batch189.py,
raw/gen-batch189.py, raw/fixgen-batch189.py (see run log),
raw/buildprobe-batch189.py, raw/gh-comment189.py.
raw/judges-batch189-<family>.log (25 prior-family re-runs).
"""

p.write_text(s + section)
print("README batch189 section appended")
