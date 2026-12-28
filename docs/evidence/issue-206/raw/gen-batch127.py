#!/usr/bin/env python3
"""Generate batch-127 judge (op249 ungated natural bytes) from batch-126 judge.

Strategy (mirrors gen-batch126*.py):
- fixtures/cores: titles page-totalnatb/chrome-totalnatb, cores 1373/1275, fused 2648.
- header: full rewrite to batch-127 (op249 total natural bytes).
- add macro DOC_IMAGE_TOTAL_NAT_BYTES 249u after 248.
- in-body: extend the fresh-leg op248 check with op249==0; insert NEW twin
  checks immediately after each batch-126 op-248 standing check with probe
  figures; leg-8 snapshot/unknown/far-arg/mutate twins for 249.
Figure map (page, chrome) for op249 by stage, probe-verified:
  fresh (0,0); idx0 adopted 800; idx1 failed 900; img0 836 (244 pinned 800);
  nat0x5 800; nat5x0 800; dec0x9 900 (247 pinned 800); dec3x0 900;
  idx0-failed 900; chrome-stamped (900,64); after reset (0,64); after reload (0,64).
"""
import pathlib

src = pathlib.Path("judges/multidoc/iddecdec_route_doc_test.c").read_text()
s = src

# --- fixtures / cores ---
s = s.replace("iddecdec_route_doc_test.c", "totalnatb_route_doc_test.c")
s = s.replace("page-iddecdec", "page-totalnatb")
s = s.replace("chrome-iddecdec", "chrome-totalnatb")
s = s.replace("page248.png", "page249.png")
s = s.replace("page2-248.png", "page2-249.png")
s = s.replace("chrome248.png", "chrome249.png")
s = s.replace("probe-batch126.c/.log", "probe-batch127.c/.log")
s = s.replace("probe-batch126", "probe-batch127")
s = s.replace("(batch 126)", "(batch 127)")
s = s.replace("2646/1274", "2648/1275")
s = s.replace("2648 = 1373+1275", "2648 = 1373+1275")
s = s.replace("PAGE_CORE_FRESH    1372ULL", "PAGE_CORE_FRESH    1373ULL")
s = s.replace("CHROME_CORE_FRESH  1274ULL", "CHROME_CORE_FRESH  1275ULL")

# --- macro ---
s = s.replace(
"""// Batch-126 with-img_id decoded-gated decoded-image bytes.
#define DOC_IMAGE_ID_DEC_DEC_BYTES 248u""",
"""// Batch-126 with-img_id decoded-gated decoded-image bytes.
// (pinned predecessor in this judge).
#define DOC_IMAGE_ID_DEC_DEC_BYTES 248u

// Batch-127 total natural-image bytes (ungated).
#define DOC_IMAGE_TOTAL_NAT_BYTES 249u""")

# --- header narrative: full rewrite ---
start = s.index("// ============================================================================")
end = s.index("#include <stdint.h>")
header = r'''// ============================================================================
// judges/multidoc/totalnatb_route_doc_test.c — the per-document
//            TOTAL natural-image BYTES resolve in the named
//            document (batch 127)
// ============================================================================
//
// WHY
//   #206 stage 1: every earlier batch routed a named-document read of
//   some per-document state, but the TOTAL natural-image BYTES
//   (every record weighed at natural dims) has no aggregate read on
//   the batch-16 numeric multiplex. Batches 90-126 filled the gated
//   image-ledger matrix: the adopted gate (img_id+nat, ops
//   194/209/212/213/230/231), the failed gate (ops
//   211/214/215/216/217/232/233/234/235/236/237/241), the
//   failed-with-img_id family (ops 222-229/238-240/242), the
//   failed∩adopted intersection (ops 218-221) and the
//   with-img_id family (ops 243-248: img_id-only, then
//   img_id+decoded-dims, each charging count/natural/decoded) —
//   but a host auditing image adoption can weigh the adopted
//   records at natural dims (op 194 — an img_id-0 record falls out
//   there while standing here at 36 — the img_id separation),
//   weigh the with-img_id records at natural dims (op 244 — the
//   same img_id separation: 800 there while 836 here), weigh the
//   failed records at natural dims (op 214 — an adopted
//   not-failed record stands here at 800 while op 214 stands at
//   0 — the failed separation, inverted), weigh the failed
//   natural-gated records at natural dims (op 241 — the nat
//   terms: a record at nat_w 0 charges a zero term here too, so
//   the separations ride the img_id/failed/dec splits), weigh
//   the with-img_id decoded-gated records at natural dims
//   (op 247 — the dec terms: a record at dec_w 0 still weighs
//   its natural bytes here in full at 900 while falling out of
//   op 247 to 800 — the dec separation) and weigh the
//   with-img_id decoded-gated records at decoded dims (op 248 —
//   the charge: the same stamps weigh 800 there while weighing
//   900 here at dec0x9 — the charge separation) yet never how
//   many natural bytes ALL records weigh under no gate term,
//   because op 194 demands an img_id and both natural dims,
//   op 244 demands an img_id, op 214 demands the failed term,
//   op 241 demands the failed term and both natural dims,
//   op 247 demands an img_id and both decoded dims, and op 248
//   charges decoded dims on the img_id+dec gate.
//   The figure rides the batch-16 numeric
//   document-state multiplex as one new op (no new export, no
//   widening of any pinned op, no signature change), keyed by
//   nothing (arg1/arg2/arg_bytes unused — the op-92/op-190
//   precedent):
//       numeric op 249 -> the TOTAL natural-image BYTES of the
//                         document `doc_id` names (every record
//                         charging nat_w*nat_h*4 — NO failed
//                         term, NO img_id term, NO nat-nonzero
//                         terms, NO dec-nonzero terms; the
//                         ungated parent of ops 194/214/241/244:
//                         an adopted not-failed record weighs
//                         here at once at 800 while op 214
//                         stands at 0 — the natural-bytes twin
//                         of op 5's ungated record count,
//                         exactly as batch-93 op 214 twins
//                         batch-90 op 194 on the failed term)
//   Numeric op 249 is the next free slot after numeric op 248
//   (with-img_id decoded-gated decoded-image bytes, batch 126);
//   numeric ops 0-248 keep their exact semantics (pinned here
//   for ops
//   0/5/19/112/113/114/115/116/117/194/208/209/211/212/213/214/215/216/217/218/219/220/221/222/223/224/225/226/227/228/229/230/231/232/233/234/235/236/237/238/239/240/241/242/243/244/245/246/247/248).
//   The read is PURE (never a decode, restamp, format, or dirty
//   stamp — op 249 sums nat_w*nat_h*4 over every standing
//   record exactly as ops 113/114 report them (the img_id/dec/
//   failed words ops 112/115/116/117 report pin the
//   separations); probe-verified): a record at `img_id` 0 still
//   weighs its natural bytes here in full while falling out of
//   ops 194/244 (the img_id separation pinned below), a record
//   at `dec_w` 0 still weighs its natural bytes here in full
//   while falling out of op 247 (the dec separation pinned
//   below), and an adopted not-failed record weighs here at
//   once while op 214 stands at 0 (the failed separation,
//   inverted, pinned below). No `failed`/`img_id` term here:
//   an adopted not-failed record weighs at once at 800
//   (pinned below).
//   Lifecycle (probe-verified,
//   docs/evidence/issue-206/raw/probe-batch127.c/.log):
//   `hokka_image_set_meta_decoded` (routed image op 4) stamps
//   fresh records at load (img_id/nat/dec all 0, failed 0), so
//   op 249 answers 0 on a fresh load; a stamp/restamp moves it
//   in the stamped document only; `dom_reset` clears `images`
//   outright, so a closed document answers gated 0 and only an
//   explicit reload restamps fresh records in that document.
//
// WHAT
//   Loads disjoint fixtures side by side (page: p + two <img> —
//   two unadopted records; chrome: p + one <img> — one unadopted
//   record; probe-verified in raw/probe-batch127.c/.log), then
//   requires, from EITHER selection:
//   - fresh-load pin: no record stamped into yet, op 249 answers
//     0 in BOTH documents (op 211/216 words 0, failed words
//     0, image counts op 5 == 2/1), and op 19 fuses the two
//     cores exactly as pinned (page core op 208 == 1373, chrome
//     == 1275, fused 2648/1275);
//   - selection independence: each document's own title (text
//     op 0) names only itself; op 249 reads identically from
//     either selection;
//   - identity-overlap binding: routed image op 4 stamps page
//     idx 0 adopted not-failed nat 20x10 dec 5x8 (img 7) ->
//     op 249 page 800 at once (NO failed/img_id gate here; every
//     record weighed at natural dims) while
//     op 194/244 pinned 800 (pinned overlap with ops 194/244 — a
//     gated sum repeats them here and a failed-gated sum
//     repeats op 214's 0 here; the img_id separation below
//     separates them) and op 211/214 pinned 0/0;
//     chrome pinned at 0;
//   - gate-separation binding: page idx 1 failed nat 5x5
//     dec 3x7 (img 9) -> op 249 page 900 (800+100) with
//     op 194/244 pinned at 900/900; idx 1 restamped failed
//     img 0 nat 9x1 dec 2x3 -> op 249 page 836 (the img_id-0
//     record still weighs its 36 natural bytes here — NO img_id
//     term; the adopted idx 0 stands at nat 20x10) with
//     op 194/244 pinned 800/800 and op 241 pinned 36 — the
//     img_id separation; idx 1 restamped failed img 4 nat
//     0x5 dec 3x7 -> op 249 page 800 (idx 1 charges a zero term
//     here — NO nat-nonzero term drops it, the product is 0)
//     while op 194/244 pinned 800/800; nat 5x0 likewise;
//     idx 1 restamped failed nat 5x5 dec 0x9 -> op 249 page
//     900 in full (idx 1 weighs its natural bytes here with NO
//     dec terms — the dec separation) while op 247 pinned 800;
 //     dec 3x0 likewise;
//   - restamp-failed mirror: page idx 0 restamped to failed
//     (img 7 kept, nat 20x10 dec 5x8) -> op 249 page 900
//     (the failed toggle moves nothing here — NO failed term;
//     idx 0 weighs its natural bytes, idx 1 stands at
//     nat 5x5 behind dec 3x0 and also weighs here)
//     with op 211 pinned 2 and op 214 pinned 900;
//   - chrome mirror + out-of-range refusal + pure-read control:
//     chrome idx 0 stamped failed nat 4x4 dec 2x6 (img 11) ->
//     op 249 chrome 64, page pinned exactly at 900; an
//     out-of-range stamp (idx 99) moves nothing; from EITHER
//     selection both documents answer their standing figures
//     (page 900, chrome 64); repeated reads (and a far-arg read)
//     move no image/node count, no accounted byte (op 19 both
//     selections + op 208 both documents), and no out_buf byte
//     (text op 50);
//   - reset pin: the routed lifecycle reset closes the NAMED
//     document only — op 249 falls to 0 there (the image records
//     cleared), chrome pins exactly at 64 (op 249); a reload
//     restamps only that document (fresh unadopted records: ops
//     211 and op 237 back to 0, chrome pinned);
//   - legacy pin: numeric ops 5/19/112/113/114/115/116/117/194/
//     208/209/211/212/213/214/215/216/217/218/219/220/221/222/223/224/225/226/227/228/229/230/231/232/233/234/235/236/237/238/239/240/241/242/243/244/245/246/247/248/249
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

out = pathlib.Path("judges/multidoc/totalnatb_route_doc_test.c")
out.write_text(s)
print(f"wrote {out} lines={s.count(chr(10))+1}")
