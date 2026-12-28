#!/usr/bin/env python3
"""Batch145 judge header rewrite (gen3): replace file header (up to #include)
with the op267 protagonist header, probe-verified numbers."""
import pathlib
p = pathlib.Path("judges/multidoc/unfailednatnatb_route_doc_test.c")
s = p.read_text()
start = s.index("// ============================================================================")
end = s.index("#include <stdint.h>")
header = r'''// ============================================================================
// judges/multidoc/unfailednatnatb_route_doc_test.c — the per-document
//            UNFAILED image NATURAL-gated NATURAL BYTES resolve in
//            the named document (batch 145)
// ============================================================================
//
// WHY
//   #206 stage 1: every earlier batch routed a named-document read of
//   some per-document state, but the UNFAILED image natural-gated
//   natural bytes (the records whose host decode stamp did not fail
//   at nonzero natural dims, weighed at natural dims) has no
//   aggregate read on the batch-16 numeric multiplex. Batches 90-144
//   filled the gated image-ledger matrix: the adopted gate
//   (img_id+nat, ops 194/209/212/213/230/231), the failed gate (ops
//   211/214/215/216/217/232/233/234/235/236/237/241), the
//   failed-with-img_id family (ops 222-229/238-240/242), the
//   failed∩adopted intersection (ops 218-221), the with-img_id
//   family (ops 243-248), the ungated totals (ops 249-255), the
//   unfailed record COUNT (batch 134, op 256), its natural-bytes
//   twin (batch 135, op 257), its decoded-bytes twin (batch 136,
//   op 258), its decoded-count twin (batch 137, op 259), its
//   natural-count twin (batch 138, op 260), its both-dims-count
//   twin (batch 139, op 261), its both-dims-natural-bytes twin
//   (batch 140, op 262), its both-dims-decoded-bytes twin
//   (batch 141, op 263), its decoded-gated-natural-bytes twin
//   (batch 142, op 264), its decoded-gated-decoded-bytes twin
//   (batch 143, op 265) and its natural-gated-decoded-bytes twin
//   (batch 144, op 266) — but a host auditing image adoption can
//   count the unfailed records (op 256), weigh the unfailed
//   records at natural dims without natural terms (op 257 — a
//   record at nat_w 0 still weighs a zero term there while
//   falling here — the nat separation), weigh the unfailed
//   records at decoded dims without natural terms (op 258 — the
//   ungated decoded twin: the same stamps weigh 160 there while
//   weighing 800 here — the charge separation), count the
//   unfailed records at decoded dims (op 259), count the
//   unfailed records at natural dims (op 260 — the count twin:
//   the same stamps count 1 there while weighing 800 here — the
//   count/charge separation), count the unfailed records at both
//   dims (op 261), weigh the unfailed records at both dims at
//   natural dims (op 262 — the both-dims twin: the same stamps
//   weigh 800 there while weighing 800 here — pinned overlap on
//   every stamp where the unfailed record stands at both dims;
//   separated structurally by the nat terms here against the
//   both-dims gate there), weigh the unfailed records at both
//   dims at decoded dims (op 263), weigh the unfailed records at
//   decoded dims at natural dims (op 264 — the same stamps weigh
//   800 there while weighing 800 here — pinned overlap on every
//   stamp where the unfailed record stands at both dims;
 //   separated jointly by the nat-gated op 241 twin here against
//   the dec-gated op 235 beside it at the dec-zero stamps, where
//   op 264 + op 235 == 900 == op 247 holds while ...), weigh the
//   unfailed records at decoded dims at decoded dims (op 265),
//   weigh the unfailed records at natural dims at decoded dims
//   (op 266 — the decoded-charge twin: the same stamps weigh 160
//   there while weighing 800 here — the charge separation), weigh
//   the FAILED records at natural dims at natural dims (op 241 —
//   the complement itself: this sum resolves op 267 + op 241
//   against op 249 on EVERY stamp, pinned 800+100==900 with one
//   record failed at 5x5 dec 3x7 img 9, 800+36==836 at img_id 0,
//   800+0==800 at nat_w 0 and nat_h 0 (the partition HOLDS at a
//   zero term — NO denial here, unlike op 266 + op 237 == 160
//   against op 250 at 244 whose failed record loses its 84
//   decoded bytes under BOTH sums), 800+100==900 at dec_w 0 and
//   dec_h 0, 0+900==900 with idx 0 restamped failed, and
//   0+64==64 in chrome) and weigh the ungated total natural
//   bytes (op 249 — the parent: the adopted idx 0 weighs the
//   same 800 here at once — pinned overlap; the nat-zero failed
//   record charges a zero term there too, so the partition
//   holds where op 266's denied) yet never how many NATURAL
//   bytes the records stand UNFAILED at natural dims weigh under
//   no other term, because op 241 counts the failed complement,
//   op 249 asks for no natural dims, op 257 asks for no natural
//   dims, op 262 additionally demands decoded dims, and op 260
//   counts records instead of weighing them. The figure rides
//   the batch-16 numeric document-state multiplex as one new op
//   (no new export, no widening of any pinned op, no signature
//   change), keyed by nothing (arg1/arg2/arg_bytes unused — the
//   op-92/op-190 precedent):
//       numeric op 267 -> the UNFAILED image NATURAL-gated
//                         NATURAL BYTES of the document `doc_id`
//                         names (the sum of nat_w*nat_h*4 over
//                         records with failed == 0 AND
//                         nat_w != 0 && nat_h != 0 — NO img_id
//                         term, NO dec-nonzero terms; the
//                         natural-gated-natural-bytes twin of
//                         `unfailed_natural_image_count`
//                         op 260, exactly as
//                         `failed_natural_natural_image_bytes`
//                         op 241 charges natural bytes on the
//                         failed natural gate and this sum
//                         twins op 241 on the failed word —
//                         the twelfth complement read in the
//                         family, arriving as the natural-charge
//                         twin of batch 144's natural-gated
//                         decoded-bytes twin and the charge
//                         twin of op 260 on the count side)
//   Numeric op 267 is the next free slot after numeric op 266
//   (unfailed natural-gated decoded bytes, batch 144);
//   numeric ops 0-266 keep their exact semantics.
//   The read is PURE (never a decode, restamp, format, or dirty
//   stamp — op 267 sums unfailed records at natural dims exactly
//   as the failed word op 117 reports per record; probe-verified
//   against probe-batch145.log pins op 241/op 242/op 249
//   directly): a fresh record at zero dims weighs zero here
//   while op 256 counts it at once (the dims separation pinned
//   below), a failed record falls here while op 249 still weighs
//   it (the complement separation pinned below), and an adopted
//   not-failed record weighs here at once (pinned overlap with
//   op 249's first 800).
//   No `img_id` term here: an unfailed record at natural dims
//   weighs even at img_id 0 (the gate has no identity term).
//   No decoded-nonzero terms here: an unfailed record at dec_w 0
//   still weighs its natural bytes here in full while falling
//   out of op 262 (separated from op 257 which asks for no dims
//   — pinned overlap at dec-nonzero stamps, nat separation here).
//   Lifecycle (probe-verified, probe-batch145 — same stamps as
//   probe-batch144, partition op 267 + op 241 vs op 249 with NO
//   nat-zero denial): `hokka_image_set_meta_decoded`
//   (routed image op 4) stamps fresh records at load (img_id/
//   nat/dec all 0, failed 0), so op 267 answers 0 on a fresh
//   load (page 0, chrome 0, while op 256 answers the record
//   count 2/1); a stamp/restamp moves it in the stamped
//   document only; `dom_reset` clears `images` outright, so a
//   closed document answers gated 0 and only an explicit reload
//   restamps fresh records.
//
// WHAT
//   Loads disjoint fixtures side by side (page: p + two <img> —
//   two unadopted records; chrome: p + one <img> — one unadopted
//   record), then requires, from EITHER selection:
//   - fresh-load pin: op 267 answers 0/0; op 19 fuses cores as
//     pinned (page 1379, chrome 1281, fused 2660/1281) [titles
//     page-unfailednatnatb / chrome-unfailednatnatb];
//   - idx 0 adopted not-failed nat 20x10 dec 5x8 (img 7) ->
//     op 267 page 800 at once, op 241/242 pinned 0/0, op 249
//     pinned 800 (partition 800+0==800), op 257/262 pinned
//     800/800 (overlap twins), op 266 pinned 160 (charge
//     separation), op 260 pinned 1;
//   - idx 1 failed nat 5x5 dec 3x7 (img 9) -> op 267 page 800
//     still, op 241/242 pinned 100/100, op 249 pinned 900
//     (partition 800+100==900);
//   - img0 restamp on the failed record: op 267 800 still
//     (op241 36, op242 0, op249 836);
//     nat-zero restamps move op 267 nothing (800 still; op241
//     falls to 0 and the partition HOLDS 800+0==800 against
//     op249 at 800 — NO denial, unlike op266+op237 vs op250);
//     dec-zero restamps move op 267 nothing (800 still; op241
//     stands at 100, partition 800+100==900, while op262 falls);
//   - idx 0 restamped failed -> op 267 page 0, op 241/242/249
//     pinned 900/900/900 (partition 0+900==900);
//   - chrome failed nat 4x4 dec 2x6 -> op 267 chrome 0,
//     op 241/242/249 chrome pinned 64/64/64;
//   - reset/reload, unknown doc, far args, pure-read controls.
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
p.write_text(s)
print("header rewritten 267 count", s.count("267"), "stale natdecb", s.count("unfailednatdecb"))
# fix stray-space comment line
s = p.read_text().replace("//   separated jointly by the nat-gated op 241 twin here against\n //   the dec-gated op 235 beside it", "//   separated jointly by the nat-gated op 241 twin here against\n//   the dec-gated op 235 beside it")
# also fix the truncated fragment in that bullet: complete it
s = s.replace("where\n//   op 264 + op 235 == 900 == op 247 holds while ...), weigh the", "where\n//   op 264 + op 235 == 900 == op 247 holds while op 267\n//   stands at 800 pinned), weigh the")
p.write_text(s)
print("stray eq lines", sum(1 for l in s.splitlines() if l.startswith("=//")))
