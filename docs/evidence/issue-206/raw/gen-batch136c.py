#!/usr/bin/env python3
"""Batch-136 step 3: header rewrite + leg-6/7 selection/pure twins + reset/reload siblings."""
import pathlib

p = pathlib.Path("judges/multidoc/unfaileddecb_route_doc_test.c")
s = p.read_text()

# ---------- header rewrite ----------
start = s.index("// ============================================================================")
end = s.index("#include <stdint.h>")
header = r'''// ============================================================================
// judges/multidoc/unfaileddecb_route_doc_test.c — the per-document
//            UNFAILED image DECODED BYTES resolve in the
//            named document (batch 136)
// ============================================================================
//
// WHY
//   #206 stage 1: every earlier batch routed a named-document read of
//   some per-document state, but the UNFAILED image decoded bytes
//   (the decoded-dims charge of every record whose host decode stamp
//   did not fail) have no aggregate read on the batch-16 numeric
//   multiplex. Batches 90-135 filled the gated image-ledger matrix:
//   the adopted gate (img_id+nat, ops 194/209/212/213/230/231), the
//   failed gate (ops 211/214/215/216/217/232/233/234/235/236/237/241),
//   the failed-with-img_id family (ops 222-229/238-240/242), the
//   failed∩adopted intersection (ops 218-221), the with-img_id
//   family (ops 243-248: img_id-only, then img_id+decoded-dims, each
//   charging count/natural/decoded), the ungated totals (ops
//   249-255: natural bytes, decoded bytes, decoded count, natural
//   count, both-dims count, both-dims natural bytes, both-dims
//   decoded bytes), the unfailed record COUNT (batch 134, op 256:
//   partitioning op 211 against op 5), and its natural-bytes twin
//   (batch 135, op 257: partitioning op 214 against op 249) —
//   but a host auditing image adoption can count the unfailed
//   records (op 256), weigh the unfailed records at natural dims
//   (op 257), weigh ALL decoded bytes (op 250), weigh the FAILED
//   decoded bytes (op 215), weigh the adopted decoded bytes
//   (op 212) and weigh the both-dims decoded bytes (op 255) yet
//   never how many decoded bytes stand UNFAILED, because op 250
//   demands no failed term and weighs the failed records too (the
//   complement separation: once any record stands failed at nonzero
//   decoded dims, op 250 stands at 244 while this sum stands at
//   160), op 215 weighs the failed complement instead (this sum
//   resolves op 258 + op 215 == op 250 on every stamp — the
//   partition separation), op 212 demands an img_id and nonzero
//   natural dims (the adopted separation: a fresh unadopted record
//   weighs zero here at load like everywhere, and an unfailed
//   record restamped to img_id 0 still weighs its decoded bytes
//   here while falling out of op 212 — pinned on the failed twin
//   record below through the gate terms), op 257 charges natural
//   dims instead (the charge separation: the same stamps weigh
//   800 there while weighing 160 here), and op 256 counts the
//   unfailed records without weighing them (the count/charge
//   separation: a fresh record counts there at once at 2/1 while
//   this sum stands at 0/0) yet never the unfailed decoded bytes
//   under no other term. The figure rides the batch-16 numeric
//   document-state multiplex as one new op (no new export, no
//   widening of any pinned op, no signature change), keyed by
//   nothing (arg1/arg2/arg_bytes unused — the op-92/op-190
//   precedent):
//       numeric op 258 -> the UNFAILED image DECODED BYTES of
//                         the document `doc_id` names (the sum
//                         of dec_w*dec_h*4 (RGBA8) over records
//                         with failed == 0 — NO img_id term, NO
//                         nat-nonzero terms, NO dec-nonzero
//                         terms; the decoded-bytes twin of
//                         `unfailed_natural_image_bytes` op 257,
//                         exactly as `failed_image_decoded_bytes`
//                         op 215 twins `failed_image_natural_bytes`
//                         op 214 on the charge inside the failed
//                         family and this sum twins op 215 on the
//                         failed word — the third complement read
//                         in the family, arriving as the decoded
//                         twin of batch 135's natural twin)
//   Numeric op 258 is the next free slot after numeric op 257
//   (unfailed natural image bytes, batch 135);
//   numeric ops 0-257 keep their exact semantics (pinned here
//   for ops
//   0/5/19/112/113/114/115/116/117/194/208/209/211/212/213/214/215/216/217/218/219/220/221/222/223/224/225/226/227/228/229/230/231/232/233/234/235/236/237/238/239/240/241/242/243/244/245/246/247/248/249/250/251/252/253/254/255/256/257).
//   The read is PURE (never a decode, restamp, format, or dirty
//   stamp — op 258 weighs unfailed records at decoded dims exactly
//   as the failed word op 117 reports per record (the img_id word
//   op 112 reports pins the adopted separation); probe-verified): a
//   fresh record at zero dims weighs zero here while op 256 counts
//   it at once (the count/charge separation pinned below), a failed
//   record falls here dropping its whole decoded charge while op
//   250 still weighs it (the complement separation pinned below),
//   and an adopted not-failed record weighs here at once (pinned
//   overlap with op 212's first 160).
//   No `img_id`/nat-nonzero/dec-nonzero term here: an unfailed
//   record weighs its decoded bytes even at img_id 0 (the gate has
//   no identity term — stamped in the legs below on the failed
//   twin's restamps through op 215/op 250, and here whenever the
//   unfailed record stands).
//   Lifecycle (probe-verified,
//   docs/evidence/issue-206/raw/probe-batch136.c/.log):
//   `hokka_image_set_meta_decoded` (routed image op 4) stamps
//   fresh records at load (img_id/nat/dec all 0, failed 0), so
//   op 258 answers 0 on a fresh load (page 0, chrome 0, while
//   op 256 answers the record count 2/1); a stamp/restamp moves it
//   in the stamped document only; `dom_reset` clears `images`
//   outright, so a closed document answers gated 0 and only an
//   explicit reload restamps fresh records in that document.
//
// WHAT
//   Loads disjoint fixtures side by side (page: p + two <img> —
//   two unadopted records; chrome: p + one <img> — one unadopted
//   record; probe-verified in raw/probe-batch136.c/.log), then
//   requires, from EITHER selection:
//   - fresh-load pin: no record stamped into yet, op 258 answers
//     0/0 in BOTH documents (op 256 answers 2/1 — the
//     count/charge separation), and op 19 fuses the two cores
//     exactly as pinned (page core op 208 == 1376, chrome == 1278,
//     fused 2654/1278);
//   - selection independence: each document's own title (text
//     op 0) names only itself; op 258 reads identically from
//     either selection;
//   - identity-overlap binding: routed image op 4 stamps page
//     idx 0 adopted not-failed nat 20x10 dec 5x8 (img 7) ->
//     op 258 page 160 at once (the unfailed record weighs its
//     decoded bytes; NO failed term changed) while op 212 pinned
//     160 (pinned overlap — the adopted gate weighs the same
//     first record here and this sum repeats it here; the failed
//     separations below separate them), op 211 pinned 0 (the
//     complement twin count), op 256 pinned 2 (the count twin),
//     op 257 pinned 800 (charge separation), op 253 pinned 1
//     (dims separation), op 255 pinned 160 (pinned overlap);
//     chrome pinned at 0;
//   - gate-separation binding: page idx 1 failed nat 5x5
//     dec 3x7 (img 9) -> op 258 page 160 still with
//     op 215 pinned 84 (this sum and op 215 partition op 250's
//     244 — the partition separation), op 211 pinned 1 (the
//     complement twin count, partition 1+1==2 on op 256),
//     op 209 pinned 2; idx 1 restamped failed img 0 nat 9x1
//     dec 2x3 -> op 258 page 160 still (the img_id-0 restamp
//     moves nothing here — NO img_id term; the adopted idx 0
//     stands unfailed weighing 160 decoded) with op 215 pinned
//     24 (the decoded-bytes twin: the failed record weighs 24
//     there while falling here) and op 209 pinned 1 — the
//     adopted separation; idx 1 restamped failed img 4 nat 0x5
//     dec 3x7 -> op 258 page 160 still (the nat terms move
//     nothing here; the adopted idx 0 stands unfailed weighing
//     160 decoded) with op 215 pinned 84 and op 209 pinned 1 —
//     the adopted separation again through the nat terms; nat
//     5x0 likewise; idx 1 restamped failed nat 5x5 dec 0x9 ->
//     op 258 page 160 still (the dec terms move nothing here)
//     with op 215 pinned 0 and op 209 pinned 2 — the adopted
//     separation through the dec terms' zero charge; dec 3x0
//     likewise;
//   - restamp-failed mirror: page idx 0 restamped to failed
//     (img 7 kept, nat 20x10 dec 5x8) -> op 258 page 0
//     (every record stands failed now — idx 1 drops behind
//     dec_h 0 in the byte reads and behind failed 1 here) with
//     op 215 pinned 160 and op 250 pinned 160 (the complement
//     and partition separations: 0 + 160 == 160), op 256 pinned
//     0 (the count twin), op 257 pinned 0 (the natural twin) and
//     op 211 pinned 2, op 5 pinned 2;
//   - chrome mirror + out-of-range refusal + pure-read control:
//     chrome idx 0 stamped failed nat 4x4 dec 2x6 (img 11) ->
//     op 258 chrome 0, page pinned exactly at 0; an
//     out-of-range stamp (idx 99) moves nothing; from EITHER
//     selection both documents answer their standing figures
//     (page 0, chrome 0); repeated reads (and a far-arg read)
//     move no image/node count, no accounted byte (op 19 both
//     selections + op 208 both documents), and no out_buf byte
//     (text op 50);
//   - reset pin: the routed lifecycle reset closes the NAMED
//     document only — op 258 falls to 0 there (the image records
//     cleared), chrome pins exactly at 0 (op 258); a reload
//     restamps only that document (fresh records weigh zero here:
//     op 258 stays 0, op 256 back to 2, ops 211/215 back to 0,
//     chrome pinned);
//   - legacy pin: numeric ops 5/19/112/113/114/115/116/117/194/
//     208/209/211/212/213/214/215/216/217/218/219/220/221/222/223/224/225/226/227/228/229/230/231/232/233/234/235/236/237/238/239/240/241/242/243/244/245/246/247/248/249/250/251/252/253/254/255/256/257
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
print("header rewritten")

# ---------- leg-6/7 siblings + reset/reload byte-vs-count disambiguation ----------
def after(label, block):
    global s
    i = s.find(label)
    assert i >= 0, f"not found: {label[:80]}"
    j = s.find('");\n', i)
    assert j >= 0
    j += len('");\n')
    s = s[:j] + block + s[j:]
    print("inserted after:", label[:60])

after("nonzero op 257 identical from chrome selection (far args ignored)",
'''        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_DEC_BYTES, DOC_PAGE, 4242u, 7u, 99ULL) == 0,
              "nonzero op 258 identical from chrome selection (far args ignored)");
''')

after("pure reads: op 257/counts/bytes/out_buf unmoved (page selection)",
'''        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              slice_len(DOC_TEXT_OUT_BUF, DOC_PAGE, 0) == out_len,
              "pure reads: op 258/counts/bytes/out_buf unmoved (page selection)");
''')

# reset sibling: byte figure 0/0 (chrome already-failed weighs 0 here; page cleared)
after("page reset: op 257 falls to 0 with cleared records, chrome pinned 0",
'''        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "page reset: op 258 falls to 0 with cleared records, chrome pinned 0 (already-failed chrome record weighs zero here)");
''')

# reload sibling: byte figure stays 0 while count twin returns to 2
after("page reload restamps its records (fresh records weigh zero natural bytes: op 257 stays 0 while op 256 returns to 2 - the count/charge separation); chrome pinned 0",
'''        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "page reload restamps its records (fresh records weigh zero decoded bytes: op 258 stays 0 while op 256 returns to 2 - the count/charge separation); chrome pinned 0");
''')

p.write_text(s)
print("step3 done, op258 refs:", s.count("DOC_IMAGE_UNFAILED_DEC_BYTES"))
