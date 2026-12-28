#!/usr/bin/env python3
"""Generate batch-130 judge (op252 ungated natural count) from batch-129 judge.

Strategy (mirrors gen-batch129*.py):
- fixtures: titles page-totalnatc/chrome-totalnatc, srcs *252.png; cores stay
  1373/1275 (title byte length preserved), fused 2648.
- header: full rewrite to batch-130 (op252 total natural count).
- add macro DOC_IMAGE_TOTAL_NAT_COUNT 252u after 251; mark 251 predecessor.
- in-body: extend fresh-leg op251 check with op252==0; insert NEW op-252 twin
  checks immediately after each batch-129 op-251 standing check with probe
  figures; leg-8 twins (snapshot consts, unknown-doc, far-arg, mutate-nothing).
Figure map (page, chrome) for op252 by stage, probe-verified (count of records
with nat_w!=0 && nat_h!=0 over ALL records; no failed/img_id/dec terms):
  fresh (0,0); idx0 adopted 1; idx1 failed 2; img0 2 (209 pinned 1, 217 pinned 1);
  nat0x5 1 (249 pinned 800, 251 pinned 2); nat5x0 1 likewise; dec0x9 2 (251 pinned 1,
  249 pinned 900 - dec separation); dec3x0 2 likewise; idx0-failed 2 (failed toggle
  moves nothing; both records stand at nonzero natural dims, 225 pinned 900);
  chrome (2,1); after reset (0,1); reload (0,1).
Separates from 209 at img0 (2 vs 1), from 217 when not-failed (1 vs 0),
from 249 at nat0 (1 here vs 800 charge there), from 251 at dec0 (2 vs 1).
"""
import pathlib

src = pathlib.Path("judges/multidoc/totaldecc_route_doc_test.c").read_text()
s = src

# --- fixtures / cores ---
s = s.replace("totaldecc_route_doc_test.c", "totalnatc_route_doc_test.c")
s = s.replace("page-totaldecc", "page-totalnatc")
s = s.replace("chrome-totaldecc", "chrome-totalnatc")
s = s.replace("page251.png", "page252.png")
s = s.replace("page2-251.png", "page2-252.png")
s = s.replace("chrome251.png", "chrome252.png")
s = s.replace("probe-batch129.c/.log", "probe-batch130.c/.log")
s = s.replace("probe-batch129", "probe-batch130")
s = s.replace("(batch 129)", "(batch 130)")
assert "1373" in s and "1275" in s and "2648" in s

# --- macro ---
s = s.replace(
"""// Batch-129 total decoded-image count (ungated).
#define DOC_IMAGE_TOTAL_DEC_COUNT 251u""",
"""// Batch-129 total decoded-image count (ungated).
// (pinned predecessor in this judge).
#define DOC_IMAGE_TOTAL_DEC_COUNT 251u

// Batch-130 total natural-image count (ungated).
#define DOC_IMAGE_TOTAL_NAT_COUNT 252u""")

# --- header narrative: full rewrite ---
start = s.index("// ============================================================================")
end = s.index("#include <stdint.h>")
header = r'''// ============================================================================
// judges/multidoc/totalnatc_route_doc_test.c — the per-document
//            TOTAL natural-image COUNT resolve in the named
//            document (batch 130)
// ============================================================================
//
// WHY
//   #206 stage 1: every earlier batch routed a named-document read of
//   some per-document state, but the TOTAL natural-image COUNT
//   (every record at nonzero natural dims) has no aggregate read on
//   the batch-16 numeric multiplex. Batches 90-129 filled the gated
//   image-ledger matrix: the adopted gate (img_id+nat, ops
//   194/209/212/213/230/231), the failed gate (ops
//   211/214/215/216/217/232/233/234/235/236/237/241), the
//   failed-with-img_id family (ops 222-229/238-240/242), the
//   failed∩adopted intersection (ops 218-221), the with-img_id
//   family (ops 243-248: img_id-only, then img_id+decoded-dims,
//   each charging count/natural/decoded), the ungated totals (ops
//   249-251: natural bytes, decoded bytes, decoded count) — but a
//   host auditing image adoption can count the adopted natural
//   records (op 209 — an img_id-0 record falls out there while
//   standing here at 1 — the img_id separation), count the failed
//   natural records (op 217 — an adopted not-failed record stands
//   here at 1 while op 217 stands at 0 — the failed separation,
//   inverted), weigh ALL records at natural dims (op 249 — the
//   count/charge separation: the same stamps weigh 900 there
//   while counting 2 here) and count ALL records at decoded dims
//   (op 251 — the nat separation: a record at dec_w 0 still
//   counts here at 2 while falling out of op 251 to 1; a record
//   at nat_w 0 falls here to 1 while op 251 stands at 2 — the
//   twin separation) yet never how many records stand at natural
//   dims under no gate term, because op 209 demands an img_id,
//   op 217 demands the failed term, op 249 charges bytes instead
//   of counting, and op 251 counts decoded dims instead of
//   natural dims.
//   The figure rides the batch-16 numeric
//   document-state multiplex as one new op (no new export, no
//   widening of any pinned op, no signature change), keyed by
//   nothing (arg1/arg2/arg_bytes unused — the op-92/op-190
//   precedent):
//       numeric op 252 -> the TOTAL natural-image COUNT of the
//                         document `doc_id` names (every record
//                         with nat_w and nat_h both nonzero —
//                         NO failed term, NO img_id term, NO
//                         dec-nonzero terms; the count twin of
//                         op 249's ungated natural total,
//                         exactly as batch-129 op 251 twins
//                         batch-128 op 250 on the count inside
//                         the ungated family, and as op 243
//                         twins op 209 on the gate)
//   Numeric op 252 is the next free slot after numeric op 251
//   (total decoded-image count, batch 129);
//   numeric ops 0-251 keep their exact semantics (pinned here
//   for ops
//   0/5/19/112/113/114/115/116/117/194/208/209/211/212/213/214/215/216/217/218/219/220/221/222/223/224/225/226/227/228/229/230/231/232/233/234/235/236/237/238/239/240/241/242/243/244/245/246/247/248/249/250/251).
//   The read is PURE (never a decode, restamp, format, or dirty
//   stamp — op 252 counts nat_w/nat_h-nonzero records exactly
//   as ops 113/114 report them (the img_id/dec/failed words
//   ops 112/115/116/117 report pin the separations);
//   probe-verified): a record at `img_id` 0 still counts here
//   while falling out of op 209 (the img_id separation pinned
//   below), a record at `dec_w` 0 still counts here while
//   falling out of op 251 (the dec separation pinned below),
//   and an adopted not-failed record counts here at once while
//   op 217 stands at 0 (the failed separation, inverted, pinned
//   below). No `failed`/`img_id` term here: an adopted
//   not-failed record counts at once at 1 (pinned below).
//   Lifecycle (probe-verified,
//   docs/evidence/issue-206/raw/probe-batch130.c/.log):
//   `hokka_image_set_meta_decoded` (routed image op 4) stamps
//   fresh records at load (img_id/nat/dec all 0, failed 0), so
//   op 252 answers 0 on a fresh load; a stamp/restamp moves it
//   in the stamped document only; `dom_reset` clears `images`
//   outright, so a closed document answers gated 0 and only an
//   explicit reload restamps fresh records in that document.
//
// WHAT
//   Loads disjoint fixtures side by side (page: p + two <img> —
//   two unadopted records; chrome: p + one <img> — one unadopted
//   record; probe-verified in raw/probe-batch130.c/.log), then
//   requires, from EITHER selection:
//   - fresh-load pin: no record stamped into yet, op 252 answers
//     0 in BOTH documents (op 211/217 words 0, failed words
//     0, image counts op 5 == 2/1), and op 19 fuses the two
//     cores exactly as pinned (page core op 208 == 1373, chrome
//     == 1275, fused 2648/1275);
//   - selection independence: each document's own title (text
//     op 0) names only itself; op 252 reads identically from
//     either selection;
//   - identity-overlap binding: routed image op 4 stamps page
//     idx 0 adopted not-failed nat 20x10 dec 5x8 (img 7) ->
//     op 252 page 1 at once (NO failed/img_id gate here; every
//     record at nonzero natural dims) while
//     op 209/243 pinned 1/1 (pinned overlap —
//     a gated count repeats them here and a failed-gated count
//     repeats op 217's 0 here; the img_id/dec separations below
//     separate them) and op 211/217 pinned 0/0;
//     chrome pinned at 0;
//   - gate-separation binding: page idx 1 failed nat 5x5
//     dec 3x7 (img 9) -> op 252 page 2 with
//     op 209/243 pinned at 2/2; idx 1 restamped failed
//     img 0 nat 9x1 dec 2x3 -> op 252 page 2 (the img_id-0
//     record still counts here — NO img_id term; the adopted
//     idx 0 stands at nat 20x10) with
//     op 209/243 pinned 1/1 and op 217 pinned 1 — the
//     img_id separation; idx 1 restamped failed img 4 nat
//     0x5 dec 3x7 -> op 252 page 1 (idx 1 drops here by the
//     nat terms themselves; the adopted idx 0 stands at nat
//     20x10) with op 209 pinned 1 and op 251 pinned 2 —
//     the nat separation rides the gate here; nat 5x0
//     likewise; idx 1 restamped failed nat 5x5 dec 0x9 ->
//     op 252 page 2 (idx 1 still counts here — NO dec-nonzero
//     terms; both records stand at nonzero natural dims)
//     while op 251 pinned 1 — the dec separation;
//     dec 3x0 likewise;
//   - restamp-failed mirror: page idx 0 restamped to failed
//     (img 7 kept, nat 20x10 dec 5x8) -> op 252 page 2
//     (the failed toggle moves nothing here — NO failed term;
//     both records stand at nonzero natural dims: idx 0 at
//     nat 20x10, idx 1 at nat 5x5 behind dec_h 0)
//     with op 211 pinned 2;
//   - chrome mirror + out-of-range refusal + pure-read control:
//     chrome idx 0 stamped failed nat 4x4 dec 2x6 (img 11) ->
//     op 252 chrome 1, page pinned exactly at 2; an
//     out-of-range stamp (idx 99) moves nothing; from EITHER
//     selection both documents answer their standing figures
//     (page 2, chrome 1); repeated reads (and a far-arg read)
//     move no image/node count, no accounted byte (op 19 both
//     selections + op 208 both documents), and no out_buf byte
//     (text op 50);
//   - reset pin: the routed lifecycle reset closes the NAMED
//     document only — op 252 falls to 0 there (the image records
//     cleared), chrome pins exactly at 1 (op 252); a reload
//     restamps only that document (fresh unadopted records: ops
//     211 and op 237 back to 0, chrome pinned);
//   - legacy pin: numeric ops 5/19/112/113/114/115/116/117/194/
//     208/209/211/212/213/214/215/216/217/218/219/220/221/222/223/224/225/226/227/228/229/230/231/232/233/234/235/236/237/238/239/240/241/242/243/244/245/246/247/248/249/250/251/252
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

out = pathlib.Path("judges/multidoc/totalnatc_route_doc_test.c")
out.write_text(s)
print(f"wrote {out} lines={s.count(chr(10))+1}")
