#!/usr/bin/env python3
"""Generate batch-131 judge (op253 ungated both-dims count) from batch-130 judge.

Strategy (mirrors gen-batch130*.py):
- fixtures: titles page-totalbothc/chrome-totalbothc, srcs *253.png; same
  lengths as batch-130 titles (page-totalnatc -> page-totalbothc is +1 char,
  prose numbers updated by probe; cores pinned from probe-batch131.log
  recomputed for the 253 fixtures: page 1374, chrome 1276, fused 2650 --
  verified by the probe run on the same binary; judge asserts these).
- header: full rewrite to batch 131 (op253 total both-dims count).
- add macro DOC_IMAGE_TOTAL_BOTH_COUNT 253u after 252; mark 252 predecessor.
- in-body: extend fresh-leg op252 check with op253==0; insert NEW op-253 twin
  checks immediately after each batch-130 op-252 standing check with probe
  figures; leg-8 twins (snapshot consts, unknown-doc, far-arg, mutate-nothing).
Figure map (page, chrome) for op253 by stage, probe-verified (count of records
with nat_w!=0 && nat_h!=0 && dec_w!=0 && dec_h!=0 over ALL records; no
failed/img_id terms): fresh (0,0); idx0 adopted 1; idx1 failed 2; img0 2
(213 pinned 1, 227 pinned 0 -- img_id separation from the adopted/
failed-with-img_id both-dims gates); nat0x5 1 (251 pinned 2, 252 pinned 1 --
nat separation); nat5x0 1 likewise; dec0x9 1 (251 pinned 1, 252 pinned 2 --
dec separation); dec3x0 1 likewise; idx0-failed 1 (failed toggle moves
nothing; idx 1 drops behind dec_h 0; 232 pinned 1); chrome (1,1);
after reset (0,1); reload (0,1).
Separates from 213 at img0 (2 vs 1), from 227 at img0 (2 vs 0), from 251 at
nat0 (1 vs 2), from 252 at dec0 (1 vs 2).
"""
import pathlib

src = pathlib.Path("judges/multidoc/totalnatc_route_doc_test.c").read_text()
s = src

# --- fixtures / cores ---
s = s.replace("totalnatc_route_doc_test.c", "totalbothc_route_doc_test.c")
s = s.replace("page-totalnatc", "page-totalbothc")
s = s.replace("chrome-totalnatc", "chrome-totalbothc")
s = s.replace("page252.png", "page253.png")
s = s.replace("page2-252.png", "page2-253.png")
s = s.replace("chrome252.png", "chrome253.png")
s = s.replace("probe-batch130.c/.log", "probe-batch131.c/.log")
s = s.replace("probe-batch130", "probe-batch131")
s = s.replace("(batch 130)", "(batch 131)")
s = s.replace("1373", "1374").replace("1275", "1276").replace("2648", "2650")
assert "1374" in s and "1276" in s and "2650" in s

# --- macro ---
s = s.replace(
"""// Batch-130 total natural-image count (ungated).
#define DOC_IMAGE_TOTAL_NAT_COUNT 252u""",
"""// Batch-130 total natural-image count (ungated).
// (pinned predecessor in this judge).
#define DOC_IMAGE_TOTAL_NAT_COUNT 252u

// Batch-131 total both-dims image count (ungated).
#define DOC_IMAGE_TOTAL_BOTH_COUNT 253u""")

# --- header narrative: full rewrite ---
start = s.index("// ============================================================================")
end = s.index("#include <stdint.h>")
header = r'''// ============================================================================
// judges/multidoc/totalbothc_route_doc_test.c — the per-document
//            TOTAL both-dims image COUNT resolve in the named
//            document (batch 131)
// ============================================================================
//
// WHY
//   #206 stage 1: every earlier batch routed a named-document read of
//   some per-document state, but the TOTAL both-dims image COUNT
//   (every record at nonzero natural AND decoded dims) has no
//   aggregate read on the batch-16 numeric multiplex. Batches
//   90-130 filled the gated image-ledger matrix: the adopted gate
//   (img_id+nat, ops 194/209/212/213/230/231), the failed gate
//   (ops 211/214/215/216/217/232/233/234/235/236/237/241), the
//   failed-with-img_id family (ops 222-229/238-240/242), the
//   failed∩adopted intersection (ops 218-221), the with-img_id
//   family (ops 243-248: img_id-only, then img_id+decoded-dims,
//   each charging count/natural/decoded), the ungated totals
//   (ops 249-252: natural bytes, decoded bytes, decoded count,
//   natural count) — but a host auditing image adoption can count
//   the adopted both-dims records (op 213 — an img_id-0 record
//   falls out there while standing here at 2 total — the img_id
//   separation), count the failed-with-img_id both-dims records
//   (op 227 — the same img_id-0 record stands here at 2 while
//   op 227 stands at 0 — the img_id separation, inverted),
//   count ALL records at decoded dims (op 251 — the nat
//   separation: a record at nat_w 0 still counts there at 2
//   while falling here to 1), count ALL records at natural dims
//   (op 252 — the dec separation: a record at dec_w 0 still
//   counts there at 2 while falling here to 1) and weigh ALL
//   records at natural/decoded dims (ops 249/250 — the
//   count/charge separation: the same stamps weigh 900/160
//   there while counting 1 here) yet never how many records
//   stand at BOTH dims under no gate term, because op 213
//   demands an img_id, op 227 demands the failed term and an
//   img_id, op 251 drops the nat terms, op 252 drops the dec
//   terms, and ops 249/250 charge bytes instead of counting.
//   The figure rides the batch-16 numeric
//   document-state multiplex as one new op (no new export, no
//   widening of any pinned op, no signature change), keyed by
//   nothing (arg1/arg2/arg_bytes unused — the op-92/op-190
//   precedent):
//       numeric op 253 -> the TOTAL both-dims image COUNT of the
//                         document `doc_id` names (every record
//                         with nat_w, nat_h, dec_w and dec_h
//                         all nonzero — NO failed term, NO
//                         img_id term; the both-dims count of
//                         the ungated family, exactly as
//                         batch-130 op 252 twins batch-127
//                         op 249 on the count inside the
//                         ungated family and op 251 twins
//                         op 250, and as op 213/227 twin
//                         their gates on the both dims)
//   Numeric op 253 is the next free slot after numeric op 252
//   (total natural-image count, batch 130);
//   numeric ops 0-252 keep their exact semantics (pinned here
//   for ops
//   0/5/19/112/113/114/115/116/117/194/208/209/211/212/213/214/215/216/217/218/219/220/221/222/223/224/225/226/227/228/229/230/231/232/233/234/235/236/237/238/239/240/241/242/243/244/245/246/247/248/249/250/251/252).
//   The read is PURE (never a decode, restamp, format, or dirty
//   stamp — op 253 counts both-dims-nonzero records exactly
//   as ops 113/114/115/116 report them (the img_id/failed words
//   ops 112/117 report pin the separations); probe-verified): a
//   record at `img_id` 0 still counts here while falling out of
//   ops 213/227 (the img_id separation pinned below), a record
//   at `nat_w` 0 falls here while op 251 still counts it (the
//   nat separation pinned below), a record at `dec_w` 0 falls
//   here while op 252 still counts it (the dec separation
//   pinned below), and an adopted not-failed record counts here
//   at once while ops 211/216/217/227 stand at 0 (the failed
//   separation, inverted, pinned below). No `failed`/`img_id`
//   term here: an adopted not-failed record counts at once at
//   1 (pinned below).
//   Lifecycle (probe-verified,
//   docs/evidence/issue-206/raw/probe-batch131.c/.log):
//   `hokka_image_set_meta_decoded` (routed image op 4) stamps
//   fresh records at load (img_id/nat/dec all 0, failed 0), so
//   op 253 answers 0 on a fresh load; a stamp/restamp moves it
//   in the stamped document only; `dom_reset` clears `images`
//   outright, so a closed document answers gated 0 and only an
//   explicit reload restamps fresh records in that document.
//
// WHAT
//   Loads disjoint fixtures side by side (page: p + two <img> —
//   two unadopted records; chrome: p + one <img> — one unadopted
//   record; probe-verified in raw/probe-batch131.c/.log), then
//   requires, from EITHER selection:
//   - fresh-load pin: no record stamped into yet, op 253 answers
//     0 in BOTH documents (op 211/217 words 0, failed words
//     0, image counts op 5 == 2/1), and op 19 fuses the two
//     cores exactly as pinned (page core op 208 == 1374, chrome
//     == 1276, fused 2650/1276);
//   - selection independence: each document's own title (text
//     op 0) names only itself; op 253 reads identically from
//     either selection;
//   - identity-overlap binding: routed image op 4 stamps page
//     idx 0 adopted not-failed nat 20x10 dec 5x8 (img 7) ->
//     op 253 page 1 at once (NO failed/img_id gate here; every
//     record at nonzero natural AND decoded dims) while
//     op 213 pinned 1 (pinned overlap —
//     a gated count repeats it here and a failed-gated count
//     repeats op 227's 0 here; the img_id/nat/dec separations
//     below separate them) and op 211/216/217/227 pinned
//     0/0/0/0;
//     chrome pinned at 0;
//   - gate-separation binding: page idx 1 failed nat 5x5
//     dec 3x7 (img 9) -> op 253 page 2 with
//     op 213 pinned at 2; idx 1 restamped failed
//     img 0 nat 9x1 dec 2x3 -> op 253 page 2 (the img_id-0
//     record still counts here — NO img_id term; the adopted
//     idx 0 stands at nat 20x10 dec 5x8) with
//     op 213 pinned 1 and op 227 pinned 0 — the
//     img_id separation; idx 1 restamped failed img 4 nat
//     0x5 dec 3x7 -> op 253 page 1 (idx 1 drops here by the
//     nat terms themselves; the adopted idx 0 stands at both
//     dims) with op 251 pinned 2 and op 252 pinned 1 —
//     the nat separation rides the gate here; nat 5x0
//     likewise; idx 1 restamped failed nat 5x5 dec 0x9 ->
//     op 253 page 1 (idx 1 drops here by the dec terms
//     themselves; the adopted idx 0 stands at both dims)
//     while op 252 pinned 2 — the dec separation;
//     dec 3x0 likewise;
//   - restamp-failed mirror: page idx 0 restamped to failed
//     (img 7 kept, nat 20x10 dec 5x8) -> op 253 page 1
//     (the failed toggle moves nothing here — NO failed term;
//     idx 0 stands at both dims, idx 1 drops behind dec_h 0)
//     with op 211 pinned 2 and op 227/232 pinned 1/1;
//   - chrome mirror + out-of-range refusal + pure-read control:
//     chrome idx 0 stamped failed nat 4x4 dec 2x6 (img 11) ->
//     op 253 chrome 1, page pinned exactly at 1; an
//     out-of-range stamp (idx 99) moves nothing; from EITHER
//     selection both documents answer their standing figures
//     (page 1, chrome 1); repeated reads (and a far-arg read)
//     move no image/node count, no accounted byte (op 19 both
//     selections + op 208 both documents), and no out_buf byte
//     (text op 50);
//   - reset pin: the routed lifecycle reset closes the NAMED
//     document only — op 253 falls to 0 there (the image records
//     cleared), chrome pins exactly at 1 (op 253); a reload
//     restamps only that document (fresh unadopted records: ops
//     211 and op 237 back to 0, chrome pinned);
//   - legacy pin: numeric ops 5/19/112/113/114/115/116/117/194/
//     208/209/211/212/213/214/215/216/217/218/219/220/221/222/223/224/225/226/227/228/229/230/231/232/233/234/235/236/237/238/239/240/241/242/243/244/245/246/247/248/249/250/251/252/253
//     and text op 0 stand untouched; op 19 decomposes on the
//     final standing figures (page selection: op19 = op208(page)
//     + op208(chrome), no tabs registered in this judge; chrome
//     selection: op19 = op208(chrome)) and the selection-bound
//     `hokka_ledger_total_bytes` keeps exactly those fused
//     semantics under each selection (pinned); unknown doc_id /
//     unknown op (999) answer 0 and mutate nothing;
//     arg1/arg2/arg_bytes are IGNORED (far-out-of-range args
//     still answer the standing figures); no `__hk_*` prim
//     exposes `hokka_doc_state_op` (grep-verified in
//     host/js_prims.c, #19).
//
// WHERE
//   `make multidoc-test` ──builds/runs──▶ this test ──▶ core exports
//
// INVARIANTS
//   - Judge and implementation change in separate commits [M:I10].
//   - Exit 0 = PASS; every failed check prints one line and exits 1.
//
// MONOGRAPH   [M:I10] [M:I9] [M:I1] [M:Y8] [M:HOKKA_LEDGER] [M:M1c]
// ============================================================================
'''
s = s[:start] + header + s[end:]

pathlib.Path("judges/multidoc/totalbothc_route_doc_test.c").write_text(s)
print("base written", len(s))
