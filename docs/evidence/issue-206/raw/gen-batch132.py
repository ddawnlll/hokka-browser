#!/usr/bin/env python3
"""Generate batch-132 judge (op254 ungated both-dims natural bytes) from batch-131 judge.

Strategy (mirrors gen-batch131*.py):
- fixtures: titles page-totalbothb/chrome-totalbothb, srcs *254.png; cores
  pinned from probe-batch132.log (page 1374, chrome 1276, fused 2650 --
  title lengths identical to batch-131, probe-verified on current binary).
- header: full rewrite to batch 132 (op254 total both-dims natural bytes).
- add macro DOC_IMAGE_TOTAL_BOTH_NAT_BYTES 254u after 253; mark 253 predecessor.
Figure map for op254 by stage, probe-verified (sum over records with
nat_w!=0 && nat_h!=0 && dec_w!=0 && dec_h!=0 of nat_w*nat_h*4 over ALL records;
no failed/img_id terms): fresh (0,0); idx0 adopted 800 (230 pinned 800,
253 pinned 1); idx1 failed 900 (233 pinned 100); img0 836 (230 pinned 800,
233 pinned 36, 253 pinned 2 -- img_id separation); nat0x5 800 (249 pinned 800,
253 pinned 1 -- nat terms drop idx1, zero charge either way);
nat5x0 800 likewise; dec0x9 800 (249 pinned 900, 253 pinned 1 -- dec terms
drop idx1); dec3x0 800 likewise; idx0-failed 800 (failed toggle moves
nothing; idx1 drops behind dec_h 0; 233 pinned 800); chrome (800,64);
after reset (0,64); reload (0,64).
Separates from 230 at img0 (836 vs 800), from 233 at idx0-adopted (800 vs 0),
from 249 at dec0 (800 vs 900), from 253 on the charge (800 here vs 1 there).
"""
import pathlib

src = pathlib.Path("judges/multidoc/totalbothc_route_doc_test.c").read_text()
s = src

# --- fixtures / cores (cores unchanged: title lengths identical) ---
s = s.replace("totalbothc_route_doc_test.c", "totalbothb_route_doc_test.c")
s = s.replace("page-totalbothc", "page-totalbothb")
s = s.replace("chrome-totalbothc", "chrome-totalbothb")
s = s.replace("page253.png", "page254.png")
s = s.replace("page2-253.png", "page2-254.png")
s = s.replace("chrome253.png", "chrome254.png")
s = s.replace("probe-batch131.c/.log", "probe-batch132.c/.log")
s = s.replace("probe-batch131", "probe-batch132")
assert "1374" in s and "1276" in s and "2650" in s

# --- macro ---
s = s.replace(
"""// Batch-131 total both-dims image count (ungated).
#define DOC_IMAGE_TOTAL_BOTH_COUNT 253u""",
"""// Batch-131 total both-dims image count (ungated).
// (pinned predecessor in this judge).
#define DOC_IMAGE_TOTAL_BOTH_COUNT 253u

// Batch-132 total both-dims natural-image bytes (ungated).
#define DOC_IMAGE_TOTAL_BOTH_NAT_BYTES 254u""")

# --- header narrative: full rewrite ---
start = s.index("// ============================================================================")
end = s.index("#include <stdint.h>")
header = r'''// ============================================================================
// judges/multidoc/totalbothb_route_doc_test.c — the per-document
//            TOTAL both-dims NATURAL image BYTES resolve in the
//            named document (batch 132)
// ============================================================================
//
// WHY
//   #206 stage 1: every earlier batch routed a named-document read of
//   some per-document state, but the TOTAL both-dims natural image
//   BYTES (every record at nonzero natural AND decoded dims weighed
//   at natural dims) has no aggregate read on the batch-16 numeric
//   multiplex. Batches 90-131 filled the gated image-ledger matrix:
//   the adopted gate (img_id+nat, ops 194/209/212/213/230/231), the
//   failed gate (ops 211/214/215/216/217/232/233/234/235/236/237/241),
//   the failed-with-img_id family (ops 222-229/238-240/242), the
//   failed∩adopted intersection (ops 218-221), the with-img_id
//   family (ops 243-248: img_id-only, then img_id+decoded-dims, each
//   charging count/natural/decoded), the ungated totals (ops
//   249-253: natural bytes, decoded bytes, decoded count, natural
//   count, both-dims count) — but a host auditing image adoption
//   can weigh the adopted both-dims records at natural dims
//   (op 230 — an img_id-0 record falls out there while standing
//   here at 836 total — the img_id separation), weigh the
//   failed-with-img_id both-dims records at natural dims (op 228 —
//   an adopted not-failed record weighs here at once at 800 while
//   op 228 stands at 0 — the failed separation, inverted), weigh
//   the failed both-dims records at natural dims (op 233 — the
//   same adopted record weighs here at 800 while op 233 stands
//   at 0 — the failed separation, inverted), weigh ALL records
//   at natural dims (op 249 — the dec separation: a record at
//   dec_w 0 still weighs there at 900 total while falling here
//   to 800), count ALL records at both dims (op 253 — the
//   count/charge separation: the same stamps count 1 there
//   while weighing 800 here) and weigh the with-img_id records
//   at decoded dims under the img_id+dec gate (op 247 — a record
//   at nat_w 0 charges a zero term there while this drops it
//   outright — the nat separation) yet never how many natural
//   bytes the records standing at BOTH dims weigh under no gate
//   term, because op 230 demands an img_id, op 228 demands the
//   failed term and an img_id, op 233 demands the failed term,
//   op 249 drops the dec terms, op 253 counts records instead
//   of charging bytes, and op 247 demands an img_id and drops
//   the nat terms. The figure rides the batch-16 numeric
//   document-state multiplex as one new op (no new export, no
//   widening of any pinned op, no signature change), keyed by
//   nothing (arg1/arg2/arg_bytes unused — the op-92/op-190
//   precedent):
//       numeric op 254 -> the TOTAL both-dims natural image
//                         BYTES of the document `doc_id` names
//                         (records with nat_w, nat_h, dec_w and
//                         dec_h all nonzero, each charging
//                         nat_w*nat_h*4 — NO failed term, NO
//                         img_id term; the both-dims
//                         natural-bytes sum of the ungated
//                         family, exactly as batch-131 op 253
//                         twins batch-127 op 249 on the count
//                         inside the ungated family and op 254
//                         twins op 253 on the charge, and as
//                         ops 230/233 charge natural bytes on
//                         their both-dims gates)
//   Numeric op 254 is the next free slot after numeric op 253
//   (total both-dims image count, batch 131);
//   numeric ops 0-253 keep their exact semantics (pinned here
//   for ops
//   0/5/19/112/113/114/115/116/117/194/208/209/211/212/213/214/215/216/217/218/219/220/221/222/223/224/225/226/227/228/229/230/231/232/233/234/235/236/237/238/239/240/241/242/243/244/245/246/247/248/249/250/251/252/253).
//   The read is PURE (never a decode, restamp, format, or dirty
//   stamp — op 254 charges both-dims-nonzero records exactly
//   as ops 113/114/115/116 report them (the img_id/failed words
//   ops 112/117 report pin the separations); probe-verified): a
//   record at `img_id` 0 still weighs here while falling out of
//   ops 230/247 (the img_id separation pinned below), a record
//   at `nat_w` 0 falls here dropping the whole record (the nat
//   separation pinned below), a record at `dec_w` 0 falls here
//   while op 249 still weighs it (the dec separation pinned
//   below), and an adopted not-failed record weighs here at
//   once while ops 211/216/217/227/228/233 stand at 0 (the
//   failed separation, inverted, pinned below). No
//   `failed`/`img_id` term here: an adopted not-failed record
//   weighs at once at 800 (pinned below).
//   Lifecycle (probe-verified,
//   docs/evidence/issue-206/raw/probe-batch132.c/.log):
//   `hokka_image_set_meta_decoded` (routed image op 4) stamps
//   fresh records at load (img_id/nat/dec all 0, failed 0), so
//   op 254 answers 0 on a fresh load; a stamp/restamp moves it
//   in the stamped document only; `dom_reset` clears `images`
//   outright, so a closed document answers gated 0 and only an
//   explicit reload restamps fresh records in that document.
//
// WHAT
//   Loads disjoint fixtures side by side (page: p + two <img> —
//   two unadopted records; chrome: p + one <img> — one unadopted
//   record; probe-verified in raw/probe-batch132.c/.log), then
//   requires, from EITHER selection:
//   - fresh-load pin: no record stamped into yet, op 254 answers
//     0 in BOTH documents (op 211/217 words 0, failed words
//     0, image counts op 5 == 2/1), and op 19 fuses the two
//     cores exactly as pinned (page core op 208 == 1374, chrome
//     == 1276, fused 2650/1276);
//   - selection independence: each document's own title (text
//     op 0) names only itself; op 254 reads identically from
//     either selection;
//   - identity-overlap binding: routed image op 4 stamps page
//     idx 0 adopted not-failed nat 20x10 dec 5x8 (img 7) ->
//     op 254 page 800 at once (NO failed/img_id gate here; every
//     record at nonzero natural AND decoded dims weighed at
//     natural dims) while op 230 pinned 800 (pinned overlap —
//     a gated sum repeats it here and a failed-gated sum
//     repeats op 233's 0 here; the img_id/dec separations
//     below separate them) and op 211/216/217/227/228/233
//     pinned 0/0/0/0/0/0, op 253 pinned 1 (count/charge
//     separation);
//     chrome pinned at 0;
//   - gate-separation binding: page idx 1 failed nat 5x5
//     dec 3x7 (img 9) -> op 254 page 900 with
//     op 230 pinned at 900, op 233 pinned 100; idx 1 restamped
//     failed img 0 nat 9x1 dec 2x3 -> op 254 page 836 (the
//     img_id-0 record still weighs here at 36 — NO img_id
//     term; the adopted idx 0 stands at nat 20x10 dec 5x8)
//     with op 230 pinned 800 and op 247 pinned 800 — the
//     img_id separation; idx 1 restamped failed img 4 nat
//     0x5 dec 3x7 -> op 254 page 800 (idx 1 drops here by the
//     nat terms themselves, charging nothing either way; the
//     adopted idx 0 stands at both dims) with op 249 pinned
//     800 and op 253 pinned 1 — the nat separation rides the
//     gate here; nat 5x0 likewise; idx 1 restamped failed
//     nat 5x5 dec 0x9 -> op 254 page 800 (idx 1 drops here by
//     the dec terms themselves; the adopted idx 0 stands at
//     both dims) while op 249 pinned 900 — the dec
//     separation; dec 3x0 likewise;
//   - restamp-failed mirror: page idx 0 restamped to failed
//     (img 7 kept, nat 20x10 dec 5x8) -> op 254 page 800
//     (the failed toggle moves nothing here — NO failed term;
//     idx 0 stands at both dims, idx 1 drops behind dec_h 0)
//     with op 211 pinned 2 and op 227/232/233 pinned 1/1/800
//     (pinned overlap);
//   - chrome mirror + out-of-range refusal + pure-read control:
//     chrome idx 0 stamped failed nat 4x4 dec 2x6 (img 11) ->
//     op 254 chrome 64, page pinned exactly at 800; an
//     out-of-range stamp (idx 99) moves nothing; from EITHER
//     selection both documents answer their standing figures
//     (page 800, chrome 64); repeated reads (and a far-arg read)
//     move no image/node count, no accounted byte (op 19 both
//     selections + op 208 both documents), and no out_buf byte
//     (text op 50);
//   - reset pin: the routed lifecycle reset closes the NAMED
//     document only — op 254 falls to 0 there (the image records
//     cleared), chrome pins exactly at 64 (op 254); a reload
//     restamps only that document (fresh unadopted records: ops
//     211 and op 237 back to 0, chrome pinned);
//   - legacy pin: numeric ops 5/19/112/113/114/115/116/117/194/
//     208/209/211/212/213/214/215/216/217/218/219/220/221/222/223/224/225/226/227/228/229/230/231/232/233/234/235/236/237/238/239/240/241/242/243/244/245/246/247/248/249/250/251/252/253/254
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

pathlib.Path("judges/multidoc/totalbothb_route_doc_test.c").write_text(s)
print("base written", len(s))
