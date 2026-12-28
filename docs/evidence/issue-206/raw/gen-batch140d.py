import pathlib
p = pathlib.Path("judges/multidoc/unfailedbothnb_route_doc_test.c")
s = p.read_text()
start = s.index("// ============================================================================")
end = s.index("#include <stdint.h>")
header = r'''// ============================================================================
// judges/multidoc/unfailedbothnb_route_doc_test.c — the per-document
//            UNFAILED image BOTH-DIMS NATURAL BYTES resolve in the
//            named document (batch 140)
// ============================================================================
//
// WHY
//   #206 stage 1: every earlier batch routed a named-document read of
//   some per-document state, but the UNFAILED image both-dims natural
//   bytes (the records whose host decode stamp did not fail at nonzero
//   natural AND decoded dims, weighed at natural dims) has no
//   aggregate read on the batch-16 numeric multiplex. Batches 90-139
//   filled the gated image-ledger matrix: the adopted gate
//   (img_id+nat, ops 194/209/212/213/230/231), the failed gate (ops
//   211/214/215/216/217/232/233/234/235/236/237/241), the
//   failed-with-img_id family (ops 222-229/238-240/242), the
//   failed∩adopted intersection (ops 218-221), the with-img_id
//   family (ops 243-248), the ungated totals (ops 249-255), the
//   unfailed record COUNT (batch 134, op 256), its natural-bytes
//   twin (batch 135, op 257), its decoded-bytes twin (batch 136,
//   op 258), its decoded-count twin (batch 137, op 259), its
//   natural-count twin (batch 138, op 260), and its both-dims-count
//   twin (batch 139, op 261) — but a host auditing image adoption
//   can count the unfailed records (op 256), weigh the unfailed
//   records at natural dims (op 257 — NO dec terms: a record at
//   dec_w 0 still weighs there while falling here), weigh the
//   unfailed records at decoded dims (op 258), count the unfailed
//   records at decoded dims (op 259), count the unfailed records
//   at natural dims (op 260), count the unfailed records at both
//   dims (op 261 — the count twin: the same stamps count 1 there
//   while weighing 800 here — the count/charge separation), weigh
//   ALL records at both dims at natural dims (op 254 — the ungated
//   parent: once any record stands failed at both dims, op 254
//   weighs 900 total while this sum stands at 800 — the complement
//   separation), weigh the FAILED records at both dims at natural
//   dims (op 233 — the complement itself: this sum resolves
//   op 262 + op 233 == op 254 on every stamp) and weigh the adopted
//   both-dims records at natural dims (op 230 — the img_id term)
//   yet never how many NATURAL bytes the records stand UNFAILED
//   at BOTH dims weigh, because op 254 counts the failed records
//   too, op 233 counts the failed complement, op 257 asks for no
//   decoded dims, and op 230 demands an img_id. The figure rides
//   the batch-16 numeric document-state multiplex as one new op
//   (no new export, no widening of any pinned op, no signature
//   change), keyed by nothing (arg1/arg2/arg_bytes unused — the
//   op-92/op-190 precedent):
//       numeric op 262 -> the UNFAILED image BOTH-DIMS NATURAL
//                         BYTES of the document `doc_id` names
//                         (the sum of nat_w*nat_h*4 over records
//                         with failed == 0 AND
//                         nat_w != 0 && nat_h != 0 &&
//                         dec_w != 0 && dec_h != 0 — NO img_id
//                         term; the both-dims-natural-bytes twin
//                         of `unfailed_natural_image_bytes`
//                         op 257, exactly as
//                         `failed_nat_dec_natural_image_bytes`
//                         op 233 charges natural bytes on the
//                         failed both-dims gate and this sum
//                         twins op 233 on the failed word —
//                         the seventh complement read in the
//                         family, arriving as the
//                         both-dims-natural-bytes twin of
//                         batch 135's natural-bytes twin)
//   Numeric op 262 is the next free slot after numeric op 261
//   (unfailed both-dims count, batch 139);
//   numeric ops 0-261 keep their exact semantics.
//   The read is PURE (never a decode, restamp, format, or dirty
//   stamp — op 262 sums unfailed records at both dims exactly
//   as the failed word op 117 reports per record; probe-verified
//   against probe-batch139.log pins op 254/op 233):
//   a fresh record at zero dims weighs zero here while op 256
//   counts it at once (the dims separation pinned below), a
//   failed record falls here while op 254 still weighs it
//   (the complement separation pinned below), and an adopted
//   not-failed record weighs here at once (pinned overlap
//   with op 230's first 800).
//   No `img_id` term here: an unfailed record at both dims
//   weighs even at img_id 0 (the gate has no identity term).
//   Lifecycle (derived from probe-batch139.log op 254/op 233
//   pins, partition op 262 + op 233 == op 254):
//   `hokka_image_set_meta_decoded` (routed image op 4) stamps
//   fresh records at load (img_id/nat/dec all 0, failed 0), so
//   op 262 answers 0 on a fresh load (page 0, chrome 0, while
//   op 256 answers the record count 2/1); a stamp/restamp moves
//   it in the stamped document only; `dom_reset` clears
//   `images` outright, so a closed document answers gated 0
//   and only an explicit reload restamps fresh records.
//
// WHAT
//   Loads disjoint fixtures side by side (page: p + two <img> —
//   two unadopted records; chrome: p + one <img> — one unadopted
//   record), then requires, from EITHER selection:
//   - fresh-load pin: op 262 answers 0/0; op 19 fuses cores as
//     pinned (page 1378, chrome 1280, fused 2658/1280) [titles
//     page-unfailedbothnb / chrome-unfailedbothnb];
//   - idx 0 adopted not-failed nat 20x10 dec 5x8 (img 7) ->
//     op 262 page 800 at once, op 233 pinned 0, op 254 pinned
//     800 (partition 800+0==800), op 257 pinned 800, op 261
//     pinned 1 (count/charge separation);
//   - idx 1 failed nat 5x5 dec 3x7 (img 9) -> op 262 page 800
//     still, op 233 pinned 100, op 254 pinned 900
//     (partition 800+100==900);
//   - img0 / nat-zero / dec-zero restamps on the failed record
//     move op 262 nothing (800 still; op 233 falls to 0 on the
//     nat/dec restamps, partition 800+0==800);
//   - idx 0 restamped failed -> op 262 page 0, op 233 pinned
//     800, op 254 pinned 800 (partition 0+800==800);
//   - chrome failed nat 4x4 dec 2x6 -> op 262 chrome 0,
//     op 233 chrome pinned 64, op 254 chrome pinned 64;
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
# Also fix remaining stale count wording in check messages that still say "counts" for protagonist - acceptable, but fix obvious "op 262 page 1" leftovers
s = s.replace("op 262 page 1", "op 262 page 800")
# define comment above protagonist define: ensure mentions 262 - patch define block text if contains 261
p.write_text(s)
print("header rewritten, 262 count", s.count("262"))
