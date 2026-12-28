import pathlib
p = pathlib.Path("judges/multidoc/unfaileddecnatb_route_doc_test.c")
s = p.read_text()
start = s.index("// ============================================================================")
end = s.index("#include <stdint.h>")
header = r'''// ============================================================================
// judges/multidoc/unfaileddecnatb_route_doc_test.c — the per-document
//            UNFAILED image DECODED-gated NATURAL BYTES resolve in
//            the named document (batch 142)
// ============================================================================
//
// WHY
//   #206 stage 1: every earlier batch routed a named-document read of
//   some per-document state, but the UNFAILED image decoded-gated
//   natural bytes (the records whose host decode stamp did not fail
//   at nonzero decoded dims, weighed at natural dims) has no
//   aggregate read on the batch-16 numeric multiplex. Batches 90-141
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
//   (batch 140, op 262), and its both-dims-decoded-bytes twin
//   (batch 141, op 263) — but a host auditing image adoption can
//   count the unfailed records (op 256), weigh the unfailed
//   records at natural dims without decoded terms (op 257 — a
//   record at dec_w 0 still weighs there while falling here),
//   weigh the unfailed records at decoded dims without natural
//   terms (op 258), count the unfailed records at decoded dims
//   (op 259 — the count twin: the same stamps count 1 there while
//   weighing 800 here — the count/charge separation), count the
//   unfailed records at natural dims (op 260), count the unfailed
//   records at both dims (op 261), weigh the unfailed records at
//   both dims at natural dims (op 262 — the both-dims twin: the
//   same stamps weigh 800 there while weighing 800 here — pinned
//   overlap on every stamp where the unfailed record stands at
//   both dims; separated structurally by the dec terms here
//   against the both-dims gate there), weigh the unfailed
//   records at both dims at decoded dims (op 263 — the charge
//   twin: the same stamps weigh 160 there while weighing 800
//   here — the charge separation), weigh the FAILED records at
//   decoded dims at natural dims (op 235 — the complement itself:
//   this sum resolves op 264 + op 235 against op 247 wherever
//   every dec-gated record carries an img_id, pinned 800+100==900
//   with one record failed at 5x5 dec 3x7 img 9, 800+0==800 at
//   nat_w 0, 0+800==800 with idx 0 restamped failed, and
//   0+64==64 in chrome; at the img_id-0 restamp the partition
//   reads 800+36==836 against op 247 at 800 — the pinned img_id
//   separation, op 247 being the img_id-gated parent where this
//   sum asks for no img_id) and weigh the with-img_id records at
//   decoded dims at natural dims (op 247 — the img_id term: the
//   adopted idx 0 weighs the same 800 here at once — pinned
//   overlap; a failed record restamped to img_id 0 still weighs
//   there under op 235 while falling here) yet never how many
//   NATURAL bytes the records stand UNFAILED at decoded dims
//   weigh under no other term, because op 235 counts the failed
//   complement, op 247 demands an img_id, op 257 asks for no
//   decoded dims, op 262 additionally demands natural dims, and
//   op 259 counts records instead of weighing them. The figure
//   rides the batch-16 numeric document-state multiplex as one
//   new op (no new export, no widening of any pinned op, no
//   signature change), keyed by nothing (arg1/arg2/arg_bytes
//   unused — the op-92/op-190 precedent):
//       numeric op 264 -> the UNFAILED image DECODED-gated
//                         NATURAL BYTES of the document `doc_id`
//                         names (the sum of nat_w*nat_h*4 over
//                         records with failed == 0 AND
//                         dec_w != 0 && dec_h != 0 — NO img_id
//                         term, NO nat-nonzero terms; the
//                         decoded-gated-natural-bytes twin of
//                         `unfailed_decoded_image_count`
//                         op 259, exactly as
//                         `failed_decoded_natural_image_bytes`
//                         op 235 charges natural bytes on the
//                         failed decoded gate and this sum
//                         twins op 235 on the failed word —
//                         the ninth complement read in the
//                         family, arriving as the decoded-gated
//                         natural-bytes twin of batch 137's
//                         decoded-count twin, the natural-charge
//                         twin of batch 141's both-dims twin
//                         on the ungated side and the decided
//                         charge twin of op 259 on the count
//                         side)
//   Numeric op 264 is the next free slot after numeric op 263
//   (unfailed both-dims decoded bytes, batch 141);
//   numeric ops 0-263 keep their exact semantics.
//   The read is PURE (never a decode, restamp, format, or dirty
//   stamp — op 264 sums unfailed records at decoded dims exactly
//   as the failed word op 117 reports per record; probe-verified
//   against probe-batch142.log pins op 235/op 247 directly):
//   a fresh record at zero dims weighs zero here while op 256
//   counts it at once (the dims separation pinned below), a
//   failed record falls here while op 247 still weighs it (the
//   complement separation pinned below), and an adopted
//   not-failed record weighs here at once (pinned overlap with
//   op 247's first 800).
//   No `img_id` term here: an unfailed record at decoded dims
//   weighs even at img_id 0 (the gate has no identity term).
//   No natural-nonzero terms here: an unfailed record at nat_w 0
//   still weighs its zero natural term here (the zero term is
//   pinned overlap with op 257, separated from op 262 which
//   additionally demands natural dims).
//   Lifecycle (probe-verified, probe-batch142 — same stamps as
//   probe-batch141, partition op 264 + op 235 vs op 247):
//   `hokka_image_set_meta_decoded` (routed image op 4) stamps
//   fresh records at load (img_id/nat/dec all 0, failed 0), so
//   op 264 answers 0 on a fresh load (page 0, chrome 0, while
//   op 256 answers the record count 2/1); a stamp/restamp moves
//   it in the stamped document only; `dom_reset` clears
//   `images` outright, so a closed document answers gated 0
//   and only an explicit reload restamps fresh records.
//
// WHAT
//   Loads disjoint fixtures side by side (page: p + two <img> —
//   two unadopted records; chrome: p + one <img> — one unadopted
//   record), then requires, from EITHER selection:
//   - fresh-load pin: op 264 answers 0/0; op 19 fuses cores as
//     pinned (page 1378, chrome 1280, fused 2658/1280) [titles
//     page-unfaileddecnatb / chrome-unfaileddecnatb];
//   - idx 0 adopted not-failed nat 20x10 dec 5x8 (img 7) ->
//     op 264 page 800 at once, op 235 pinned 0, op 247 pinned
//     800 (partition 800+0==800), op 257 pinned 800,
//     op 262 pinned 800 (both-dims twin overlap), op 263
//     pinned 160 (charge separation), op 259 pinned 1;
//   - idx 1 failed nat 5x5 dec 3x7 (img 9) -> op 264 page 800
//     still, op 235 pinned 100, op 247 pinned 900
//     (partition 800+100==900);
//   - img0 restamp on the failed record: op 264 800 still
//     (op235 36, op247 800 — the pinned img_id separation);
//     nat-zero / dec-zero restamps move op 264 nothing
//     (800 still; op235 falls to 0, partition 800+0==800);
//   - idx 0 restamped failed -> op 264 page 0, op 235 pinned
//     800, op 247 pinned 800 (partition 0+800==800);
//   - chrome failed nat 4x4 dec 2x6 -> op 264 chrome 0,
//     op 235 chrome pinned 64, op 247 chrome pinned 64;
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
# fix stale protagonist figures left in mid-file check strings mentioning 160 for op264
s = s.replace("op 264 page 160", "op 264 page 800")
p.write_text(s)
print("header rewritten, 264 count", s.count("264"), "stale bothdb", s.count("unfailedbothdb"))
print("stale op264-page-160", s.count("op 264 page 160"))
