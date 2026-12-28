#!/usr/bin/env python3
"""Generate batch-128 judge (op250 ungated decoded bytes) from batch-127 judge.

Strategy (mirrors gen-batch127*.py):
- fixtures: titles page-totaldecb/chrome-totaldecb, srcs *250.png; cores stay
  1373/1275 (title byte length preserved), fused 2648.
- header: full rewrite to batch-128 (op250 total decoded bytes).
- add macro DOC_IMAGE_TOTAL_DEC_BYTES 250u after 249; mark 249 predecessor.
- in-body: extend fresh-leg op249 check with op250==0; insert NEW op-250 twin
  checks immediately after each batch-127 op-249 standing check with probe
  figures; leg-8 twins (snapshot consts, unknown-doc, far-arg, mutate-nothing).
Figure map (page, chrome) for op250 by stage, probe-verified (dec_w*dec_h*4
summed over ALL records; idx0 dec 5x8=160, idx1 dec 3x7=84, img0 dec 2x3=24,
chrome dec 2x6=48):
  fresh (0,0); idx0 adopted 160; idx1 failed 244; img0 184 (248 pinned 160,
  236 pinned 24); nat0x5 244 in full (248 also 244, 231 pinned 160);
  nat5x0 244 likewise; dec0x9 160 (idx1 zero decoded term here, 247 pinned 800);
  dec3x0 160 likewise; idx0-failed 160 (failed toggle moves nothing, idx1
  stands dec3x0); chrome-stamped (160,48); after reset (0,48); reload (0,48).
"""
import pathlib

src = pathlib.Path("judges/multidoc/totalnatb_route_doc_test.c").read_text()
s = src

# --- fixtures / cores ---
s = s.replace("totalnatb_route_doc_test.c", "totaldecb_route_doc_test.c")
s = s.replace("page-totalnatb", "page-totaldecb")
s = s.replace("chrome-totalnatb", "chrome-totaldecb")
s = s.replace("page249.png", "page250.png")
s = s.replace("page2-249.png", "page2-250.png")
s = s.replace("chrome249.png", "chrome250.png")
s = s.replace("probe-batch127.c/.log", "probe-batch128.c/.log")
s = s.replace("probe-batch127", "probe-batch128")
s = s.replace("(batch 127)", "(batch 128)")
# cores 1373/1275 already correct for the equal-length titles; assert:
assert "1373" in s and "1275" in s and "2648" in s

# --- macro ---
s = s.replace(
"""// Batch-127 total natural-image bytes (ungated).
#define DOC_IMAGE_TOTAL_NAT_BYTES 249u""",
"""// Batch-127 total natural-image bytes (ungated).
// (pinned predecessor in this judge).
#define DOC_IMAGE_TOTAL_NAT_BYTES 249u

// Batch-128 total decoded-image bytes (ungated).
#define DOC_IMAGE_TOTAL_DEC_BYTES 250u""")

# --- header narrative: full rewrite ---
start = s.index("// ============================================================================")
end = s.index("#include <stdint.h>")
header = r'''// ============================================================================
// judges/multidoc/totaldecb_route_doc_test.c — the per-document
//            TOTAL decoded-image BYTES resolve in the named
//            document (batch 128)
// ============================================================================
//
// WHY
//   #206 stage 1: every earlier batch routed a named-document read of
//   some per-document state, but the TOTAL decoded-image BYTES
//   (every record weighed at decoded dims) has no aggregate read on
//   the batch-16 numeric multiplex. Batches 90-127 filled the gated
//   image-ledger matrix: the adopted gate (img_id+nat, ops
//   194/209/212/213/230/231), the failed gate (ops
//   211/214/215/216/217/232/233/234/235/236/237/241), the
//   failed-with-img_id family (ops 222-229/238-240/242), the
//   failed∩adopted intersection (ops 218-221), the with-img_id
//   family (ops 243-248: img_id-only, then img_id+decoded-dims,
//   each charging count/natural/decoded) and the ungated natural
//   total (op 249) — but a host auditing image adoption can weigh
//   the adopted records at decoded dims (op 212 — an img_id-0
//   record falls out there while standing here at 24 — the
//   img_id separation), weigh the with-img_id records at decoded
//   dims (op 245 — the same img_id separation: 160 there while
//   184 here), weigh the failed records at decoded dims (op 215
//   — an adopted not-failed record stands here at 160 while op 215
//   stands at 0 — the failed separation, inverted), weigh the
//   adopted both-dims records at decoded dims (op 231 — the nat
//   terms: a record at nat_w 0 stands here in full at 244 while
//   falling out of op 231 to 160 — the nat separation), weigh
//   the with-img_id decoded-gated records at decoded dims
//   (op 248 — the img_id and dec terms TOO: a record at dec_w 0
//   charges a zero term under both, so the separations ride the
//   img_id/nat splits, and an img_id-0 record falls out of op 248
//   to 160 while standing here at 184) and weigh ALL records at
//   natural dims (op 249 — the charge: the same stamps weigh 800
//   there while weighing 160 here — the charge separation) yet
//   never how many decoded bytes ALL records weigh under no gate
//   term, because op 212 demands an img_id and both natural
//   dims, op 245 demands an img_id, op 215 demands the failed
//   term, op 231 demands an img_id and both natural and decoded
//   dims, op 248 demands an img_id and both decoded dims, and
//   op 249 charges natural dims on no gate.
//   The figure rides the batch-16 numeric
//   document-state multiplex as one new op (no new export, no
//   widening of any pinned op, no signature change), keyed by
//   nothing (arg1/arg2/arg_bytes unused — the op-92/op-190
//   precedent):
//       numeric op 250 -> the TOTAL decoded-image BYTES of the
//                         document `doc_id` names (every record
//                         charging dec_w*dec_h*4 — NO failed
//                         term, NO img_id term, NO nat-nonzero
//                         terms, NO dec-nonzero terms; the
//                         ungated parent of ops 212/215/245:
//                         an adopted not-failed record weighs
//                         here at once at 160 while op 215
//                         stands at 0 — the decoded-bytes twin
//                         of op 249's ungated natural total,
//                         exactly as batch-123 op 245 twins
//                         batch-92 op 212 on the charge inside
//                         the img_id-only family)
//   Numeric op 250 is the next free slot after numeric op 249
//   (total natural-image bytes, batch 127);
//   numeric ops 0-249 keep their exact semantics (pinned here
//   for ops
//   0/5/19/112/113/114/115/116/117/194/208/209/211/212/213/214/215/216/217/218/219/220/221/222/223/224/225/226/227/228/229/230/231/232/233/234/235/236/237/238/239/240/241/242/243/244/245/246/247/248/249).
//   The read is PURE (never a decode, restamp, format, or dirty
//   stamp — op 250 sums dec_w*dec_h*4 over every standing
//   record exactly as ops 115/116 report them (the img_id/nat/
//   failed words ops 112/113/114/117 report pin the
//   separations); probe-verified): a record at `img_id` 0 still
//   weighs its decoded bytes here in full while falling out of
//   ops 212/245/248 (the img_id separation pinned below), a
//   record at `nat_w` 0 still weighs its decoded bytes here in
//   full while falling out of ops 212/231 (the nat separation
//   pinned below), and an adopted not-failed record weighs here
//   at once while op 215 stands at 0 (the failed separation,
//   inverted, pinned below). No `failed`/`img_id` term here:
//   an adopted not-failed record weighs at once at 160
//   (pinned below).
//   Lifecycle (probe-verified,
//   docs/evidence/issue-206/raw/probe-batch128.c/.log):
//   `hokka_image_set_meta_decoded` (routed image op 4) stamps
//   fresh records at load (img_id/nat/dec all 0, failed 0), so
//   op 250 answers 0 on a fresh load; a stamp/restamp moves it
//   in the stamped document only; `dom_reset` clears `images`
//   outright, so a closed document answers gated 0 and only an
//   explicit reload restamps fresh records in that document.
//
// WHAT
//   Loads disjoint fixtures side by side (page: p + two <img> —
//   two unadopted records; chrome: p + one <img> — one unadopted
//   record; probe-verified in raw/probe-batch128.c/.log), then
//   requires, from EITHER selection:
//   - fresh-load pin: no record stamped into yet, op 250 answers
//     0 in BOTH documents (op 211/216 words 0, failed words
//     0, image counts op 5 == 2/1), and op 19 fuses the two
//     cores exactly as pinned (page core op 208 == 1373, chrome
//     == 1275, fused 2648/1275);
//   - selection independence: each document's own title (text
//     op 0) names only itself; op 250 reads identically from
//     either selection;
//   - identity-overlap binding: routed image op 4 stamps page
//     idx 0 adopted not-failed nat 20x10 dec 5x8 (img 7) ->
//     op 250 page 160 at once (NO failed/img_id gate here; every
//     record weighed at decoded dims) while
//     op 212/231/245/248 pinned 160/160/160/160 (pinned overlap —
//     a gated sum repeats them here and a failed-gated sum
//     repeats op 215's 0 here; the img_id/nat separations below
//     separate them) and op 211/215 pinned 0/0;
//     chrome pinned at 0;
//   - gate-separation binding: page idx 1 failed nat 5x5
//     dec 3x7 (img 9) -> op 250 page 244 (160+84) with
//     op 212/245/248 pinned at 244/244/244; idx 1 restamped failed
//     img 0 nat 9x1 dec 2x3 -> op 250 page 184 (the img_id-0
//     record still weighs its 24 decoded bytes here — NO img_id
//     term; the adopted idx 0 stands at dec 5x8) with
//     op 212/245/248 pinned 160/160/160 and op 236 pinned 24 — the
//     img_id separation; idx 1 restamped failed img 4 nat
//     0x5 dec 3x7 -> op 250 page 244 in full (idx 1 weighs its
//     decoded bytes here — NO nat-nonzero terms; the adopted
//     idx 0 stands at dec 5x8) with op 212/231 pinned 160/160 —
 //     the nat separation; nat 5x0 likewise;
//     idx 1 restamped failed nat 5x5 dec 0x9 -> op 250 page
//     160 (idx 1 charges a zero decoded term here — the product
//     is 0, NO dec-nonzero term drops it — the dec separation
//     rides the product) while op 249 pinned 900;
//     dec 3x0 likewise;
//   - restamp-failed mirror: page idx 0 restamped to failed
//     (img 7 kept, nat 20x10 dec 5x8) -> op 250 page 160
//     (the failed toggle moves nothing here — NO failed term;
//     idx 0 weighs its decoded bytes, idx 1 stands at
//     dec 3x0 behind a zero decoded term and also weighs here)
//     with op 211 pinned 2 and op 215 pinned 160;
//   - chrome mirror + out-of-range refusal + pure-read control:
//     chrome idx 0 stamped failed nat 4x4 dec 2x6 (img 11) ->
//     op 250 chrome 48, page pinned exactly at 160; an
//     out-of-range stamp (idx 99) moves nothing; from EITHER
//     selection both documents answer their standing figures
//     (page 160, chrome 48); repeated reads (and a far-arg read)
//     move no image/node count, no accounted byte (op 19 both
//     selections + op 208 both documents), and no out_buf byte
//     (text op 50);
//   - reset pin: the routed lifecycle reset closes the NAMED
//     document only — op 250 falls to 0 there (the image records
//     cleared), chrome pins exactly at 48 (op 250); a reload
//     restamps only that document (fresh unadopted records: ops
//     211 and op 237 back to 0, chrome pinned);
//   - legacy pin: numeric ops 5/19/112/113/114/115/116/117/194/
//     208/209/211/212/213/214/215/216/217/218/219/220/221/222/223/224/225/226/227/228/229/230/231/232/233/234/235/236/237/238/239/240/241/242/243/244/245/246/247/248/249/250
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

out = pathlib.Path("judges/multidoc/totaldecb_route_doc_test.c")
out.write_text(s)
print(f"wrote {out} lines={s.count(chr(10))+1}")
