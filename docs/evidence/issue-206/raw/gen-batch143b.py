import pathlib
p = pathlib.Path("judges/multidoc/unfaileddecdedb_route_doc_test.c")
s = p.read_text()
start = s.index("// ============================================================================")
end = s.index("#include <stdint.h>")
header = r'''// ============================================================================
// judges/multidoc/unfaileddecdedb_route_doc_test.c — the per-document
//            UNFAILED image DECODED-gated DECODED BYTES resolve in
//            the named document (batch 143)
// ============================================================================
//
// WHY
//   #206 stage 1: every earlier batch routed a named-document read of
//   some per-document state, but the UNFAILED image decoded-gated
//   decoded bytes (the records whose host decode stamp did not fail
//   at nonzero decoded dims, weighed at decoded dims) has no
//   aggregate read on the batch-16 numeric multiplex. Batches 90-142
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
//   (batch 141, op 263), and its decoded-gated-natural-bytes twin
//   (batch 142, op 264) — but a host auditing image adoption can
//   count the unfailed records (op 256), weigh the unfailed
//   records at natural dims without decoded terms (op 257 — a
//   record at dec_w 0 still weighs there while falling here),
//   weigh the unfailed records at decoded dims without natural
//   terms (op 258 — the ungated decoded twin: the same stamps
//   weigh 160 there while weighing 160 here — pinned overlap on
//   every stamp where the unfailed record stands at decoded dims;
//   separated structurally by the dec terms here against the
//   ungated gate there), count the unfailed records at decoded
//   dims (op 259 — the count twin: the same stamps count 1 there
//   while weighing 160 here — the count/charge separation), count
//   the unfailed records at natural dims (op 260), count the
//   unfailed records at both dims (op 261), weigh the unfailed
//   records at both dims at natural dims (op 262), weigh the
//   unfailed records at both dims at decoded dims (op 263 — the
//   both-dims twin: the same stamps weigh 160 there while
//   weighing 160 here — pinned overlap on every stamp where the
//   unfailed record stands at both dims; separated structurally
//   by the dec terms here against the both-dims gate there),
//   weigh the unfailed records at decoded dims at natural dims
//   (op 264 — the charge twin: the same stamps weigh 800 there
//   while weighing 160 here — the charge separation), weigh the
//   FAILED records at decoded dims at decoded dims (op 236 — the
//   complement itself: this sum resolves op 265 + op 236 against
//   op 248 wherever every dec-gated record carries an img_id,
//   pinned 160+84==244 with one record failed at 5x5 dec 3x7 img
//   9, 160+0==160 at dec_w 0, 0+160==160 with idx 0 restamped
//   failed, and 0+48==48 in chrome; at the img_id-0 restamp the
//   partition reads 160+24==184 against op 248 at 160 — the
//   pinned img_id separation, op 248 being the img_id-gated
//   parent where this sum asks for no img_id) and weigh the
//   with-img_id records at decoded dims at decoded dims (op 248
//   — the img_id term: the adopted idx 0 weighs the same 160
//   here at once — pinned overlap; a failed record restamped to
//   img_id 0 still weighs there under op 236 while falling
//   here) yet never how many DECODED bytes the records stand
//   UNFAILED at decoded dims weigh under no other term, because
//   op 236 counts the failed complement, op 248 demands an
//   img_id, op 258 asks for no decoded dims, op 263 additionally
//   demands natural dims, and op 259 counts records instead of
//   weighing them. The figure rides the batch-16 numeric
//   document-state multiplex as one new op (no new export, no
//   widening of any pinned op, no signature change), keyed by
//   nothing (arg1/arg2/arg_bytes unused — the op-92/op-190
//   precedent):
//       numeric op 265 -> the UNFAILED image DECODED-gated
//                         DECODED BYTES of the document `doc_id`
//                         names (the sum of dec_w*dec_h*4 over
//                         records with failed == 0 AND
//                         dec_w != 0 && dec_h != 0 — NO img_id
//                         term, NO nat-nonzero terms; the
//                         decoded-gated-decoded-bytes twin of
//                         `unfailed_decoded_image_count`
//                         op 259, exactly as
//                         `failed_decoded_decoded_image_bytes`
//                         op 236 charges decoded bytes on the
//                         failed decoded gate and this sum
//                         twins op 236 on the failed word —
//                         the tenth complement read in the
//                         family, arriving as the decoded-charge
//                         twin of batch 142's decoded-gated
//                         natural-bytes twin, the decoded twin
//                         of batch 141's both-dims twin on the
//                         ungated side and the decided charge
//                         twin of op 259 on the count side)
//   Numeric op 265 is the next free slot after numeric op 264
//   (unfailed decoded-gated natural bytes, batch 142);
//   numeric ops 0-264 keep their exact semantics.
//   The read is PURE (never a decode, restamp, format, or dirty
//   stamp — op 265 sums unfailed records at decoded dims exactly
//   as the failed word op 117 reports per record; probe-verified
//   against probe-batch143.log pins op 236/op 248 directly):
//   a fresh record at zero dims weighs zero here while op 256
//   counts it at once (the dims separation pinned below), a
//   failed record falls here while op 248 still weighs it (the
//   complement separation pinned below), and an adopted
//   not-failed record weighs here at once (pinned overlap with
//   op 248's first 160).
//   No `img_id` term here: an unfailed record at decoded dims
//   weighs even at img_id 0 (the gate has no identity term).
//   No natural-nonzero terms here: an unfailed record at nat_w 0
//   still weighs its decoded bytes here in full (separated from
//   op 263 which additionally demands natural dims).
//   Lifecycle (probe-verified, probe-batch143 — same stamps as
//   probe-batch142, partition op 265 + op 236 vs op 248):
//   `hokka_image_set_meta_decoded` (routed image op 4) stamps
//   fresh records at load (img_id/nat/dec all 0, failed 0), so
//   op 265 answers 0 on a fresh load (page 0, chrome 0, while
//   op 256 answers the record count 2/1); a stamp/restamp moves
//   it in the stamped document only; `dom_reset` clears
//   `images` outright, so a closed document answers gated 0
//   and only an explicit reload restamps fresh records.
//
// WHAT
//   Loads disjoint fixtures side by side (page: p + two <img> —
//   two unadopted records; chrome: p + one <img> — one unadopted
//   record), then requires, from EITHER selection:
//   - fresh-load pin: op 265 answers 0/0; op 19 fuses cores as
//     pinned (page 1379, chrome 1281, fused 2660/1281) [titles
//     page-unfaileddecdedb / chrome-unfaileddecdedb];
//   - idx 0 adopted not-failed nat 20x10 dec 5x8 (img 7) ->
//     op 265 page 160 at once, op 236 pinned 0, op 248 pinned
//     160 (partition 160+0==160), op 258 pinned 160 (ungated
//     twin overlap), op 263 pinned 160 (both-dims twin overlap),
//     op 264 pinned 800 (charge separation), op 259 pinned 1;
//   - idx 1 failed nat 5x5 dec 3x7 (img 9) -> op 265 page 160
//     still, op 236 pinned 84, op 248 pinned 244
//     (partition 160+84==244);
//   - img0 restamp on the failed record: op 265 160 still
//     (op236 24, op248 160 — the pinned img_id separation);
//     nat-zero restamps move op 265 nothing (160 still, dec
//     charge intact; op236 stands at 84, partition
//     160+84==244); dec-zero restamps move op 265 nothing
//     (160 still; op236 falls to 0, partition 160+0==160);
//   - idx 0 restamped failed -> op 265 page 0, op 236 pinned
//     160, op 248 pinned 160 (partition 0+160==160);
//   - chrome failed nat 4x4 dec 2x6 -> op 265 chrome 0,
//     op 236 chrome pinned 48, op 248 chrome pinned 48;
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
print("header rewritten 265 count", s.count("265"), "stale decnatb", s.count("unfaileddecnatb"))
