#!/usr/bin/env python3
"""Batch144 judge header rewrite (gen3): replace file header (up to #include)
with the op266 protagonist header, probe-verified numbers."""
import pathlib
p = pathlib.Path("judges/multidoc/unfailednatdecb_route_doc_test.c")
s = p.read_text()
start = s.index("// ============================================================================")
end = s.index("#include <stdint.h>")
header = r'''// ============================================================================
// judges/multidoc/unfailednatdecb_route_doc_test.c — the per-document
//            UNFAILED image NATURAL-gated DECODED BYTES resolve in
//            the named document (batch 144)
// ============================================================================
//
// WHY
//   #206 stage 1: every earlier batch routed a named-document read of
//   some per-document state, but the UNFAILED image natural-gated
//   decoded bytes (the records whose host decode stamp did not fail
//   at nonzero natural dims, weighed at decoded dims) has no
//   aggregate read on the batch-16 numeric multiplex. Batches 90-143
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
//   (batch 142, op 264) and its decoded-gated-decoded-bytes twin
//   (batch 143, op 265) — but a host auditing image adoption can
//   count the unfailed records (op 256), weigh the unfailed
//   records at natural dims without decoded terms (op 257 — a
//   record at dec_w 0 still weighs there while falling here on a
//   zero term), weigh the unfailed records at decoded dims without
//   natural terms (op 258 — the ungated decoded twin: the same
//   stamps weigh 160 there while weighing 160 here — pinned
//   overlap on every stamp where the unfailed record stands at
//   natural dims; separated structurally by the nat terms here
//   against the ungated gate there), count the unfailed records
//   at decoded dims (op 259), count the unfailed records at
//   natural dims (op 260 — the count twin: the same stamps count
//   1 there while weighing 160 here — the count/charge
//   separation), count the unfailed records at both dims
//   (op 261), weigh the unfailed records at both dims at natural
//   dims (op 262), weigh the unfailed records at both dims at
//   decoded dims (op 263 — the both-dims twin: the same stamps
//   weigh 160 there while weighing 160 here — pinned overlap on
//   every stamp where the unfailed record stands at both dims;
//   separated structurally by the nat terms here against the
//   both-dims gate there), weigh the unfailed records at decoded
//   dims at natural dims (op 264 — the charge twin: the same
//   stamps weigh 800 there while weighing 160 here — the charge
//   separation), weigh the unfailed records at decoded dims at
//   decoded dims (op 265 — the gate twin: the same stamps weigh
//   160 there while weighing 160 here — pinned overlap on every
//   stamp in this judge where the unfailed record stands at both
//   dims; separated jointly — never by a figure alone here — by
//   the nat-gated op 237 twin below against the dec-gated op 236
//   beside it at the nat-zero stamps, where op 265 + op 236 ==
//   244 == op 248 still partitions while op 266 + op 237 == 160
//   against op 250 at 244), weigh the FAILED records at natural
//   dims at decoded dims (op 237 — the complement itself: this
//   sum resolves op 266 + op 237 against op 250 ONLY where every
//   nat-gated record carries decoded dims under the charge,
//   pinned 160+84==244 with one record failed at 5x5 dec 3x7
//   img 9, 160+24==184 at img_id 0, 160+0==160 at dec_w 0,
//   0+160==160 with idx 0 restamped failed, and 0+48==48 in
//   chrome; at the nat_w-0 and nat_h-0 restamps the partition
//   DENIED: 160+0==160 against op 250 at 244 — the failed
//   record at natural-zero dims falls BOTH sums, its 84 decoded
//   bytes charged by neither, the pinned natural-gate denial
//   separating this sum from op 265 whose dec gate still
//   partitions at the same stamps) and weigh the ungated total
//   decoded bytes (op 250 — the parent: the adopted idx 0 weighs
//   the same 160 here at once — pinned overlap; the nat-zero
//   failed record still weighs there at 244 while falling here
//   under both the failed and the nat terms) yet never how many
//   DECODED bytes the records stand UNFAILED at natural dims
//   weigh under no other term, because op 237 counts the failed
//   complement, op 250 asks for no natural dims, op 258 asks for
//   no natural dims, op 263 additionally demands decoded dims,
=//   and op 260 counts records instead of weighing them. The
//   figure rides the batch-16 numeric document-state multiplex
//   as one new op (no new export, no widening of any pinned op,
//   no signature change), keyed by nothing (arg1/arg2/arg_bytes
//   unused — the op-92/op-190 precedent):
//       numeric op 266 -> the UNFAILED image NATURAL-gated
//                         DECODED BYTES of the document `doc_id`
//                         names (the sum of dec_w*dec_h*4 over
//                         records with failed == 0 AND
//                         nat_w != 0 && nat_h != 0 — NO img_id
//                         term, NO dec-nonzero terms; the
//                         natural-gated-decoded-bytes twin of
//                         `unfailed_natural_image_count`
//                         op 260, exactly as
//                         `failed_natural_decoded_image_bytes`
//                         op 237 charges decoded bytes on the
//                         failed natural gate and this sum
//                         twins op 237 on the failed word —
//                         the eleventh complement read in the
//                         family, arriving as the natural-gated
//                         twin of batch 143's decoded-gated
//                         decoded-bytes twin and the charge
//                         twin of op 260 on the count side)
//   Numeric op 266 is the next free slot after numeric op 265
//   (unfailed decoded-gated decoded bytes, batch 143);
//   numeric ops 0-265 keep their exact semantics.
//   The read is PURE (never a decode, restamp, format, or dirty
//   stamp — op 266 sums unfailed records at decoded dims exactly
//   as the failed word op 117 reports per record; probe-verified
//   against probe-batch144.log pins op 237/op 240/op 250
//   directly): a fresh record at zero dims weighs zero here
//   while op 256 counts it at once (the dims separation pinned
//   below), a failed record falls here while op 250 still weighs
//   it (the complement separation pinned below), and an adopted
//   not-failed record weighs here at once (pinned overlap with
//   op 250's first 160).
//   No `img_id` term here: an unfailed record at natural dims
//   weighs even at img_id 0 (the gate has no identity term).
//   No decoded-nonzero terms here: an unfailed record at dec_w 0
//   weighs a zero term here and so falls out (separated from
//   op 258 which asks for no dims and still weighs the zero
//   term there — the same figures, separated structurally).
//   Lifecycle (probe-verified, probe-batch144 — same stamps as
//   probe-batch143, partition op 266 + op 237 vs op 250 with the
//   pinned nat-zero denial): `hokka_image_set_meta_decoded`
//   (routed image op 4) stamps fresh records at load (img_id/
//   nat/dec all 0, failed 0), so op 266 answers 0 on a fresh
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
//   - fresh-load pin: op 266 answers 0/0; op 19 fuses cores as
//     pinned (page 1379, chrome 1281, fused 2660/1281) [titles
//     page-unfailednatdecb / chrome-unfailednatdecb];
//   - idx 0 adopted not-failed nat 20x10 dec 5x8 (img 7) ->
//     op 266 page 160 at once, op 237/240 pinned 0/0, op 250
//     pinned 160 (partition 160+0==160), op 258/263/265 pinned
//     160/160/160 (overlap twins), op 264 pinned 800 (charge
//     separation), op 260 pinned 1;
//   - idx 1 failed nat 5x5 dec 3x7 (img 9) -> op 266 page 160
//     still, op 237/240 pinned 84/84, op 250 pinned 244
//     (partition 160+84==244);
//   - img0 restamp on the failed record: op 266 160 still
//     (op237 24, op240 0, op250 184);
//     nat-zero restamps move op 266 nothing (160 still; op237
//     falls to 0 and the partition is DENIED 160+0==160 against
//     op250 at 244 while op265+op236==244==op248 still holds);
//     dec-zero restamps move op 266 nothing (160 still, via the
//     zero dec charge on the failed record; op237 falls to 0,
//     partition 160+0==160 against op250 at 160);
//   - idx 0 restamped failed -> op 266 page 0, op 237/240/250
//     pinned 160/160/160 (partition 0+160==160);
//   - chrome failed nat 4x4 dec 2x6 -> op 266 chrome 0,
//     op 237/240/250 chrome pinned 48/48/48;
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
print("header rewritten 266 count", s.count("266"), "stale decdedb", s.count("unfaileddecdedb"))
# fix the one intentional stray '=' line marker introduced above (keep comment uniform)
s = p.read_text().replace("//   and op 260 counts", "//   and op 260 counts")
p.write_text(s)
print("stray eq lines", sum(1 for l in s.splitlines() if l.startswith("=//")))
