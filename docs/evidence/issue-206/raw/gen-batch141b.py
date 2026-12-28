import pathlib
p = pathlib.Path("judges/multidoc/unfailedbothdb_route_doc_test.c")
s = p.read_text()
start = s.index("// ============================================================================")
end = s.index("#include <stdint.h>")
header = r'''// ============================================================================
// judges/multidoc/unfailedbothdb_route_doc_test.c — the per-document
//            UNFAILED image BOTH-DIMS DECODED BYTES resolve in the
//            named document (batch 141)
// ============================================================================
//
// WHY
//   #206 stage 1: every earlier batch routed a named-document read of
//   some per-document state, but the UNFAILED image both-dims decoded
//   bytes (the records whose host decode stamp did not fail at nonzero
//   natural AND decoded dims, weighed at decoded dims) has no
//   aggregate read on the batch-16 numeric multiplex. Batches 90-140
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
//   twin (batch 139, op 261), and its both-dims-natural-bytes
//   twin (batch 140, op 262) — but a host auditing image adoption
//   can count the unfailed records (op 256), weigh the unfailed
//   records at natural dims (op 257), weigh the unfailed records
//   at decoded dims (op 258 — NO nat terms: a record at nat_w 0
//   still weighs there while falling here), count the unfailed
//   records at decoded dims (op 259), count the unfailed records
//   at natural dims (op 260), count the unfailed records at both
//   dims (op 261 — the count twin: the same stamps count 1 there
//   while weighing 160 here — the count/charge separation), weigh
//   the unfailed records at both dims at natural dims (op 262 —
//   the charge twin: the same stamps weigh 800 there while
//   weighing 160 here — the charge separation), weigh ALL records
//   at both dims at decoded dims (op 255 — the ungated parent:
//   once any record stands failed at both dims, op 255 weighs 244
//   total while this sum stands at 160 — the complement
//   separation), weigh the FAILED records at both dims at decoded
//   dims (op 234 — the complement itself: this sum resolves
//   op 263 + op 234 == op 255 on every stamp) and weigh the adopted
//   both-dims records at decoded dims (op 231 — the img_id term)
//   yet never how many DECODED bytes the records stand UNFAILED
//   at BOTH dims weigh, because op 255 counts the failed records
//   too, op 234 counts the failed complement, op 258 asks for no
//   natural dims, and op 231 demands an img_id. The figure rides
//   the batch-16 numeric document-state multiplex as one new op
//   (no new export, no widening of any pinned op, no signature
//   change), keyed by nothing (arg1/arg2/arg_bytes unused — the
//   op-92/op-190 precedent):
//       numeric op 263 -> the UNFAILED image BOTH-DIMS DECODED
//                         BYTES of the document `doc_id` names
//                         (the sum of dec_w*dec_h*4 over records
//                         with failed == 0 AND
//                         nat_w != 0 && nat_h != 0 &&
//                         dec_w != 0 && dec_h != 0 — NO img_id
//                         term; the both-dims-decoded-bytes twin
//                         of `unfailed_decoded_image_bytes`
//                         op 258, exactly as
//                         `failed_nat_dec_decoded_image_bytes`
//                         op 234 charges decoded bytes on the
//                         failed both-dims gate and this sum
//                         twins op 234 on the failed word —
//                         the eighth complement read in the
//                         family, arriving as the
//                         both-dims-decoded-bytes twin of
//                         batch 136's decoded-bytes twin)
//   Numeric op 263 is the next free slot after numeric op 262
//   (unfailed both-dims natural bytes, batch 140);
//   numeric ops 0-262 keep their exact semantics.
//   The read is PURE (never a decode, restamp, format, or dirty
//   stamp — op 263 sums unfailed records at both dims exactly
//   as the failed word op 117 reports per record; probe-verified
//   against probe-batch140.log pins op 255/op 234 — the probe
//   prints op 255/234 directly):
//   a fresh record at zero dims weighs zero here while op 256
//   counts it at once (the dims separation pinned below), a
//   failed record falls here while op 255 still weighs it
//   (the complement separation pinned below), and an adopted
//   not-failed record weighs here at once (pinned overlap
//   with op 231's first 160).
//   No `img_id` term here: an unfailed record at both dims
//   weighs even at img_id 0 (the gate has no identity term).
//   Lifecycle (probe-verified, probe-batch141 — same stamps as
//   probe-batch140, partition op 263 + op 234 == op 255):
//   `hokka_image_set_meta_decoded` (routed image op 4) stamps
//   fresh records at load (img_id/nat/dec all 0, failed 0), so
//   op 263 answers 0 on a fresh load (page 0, chrome 0, while
//   op 256 answers the record count 2/1); a stamp/restamp moves
//   it in the stamped document only; `dom_reset` clears
//   `images` outright, so a closed document answers gated 0
//   and only an explicit reload restamps fresh records.
//
// WHAT
//   Loads disjoint fixtures side by side (page: p + two <img> —
//   two unadopted records; chrome: p + one <img> — one unadopted
//   record), then requires, from EITHER selection:
//   - fresh-load pin: op 263 answers 0/0; op 19 fuses cores as
//     pinned (page 1378, chrome 1280, fused 2658/1280) [titles
//     page-unfailedbothdb / chrome-unfailedbothdb];
//   - idx 0 adopted not-failed nat 20x10 dec 5x8 (img 7) ->
//     op 263 page 160 at once, op 234 pinned 0, op 255 pinned
//     160 (partition 160+0==160), op 258 pinned 160, op 262
//     pinned 800 (charge separation), op 261 pinned 1;
//   - idx 1 failed nat 5x5 dec 3x7 (img 9) -> op 263 page 160
//     still, op 234 pinned 84, op 255 pinned 244
//     (partition 160+84==244);
//   - img0 / nat-zero / dec-zero restamps on the failed record
//     move op 263 nothing (160 still; op 234 falls to 0 on the
//     nat/dec restamps, partition 160+0==160);
//   - idx 0 restamped failed -> op 263 page 0, op 234 pinned
//     160, op 255 pinned 160 (partition 0+160==160);
//   - chrome failed nat 4x4 dec 2x6 -> op 263 chrome 0,
//     op 234 chrome pinned 48, op 255 chrome pinned 48;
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
# fix stale protagonist figures left in mid-file check strings mentioning 800 for op263
s = s.replace("op 263 page 800", "op 263 page 160")
# partition wording in the few protagonist strings that cite op262+op233: update to op263+op234/op255 where protagonist
s = s.replace("op263 + op233 == op254", "op263 + op234 == op255")
p.write_text(s)
print("header rewritten, 263 count", s.count("263"), "stale bothnb", s.count("unfailedbothnb"))
