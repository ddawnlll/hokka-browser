#!/usr/bin/env python3
"""Generate batch-126 judge (op248 twin) from batch-125 judge (iddecnat).

Strategy:
- fixtures/cores: titles page-iddecdec/chrome-iddecdec, cores 1372/1274, fused 2646.
- header: rewrite the batch-125 narrative to batch-126 (op248 decoded charge).
- add macro DOC_IMAGE_ID_DEC_DEC_BYTES 248u after 247.
- insert NEW twin checks immediately after each batch-125 op-247 standing check
  (fresh legs use ==0 so they pass pre-fix by construction; nonzero legs fail RED).
- legacy op-247 checks stay untouched (pinned predecessors).
Figure map (page, chrome) for op248 by stage, probe-verified:
  fresh (0,0); idx0 adopted (160,0); idx1 failed (244,0); img0 (160,0);
  nat0x5 (244,0); nat5x0 (244,0); dec0x9 (160,0); dec3x0 (160,0);
  idx0-failed (160,0); chrome-stamped (160,48); after reset (0,48); after reload (0,48).
"""
import pathlib

src = pathlib.Path("judges/multidoc/iddecnat_route_doc_test.c").read_text()
s = src

# --- fixtures / cores ---
s = s.replace("iddecnat_route_doc_test.c", "iddecdec_route_doc_test.c")
s = s.replace("page-iddeccnat", "page-iddecdec")
s = s.replace("chrome-iddeccnat", "chrome-iddecdec")
s = s.replace("page247.png", "page248.png")
s = s.replace("page2-247.png", "page2-248.png")
s = s.replace("chrome247.png", "chrome248.png")
s = s.replace("probe-batch125.c/.log", "probe-batch126.c/.log")
s = s.replace("probe-batch125", "probe-batch126")
s = s.replace("(batch 125)", "(batch 126)")
s = s.replace("2642/1272", "2646/1274")
s = s.replace("PAGE_CORE_FRESH    1373ULL", "PAGE_CORE_FRESH    1372ULL")
s = s.replace("CHROME_CORE_FRESH  1275ULL", "CHROME_CORE_FRESH  1274ULL")

# --- macro ---
s = s.replace(
"""// Batch-125 with-img_id decoded-gated natural-image bytes.
#define DOC_IMAGE_ID_DEC_NAT_BYTES 247u""",
"""// Batch-125 with-img_id decoded-gated natural-image bytes.
// (pinned predecessor in this judge).
#define DOC_IMAGE_ID_DEC_NAT_BYTES 247u

// Batch-126 with-img_id decoded-gated decoded-image bytes.
#define DOC_IMAGE_ID_DEC_DEC_BYTES 248u""")

# --- header narrative: batch125 op247 -> batch126 op248 (decoded charge) ---
# Replace the whole header block between the file banner and #include.
start = s.index("// ============================================================================")
end = s.index("#include <stdint.h>")
header = r'''// ============================================================================
// judges/multidoc/iddecdec_route_doc_test.c — the per-document
//            with-img_id DECODED-gated DECODED-image BYTES
//            resolve in the named document (batch 126)
// ============================================================================
//
// WHY
//   #206 stage 1: every earlier batch routed a named-document read of
//   some per-document state, but the with-img_id
//   DECODED-gated DECODED-image BYTES (records carrying a
//   nonzero `img_id` at decoded dims, weighed at decoded
//   dims) has no aggregate read on the batch-16 numeric
//   multiplex. Batch 121 routed the with-img_id count
//   (op 243: img_id-only gate), batch 122 the with-img_id
//   natural bytes (op 244: img_id-only gate charging
//   nat_w*nat_h*4), batch 123 the with-img_id decoded bytes
//   (op 245: img_id-only gate charging dec_w*dec_h*4),
//   batch 124 the with-img_id decoded count (op 246:
//   img_id+dec gate counting records) and batch 125 the
//   with-img_id decoded-gated natural bytes (op 247:
//   img_id+dec gate charging nat_w*nat_h*4) — but a host
//   auditing image adoption can weigh the with-img_id records
//   at decoded dims under the img_id-only gate (op 245 — a
//   record at dec_w 0 charges a zero term there while falling
//   here — the dec-gate separation), weigh the failed decoded
//   records at decoded dims (op 236 — the failed term, NO
//   img_id term: a failed record at img_id 0 weighs 24 there
//   while falling here), weigh the adopted records at both
//   dims (op 231 — nat-nonzero terms TOO: a record at nat_w 0
//   still weighs its decoded bytes here in full while falling
//   out of op 231 — the nat separation), weigh the
//   failed-with-img_id decoded records at decoded dims
//   (op 239 — the failed term TOO: an adopted not-failed
//   record weighs here at once at 160 while op 239 stands at
//   0 — the failed separation, inverted), weigh the
//   with-img_id records at natural dims under the
//   img_id+dec gate (op 247 — natural charge instead of
//   decoded charge: the same stamps weigh 800 there while
//   weighing 160 here — the charge separation) and count
//   the img_id+dec records (op 246 — records instead of
//   bytes: the same stamps count 1 there while weighing 160
//   here — the charge separation) yet never how many decoded
//   bytes the records carrying a nonzero `img_id` at BOTH
//   decoded dims weigh under no other gate term, because
//   op 245 demands no decoded dims, op 236 demands the
//   failed term and no img_id term, op 231 additionally
//   demands both natural dims nonzero, op 239 demands the
//   failed term too, op 247 charges natural dims on this
//   gate, and op 246 counts records instead of weighing
//   bytes.
//   The figure rides the batch-16 numeric
//   document-state multiplex as one new op (no new export, no
//   widening of any pinned op, no signature change), keyed by
//   nothing (arg1/arg2/arg_bytes unused — the op-92/op-190
//   precedent):
//       numeric op 248 -> the with-img_id DECODED-gated
//                         DECODED-image BYTES of the document
//                         `doc_id` names (records with
//                         `img_id != 0` AND `dec_w != 0` AND
//                         `dec_h != 0`, each charging
//                         dec_w*dec_h*4 — NO failed term, NO
//                         nat-nonzero terms; the EXACT
//                         `img_id`+decoded-dims gate charging
//                         decoded bytes: an adopted not-failed
//                         record weighs here at once at 160
//                         while op 239 stands at 0 — the
//                         decoded-bytes twin of batch-125
//                         op 247's gate, exactly as batch-123
//                         op 245 twins batch-122 op 244 on the
//                         charge inside the img_id-only family)
//   Numeric op 248 is the next free slot after numeric op 247
//   (with-img_id decoded-gated natural-image bytes, batch 125);
//   numeric ops 0-247 keep their exact semantics (pinned here
//   for ops
//   0/5/19/112/113/114/115/116/117/194/208/209/211/212/213/214/215/216/217/218/219/220/221/222/223/224/225/226/227/228/229/230/231/232/233/234/235/236/237/238/239/240/241/242/243/244/245/246/247).
//   The read is PURE (never a decode, restamp, format, or dirty
//   stamp — op 248 sums dec_w*dec_h*4 over the standing
//   `img_id`/`dec_w`/`dec_h` words exactly as ops
//   112/115/116 report them (the failed/nat words ops
//   117/113/114 report pin the separations);
//   probe-verified): on a live document an adopted
//   not-failed record carrying an `img_id` at decoded dims
//   weighs decoded bytes under ops 231 AND op 248 (the pinned
//   overlap, here weighed at the img_id+dec gate charging
//   decoded bytes for the first time), while a failed record
//   at `img_id` 0 falls OUT of op 248 while op 236 stands in
//   full (the img_id separation pinned below), a failed
//   record at `nat_w` 0 still weighs its decoded bytes here
//   in full while falling out of op 231 (the nat separation
//   pinned below), and a record at `dec_w` 0 falls OUT of
//   op 248 while op 245 charges a zero term there (the
//   dec-gate separation pinned below). No `failed` term here:
//   an adopted not-failed record weighs at once at 160
//   (pinned below).
//   Lifecycle (probe-verified,
//   docs/evidence/issue-206/raw/probe-batch126.c/.log):
//   `hokka_image_set_meta_decoded` (routed image op 4) stamps
//   fresh records at load (img_id/nat/dec all 0, failed 0), so
//   op 248 answers 0 on a fresh load; a stamp/restamp moves it
//   in the stamped document only; `dom_reset` clears `images`
//   outright, so a closed document answers gated 0 and only an
//   explicit reload restamps fresh records in that document.
//
// WHAT
//   Loads disjoint fixtures side by side (page: p + two <img> —
//   two unadopted records; chrome: p + one <img> — one unadopted
//   record; probe-verified in raw/probe-batch126.c/.log), then
//   requires, from EITHER selection:
//   - fresh-load pin: no record stamped into yet, op 248 answers
//     0 in BOTH documents (op 211/216 words 0, failed words
//     0, image counts op 5 == 2/1), and op 19 fuses the two
//     cores exactly as pinned (page core op 208 == 1372, chrome
//     == 1274, fused 2646/1274);
//   - selection independence: each document's own title (text
//     op 0) names only itself; op 248 reads identically from
//     either selection;
//   - identity-overlap binding: routed image op 4 stamps page
//     idx 0 adopted not-failed nat 20x10 dec 5x8 (img 7) ->
//     op 248 page 160 at once (NO failed term here; the
//     img_id+dec gate charging decoded bytes) while
//     op 231 pinned 160 (pinned overlap with op 231 — a
//     nat-gated sum repeats op 231 here and a failed-gated
//     sum repeats op 239's 0 here; the nat separation below
//     separates them) and op 211/239 pinned 0/0;
//     chrome pinned at 0;
//   - gate-separation binding: page idx 1 failed nat 5x5
//     dec 3x7 (img 9) -> op 248 page 244 (160+84) with
//     op 231/239 pinned at 244/84; idx 1 restamped failed
//     img 0 nat 9x1 dec 2x3 -> op 248 page 160 (the img_id
//     term here: idx 1 falls, the adopted idx 0 stands at
//     dec 5x8) with op 236 pinned 24, op 239 pinned 0 and
//     op 231 pinned 160; idx 1 restamped failed img 4 nat
//     0x5 dec 3x7 -> op 248 page 244 in full (idx 1 weighs
//     its decoded bytes here — NO nat-nonzero terms, nat
//     separation) while op 231 pinned 160 and op 239 pinned
//     84; nat 5x0 likewise; idx 1 restamped failed nat 5x5
//     dec 0x9 -> op 248 page 160 (idx 1 falls at dec_w 0 —
//     the dec terms here, dec-gate separation) with op 239
//     pinned 0 and op 245 pinned 160; dec 3x0 likewise;
//   - restamp-failed mirror: page idx 0 restamped to failed
//     (img 7 kept, nat 20x10 dec 5x8) -> op 248 page 160
//     (the failed toggle moves nothing here — NO failed
//     term; idx 0 weighs its decoded bytes, idx 1 stands
//     at dec 3x0 and falls)
//     with op 211 pinned 2 and op 239 pinned 160;
//   - chrome mirror + out-of-range refusal + pure-read control:
//     chrome idx 0 stamped failed nat 4x4 dec 2x6 (img 11) ->
//     op 248 chrome 48, page pinned exactly at 160; an
//     out-of-range stamp (idx 99) moves nothing; from EITHER
//     selection both documents answer their standing figures
//     (page 160, chrome 48); repeated reads (and a far-arg read)
//     move no image/node count, no accounted byte (op 19 both
//     selections + op 208 both documents), and no out_buf byte
//     (text op 50);
//   - reset pin: the routed lifecycle reset closes the NAMED
//     document only — op 248 falls to 0 there (the image records
//     cleared), chrome pins exactly at 48 (op 248); a reload
//     restamps only that document (fresh unadopted records: ops
//     211 and op 237 back to 0, chrome pinned);
//   - legacy pin: numeric ops 5/19/112/113/114/115/116/117/194/
//     208/209/211/212/213/214/215/216/217/218/219/220/221/222/223/224/225/226/227/228/229/230/231/232/233/234/235/236/237/238/239/240/241/242/243/244/245/246/247/248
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

# Fix remaining batch-125 header refs in the macro comment block above defines list.
s = s.replace("Batch-16/55/87/90/91/92/93/94/95/96/97/98/99/100/101 pinned reads",
              "Batch-16/55/87/90/91/92/93/94/95/96/97/98/99/100/101 pinned reads")

out = pathlib.Path("judges/multidoc/iddecdec_route_doc_test.c")
out.write_text(s)
print(f"wrote {out} lines={s.count(chr(10))+1}")
