// ============================================================================
// judges/multidoc/fnatf_route_doc_test.c — the per-document
//            failed-with-img_id both-dims DECODED-image BYTES
//            resolve in the named document (batch 107)
// ============================================================================
//
// WHY
//   #206 stage 1: every earlier batch routed a named-document read of
//   some per-document state, but the failed-with-img_id DECODED-image
//   BYTES have no aggregate read on the batch-16 numeric multiplex.
//   Batch 91 routed the failed count (op 211: failed != 0 under no
//   other term), batch 93 the failed decoded bytes (op 215: the
//   failed gate charging dec_w*dec_h*4), batch 99 the
//   failed-intersect-adopted decoded bytes (op 221: the intersection
//   gate charging the same decoded figure), batch 100 the
//   failed-with-img_id count (op 222: failed gate PLUS the `img_id`
//   term, NO nat term, NO dec term), batch 101 the failed-with-img_id
//   DECODED count (op 223: the same gate PLUS both dec dims nonzero,
//   NO nat term). But neither document's failed-with-img_id DECODED
//   BYTES — the records passing the failed gate that ALSO carry a
//   nonzero `img_id`, each charging dec_w*dec_h*4, with NO nat term
//   and NO dec-nonzero term (a zero decoded dim charges a zero term,
//   exactly as ops 212/215/221 charge it) — are answered anywhere: a
//   host auditing a failed decode's pixels can weigh its failed
//   decoded subset (op 215), its failed-intersect-adopted decoded
//   subset (op 221) and count its failed-with-img_id decoded subset
//   (op 223) yet never how many decoded bytes the failed records
//   carrying BOTH an adopted identity stand at, because op 215
//   charges a failed record at img_id 0 indistinguishably (no
//   `img_id` term), op 221 additionally demands both nat dims
//   nonzero — a failed-with-img_id record at nat_w 0 with decoded
//   pixels standing falls out of op 221 while still weighing here —
//   and op 212 charges an adopted not-failed record the failed gate
//   must exclude (probe-verified). The figure rides the batch-16
//   numeric document-state multiplex as one new op (no new export, no
//   widening of any pinned op, no signature change), keyed by
//   nothing (arg1/arg2/arg_bytes unused — the op-92/op-190
//   precedent):
//       numeric op 224 -> the failed-with-img_id decoded-image BYTES
//                         of the document `doc_id` names (sum of
//                         dec_w*dec_h*4 over records with
//                         `failed != 0` AND `img_id != 0` — the EXACT
//                         `failed_image_count` gate op 211 counts by
//                         PLUS the single `img_id` term; NO nat term,
//                         NO dec-nonzero term — a zero decoded dim
//                         charges a zero term, exactly as ops
//                         212/215/221 charge it; the decoded-dims byte
//                         twin of batch-101 op 223 exactly as op 221
//                         twins op 219, standing beside op 215
//                         (failed gate alone) and op 221 (the
//                         failed-intersect-adopted intersection))
//   Batch 102 routed op 224 (failed-with-img_id DECODED bytes:
//   failed+img_id gate charging dec_w*dec_h*4), and batch 103
//   routes its NATURAL-dims twin beside it: sum of
//   nat_w*nat_h*4 over records with `failed != 0` AND
//   `img_id != 0` — NO dec term, NO nat-nonzero term (a zero
//   natural dim charges a zero term, exactly as ops 214/220
//   charge it). Until op 225 a host auditing a failed decode's
//   footprint could weigh the failed natural records (op 214),
//   weigh the failed∩adopted natural records (op 220), weigh
//   the failed-with-img_id decoded records (op 224) and count
//   the failed-with-img_id records (op 222) yet never how many
//   NATURAL bytes the failed records carrying BOTH an adopted
//   identity stand at, because op 214 charges a failed record
//   at img_id 0 indistinguishably (no `img_id` term), op 220
//   additionally demands both nat dims nonzero (a
//   failed-with-img_id record at nat_w 0 charges a zero term
//   here while falling out of op 220), and op 224 weighs the
//   same records at decoded dims (the twins separate only
//   when nat != dec — every stamp below keeps them apart on
//   purpose; probe-verified). The figure rides the batch-16
//   numeric document-state multiplex as one new op (no new
//   export, no widening of any pinned op, no signature
//   change), keyed by nothing (arg1/arg2/arg_bytes unused —
//   the op-92/op-190 precedent):
//       numeric op 225 -> the failed-with-img_id natural-image
//                         BYTES of the document `doc_id` names
//                         (sum of nat_w*nat_h*4 over records
//                         with `failed != 0` AND `img_id != 0`
//                         — the EXACT `failed_image_count` gate
//                         op 211 counts by PLUS the single
//                         `img_id` term; NO dec term, NO
//                         nat-nonzero term — a zero natural dim
//                         charges a zero term, exactly as ops
//                         214/220 charge it; the natural-dims
//                         byte twin of batch-102 op 224,
//                         exactly as op 220 twins op 221 on the
//                         intersection)
//   Batch 103 routed op 225 (failed-with-img_id NATURAL bytes:
//   failed+img_id gate charging nat_w*nat_h*4), and batch 104
//   routes its natural-dims count twin beside it: count of
//   records with `failed != 0` AND `img_id != 0` whose natural
//   dims are BOTH nonzero — NO dec term (a zero decoded dim
//   leaves the record standing here while op 223 falls).
//   Until op 226 a host auditing a failed decode could count
//   the failed-with-img_id records (op 222), count the
//   failed-with-img_id decoded records (op 223), weigh the
//   failed-with-img_id natural records (op 225) and count the
//   failed-intersect-adopted records (op 218) yet never how
//   many failed-with-img_id records stand at natural dims,
//   because op 222 drops no record at nat 0 here-counted,
//   op 223 additionally demands decoded pixels (a record at
//   dec_w 0 falls out of op 223 while standing here), and
//   op 218 is the same gate reached by intersection —
//   pinned equality, never a substitute read. The figure
//   rides the batch-16 numeric document-state multiplex as
//   one new op (no new export, no widening of any pinned op,
//   no signature change), keyed by nothing
//   (arg1/arg2/arg_bytes unused — the op-92/op-190 precedent):
//       numeric op 226 -> the failed-with-img_id natural-image
//                         COUNT of the document `doc_id` names
//                         (records with `failed != 0` AND
//                         `img_id != 0` AND `nat_w != 0` AND
//                         `nat_h != 0` — the EXACT
//                         `failed_image_count` gate op 211
//                         counts by PLUS the single `img_id`
//                         term PLUS both natural-dims terms;
//                         NO dec term; the natural-dims count
//                         twin of batch-101 op 223, exactly as
//                         op 217 twins op 216 on the failed
//                         gate and op 218 stands beside both)
//   Batch 104 routed op 226 (failed-with-img_id NATURAL
//   count: failed+img_id+nat gate, NO dec term), and batch 105
//   routes its BOTH-dims count twin beside it: count of
//   records with `failed != 0` AND `img_id != 0` whose natural
//   dims are BOTH nonzero AND whose decoded dims are BOTH
//   nonzero. Until op 227 a host auditing a failed decode
//   could count the failed-with-img_id records (op 222),
//   count the failed-with-img_id decoded records (op 223),
//   count the failed-with-img_id natural records (op 226),
//   count the failed-intersect-adopted decoded records
//   (op 219) yet never how many failed-with-img_id records
//   stand at BOTH natural and decoded dims, because op 223
//   demands no nat term (a failed-with-img_id record at
//   nat_w 0 stands there while falling here), op 226
//   demands no dec term (a record at dec_w 0 stands there
//   while falling here), and op 219 is the same gate reached
//   by intersection — pinned equality, never a substitute
//   read. The figure rides the batch-16 numeric document-
//   state multiplex as one new op (no new export, no widening
//   of any pinned op, no signature change), keyed by nothing
//   (arg1/arg2/arg_bytes unused — the op-92/op-190 precedent):
//       numeric op 227 -> the failed-with-img_id both-dims
//                         image COUNT of the document
//                         `doc_id` names (records with
//                         `failed != 0` AND `img_id != 0`
//                         AND `nat_w != 0` AND `nat_h != 0`
//                         AND `dec_w != 0` AND `dec_h != 0`
//                         — the EXACT `failed_image_count`
//                         gate op 211 counts by PLUS the
//                         single `img_id` term PLUS both
//                         natural-dims terms PLUS both
//                         decoded-dims terms; the both-dims
//                         count twin of batch-104 op 226 /
//                         batch-101 op 223, exactly as
//                         op 219 twins op 218 on the
//                         intersection)
//   Batch 105 routed op 227 (failed-with-img_id BOTH-dims
//   count: failed+img_id+nat+dec gate), and batch 106 routes
//   its NATURAL-dims byte twin beside it: sum of
//   nat_w*nat_h*4 over records with `failed != 0` AND
//   `img_id != 0` AND `nat_w != 0` AND `nat_h != 0` AND
//   `dec_w != 0` AND `dec_h != 0` — the exact gate of op 227
//   (failed∩adopted decoded count's twin family), charging
//   NATURAL bytes. Until op 228 a host auditing a failed
//   decode could count the failed-with-img_id both-dims
//   records (op 227), weigh the failed-with-img_id natural
//   records (op 225 — NO dec term: a record at dec_w 0 still
//   charges there while falling here — the dec separation),
//   weigh the failed∩adopted natural records (op 220 — the
//   same gate reached by intersection — pinned equality on
//   every stamp) yet never how many NATURAL bytes the
//   failed-with-img_id records standing at BOTH dims weigh,
//   because op 225 charges a record at dec_w 0 (and a record
//   at nat_w 0 charges a zero term there under no nat-nonzero
//   gate) while this sum drops both, and op 224 weighs the
//   both-dims-adjacent records at decoded dims under the
//   img_id gate with NO nat/dec-nonzero terms. The figure
//   rides the batch-16 numeric document-state multiplex as
//   one new op (no new export, no widening of any pinned op,
//   no signature change), keyed by nothing (arg1/arg2/
//   arg_bytes unused — the op-92/op-190 precedent):
//       numeric op 228 -> the failed-with-img_id both-dims
//                         NATURAL-image BYTES of the document
//                         `doc_id` names (sum of
//                         nat_w*nat_h*4 over records with
//                         `failed != 0` AND `img_id != 0` AND
//                         `nat_w != 0` AND `nat_h != 0` AND
//                         `dec_w != 0` AND `dec_h != 0` — the
//                         EXACT `failed_image_count` gate op
//                         211 counts by PLUS the single
//                         `img_id` term PLUS both natural-
//                         dims terms PLUS both decoded-dims
//                         terms; the both-dims natural-bytes
//                         twin of batch-105 op 227, exactly as
//                         op 225 twins op 226 and op 220 twins
//                         op 218 on the intersection; this sum
//                         has the exact gate of op 227 / op 219
//                         — pinned equality of the gate, the
//                         byte charge differing from op 221's
//                         decoded charge)
//   Batch 106 routed op 228 (failed-with-img_id BOTH-dims
//   NATURAL bytes: both-dims gate charging nat_w*nat_h*4),
//   and batch 107 routes its DECODED-dims byte twin beside
//   it: sum of dec_w*dec_h*4 over records with `failed != 0`
//   AND `img_id != 0` AND `nat_w != 0` AND `nat_h != 0` AND
//   `dec_w != 0` AND `dec_h != 0` — the exact gate of op 227 /
//   op 228, charging DECODED bytes. Until op 229 a host
//   auditing a failed decode could count the failed-with-
//   img_id both-dims records (op 227), weigh the failed-with-
//   img_id both-dims natural records (op 228) and weigh the
//   failed∩adopted decoded records (op 221 — the same gate
//   reached by intersection — pinned equality on every
//   stamp) yet never how many DECODED bytes the failed-with-
//   img_id records standing at BOTH dims weigh as the
//   identity-gated family read, because op 224 weighs the
//   img_id-gated records at decoded dims with NO nat term
//   and NO dec-nonzero term (a record at nat_w 0 still
//   charges there while falling here — the nat separation;
//   a record at dec_w 0 charges a zero term there while
//   falling out of this gate) and op 228 charges the same
//   gate at natural dims (the twins separate only when
//   nat != dec — every stamp below keeps them apart on
//   purpose; probe-verified). The figure rides the batch-16
//   numeric document-state multiplex as one new op (no new
//   export, no widening of any pinned op, no signature
//   change), keyed by nothing (arg1/arg2/arg_bytes unused —
//   the op-92/op-190 precedent):
//       numeric op 229 -> the failed-with-img_id both-dims
//                         DECODED-image BYTES of the document
//                         `doc_id` names (sum of
//                         dec_w*dec_h*4 over records with
//                         `failed != 0` AND `img_id != 0` AND
//                         `nat_w != 0` AND `nat_h != 0` AND
//                         `dec_w != 0` AND `dec_h != 0` — the
//                         EXACT `failed_image_count` gate op
//                         211 counts by PLUS the single
//                         `img_id` term PLUS both natural-
//                         dims terms PLUS both decoded-dims
//                         terms; the both-dims decoded-bytes
//                         twin of batch-106 op 228, exactly as
//                         op 224 twins op 225 and op 221 twins
//                         op 220; this sum has the exact gate
//                         of op 227 / op 228 / op 219 — pinned
//                         equality of the gate, the byte
//                         charge differing from op 228's
//                         natural charge)
//   Numeric op 229 is the next free slot after numeric op 228
//   (failed-with-img_id both-dims natural-image bytes, batch 106);
//   Numeric op 228 is the next free slot after numeric op 227
//   (failed-with-img_id both-dims image count, batch 105);
//   numeric op 227 is the next free slot after numeric op 226
//   (failed-with-img_id natural-image count, batch 104);
//   numeric ops 0-227 keep their exact semantics (pinned here
//   for ops
//   0/5/19/112/113/114/115/116/117/194/208/209/211/212/213/214/215/216/217/218/219/220/221/222/223/224/225/226/227/228).
//   The read is PURE (never a decode, restamp, format, or dirty
//   stamp — op 227 counts the standing `failed`/`img_id`/
//   `nat_w`/`nat_h`/`dec_w`/`dec_h` words exactly as ops
//   117/112/113/114/115/116 report them).
//   Op 194/209/211/212/213/214/215/216/217/218/219/220/221/222/223/224/225/226/227
//   contrast is pinned throughout: every failed stamp below keeps
//   nat != dec on purpose and walks each gate term to zero in turn,
//   so any implementation charging the wrong gate (the failed gate
//   repeats op 215; the failed-intersect-adopted gate repeats op
//   221; a dec-nonzero-gated sum repeats op 215's charge on a record
//   this sum must still weigh at zero) fails loudly.
//   Lifecycle (probe-verified,
//   docs/evidence/issue-206/raw/probe-batch105.c/.log):
//   `hokka_image_set_meta_decoded` (routed image op 4) stamps
//   fresh records at load (img_id/nat/dec all 0, failed 0), so
//   op 224 answers 0 on a fresh load; a stamp/restamp moves it in
//   the stamped document only; a failed record stamped with
//   adopted-looking natural dims and nonzero decoded dims weighs
//   under ops 194/209/211/212/213/214/215/216/217/218/219/220/221/222
//   AND op 223 AND op 224 (the pinned overlap, here weighed at
//   identity-gated decoded dims for the first time); a failed
//   record at img_id 0 falls OUT of op 224 AND op 222/op 223/op
//   219/op 220/op 221 while op 211/215/216/217 stay pinned (the
//   `img_id` term — pinned separation); a zero natural width OR
//   height drops that record from op 218/op 219/op 220/op 221/
//   op 217 while op 224 stays pinned — NO nat term, probe-verified:
//   nat 0x5 and nat 5x0 keep op 224 at 84 with op 215/223 pinned at
//   84/1 while op 221 stands at 0 (the nat separation, the leg
//   op 221 cannot answer); a zero DECODED width OR height charges
//   a zero term here with ops 215/221 while op 222/op 218/op 220
//   stay pinned (probe-verified: dec 0x9 and dec 3x0 restamps drop
//   op 224 to 0 while op 220 stands at 100 — the dec separation);
//   `dom_reset` clears `eng.images` outright, so a closed document
//   answers 0 and only an explicit reload restamps fresh records
//   there.
//
// WHAT
//   Loads disjoint fixtures side by side (page: p + two <img> —
//   two unadopted records; chrome: p + one <img> — one unadopted
//   record; probe-verified in raw/probe-batch105.c/.log), then
//   requires, from EITHER selection:
//   - fresh-load pin: no record stamped into yet, op 224, op 225 AND op 226 answer 0
//     in BOTH documents (op 223/222/221/220/219/218/217/216/211/209
//     and op 215/214/194 words 0, failed words 0, image counts
//     op 5 == 2/1), and op 19 fuses the two cores exactly as pinned
//     (page core op 208 == 1369, chrome == 1271, fused 2640/1271);
//   - selection independence: each document's own title (text
//     op 0) names only itself; op 224 reads identically from
//     either selection;
//   - adopted-control binding: routed image op 4 stamps land in
//     the NAMED document only: page idx 0 adopted not-failed
//     nat 20x10 dec 5x8 (img 7) -> op 224 stays 0 while
//     op 194 800 / op 209 1 / op 212 160 / op 213 1 / op 223 0 (the
//     failed-term control — an img_id-gated or ungated sum fails
//     here); chrome pinned at 0 throughout;
//   - overlap binding: page idx 1 failed with nat 5x5 and
//     dec 3x7 (img 9) -> op 224 page 84, op 223 page 1, op 222
//     page 1, op 221 page 84, op 220 page 100, op 219 -> 1,
//     op 218 -> 1, op 217 -> 1, op 216 -> 1, op 211 -> 1,
//     op 209 -> 2, op 214 100 / op 215 84, op 194 -> 900 AND
//     op 212 -> 244 (pinned overlap); idx 1 restamped failed with
//     img_id 0 nat 9x1 dec 2x3 -> op 224 falls to 0 WHILE op 215
//     stays pinned at 24, op 211/216/217 stay pinned at 1,
//     op 214 falls to 36, op 194/212 fall with the record to
//     800/160, op 209/213 to 1, op 218/op 219/op 220/op 221/
//     op 222/op 223 fall to 0 with it (the `img_id` separation —
//     probe-verified); idx 1 restamped failed img 4 nat 0x5
//     dec 3x7 -> op 224 climbs to 84 (nat_w 0 drops the record
//     from op 221/op 220/op 219/op 218/op 217 while op 224/op 223/
//     op 222/op 215/op 216 stay pinned at 84/1/1/84/1 — the nat
//     separation, NO nat term); idx 1 restamped nat 5x0:
//     op 224 stays 84 (nat_h 0 likewise); idx 1 restamped failed
//     img 4 nat 5x5 dec 0x9 -> op 224 falls to 0 (a zero decoded
//     dim charges a zero term here with ops 215/221 while op 222/
//     op 218/op 220 stay pinned at 1/1/100 — the dec separation);
//     idx 1 restamped dec 3x0 -> op 224 stays 0 (dec_h 0 likewise);
//   - restamp-failed mirror: page idx 0 restamped to failed
//     (img 7 kept, nat 20x10 dec 5x8) -> op 224 climbs to 160
//     (idx 0 weighs 5*8*4 = 160, idx 1 stands at dec_h 0 and
//     charges 0), op 215/op 221 climb to 160/160, op 222 -> 2,
//     op 223 pinned 1, op 219 pinned 1, WHILE op 194/209/212/213
//     stay pinned at 900/2/160/1 (the same records still pass the
//     adopted gate — the overlap from the other side);
//   - chrome mirror + out-of-range refusal + pure-read control:
//     chrome idx 0 stamped failed nat 4x4 dec 2x6 (img 11) ->
//     op 224 chrome 48, page pinned exactly at 160; an
//     out-of-range failed stamp (idx 99) moves nothing; from
//     EITHER selection both documents answer their standing
//     figures (page 160, chrome 48); repeated reads (and a far-arg
//     read) move no image/node count, no accounted byte (op 19
//     both selections + op 208 both documents), and no out_buf
//     byte (text op 50);
//   - both-dims natural-bytes binding (batch 106, op 228):
//     same stamps as op 227 but charging nat_w*nat_h*4 under
//     the both-dims gate: page idx 1 failed nat5x5 dec3x7 img9
//     -> op 228 page 100 with op 220/225 pinned 100 and op 227
//     pinned 1; img0 -> 0 with op 214 pinned 36; nat_w 0 /
//     nat_h 0 -> 0 with op 224 pinned 84; dec_w 0 / dec_h 0 ->
//     0 WHILE op 225/220 stay pinned 100 (the dec separation —
//     op 225 has NO dec term); idx 0 restamp failed nat20x10
//     dec5x8 -> op 228 page 800 (idx 1 at dec_h 0 falls out
//     while op 225 climbs to 900); chrome failed nat4x4
//     dec2x6 -> op 228 chrome 64, page pinned 800; OOR stamp
//     moves nothing; reset/reload pins as for op 227;
//   - both-dims decoded-bytes binding (batch 107, op 229):
//     same stamps as op 228 but charging dec_w*dec_h*4 under
//     the both-dims gate: page idx 1 failed nat5x5 dec3x7 img9
//     -> op 229 page 84 with op 221 pinned 84 and op 228 at
//     100 (nat/dec twin separation); img0 -> 0 with op 215
//     pinned 24; nat_w 0 / nat_h 0 -> 0 WHILE op 224 stays
//     pinned 84 (the nat separation — op 224 has NO nat
//     term); dec_w 0 / dec_h 0 -> 0 WHILE op 225/220 stay
//     pinned 100 (the dec separation); idx 0 restamp failed
//     nat20x10 dec5x8 -> op 229 page 160 with op 224 pinned
//     160 and op 228 at 800; chrome failed nat4x4 dec2x6 ->
//     op 229 chrome 48, page pinned 160; OOR stamp moves
//     nothing; reset/reload pins as for op 228;
//   - reset pin: the routed lifecycle reset closes the NAMED
//     document only — op 224 falls to 0 there (the image records
//     cleared), chrome pins exactly at 48 (op 224); a reload
//     restamps only that document (fresh unadopted records: ops
//     211/214/215/216/217/218/219/220/221/222/223/224 back to 0,
//     chrome pinned);
//   - legacy pin: numeric ops 5/19/112/113/114/115/116/117/194/
//     208/209/211/212/213/214/215/216/217/218/219/220/221/222/223/224/225/226/227
//     and text op 0 stand untouched; op 19 decomposes on the final
//     standing figures (page selection: op19 = op208(page) +
//     op208(chrome), no tabs registered in this judge; chrome
//     selection: op19 = op208(chrome)) and the selection-bound
//     `hokka_ledger_total_bytes` keeps exactly those fused
//     semantics under each selection (pinned); unknown doc_id /
//     unknown op (999) answer 0 and mutate nothing;
//     arg1/arg2/arg_bytes are IGNORED (far-out-of-range args still
//     answer the standing figures); no `__hk_*` prim exposes
//     `hokka_doc_state_op` (grep-verified in host/js_prims.c, #19).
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
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "hokka_core.h"

#define DOC_PAGE    0u
#define DOC_CHROME  1u
#define DOC_UNKNOWN 9u

// Batch-18 routed lifecycle op used here: reset (numeric).
#define LIFE_RESET 0u

// Batch-16/55/87/90/91/92/93/94/95/96/97/98/99/100/101 pinned reads
// re-pinned here (legacy pin leg): 0 nodes, 5 images, 19 ledger
// total (fused), 112 img_id, 113/114 nat dims, 115/116 decoded
// dims, 117 failed word, 194 adopted (natural) image bytes, 208
// gated core total, 209 adopted-image count, 211 failed-image
// count, 212 decoded-image bytes, 213 decoded-image count, 214
// failed nat bytes, 215 failed dec bytes, 216 failed dec count,
// 217 failed nat count, 218 failed∩adopted count, 219
// failed∩adopted dec count, 220 failed∩adopted nat bytes, 221
// failed∩adopted dec bytes, 222 failed-id count, 223
// failed-id dec count.
#define DOC_NODE_COUNT     0u
#define DOC_IMAGE_COUNT    5u
#define DOC_LEDGER_TOTAL   19u
#define DOC_IMAGE_ID       112u
#define DOC_IMAGE_NAT_W    113u
#define DOC_IMAGE_NAT_H    114u
#define DOC_IMAGE_DEC_W    115u
#define DOC_IMAGE_DEC_H    116u
#define DOC_IMAGE_FAILED           117u
#define DOC_LEDGER_IMAGE           194u
#define DOC_LEDGER_CORE            208u
#define DOC_LEDGER_ADOPTED         209u
#define DOC_IMAGE_FAILED_N         211u
#define DOC_IMAGE_DECODED_BYTES    212u
#define DOC_IMAGE_DECODED_COUNT    213u
#define DOC_IMAGE_FAILED_NAT_BYTES 214u
#define DOC_IMAGE_FAILED_DEC_BYTES 215u
#define DOC_IMAGE_FAILED_DEC_COUNT 216u
#define DOC_IMAGE_FAILED_NAT_COUNT 217u
#define DOC_IMAGE_FAILED_ADOPTED_COUNT      218u
#define DOC_IMAGE_FAILED_ADOPTED_DEC_COUNT  219u
#define DOC_IMAGE_FAILED_ADOPTED_NAT_BYTES  220u
#define DOC_IMAGE_FAILED_ADOPTED_DEC_BYTES  221u

// Batch-100 failed-with-img_id image count (pinned predecessor).
#define DOC_IMAGE_FAILED_ID_COUNT 222u

// Batch-101 failed-with-img_id decoded-image count (pinned
// predecessor in this judge).
#define DOC_IMAGE_FAILED_ID_DEC_COUNT 223u

// Batch-102 failed-with-img_id decoded-image bytes (pinned
// predecessor in this judge).
#define DOC_IMAGE_FAILED_ID_DEC_BYTES 224u

// Batch-103 failed-with-img_id natural-image bytes (pinned
// predecessor in this judge).
#define DOC_IMAGE_FAILED_ID_NAT_BYTES 225u

// Batch-104 failed-with-img_id natural-image count.
#define DOC_IMAGE_FAILED_ID_NAT_COUNT 226u

// Batch-105 failed-with-img_id both-dims image count (pinned
// predecessor in this judge).
#define DOC_IMAGE_FAILED_ID_BOTH_COUNT 227u

// Batch-106 failed-with-img_id both-dims natural-image bytes.
#define DOC_IMAGE_FAILED_ID_BOTH_NAT_BYTES 228u

// Batch-107 failed-with-img_id both-dims decoded-image bytes.
#define DOC_IMAGE_FAILED_ID_BOTH_DEC_BYTES 229u

// Batch-28 routed image stamp used as fixture setup: op 4
// SET_META_DECODED_FULL_DIMS (arg1 = index bits 0..30 | failed
// flag bit 31, arg2 = nat_w<<16 | nat_h, arg_bytes = img_id<<32 |
// dec_w<<16 | dec_h).
#define IMAGE_OP_SET_META_DECODED_DIMS 4u

// Batch-16 text ops pinned here (title binding + purity legs).
#define DOC_TEXT_TITLE   0u
#define DOC_TEXT_OUT_BUF 50u

static int g_fail = 0;

// Records one failed check.
static void check(int ok, const char *what) {
    if (!ok) { printf("FAIL %s\n", what); g_fail = 1; }
}

// Wraps a C string as a core slice.
static sl_u8 slice_of(const char *text) {
    sl_u8 slice = {(uint8_t *)text, (int64_t)strlen(text)};
    return slice;
}

// Legacy load of `html` into the selected document at `width`
// (fixture setup only).
static uint32_t legacy_load(const char *html, float width) {
    hokka_doc_reset();
    return hokka_load_html(slice_of(html), width);
}

// True when text op `op`'s slice in `doc_id` (arg1 = 0)
// byte-equals `want`.
static int slice_equals_str(uint32_t op, uint32_t doc_id, const char *want) {
    int64_t len = -1;
    const uint8_t *slice =
        hokka_doc_state_op_text(op, doc_id, 0, slice_of(""), &len);
    size_t want_len = strlen(want);
    if (len < 0 || (size_t)len != want_len) { return 0; }
    if (want_len == 0) { return 1; }
    return slice && memcmp(slice, want, want_len) == 0;
}

// Length of text op `op`'s slice in `doc_id` (arg1 as given),
// or -1 on refusal.
static int64_t slice_len(uint32_t op, uint32_t doc_id, uint32_t arg1) {
    int64_t len = -1;
    (void)hokka_doc_state_op_text(op, doc_id, arg1, slice_of(""), &len);
    return len;
}

// Disjoint fixtures (probe-verified; raw/probe-batch103.c): page
// carries two <img> records, chrome one; neither carries a style
// or script. Every record stands unadopted (img_id/nat/dec 0)
// and unfailed at load. Titles page-fbdec / chrome-fbdec give
// fresh cores page 1369 / chrome 1271 (probe-batch103).
static const char kPageHtml[] =
    "<!doctype html><html><head><title>page-fbdec</title></head><body>"
    "<p id=pageone>hi</p><img src=page102.png><img src=page2-102.png>"
    "</body></html>";
static const char kChromeHtml[] =
    "<!doctype html><html><head><title>chrome-fbdec</title></head><body>"
    "<p id=chromex>z</p><img src=chrome102.png>"
    "</body></html>";

static const char kPageTitle[] = "page-fbdec";
static const char kChromeTitle[] = "chrome-fbdec";

// Probe-verified standing figures on these fixtures: fresh loads
// (no stamps) — page core 1369, chrome core 1271, page fused
// op 19 under page selection 2640 = 1369+1271, chrome 1271.
#define PAGE_CORE_FRESH    1369ULL
#define CHROME_CORE_FRESH  1271ULL

// arg1 packing for routed image op 4 (batch-28 idiom, copied here
// so this judge stays independent of the batch-28 judge).
static uint32_t dims_arg1(uint32_t idx, uint32_t failed) {
    return (failed ? 0x80000000u : 0u) | (idx & 0x7FFFFFFFu);
}

// Stamps image record `idx` of `doc_id` through routed image op 4:
// full img_id, nat/dec dims (16-bit fields), failed flag.
static void stamp_image(uint32_t doc_id, uint32_t idx, uint32_t failed,
                        uint32_t img_id, uint32_t nat_w, uint32_t nat_h,
                        uint32_t dec_w, uint32_t dec_h) {
    uint32_t arg2 = (nat_w << 16) | nat_h;
    uint64_t arg_bytes = ((uint64_t)img_id << 32) |
                         ((uint64_t)dec_w << 16) | dec_h;
    (void)hokka_image_op(IMAGE_OP_SET_META_DECODED_DIMS, doc_id,
                         dims_arg1(idx, failed), arg2, arg_bytes);
}

int main(int argc, char **argv) {
    goose_init(argc, argv);

    // Setup: disjoint fixtures side by side (legacy selection-bound
    // loads are fixture setup only; every read below is routed).
    (void)hokka_doc_select(DOC_PAGE);
    (void)legacy_load(kPageHtml, 800.0f);
    (void)hokka_doc_select(DOC_CHROME);
    (void)legacy_load(kChromeHtml, 1024.0f);
    (void)hokka_doc_select(DOC_PAGE);

    const uint64_t page_nodes = hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0);
    const uint64_t chrome_nodes = hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0);

    // 1. Fresh-load pin: no record stamped — op 224 answers 0 in
    //    both documents (op 221/220/219/218/217/216/211/209 and
    //    failed words 0, image counts 2/1), op 19 fuses the two
    //    cores with no other term (page 2640 = 1369+1271, chrome
    //    1271 — probe-verified), op 208 pins the cores.
    {
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 0,
              "fresh loads: op 222 answers 0 in both documents (no failed record carries an img_id)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_PAGE, 0, 0, 0) == 0,
              "fresh loads: op 223 answers 0 in both documents (no failed record carries an img_id at decoded dims)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0,
              "fresh loads: op 224 answers 0 in both documents (no failed record carries an img_id)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0,
              "fresh loads: op 225 answers 0 in both documents (no failed record carries an img_id)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 0,
              "fresh loads: op 226 answers 0 in both documents (no failed record carries an img_id at natural dims)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 0,
              "fresh loads: op 227 answers 0 in both documents (no failed record stands at both dims)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0,
              "fresh loads: op 228 answers 0 in both documents (no failed-with-img_id both-dims natural bytes)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0,
              "fresh loads: op 229 answers 0 in both documents (no failed-with-img_id both-dims decoded bytes)");
        check(hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_LEDGER_ADOPTED, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED, DOC_PAGE, 1, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED, DOC_CHROME, 0, 0, 0) == 0,
              "fresh loads: records unfailed/unadopted (ops 209/211 and failed words 0)");
        check(hokka_doc_state_op(DOC_LEDGER_CORE, DOC_PAGE, 0, 0, 0) == PAGE_CORE_FRESH &&
              hokka_doc_state_op(DOC_LEDGER_CORE, DOC_CHROME, 0, 0, 0) == CHROME_CORE_FRESH &&
              hokka_doc_state_op(DOC_LEDGER_TOTAL, DOC_PAGE, 0, 0, 0) ==
                  PAGE_CORE_FRESH + CHROME_CORE_FRESH &&
              hokka_doc_state_op(DOC_LEDGER_TOTAL, DOC_CHROME, 0, 0, 0) == CHROME_CORE_FRESH,
              "fresh loads: op 19 fuses the probe cores exactly (2640/1271)");
    }

    // 2. Selection independence: each document's own title names
    //    only itself; op 222 answers identically from either
    //    selection (here both still stand at 0 — the discriminating
    //    cross-selection reads ride leg 6 on nonzero figures).
    {
        (void)hokka_doc_select(DOC_CHROME);
        check(slice_equals_str(DOC_TEXT_TITLE, DOC_CHROME, kChromeTitle) &&
              slice_equals_str(DOC_TEXT_TITLE, DOC_PAGE, kPageTitle) &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_COUNT, DOC_PAGE, 0, 0, 0) == 0,
              "op 222 identical from chrome selection (fresh figures)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_COUNT, DOC_CHROME, 0, 0, 0) == 0,
              "op 223 identical from chrome selection (fresh figures)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0,
              "op 224 identical from chrome selection (fresh figures)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0,
              "op 225 identical from chrome selection (fresh figures)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 0,
              "op 226 identical from chrome selection (fresh figures)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 0,
              "op 227 identical from chrome selection (fresh figures)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0,
              "op 228 identical from chrome selection (fresh figures)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0,
              "op 229 identical from chrome selection (fresh figures)");
        (void)hokka_doc_select(DOC_PAGE);
        check(slice_equals_str(DOC_TEXT_TITLE, DOC_PAGE, kPageTitle) &&
              slice_equals_str(DOC_TEXT_TITLE, DOC_CHROME, kChromeTitle) &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_COUNT, DOC_PAGE, 0, 0, 0) == 0,
              "op 222 identical from page selection (selection-independent)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_COUNT, DOC_CHROME, 0, 0, 0) == 0,
              "op 223 identical from page selection (selection-independent)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "op 224 identical from page selection (selection-independent)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "op 225 identical from page selection (selection-independent)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_COUNT, DOC_CHROME, 0, 0, 0) == 0,
              "op 226 identical from page selection (selection-independent)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 0,
              "op 227 identical from page selection (selection-independent)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0,
              "op 228 identical from page selection (selection-independent)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0,
              "op 229 identical from page selection (selection-independent)");
    }

    // 3. Adopted-control binding: page idx 0 adopted not-failed
    //    nat 20x10 dec 5x8 (img 7): op 222 stays 0 while
    //    op 194 800 / op 209 1 / op 212 160 / op 213 1 (the
    //    failed-term control — an img_id-gated or ungated count
    //    fails here), chrome pinned at 0.
    {
        stamp_image(DOC_PAGE, 0, 0, 7, 20, 10, 5, 8);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_LEDGER_IMAGE, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_LEDGER_ADOPTED, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_CHROME, 0, 0, 0) == 0,
              "page idx 0 adopted not-failed: op 222 stays 0 (failed-term control), op 209 1");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_COUNT, DOC_CHROME, 0, 0, 0) == 0,
              "page idx 0 adopted not-failed: op 223 stays 0 (failed-term control), op 213 1");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0,
              "page idx 0 adopted not-failed: op 224 stays 0 (failed-term control), op 212 160");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0,
              "page idx 0 adopted not-failed: op 225 stays 0 (failed-term control), op 214 0");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 0,
              "page idx 0 adopted not-failed: op 226 stays 0 (failed-term control), op 217 0");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 0,
              "page idx 0 adopted not-failed: op 227 stays 0 (failed-term control), op 219 0");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0,
              "page idx 0 adopted not-failed: op 228 stays 0 (failed-term control), op 220 0");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0,
              "page idx 0 adopted not-failed: op 229 stays 0 (failed-term control), op 221 0");
    }

    // 4. Overlap binding: page idx 1 failed with nat 5x5 and
    //    dec 3x7 (img 9): op 222 page 1, op 221 84, op 220 100,
    //    op 219/218/217/216/211 -> 1, op 209 -> 2, op 214 100 /
    //    op 215 84, op 194 -> 900 AND op 212 -> 244 (pinned
    //    overlap). Idx 1 restamped failed with img_id 0 nat 9x1
    //    dec 2x3: op 222 falls to 0 WHILE op 211/216/217 stay
    //    pinned at 1, op 215 stays 24, op 214 falls to 36,
    //    op 194/212 fall with the record to 800/160, op 209/213 to
    //    1, op 218/219/220/221 fall to 0 with it (the `img_id`
    //    separation — probe-verified). Idx 1 restamped failed
    //    img 4 nat 0x5 dec 3x7: op 222 climbs to 1 (nat_w 0 drops
    //    the record from op 218/219/220/221/217 while op 222 stays
    //    pinned — the nat separation, NO nat term). Idx 1
    //    restamped nat 5x0: op 222 stays 1 (nat_h 0 likewise).
    //    Idx 1 restamped failed img 4 nat 5x5 dec 0x9: op 222
    //    stays 1 (dec_w 0 drops op 219/op 216 while this count
    //    stands — the dec separation, NO dec term) while op 220
    //    climbs to 100, op 221 stays 0, op 218 climbs to 1,
    //    op 216 falls to 0, op 215 to 0, op 213 to 1, op 194/209 to
    //    900/2, op 212 stays 160, op 217 climbs to 1. Idx 1
    //    restamped dec 3x0: op 222 stays 1 (dec_h 0 likewise).
    {
        stamp_image(DOC_PAGE, 1, 1, 9, 5, 5, 3, 7);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED, DOC_PAGE, 1, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84 &&
              hokka_doc_state_op(DOC_LEDGER_IMAGE, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_BYTES, DOC_PAGE, 0, 0, 0) == 244 &&
              hokka_doc_state_op(DOC_LEDGER_ADOPTED, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_CHROME, 0, 0, 0) == 0,
              "page idx 1 failed nat5x5 dec3x7 img9: op 222 page 1 (failed record carries an img_id)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_COUNT, DOC_CHROME, 0, 0, 0) == 0,
              "page idx 1 failed nat5x5 dec3x7 img9: op 223 page 1 (failed-with-img_id record stands decoded)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "page idx 1 failed nat5x5 dec3x7 img9: op 224 page 84 (failed-with-img_id decoded bytes)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "page idx 1 failed nat5x5 dec3x7 img9: op 225 page 100 (failed-with-img_id natural bytes)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_COUNT, DOC_CHROME, 0, 0, 0) == 0,
              "page idx 1 failed nat5x5 dec3x7 img9: op 226 page 1 (failed-with-img_id natural count)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 0,
              "page idx 1 failed nat5x5 dec3x7 img9: op 227 page 1 (failed-with-img_id both-dims count)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "page idx 1 failed nat5x5 dec3x7 img9: op 228 page 100 (failed-with-img_id both-dims natural bytes), op 220/227 pinned 100/1");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "page idx 1 failed nat5x5 dec3x7 img9: op 229 page 84 (failed-with-img_id both-dims decoded bytes), op 221/227 pinned 84/1");
        stamp_image(DOC_PAGE, 1, 1, 0, 9, 1, 2, 3);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_ID, DOC_PAGE, 1, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_NAT_W, DOC_PAGE, 1, 0, 0) == 9 &&
              hokka_doc_state_op(DOC_IMAGE_NAT_H, DOC_PAGE, 1, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_DEC_W, DOC_PAGE, 1, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_DEC_H, DOC_PAGE, 1, 0, 0) == 3 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 24 &&
              hokka_doc_state_op(DOC_LEDGER_IMAGE, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_LEDGER_ADOPTED, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_COUNT, DOC_PAGE, 0, 0, 0) == 1,
              "page idx 1 failed img0 nat9x1 dec2x3: op 222 falls to 0, ops 216/217 pinned 1 (img_id separation)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 0,
              "page idx 1 failed img0 nat9x1 dec2x3: op 223 stays 0, op 216 pinned 1 (img_id separation)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 24 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_PAGE, 0, 0, 0) == 0,
              "page idx 1 failed img0 nat9x1 dec2x3: op 224 stays 0, op 215 pinned 24 (img_id separation)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_PAGE, 0, 0, 0) == 0,
              "page idx 1 failed img0 nat9x1 dec2x3: op 225 stays 0, op 214 pinned 36 (img_id separation)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_PAGE, 0, 0, 0) == 0,
              "page idx 1 failed img0 nat9x1 dec2x3: op 226 stays 0, op 217 pinned 1 (img_id separation)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_PAGE, 0, 0, 0) == 0,
              "page idx 1 failed img0 nat9x1 dec2x3: op 227 stays 0, op 217 pinned 1 (img_id separation)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0,
              "page idx 1 failed img0 nat9x1 dec2x3: op 228 stays 0, op 214 pinned 36 (img_id separation)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 24 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0,
              "page idx 1 failed img0 nat9x1 dec2x3: op 229 stays 0, op 215 pinned 24 (img_id separation)");
        stamp_image(DOC_PAGE, 1, 1, 4, 0, 5, 3, 7);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84 &&
              hokka_doc_state_op(DOC_IMAGE_ID, DOC_PAGE, 1, 0, 0) == 4 &&
              hokka_doc_state_op(DOC_IMAGE_NAT_W, DOC_PAGE, 1, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_NAT_H, DOC_PAGE, 1, 0, 0) == 5 &&
              hokka_doc_state_op(DOC_IMAGE_DEC_W, DOC_PAGE, 1, 0, 0) == 3 &&
              hokka_doc_state_op(DOC_IMAGE_DEC_H, DOC_PAGE, 1, 0, 0) == 7 &&
              hokka_doc_state_op(DOC_LEDGER_IMAGE, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_LEDGER_ADOPTED, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_COUNT, DOC_PAGE, 0, 0, 0) == 1,
              "page idx 1 failed img4 nat0x5 dec3x7: op 222 climbs to 1, ops 217/218 pinned 0 (nat separation)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_PAGE, 0, 0, 0) == 1,
              "page idx 1 failed img4 nat0x5 dec3x7: op 223 climbs to 1, op 219 pinned 0 (nat separation, NO nat term)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84,
              "page idx 1 failed img4 nat0x5 dec3x7: op 224 climbs to 84, op 221 pinned 0 (nat separation, NO nat term)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84,
              "page idx 1 failed img4 nat0x5 dec3x7: op 225 charge is 0 (zero natural dim), op 224 pinned 84 (nat separation, NO nat-nonzero term)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_COUNT, DOC_PAGE, 0, 0, 0) == 0,
              "page idx 1 failed img4 nat0x5 dec3x7: op 226 falls to 0 (nat_w 0 drops the record), ops 222/223 pinned 1 (nat separation)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1,
              "page idx 1 failed img4 nat0x5 dec3x7: op 227 falls to 0 (nat_w 0 drops the record), ops 222/223 pinned 1 (nat separation)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0,
              "page idx 1 failed img4 nat0x5 dec3x7: op 228 falls to 0 (nat_w 0 drops the record), op 224 pinned 84 (nat separation)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0,
              "page idx 1 failed img4 nat0x5 dec3x7: op 229 falls to 0 (nat_w 0 drops the record), op 224 pinned 84 (nat separation)");
        stamp_image(DOC_PAGE, 1, 1, 4, 5, 0, 3, 7);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84 &&
              hokka_doc_state_op(DOC_IMAGE_NAT_W, DOC_PAGE, 1, 0, 0) == 5 &&
              hokka_doc_state_op(DOC_IMAGE_NAT_H, DOC_PAGE, 1, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_LEDGER_ADOPTED, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_COUNT, DOC_PAGE, 0, 0, 0) == 1,
              "page idx 1 failed nat5x0: op 222 stays 1 (nat_h 0 charges nothing either), op 211 pinned");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 0,
              "page idx 1 failed nat5x0: op 223 stays 1 (nat_h 0 likewise), op 219 pinned 0");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0,
              "page idx 1 failed nat5x0: op 224 stays 84 (nat_h 0 likewise), op 221 pinned 0");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84,
              "page idx 1 failed nat5x0: op 225 stays 0 (nat_h 0 likewise), op 224 pinned 84");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0,
              "page idx 1 failed nat5x0: op 226 stays 0 (nat_h 0 likewise), op 222 pinned 1");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0,
              "page idx 1 failed nat5x0: op 227 stays 0 (nat_h 0 likewise), op 222 pinned 1");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0,
              "page idx 1 failed nat5x0: op 228 stays 0 (nat_h 0 likewise), op 222 pinned 1");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_PAGE, 0, 0, 0) == 1,
              "page idx 1 failed nat5x0: op 229 stays 0 (nat_h 0 likewise), op 224 pinned 84");
        stamp_image(DOC_PAGE, 1, 1, 4, 5, 5, 0, 9);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_DEC_W, DOC_PAGE, 1, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_DEC_H, DOC_PAGE, 1, 0, 0) == 9 &&
              hokka_doc_state_op(DOC_LEDGER_IMAGE, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_LEDGER_ADOPTED, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_CHROME, 0, 0, 0) == 0,
              "page idx 1 failed img4 nat5x5 dec0x9: op 222 stays 1, ops 216/219 pinned 0 (dec separation)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_COUNT, DOC_PAGE, 0, 0, 0) == 1,
              "page idx 1 failed img4 nat5x5 dec0x9: op 223 falls to 0, ops 218/222 pinned 1 (dec separation)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_PAGE, 0, 0, 0) == 1,
              "page idx 1 failed img4 nat5x5 dec0x9: op 224 charge is 0 (zero decoded dim), ops 220/222 (dec separation)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_PAGE, 0, 0, 0) == 1,
              "page idx 1 failed img4 nat5x5 dec0x9: op 225 stays 100 (NO dec term), op 224 pinned 0 (dec separation)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_PAGE, 0, 0, 0) == 1,
              "page idx 1 failed img4 nat5x5 dec0x9: op 226 stays 1 (NO dec term), op 223 pinned 0 (dec separation)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 0,
              "page idx 1 failed img4 nat5x5 dec0x9: op 227 falls to 0 (dec_w 0 drops the record), ops 222/226 pinned 1 (dec separation)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0,
              "page idx 1 failed img4 nat5x5 dec0x9: op 228 drops to 0 (dec_w 0 drops the record), ops 220/225 pinned 100 (dec separation, NO dec term in op 225)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0,
              "page idx 1 failed img4 nat5x5 dec0x9: op 229 drops to 0 (dec_w 0 drops the record), op 225 pinned 100 (dec separation, NO dec term in op 225)");
        stamp_image(DOC_PAGE, 1, 1, 4, 5, 5, 3, 0);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_DEC_W, DOC_PAGE, 1, 0, 0) == 3 &&
              hokka_doc_state_op(DOC_IMAGE_DEC_H, DOC_PAGE, 1, 0, 0) == 0,
              "page idx 1 failed img4 nat5x5 dec3x0: op 222 stays 1 (dec_h 0 likewise), op 211 pinned");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_PAGE, 0, 0, 0) == 1,
              "page idx 1 failed img4 nat5x5 dec3x0: op 223 stays 0 (dec_h 0 likewise), op 222 pinned 1");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_PAGE, 0, 0, 0) == 1,
              "page idx 1 failed img4 nat5x5 dec3x0: op 224 stays 0 (dec_h 0 likewise), op 222 pinned 1");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0,
              "page idx 1 failed img4 nat5x5 dec3x0: op 225 stays 100 (dec_h 0 likewise, NO dec term)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 0,
              "page idx 1 failed img4 nat5x5 dec3x0: op 226 stays 1 (dec_h 0 likewise, NO dec term)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 0,
              "page idx 1 failed img4 nat5x5 dec3x0: op 227 stays 0 (dec_h 0 likewise)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 0,
              "page idx 1 failed img4 nat5x5 dec3x0: op 228 stays 0 (dec_h 0 likewise), op 225 pinned 100");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0,
              "page idx 1 failed img4 nat5x5 dec3x0: op 229 stays 0 (dec_h 0 likewise), op 225 pinned 100");
    }

    // 5. Restamp-failed mirror: page idx 0 restamped to failed
    //    (img 7 kept, nat 20x10 dec 5x8): op 222 climbs to 2,
    //    op 218 -> 2, op 219 pinned 1, op 217 -> 2, op 216 pinned 1,
    //    op 211 -> 2, op 214 900 / op 215 160, op 220 900 / op 221
    //    160, WHILE op 194/209/212/213 stay pinned at 900/2/160/1
    //    (the same records still pass the adopted gate — the
    //    overlap from the other side).
    {
        stamp_image(DOC_PAGE, 0, 1, 7, 20, 10, 5, 8);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_LEDGER_IMAGE, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_LEDGER_ADOPTED, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_CHROME, 0, 0, 0) == 0,
              "page idx 0 restamped failed: op 222 page 2, op 218 page 2 (both failed records carry img_ids)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_COUNT, DOC_CHROME, 0, 0, 0) == 0,
              "page idx 0 restamped failed: op 223 page 1 (idx 0 decoded, idx 1 at dec_h 0), op 219 pinned 1");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_PAGE, 0, 0, 0) == 2,
              "page idx 0 restamped failed: op 224 page 160, op 215/221 pinned 160");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160,
              "page idx 0 restamped failed: op 225 page 900, op 224 pinned 160 (nat/dec twin separation)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_COUNT, DOC_PAGE, 0, 0, 0) == 2,
              "page idx 0 restamped failed: op 226 page 2 (idx 0 decoded, idx 1 at dec_h 0 only), op 223 pinned 1");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1,
              "page idx 0 restamped failed: op 227 page 1 (idx 0 both-dims, idx 1 at dec_h 0), op 219 pinned 1");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1,
              "page idx 0 restamped failed: op 228 page 800 (idx 0 both-dims nat 20x10, idx 1 at dec_h 0), op 225 pinned 900 (dec separation)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800,
              "page idx 0 restamped failed: op 229 page 160 (idx 0 both-dims dec 5x8, idx 1 at dec_h 0), op 228 pinned 800 (nat/dec twin separation)");
    }

    // 6. Chrome mirror + out-of-range refusal + pure-read
    //    control: chrome idx 0 stamped failed nat 4x4 dec 2x6
    //    (img 11): op 222 chrome 1, op 221 chrome 48, op 220 chrome
    //    64, op 219/218/217/216/211 chrome 1, op 209 chrome 1,
    //    op 214 chrome 64 / op 215 chrome 48, op 194 chrome 64 /
    //    op 212 chrome 48 / op 213 chrome 1 (overlap pinned), page
    //    pins exactly at op 222 2 / op 218 2. An out-of-range failed
    //    stamp (idx 99) moves nothing. From EITHER selection both
    //    documents answer their standing figures (page 2, chrome
    //    1); repeated reads (and a far-arg read) move no image/node
    //    count, no accounted byte (op 19 both selections + op 208
    //    both documents), and no out_buf byte (text op 50).
    {
        stamp_image(DOC_CHROME, 0, 1, 11, 4, 4, 2, 6);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_DEC_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_LEDGER_ADOPTED, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48 &&
              hokka_doc_state_op(DOC_LEDGER_IMAGE, DOC_CHROME, 0, 0, 0) == 64 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_BYTES, DOC_CHROME, 0, 0, 0) == 48 &&
              hokka_doc_state_op(DOC_IMAGE_DECODED_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 2,
              "chrome idx 0 failed nat4x4 dec2x6: op 222 chrome 1, page pinned 2");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1,
              "chrome idx 0 failed nat4x4 dec2x6: op 223 chrome 1, page pinned 1");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160,
              "chrome idx 0 failed nat4x4 dec2x6: op 224 chrome 48, page pinned 160");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900,
              "chrome idx 0 failed nat4x4 dec2x6: op 225 chrome 64, page pinned 900");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 2,
              "chrome idx 0 failed nat4x4 dec2x6: op 226 chrome 1, page pinned 2");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1,
              "chrome idx 0 failed nat4x4 dec2x6: op 227 chrome 1, page pinned 1");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800,
              "chrome idx 0 failed nat4x4 dec2x6: op 228 chrome 64, page pinned 800");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160,
              "chrome idx 0 failed nat4x4 dec2x6: op 229 chrome 48, page pinned 160");
        stamp_image(DOC_PAGE, 99, 1, 3, 8, 8, 8, 8);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_CHROME, 0, 0, 0) == 1,
              "out-of-range failed stamp (idx 99) moves no failed-with-img_id count");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_CHROME, 0, 0, 0) == 1,
              "out-of-range failed stamp (idx 99) moves no failed-with-img_id decoded count");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE, 0, 0, 0) == 2,
              "out-of-range failed stamp (idx 99) moves no failed-with-img_id decoded bytes");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE, 0, 0, 0) == 2,
              "out-of-range failed stamp (idx 99) moves no failed-with-img_id natural bytes");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE, 0, 0, 0) == 2,
              "out-of-range failed stamp (idx 99) moves no failed-with-img_id natural count");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE, 0, 0, 0) == 2,
              "out-of-range failed stamp (idx 99) moves no failed-with-img_id both-dims count");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE, 0, 0, 0) == 2,
              "out-of-range failed stamp (idx 99) moves no failed-with-img_id both-dims natural bytes");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE, 0, 0, 0) == 2,
              "out-of-range failed stamp (idx 99) moves no failed-with-img_id both-dims decoded bytes");

        const uint64_t fused_page = hokka_doc_state_op(DOC_LEDGER_TOTAL, DOC_PAGE, 0, 0, 0);
        const uint64_t fused_chrome = hokka_doc_state_op(DOC_LEDGER_TOTAL, DOC_CHROME, 0, 0, 0);
        (void)hokka_doc_select(DOC_CHROME);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_PAGE, 4242u, 7u, 99ULL) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_COUNT, DOC_PAGE, 0, 0, 0) == 2,
              "nonzero op 222 identical from chrome selection (far args ignored)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_COUNT, DOC_PAGE, 4242u, 7u, 99ULL) == 1,
              "nonzero op 223 identical from chrome selection (far args ignored)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_BYTES, DOC_PAGE, 4242u, 7u, 99ULL) == 160,
              "nonzero op 224 identical from chrome selection (far args ignored)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_PAGE, 4242u, 7u, 99ULL) == 900,
              "nonzero op 225 identical from chrome selection (far args ignored)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_COUNT, DOC_PAGE, 4242u, 7u, 99ULL) == 2,
              "nonzero op 226 identical from chrome selection (far args ignored)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_PAGE, 4242u, 7u, 99ULL) == 1,
              "nonzero op 227 identical from chrome selection (far args ignored)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_NAT_BYTES, DOC_PAGE, 4242u, 7u, 99ULL) == 800,
              "nonzero op 228 identical from chrome selection (far args ignored)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_DEC_BYTES, DOC_PAGE, 4242u, 7u, 99ULL) == 160,
              "nonzero op 229 identical from chrome selection (far args ignored)");
        (void)hokka_doc_select(DOC_PAGE);
        const int64_t out_len = slice_len(DOC_TEXT_OUT_BUF, DOC_PAGE, 0);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) == page_nodes &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) == chrome_nodes &&
              hokka_doc_state_op(DOC_LEDGER_TOTAL, DOC_PAGE, 0, 0, 0) == fused_page &&
              hokka_doc_state_op(DOC_LEDGER_TOTAL, DOC_CHROME, 0, 0, 0) == fused_chrome &&
              slice_len(DOC_TEXT_OUT_BUF, DOC_PAGE, 0) == out_len,
              "pure reads: op 222/counts/bytes/out_buf unmoved (page selection)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              slice_len(DOC_TEXT_OUT_BUF, DOC_PAGE, 0) == out_len,
              "pure reads: op 223/counts/bytes/out_buf unmoved (page selection)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48 &&
              slice_len(DOC_TEXT_OUT_BUF, DOC_PAGE, 0) == out_len,
              "pure reads: op 224/counts/bytes/out_buf unmoved (page selection)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64 &&
              slice_len(DOC_TEXT_OUT_BUF, DOC_PAGE, 0) == out_len,
              "pure reads: op 225/counts/bytes/out_buf unmoved (page selection)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              slice_len(DOC_TEXT_OUT_BUF, DOC_PAGE, 0) == out_len,
              "pure reads: op 226/counts/bytes/out_buf unmoved (page selection)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              slice_len(DOC_TEXT_OUT_BUF, DOC_PAGE, 0) == out_len,
              "pure reads: op 227/counts/bytes/out_buf unmoved (page selection)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64 &&
              slice_len(DOC_TEXT_OUT_BUF, DOC_PAGE, 0) == out_len,
              "pure reads: op 228/counts/bytes/out_buf unmoved (page selection)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48 &&
              slice_len(DOC_TEXT_OUT_BUF, DOC_PAGE, 0) == out_len,
              "pure reads: op 229/counts/bytes/out_buf unmoved (page selection)");
    }

    // 7. Reset pin: the routed lifecycle reset closes the NAMED
    //    document only — op 222 falls to 0 there (image records
    //    cleared; node/image counts 0), op 211 falls with them,
    //    chrome pins exactly at 1 (op 222). A reload restamps only
    //    that document (fresh unadopted records: ops
    //    211/214/215/216/217/218/219/220/221/222 back to 0, chrome
    //    pinned).
    {
        check(hokka_doc_lifecycle_op(LIFE_RESET, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48,
              "page reset: op 222 falls to 0 with cleared records, chrome pinned 1");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_DEC_COUNT, DOC_CHROME, 0, 0, 0) == 1,
              "page reset: op 223 falls to 0 with cleared records, chrome pinned 1");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48,
              "page reset: op 224 falls to 0 with cleared records, chrome pinned 48");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64,
              "page reset: op 225 falls to 0 with cleared records, chrome pinned 64");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_COUNT, DOC_CHROME, 0, 0, 0) == 1,
              "page reset: op 226 falls to 0 with cleared records, chrome pinned 1");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_COUNT, DOC_CHROME, 0, 0, 0) == 1,
              "page reset: op 227 falls to 0 with cleared records, chrome pinned 1");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64,
              "page reset: op 228 falls to 0 with cleared records, chrome pinned 64");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48,
              "page reset: op 229 falls to 0 with cleared records, chrome pinned 48");
        (void)hokka_doc_select(DOC_PAGE);
        (void)legacy_load(kPageHtml, 800.0f);
        (void)hokka_doc_select(DOC_PAGE);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_COUNT, DOC_CHROME, 0, 0, 0) == 1,
              "page reload restamps its records (ops 211/214/215/216/217/218/219/220/221/222 0); chrome pinned 1");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE, 0, 0, 0) == 2,
              "page reload restamps its records (ops 211/214/215/216/217/218/219/220/221/222/223 0); chrome pinned 1");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 0,
              "page reload restamps its records (ops 211/214/215/216/217/218/219/220/221/222/223/224 0); chrome pinned 48");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 0,
              "page reload restamps its records (ops 211/214/215/216/217/218/219/220/221/222/223/224/225 0); chrome pinned 64");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 0,
              "page reload restamps its records (ops 211/214/215/216/217/218/219/220/221/222/223/224/225/226 0); chrome pinned 1");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 0,
              "page reload restamps its records (ops 211/214/215/216/217/218/219/220/221/222/223/224/225/226/227 0); chrome pinned 1");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 0,
              "page reload restamps its records (ops 211/214/215/216/217/218/219/220/221/222/223/224/225/226/227/228 0); chrome pinned 64");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 0,
              "page reload restamps its records (ops 211/214/215/216/217/218/219/220/221/222/223/224/225/226/227/228/229 0); chrome pinned 48");
    }

    // 8. Legacy pin + refusals: numeric ops 5/19/112/113/114/115/
    //    116/117/194/208/209/211/212/213/214/215/216/217/218/219/220/221/222/223
    //    and text op 0 stand untouched; on the final standing
    //    figures op 19 decomposes per selection (page:
    //    op208(page)+op208(chrome) — no tabs registered in this
    //    judge; chrome: op208(chrome)) and the selection-bound
    //    `hokka_ledger_total_bytes` keeps exactly those fused
    //    semantics under each selection; unknown doc_id answers
    //    0 for op 222/223/224/225/226/227, an unknown op (999) answers 0 from either
    //    document, arg1/arg2/arg_bytes are IGNORED
    //    (far-out-of-range args still answer the standing
    //    figures); none of the refusals mutates anything.
    {
        check(hokka_doc_state_op(DOC_LEDGER_TOTAL, DOC_PAGE, 0, 0, 0) ==
                  hokka_doc_state_op(DOC_LEDGER_CORE, DOC_PAGE, 0, 0, 0) +
                  hokka_doc_state_op(DOC_LEDGER_CORE, DOC_CHROME, 0, 0, 0) &&
              hokka_doc_state_op(DOC_LEDGER_TOTAL, DOC_CHROME, 0, 0, 0) ==
                  hokka_doc_state_op(DOC_LEDGER_CORE, DOC_CHROME, 0, 0, 0),
              "op 19 decomposition pinned on final figures (page fused, chrome alone)");
        (void)hokka_doc_select(DOC_PAGE);
        check(hokka_ledger_total_bytes() ==
                  hokka_doc_state_op(DOC_LEDGER_TOTAL, DOC_PAGE, 0, 0, 0),
              "legacy hokka_ledger_total_bytes under page selection keeps fused semantics (pinned)");
        (void)hokka_doc_select(DOC_CHROME);
        check(hokka_ledger_total_bytes() ==
                  hokka_doc_state_op(DOC_LEDGER_TOTAL, DOC_CHROME, 0, 0, 0),
              "legacy hokka_ledger_total_bytes under chrome selection keeps lone semantics (pinned)");
        (void)hokka_doc_select(DOC_PAGE);
        check(hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) == page_nodes &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) == chrome_nodes &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              slice_equals_str(DOC_TEXT_TITLE, DOC_PAGE, kPageTitle) &&
              slice_equals_str(DOC_TEXT_TITLE, DOC_CHROME, kChromeTitle),
              "batch-16 pinned reads stand (counts, titles)");

        const uint64_t page_failed_id_count = hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_PAGE, 0, 0, 0);
        const uint64_t chrome_failed_id_count = hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_CHROME, 0, 0, 0);
        const uint64_t page_failed_adopted_count = hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_COUNT, DOC_PAGE, 0, 0, 0);
        const uint64_t chrome_failed_adopted_count = hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_COUNT, DOC_CHROME, 0, 0, 0);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_UNKNOWN, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_COUNT, DOC_UNKNOWN, 0, 0, 0) == 0,
              "op 222 with unknown doc_id answers 0");
        const uint64_t page_failed_id_dec_count = hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_COUNT, DOC_PAGE, 0, 0, 0);
        const uint64_t chrome_failed_id_dec_count = hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_COUNT, DOC_CHROME, 0, 0, 0);
        const uint64_t page_failed_id_dec_bytes = hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0);
        const uint64_t chrome_failed_id_dec_bytes = hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_BYTES, DOC_CHROME, 0, 0, 0);
        const uint64_t page_failed_id_nat_bytes = hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0);
        const uint64_t chrome_failed_id_nat_bytes = hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_CHROME, 0, 0, 0);
        const uint64_t page_failed_id_nat_count = hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_COUNT, DOC_PAGE, 0, 0, 0);
        const uint64_t page_failed_id_both_count = hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0);
        const uint64_t chrome_failed_id_both_count = hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_CHROME, 0, 0, 0);
        const uint64_t page_failed_id_both_nat_bytes = hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0);
        const uint64_t chrome_failed_id_both_nat_bytes = hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0);
        const uint64_t page_failed_id_both_dec_bytes = hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0);
        const uint64_t chrome_failed_id_both_dec_bytes = hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0);
        const uint64_t chrome_failed_id_nat_count = hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_COUNT, DOC_CHROME, 0, 0, 0);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_COUNT, DOC_UNKNOWN, 0, 0, 0) == 0,
              "op 223 with unknown doc_id answers 0");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_BYTES, DOC_UNKNOWN, 0, 0, 0) == 0,
              "op 224 with unknown doc_id answers 0");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_UNKNOWN, 0, 0, 0) == 0,
              "op 225 with unknown doc_id answers 0");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_COUNT, DOC_UNKNOWN, 0, 0, 0) == 0,
              "op 226 with unknown doc_id answers 0");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_UNKNOWN, 0, 0, 0) == 0,
              "op 227 with unknown doc_id answers 0");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_NAT_BYTES, DOC_UNKNOWN, 0, 0, 0) == 0,
              "op 228 with unknown doc_id answers 0");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_DEC_BYTES, DOC_UNKNOWN, 0, 0, 0) == 0,
              "op 229 with unknown doc_id answers 0");
        check(hokka_doc_state_op(999, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(999, DOC_CHROME, 0, 0, 0) == 0,
              "unknown numeric op 999 answers 0 from either document");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_PAGE, 4242u, 7u, 99ULL) == page_failed_id_count &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_CHROME, 4242u, 7u, 99ULL) == chrome_failed_id_count &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_COUNT, DOC_PAGE, 4242u, 7u, 99ULL) == page_failed_adopted_count &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_COUNT, DOC_CHROME, 4242u, 7u, 99ULL) == chrome_failed_adopted_count &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_COUNT, DOC_PAGE, 4242u, 7u, 99ULL) == page_failed_id_dec_count &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_COUNT, DOC_CHROME, 4242u, 7u, 99ULL) == chrome_failed_id_dec_count,
              "arg1/arg2/arg_bytes ignored: far-out-of-range args still answer standing figures");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_BYTES, DOC_PAGE, 4242u, 7u, 99ULL) == page_failed_id_dec_bytes &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_BYTES, DOC_CHROME, 4242u, 7u, 99ULL) == chrome_failed_id_dec_bytes,
              "arg1/arg2/arg_bytes ignored for op 224: far-out-of-range args still answer standing figures");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_PAGE, 4242u, 7u, 99ULL) == page_failed_id_nat_bytes &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_CHROME, 4242u, 7u, 99ULL) == chrome_failed_id_nat_bytes,
              "arg1/arg2/arg_bytes ignored for op 225: far-out-of-range args still answer standing figures");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_COUNT, DOC_PAGE, 4242u, 7u, 99ULL) == page_failed_id_nat_count &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_COUNT, DOC_CHROME, 4242u, 7u, 99ULL) == chrome_failed_id_nat_count,
              "arg1/arg2/arg_bytes ignored for op 226: far-out-of-range args still answer standing figures");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_PAGE, 4242u, 7u, 99ULL) == page_failed_id_both_count &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_CHROME, 4242u, 7u, 99ULL) == chrome_failed_id_both_count,
              "arg1/arg2/arg_bytes ignored for op 227: far-out-of-range args still answer standing figures");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_NAT_BYTES, DOC_PAGE, 4242u, 7u, 99ULL) == page_failed_id_both_nat_bytes &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_NAT_BYTES, DOC_CHROME, 4242u, 7u, 99ULL) == chrome_failed_id_both_nat_bytes,
              "arg1/arg2/arg_bytes ignored for op 228: far-out-of-range args still answer standing figures");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_DEC_BYTES, DOC_PAGE, 4242u, 7u, 99ULL) == page_failed_id_both_dec_bytes &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_DEC_BYTES, DOC_CHROME, 4242u, 7u, 99ULL) == chrome_failed_id_both_dec_bytes,
              "arg1/arg2/arg_bytes ignored for op 229: far-out-of-range args still answer standing figures");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_PAGE, 0, 0, 0) == page_failed_id_count &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_COUNT, DOC_CHROME, 0, 0, 0) == chrome_failed_id_count &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_COUNT, DOC_PAGE, 0, 0, 0) == page_failed_adopted_count &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ADOPTED_COUNT, DOC_CHROME, 0, 0, 0) == chrome_failed_adopted_count &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_COUNT, DOC_PAGE, 0, 0, 0) == page_failed_id_dec_count &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_COUNT, DOC_CHROME, 0, 0, 0) == chrome_failed_id_dec_count &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == page_failed_id_dec_bytes &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_DEC_BYTES, DOC_CHROME, 0, 0, 0) == chrome_failed_id_dec_bytes &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_PAGE, 0, 0, 0) == page_failed_id_nat_bytes &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_BYTES, DOC_CHROME, 0, 0, 0) == chrome_failed_id_nat_bytes &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_COUNT, DOC_PAGE, 0, 0, 0) == page_failed_id_nat_count &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == page_failed_id_both_count &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == chrome_failed_id_both_count &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == page_failed_id_both_nat_bytes &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == chrome_failed_id_both_nat_bytes &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_DEC_BYTES, DOC_PAGE, 0, 0, 0) == page_failed_id_both_dec_bytes &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == chrome_failed_id_both_dec_bytes &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_ID_NAT_COUNT, DOC_CHROME, 0, 0, 0) == chrome_failed_id_nat_count &&
              slice_len(999, DOC_PAGE, 0) == 0,
              "unknown-doc/op and ignored-arg reads mutate no figures or counts");
    }

    printf("RESULT %s\n", g_fail ? "FAIL" : "PASS");
    return g_fail ? 1 : 0;
}
