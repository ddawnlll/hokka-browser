#!/usr/bin/env python3
"""Batch-139 step 3: header rewrite + leg-6/7 selection/pure twins + reset/reload siblings."""
import pathlib

p = pathlib.Path("judges/multidoc/unfailedbothc_route_doc_test.c")
s = p.read_text()

start = s.index("// ============================================================================")
end = s.index("#include <stdint.h>")
header = r'''// ============================================================================
// judges/multidoc/unfailedbothc_route_doc_test.c — the per-document
//            UNFAILED image BOTH-DIMS COUNT resolve in the
//            named document (batch 139)
// ============================================================================
//
// WHY
//   #206 stage 1: every earlier batch routed a named-document read of
//   some per-document state, but the UNFAILED image both-dims count
//   (the records whose host decode stamp did not fail at nonzero
//   natural AND decoded dims) has no aggregate read on the batch-16
//   numeric multiplex. Batches 90-138 filled the gated image-ledger
//   matrix: the adopted gate (img_id+nat, ops 194/209/212/213/230/231),
//   the failed gate (ops 211/214/215/216/217/232/233/234/235/236/237/241),
//   the failed-with-img_id family (ops 222-229/238-240/242), the
//   failed∩adopted intersection (ops 218-221), the with-img_id
//   family (ops 243-248: img_id-only, then img_id+decoded-dims, each
//   charging count/natural/decoded), the ungated totals (ops
//   249-255: natural bytes, decoded bytes, decoded count, natural
//   count, both-dims count, both-dims natural bytes, both-dims
//   decoded bytes), the unfailed record COUNT (batch 134, op 256:
//   partitioning op 211 against op 5), its natural-bytes twin
//   (batch 135, op 257: partitioning op 214 against op 249), its
//   decoded-bytes twin (batch 136, op 258: partitioning op 215
//   against op 250), its decoded-count twin (batch 137, op 259:
//   partitioning op 216 against op 251), and its natural-count
//   twin (batch 138, op 260: partitioning op 217 against op 252) —
//   but a host auditing image adoption can count the unfailed records
//   (op 256), weigh the unfailed records at natural dims (op 257),
//   weigh the unfailed records at decoded dims (op 258), count the
//   unfailed records at decoded dims (op 259), count the unfailed
//   records at natural dims (op 260), count ALL records at both
//   dims (op 253), count the FAILED records at both dims (op 232),
//   count the adopted records (op 209) and count the
//   with-img_id records (op 243) yet never how many records stand
//   UNFAILED at BOTH dims, because op 253 demands no failed term
//   and counts the failed records too (the complement separation:
//   once any record stands failed at both dims, op 253 stands at
//   2 while this count stands at 1), op 232 counts the failed
//   complement instead (this count resolves
//   op 261 + op 232 == op 253 on every stamp — the partition
//   separation), op 209 demands an img_id and nonzero natural dims
//   (the adopted separation: a fresh unadopted record counts zero
//   here at load like everywhere, and an unfailed record restamped
//   to img_id 0 still counts here while falling out of op 209 —
//   pinned on the failed twin record below through the gate
//   terms), op 256 counts the unfailed records without asking for
//   either dims (the dims separation: a fresh record counts there
//   at once at 2/1 while this count stands at 0/0), op 259 counts
//   the unfailed records at decoded dims only and op 260 at
//   natural dims only (the single-dims twin separations: on the
//   stamp sequence below the figures coincide with this count 1/1
//   — pinned overlap — separated structurally by the both-dims
//   terms here against the single-dims terms there), and ops
//   257/258 weigh the unfailed bytes instead of counting the
//   records (the count/charge separation: the same stamps weigh
//   800/160 there while counting 1 here) yet never the unfailed
//   both-dims count under no other term. The figure rides the
//   batch-16 numeric document-state multiplex as one new op (no
//   new export, no widening of any pinned op, no signature
//   change), keyed by nothing (arg1/arg2/arg_bytes unused — the
//   op-92/op-190 precedent):
//       numeric op 261 -> the UNFAILED image BOTH-DIMS COUNT of
//                         the document `doc_id` names (the count
//                         of records with failed == 0 AND
//                         nat_w != 0 && nat_h != 0 &&
//                         dec_w != 0 && dec_h != 0 — NO img_id
//                         term; the both-dims-count twin of
//                         `unfailed_image_count` op 256,
//                         exactly as
//                         `failed_nat_dec_image_count` op 232
//                         gates its failed count on both dims
//                         and this count twins op 232 on the
//                         failed word — the sixth complement
//                         read in the family, arriving as the
//                         both-dims-count twin of batch 134's
//                         count twin)
//   Numeric op 261 is the next free slot after numeric op 260
//   (unfailed natural image count, batch 138);
//   numeric ops 0-260 keep their exact semantics (pinned here
//   for ops
//   0/5/19/112/113/114/115/116/117/194/208/209/211/212/213/214/215/216/217/218/219/220/221/222/223/224/225/226/227/228/229/230/231/232/233/234/235/236/237/238/239/240/241/242/243/244/245/246/247/248/249/250/251/252/253/254/255/256/257/258/259/260).
//   The read is PURE (never a decode, restamp, format, or dirty
//   stamp — op 261 counts unfailed records at both dims exactly
//   as the failed word op 117 reports per record (the img_id word
//   op 112 reports pins the adopted separation); probe-verified): a
//   fresh record at zero dims counts zero here while op 256 counts
//   it at once (the dims separation pinned below), a failed record
//   falls here while op 253 still counts it (the complement
//   separation pinned below), and an adopted not-failed record
//   counts here at once (pinned overlap with op 209's first 1).
//   No `img_id` term here: an unfailed record at both dims counts
//   even at img_id 0 (the gate has no identity term — stamped in
//   the legs below on the failed twin's restamps through op
//   232/op 253, and here whenever the unfailed record stands).
//   Lifecycle (probe-verified,
//   docs/evidence/issue-206/raw/probe-batch139.c/.log):
//   `hokka_image_set_meta_decoded` (routed image op 4) stamps
//   fresh records at load (img_id/nat/dec all 0, failed 0), so
//   op 261 answers 0 on a fresh load (page 0, chrome 0, while
//   op 256 answers the record count 2/1); a stamp/restamp moves it
//   in the stamped document only; `dom_reset` clears `images`
//   outright, so a closed document answers gated 0 and only an
//   explicit reload restamps fresh records in that document.
//
// WHAT
//   Loads disjoint fixtures side by side (page: p + two <img> —
//   two unadopted records; chrome: p + one <img> — one unadopted
//   record; probe-verified in raw/probe-batch139.c/.log), then
//   requires, from EITHER selection:
//   - fresh-load pin: no record stamped into yet, op 261 answers
//     0/0 in BOTH documents (op 256 answers 2/1 — the dims
//     separation), and op 19 fuses the two cores exactly as
//     pinned (page core op 208 == 1378, chrome == 1280, fused
//     2658/1280);
//   - selection independence: each document's own title (text
//     op 0) names only itself; op 261 reads identically from
//     either selection;
//   - identity-overlap binding: routed image op 4 stamps page
//     idx 0 adopted not-failed nat 20x10 dec 5x8 (img 7) ->
//     op 261 page 1 at once (the unfailed record at both dims
//     counts here; NO failed term changed) while op 209 pinned
//     1 (pinned overlap — the adopted gate counts the same first
//     record here and this count repeats it here; the failed
//     separations below separate them), op 211 pinned 0 (the
//     complement twin count), op 256 pinned 2 (the dims
//     separation), op 257 pinned 800 (count/charge separation),
//     op 253 pinned 1 (partition 1+0==1), op 232 pinned 0
//     (both-dims twin);
//     chrome pinned at 0;
//   - gate-separation binding: page idx 1 failed nat 5x5
//     dec 3x7 (img 9) -> op 261 page 1 still with
//     op 232 pinned 1 (this count and op 232 partition op 253's
//     2 — the partition separation), op 211 pinned 1 (the
//     complement twin count, partition 1+1==2 on op 256),
//     op 209 pinned 2; idx 1 restamped failed img 0 nat 9x1
//     dec 2x3 -> op 261 page 1 still (the img_id-0 restamp
//     moves nothing here — NO img_id term; the adopted idx 0
//     stands unfailed at both dims) with op 232 pinned
//     1 (the both-dims twin: the failed record counts
//     there while falling here) and op 209 pinned 1 — the
//     adopted separation; idx 1 restamped failed img 4 nat 0x5
//     dec 3x7 -> op 261 page 1 still (the nat terms move
//     nothing here on the failed record — the failed term
//     already dropped it; the adopted idx 0 stands unfailed at
//     both dims) with op 232 pinned 0 and op 209 pinned 1 —
//     the adopted separation again through the nat terms; nat
//     5x0 likewise; idx 1 restamped failed nat 5x5 dec 0x9 ->
//     op 261 page 1 still (the dec terms move nothing here on
//     the failed record — the failed term already dropped it;
 //     the adopted idx 0 stands unfailed at both dims) with
//     op 232 pinned 0 and op 209 pinned 2 — the adopted
//     separation through the dec terms' zero charge; dec 3x0
//     likewise;
//   - restamp-failed mirror: page idx 0 restamped to failed
//     (img 7 kept, nat 20x10 dec 5x8) -> op 261 page 0
//     (every record stands failed now — both records drop
//     behind the failed term) with op 232 pinned 1 and op 253
//     pinned 1 (the complement and partition separations:
//     0 + 1 == 1), op 256 pinned 0 (the dims separation),
//     op 257 pinned 0 (the byte twin) and op 211 pinned 2,
//     op 5 pinned 2;
//   - chrome mirror + out-of-range refusal + pure-read control:
//     chrome idx 0 stamped failed nat 4x4 dec 2x6 (img 11) ->
//     op 261 chrome 0, page pinned exactly at 0; an
//     out-of-range stamp (idx 99) moves nothing; from EITHER
//     selection both documents answer their standing figures
//     (page 0, chrome 0); repeated reads (and a far-arg read)
//     move no image/node count, no accounted byte (op 19 both
//     selections + op 208 both documents), and no out_buf byte
//     (text op 50);
//   - reset pin: the routed lifecycle reset closes the NAMED
//     document only — op 261 falls to 0 there (the image records
//     cleared), chrome pins exactly at 0 (op 261); a reload
//     restamps only that document (fresh records stand at zero
//     dims: op 261 stays 0, op 256 back to 2, ops
//     211/232 back to 0, chrome pinned);
//   - legacy pin: numeric ops 5/19/112/113/114/115/116/117/194/
//     208/209/211/212/213/214/215/216/217/218/219/220/221/222/223/224/225/226/227/228/229/230/231/232/233/234/235/236/237/238/239/240/241/242/243/244/245/246/247/248/249/250/251/252/253/254/255/256/257/258/259/260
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
# fix accidental leading-space comment line from template
s = s.replace("\n //     the adopted idx 0 stands unfailed at both dims)", "\n//     the adopted idx 0 stands unfailed at both dims)")
print("header rewritten")

def after(label, block):
    global s
    i = s.find(label)
    assert i >= 0, f"not found: {label[:80]}"
    j = s.find('");\n', i)
    assert j >= 0
    j += len('");\n')
    s = s[:j] + block + s[j:]
    print("inserted after:", label[:60])

after("nonzero op 260 identical from chrome selection (far args ignored)",
'''        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_BOTH_COUNT, DOC_PAGE, 4242u, 7u, 99ULL) == 0,
              "nonzero op 261 identical from chrome selection (far args ignored)");
''')

after("pure reads: op 260/counts/bytes/out_buf unmoved (page selection)",
'''        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              slice_len(DOC_TEXT_OUT_BUF, DOC_PAGE, 0) == out_len,
              "pure reads: op 261/counts/bytes/out_buf unmoved (page selection)");
''')

after("page reset: op 260 falls to 0 with cleared records, chrome pinned 0",
'''        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 0,
              "page reset: op 261 falls to 0 with cleared records, chrome pinned 0 (already-failed chrome record counts zero here)");
''')

after("page reload restamps its records (fresh records stand at zero natural dims: op 260 stays 0 while op 256 returns to 2 - the dims separation); chrome pinned 0",
'''        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 0,
              "page reload restamps its records (fresh records stand at zero dims: op 261 stays 0 while op 256 returns to 2 - the dims separation); chrome pinned 0");
''')

p.write_text(s)
print("step3 done, op261 refs:", s.count("DOC_IMAGE_UNFAILED_BOTH_COUNT"))
