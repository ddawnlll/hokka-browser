#!/usr/bin/env python3
"""Generate batch-129 judge (op251 ungated decoded count) from batch-128 judge.

Strategy (mirrors gen-batch128*.py):
- fixtures: titles page-totaldecc/chrome-totaldecc, srcs *251.png; cores stay
  1373/1275 (title byte length preserved), fused 2648.
- header: full rewrite to batch-129 (op251 total decoded count).
- add macro DOC_IMAGE_TOTAL_DEC_COUNT 251u after 250; mark 250 predecessor.
- in-body: extend fresh-leg op250 check with op251==0; insert NEW op-251 twin
  checks immediately after each batch-128 op-250 standing check with probe
  figures; leg-8 twins (snapshot consts, unknown-doc, far-arg, mutate-nothing).
Figure map (page, chrome) for op251 by stage, probe-verified (count of records
with dec_w!=0 && dec_h!=0 over ALL records; no failed/img_id/nat terms):
  fresh (0,0); idx0 adopted 1; idx1 failed 2; img0 2 (246 pinned 1, 216 pinned 1);
  nat0x5 2 (246 also 2, 213 pinned 1); nat5x0 2 likewise; dec0x9 1 (idx1 drops
  here, 246 also 1, 249 pinned 900); dec3x0 1 likewise; idx0-failed 1 (failed
  toggle moves nothing; idx1 stands dec3x0 dropped, 246 pinned 1); chrome (1,1);
  after reset (0,1); reload (0,1).
Separates from 246 at img0 (2 vs 1), from 213 at nat0 (2 vs 1), from 216 when
not-failed (1 vs 0), from 5 at dec0 (1 vs 2).
"""
import pathlib

src = pathlib.Path("judges/multidoc/totaldecb_route_doc_test.c").read_text()
s = src

# --- fixtures / cores ---
s = s.replace("totaldecb_route_doc_test.c", "totaldecc_route_doc_test.c")
s = s.replace("page-totaldecb", "page-totaldecc")
s = s.replace("chrome-totaldecb", "chrome-totaldecc")
s = s.replace("page250.png", "page251.png")
s = s.replace("page2-250.png", "page2-251.png")
s = s.replace("chrome250.png", "chrome251.png")
s = s.replace("probe-batch128.c/.log", "probe-batch129.c/.log")
s = s.replace("probe-batch128", "probe-batch129")
s = s.replace("(batch 128)", "(batch 129)")
# cores 1373/1275 already correct for the equal-length titles; assert:
assert "1373" in s and "1275" in s and "2648" in s

# --- macro ---
s = s.replace(
"""// Batch-128 total decoded-image bytes (ungated).
#define DOC_IMAGE_TOTAL_DEC_BYTES 250u""",
"""// Batch-128 total decoded-image bytes (ungated).
// (pinned predecessor in this judge).
#define DOC_IMAGE_TOTAL_DEC_BYTES 250u

// Batch-129 total decoded-image count (ungated).
#define DOC_IMAGE_TOTAL_DEC_COUNT 251u""")

# --- header narrative: full rewrite ---
start = s.index("// ============================================================================")
end = s.index("#include <stdint.h>")
header = r'''// ============================================================================
// judges/multidoc/totaldecc_route_doc_test.c — the per-document
//            TOTAL decoded-image COUNT resolve in the named
//            document (batch 129)
// ============================================================================
//
// WHY
//   #206 stage 1: every earlier batch routed a named-document read of
//   some per-document state, but the TOTAL decoded-image COUNT
//   (every record at nonzero decoded dims) has no aggregate read on
//   the batch-16 numeric multiplex. Batches 90-128 filled the gated
//   image-ledger matrix: the adopted gate (img_id+nat, ops
//   194/209/212/213/230/231), the failed gate (ops
//   211/214/215/216/217/232/233/234/235/236/237/241), the
//   failed-with-img_id family (ops 222-229/238-240/242), the
//   failed∩adopted intersection (ops 218-221), the with-img_id
//   family (ops 243-248: img_id-only, then img_id+decoded-dims,
//   each charging count/natural/decoded), the ungated natural
//   total (op 249) and the ungated decoded total (op 250) — but a
//   host auditing image adoption can count the adopted decoded
//   records (op 213 — an img_id-0 record falls out there while
//   standing here at 1 — the img_id separation), count the
//   failed decoded records (op 216 — an adopted not-failed record
//   stands here at 1 while op 216 stands at 0 — the failed
//   separation, inverted), count the with-img_id decoded records
//   (op 246 — the same img_id separation: 1 there while 2 here),
//   weigh ALL records at decoded dims (op 250 — the count/charge
//   separation: the same stamps weigh 244 there while counting 2
//   here) and weigh ALL records at natural dims (op 249 — the
//   charge separation: the same stamps weigh 900 there while
//   counting 2 here) yet never how many records stand at decoded
//   dims under no gate term, because op 213 demands an img_id
//   and both natural dims, op 216 demands the failed term, op
//   246 demands an img_id, and ops 249/250 charge bytes instead
//   of counting.
//   The figure rides the batch-16 numeric
//   document-state multiplex as one new op (no new export, no
//   widening of any pinned op, no signature change), keyed by
//   nothing (arg1/arg2/arg_bytes unused — the op-92/op-190
//   precedent):
//       numeric op 251 -> the TOTAL decoded-image COUNT of the
//                         document `doc_id` names (every record
//                         with dec_w and dec_h both nonzero —
//                         NO failed term, NO img_id term, NO
//                         nat-nonzero terms; the count twin of
//                         op 250's ungated decoded total,
//                         exactly as batch-124 op 246 twins
//                         batch-92 op 213 on the img_id term
//                         inside the decoded family, and as
//                         op 243 twins op 209 on the gate)
//   Numeric op 251 is the next free slot after numeric op 250
//   (total decoded-image bytes, batch 128);
//   numeric ops 0-250 keep their exact semantics (pinned here
//   for ops
//   0/5/19/112/113/114/115/116/117/194/208/209/211/212/213/214/215/216/217/218/219/220/221/222/223/224/225/226/227/228/229/230/231/232/233/234/235/236/237/238/239/240/241/242/243/244/245/246/247/248/249/250).
//   The read is PURE (never a decode, restamp, format, or dirty
//   stamp — op 251 counts dec_w/dec_h-nonzero records exactly
//   as ops 115/116 report them (the img_id/nat/failed words
//   ops 112/113/114/117 report pin the separations);
//   probe-verified): a record at `img_id` 0 still counts here
//   while falling out of ops 213/246 (the img_id separation
//   pinned below), a record at `nat_w` 0 still counts here
//   while falling out of op 213 (the nat separation pinned
//   below), and an adopted not-failed record counts here at
//   once while op 216 stands at 0 (the failed separation,
//   inverted, pinned below). No `failed`/`img_id` term here:
//   an adopted not-failed record counts at once at 1
//   (pinned below).
//   Lifecycle (probe-verified,
//   docs/evidence/issue-206/raw/probe-batch129.c/.log):
//   `hokka_image_set_meta_decoded` (routed image op 4) stamps
//   fresh records at load (img_id/nat/dec all 0, failed 0), so
//   op 251 answers 0 on a fresh load; a stamp/restamp moves it
//   in the stamped document only; `dom_reset` clears `images`
//   outright, so a closed document answers gated 0 and only an
//   explicit reload restamps fresh records in that document.
//
// WHAT
//   Loads disjoint fixtures side by side (page: p + two <img> —
//   two unadopted records; chrome: p + one <img> — one unadopted
//   record; probe-verified in raw/probe-batch129.c/.log), then
//   requires, from EITHER selection:
//   - fresh-load pin: no record stamped into yet, op 251 answers
//     0 in BOTH documents (op 211/216 words 0, failed words
//     0, image counts op 5 == 2/1), and op 19 fuses the two
//     cores exactly as pinned (page core op 208 == 1373, chrome
//     == 1275, fused 2648/1275);
//   - selection independence: each document's own title (text
//     op 0) names only itself; op 251 reads identically from
//     either selection;
//   - identity-overlap binding: routed image op 4 stamps page
//     idx 0 adopted not-failed nat 20x10 dec 5x8 (img 7) ->
//     op 251 page 1 at once (NO failed/img_id gate here; every
//     record at nonzero decoded dims) while
//     op 213/246 pinned 1/1 (pinned overlap —
//     a gated count repeats them here and a failed-gated count
//     repeats op 216's 0 here; the img_id/nat separations below
//     separate them) and op 211/216 pinned 0/0;
//     chrome pinned at 0;
//   - gate-separation binding: page idx 1 failed nat 5x5
//     dec 3x7 (img 9) -> op 251 page 2 with
//     op 213/246 pinned at 2/2; idx 1 restamped failed
//     img 0 nat 9x1 dec 2x3 -> op 251 page 2 (the img_id-0
//     record still counts here — NO img_id term; the adopted
//     idx 0 stands at dec 5x8) with
//     op 213/246 pinned 1/1 and op 216 pinned 1 — the
//     img_id separation; idx 1 restamped failed img 4 nat
//     0x5 dec 3x7 -> op 251 page 2 (idx 1 counts here — NO
//     nat-nonzero terms; the adopted idx 0 stands at dec 5x8)
//     with op 213 pinned 1 and op 246 pinned 2 —
//     the nat separation; nat 5x0 likewise;
//     idx 1 restamped failed nat 5x5 dec 0x9 -> op 251 page
//     1 (idx 1 drops here by the dec terms themselves; the
//     adopted idx 0 stands at dec 5x8 — the dec separation
//     rides the gate here) while op 249 pinned 900;
//     dec 3x0 likewise;
//   - restamp-failed mirror: page idx 0 restamped to failed
//     (img 7 kept, nat 20x10 dec 5x8) -> op 251 page 1
//     (the failed toggle moves nothing here — NO failed term;
//     idx 0 counts at dec 5x8, idx 1 stands at
//     dec 3x0 and drops here)
//     with op 211 pinned 2;
//   - chrome mirror + out-of-range refusal + pure-read control:
//     chrome idx 0 stamped failed nat 4x4 dec 2x6 (img 11) ->
//     op 251 chrome 1, page pinned exactly at 1; an
//     out-of-range stamp (idx 99) moves nothing; from EITHER
//     selection both documents answer their standing figures
//     (page 1, chrome 1); repeated reads (and a far-arg read)
//     move no image/node count, no accounted byte (op 19 both
//     selections + op 208 both documents), and no out_buf byte
//     (text op 50);
//   - reset pin: the routed lifecycle reset closes the NAMED
//     document only — op 251 falls to 0 there (the image records
//     cleared), chrome pins exactly at 1 (op 251); a reload
//     restamps only that document (fresh unadopted records: ops
//     211 and op 237 back to 0, chrome pinned);
//   - legacy pin: numeric ops 5/19/112/113/114/115/116/117/194/
//     208/209/211/212/213/214/215/216/217/218/219/220/221/222/223/224/225/226/227/228/229/230/231/232/233/234/235/236/237/238/239/240/241/242/243/244/245/246/247/248/249/250/251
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

out = pathlib.Path("judges/multidoc/totaldecc_route_doc_test.c")
out.write_text(s)
print(f"wrote {out} lines={s.count(chr(10))+1}")
