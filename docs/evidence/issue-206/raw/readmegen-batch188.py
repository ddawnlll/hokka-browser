#!/usr/bin/env python3
"""Batch188: append README evidence section for batch 188 (op 310)."""
import pathlib

p = pathlib.Path("docs/evidence/issue-206/README.md")
s = p.read_text()
assert "Batch 188" not in s, "batch 188 section already present"

section = """

## Batch 188 (#206): op 310 — owned both-gated natural bytes

Numeric op 310 on `hokka_doc_state_op` sums nat_w*nat_h*4 over
records with `dom_dense != NONE_U32` (owned only) AND
`nat_w != 0` AND `nat_h != 0` AND `dec_w != 0` AND
`dec_h != 0` — the `<img>`-owned records behind the both gate,
by natural pixels — NO failed term, NO img_id term (the
both-gated natural-bytes twin of `total_both_natural_image_bytes`
op 254 on the owned gate, exactly as op 307 twins op 254 on the
ownerless gate; this sum twins op 309 on the charge).
Until op 310 a host auditing owned resources could count the
owned records at both dims (op 309 — count 2 there while
weighing 900 here), weigh the owned records at natural dims by
natural pixels (op 304 — weigh 900 there while weighing 100
here at an owned dec_w 0), weigh the owned records at decoded
dims by natural pixels (op 298 — weigh 100 there while weighing
900 here at both dims), weigh the owned records ungated by
natural pixels (op 292 — weigh 900 there while weighing 100
here at dec_w 0), weigh the ownerless records at both dims by
natural pixels (op 307 — weigh 36 there while weighing 900
here), weigh every record at both dims by natural pixels
(op 254 — weigh 936 there while weighing 900 here), count the
failed records (op 211 — a failed owned record raises it while
this sum stands at 900 with no failed term), and read one
record's raw `dom_dense` word (op 118 — the per-record parent)
yet never how many OWNED natural bytes stand AT BOTH DIMS in
the document without an op-118 scan. This sum resolves
op 310 + op 307 == op 254 on EVERY stamp (pinned 800+0==800 on
the adopted-owned stamp, 900+36==936 with the background record
itself stamp-failed at img_id 0 nat 9x1 dec 2x3 (ops 289/290/
294/300/301/302/306/308/309 climb beside it), restamped img 0,
adopted img 77 not-failed, at bg dec_w 0 / dec_h 0 / nat_w 0 /
nat_h 0 (op 310 holds at 900 beside op 254 falling to 900 while
op 307 falls to 0), 100+36==136 with an owned record restamped
at dec_w 0 / dec_h 0 / nat_w 0 / nat_h 0 (op 310 falls beside
op 254 falling to 136: op 307 holds at 36, op 304 holds at 900
at dec stamps, op 309 falls to 1); and 64+72==136 in chrome
with the owned record failed img 11 nat 4x4 dec 2x6 and the
background record at nat 6x3 dec 2x1; the failed separation —
a failed owned record still weighs here at 900 while op 211
climbs to 2; the img_id separation — restamping img 0 /
adopting img 77 moves nothing here; the gate separation —
op 307 weighs 36 there on the ownerless gate while weighing
900 here on the owned gate).
Probe-verified (probe-batch188.c/.log, 0 MISMATCH): fresh page
3 records (idx0/idx1 owned dom_dense 11/12, idx2 ownerless
NONE_U32), chrome 2 records (idx0 owned 11, idx1 ownerless);
op 310 answers 0 (fallback) pre-fix and would answer 0/0 fresh,
800/900 page and 64 chrome on the pinned stamps; companion ops
pinned per record (112-118) and in aggregate (254=0/800/900/
936/900/900/136/136/136, 255=0/160/244/268/244/244/108/108/56,
289=0/36/36/0/72, 290=0/24/24/0/8, 294=0/0/1/0/1,
295=0/36/36/0/72, 296=0/24/24/24/8, 300=0/0/1/1/0/1,
301=0/36/36/36/72, 302=0/24/24/0/8,
303=0/1/2/2/2/1/2, 306=0/0/1/1/0/1,
307=0/36/36/0/72, 308=0/24/24/0/8,
304=0/800/900/900/100/900, 298=0/800/900/900/100/900,
309=0/1/2/2/1/2, 297=0/1/2/2/1/2, 211=0/1/2/1, 256=3/2/1/2);
reset answers 0 with op 118 at-length 0 (never NONE_U32);
reload re-registers the owned records unstamped at load.
Fresh cores with the bg310 titles: page 1589 /
chrome 1494 (probe-batch188).
Note: the fix is built on RED `727e12e`. Op 310 is the
owned-gate both-gated natural bytes after batch 187 (op 309
owned both-gated count) — this sum partitioning op 254 with
op 307; the owned decoded-bytes twin is the next cell. The
judge is the new `ownbothnb` binary and Makefile rule
(batch 187 fixture pattern, transposed from `ownbothc`
charge) — `make multidoc-test` wiring included in the RED
commit.
Ops 0-309 untouched. No `__hk_*` prim (#19, grep-verified:
0 matches for hokka_doc_state_op in host/js_prims.c).
Wired into multidoc-test via the new rule (RED judge
727e12e).

Verified (Linux, base 727e12e RED): RED pre-fix
RESULT FAIL exit 1 (21 legs, judges-batch188a-red.log);
ownbothnb RESULT PASS (targeted);
multidoc-test PASS (171 RESULT PASS legs incl.
ownbothnb + core_snapshot, 0 FAIL);
prior family re-runs PASS (ownbothc/bgbothdb/bgbothnb/
bgbothc/ownnatdecb/ownnatb2/bgnatb/bgnatc/bgdecb/bgdecnat/
bgdecdec/bgdecc/ownnatc/owndecdec/owndecnat/owndecc/
owndecb/ownnatb/ownimgcnt/bgimgcnt/totaldecc/totaldecb/
totaldecnatb/totalnatnatb);
v8-judge ALL V0 REAL-V8 JUDGES PASSED (worktree-local
CARGO_TARGET_DIR=build/cargo-local rebuild);
page-click exit 0 (CLICKED OK); form-input ALL PASS;
pointer-selection RESULT: all checks passed;
citations PASS (2412 verified);
regression_gate --help exit 0 + --self-test PASS;
WPT url (--hokka-only) 912/915, 3 failed, 0 crashed/timed_out
(identical to batch187 modulo duration/time).
Full regression_gate not re-run (pre-existing m2_net denial
failure since batch 51, unrelated). Evidence:
docs/evidence/issue-206/raw/judges-batch188*.log. #206 stays OPEN.
Not pushed to main.

Raw logs: raw/judges-batch188a-red.log,
raw/judges-batch188-ownbothnb.log,
raw/judges-batch188-multidoc.log,
raw/judges-batch188-v8.log,
raw/judges-batch188-pageclick.log, raw/judges-batch188-forminput.log,
raw/judges-batch188-pointersel.log, raw/judges-batch188-citations.log,
raw/judges-batch188-rg-help.log, raw/judges-batch188-rg-selftest.log,
raw/judges-batch188-wpt.log, raw/judges-batch188-wpt.json,
raw/judges-batch188-wpt.html, raw/run-batch188.log,
raw/probe-batch188.c/log, raw/run-batch188.py,
raw/gen-batch188.py, raw/gen-batch188b.py, raw/gen-batch188c.py,
raw/gen-batch188d.py, raw/mkgen-batch188.py,
raw/buildprobe-batch188.py, raw/gh-comment188.py.
raw/judges-batch188-<family>.log (24 prior-family re-runs).
"""

p.write_text(s.rstrip("\n") + "\n" + section)
print("README batch 188 appended")
