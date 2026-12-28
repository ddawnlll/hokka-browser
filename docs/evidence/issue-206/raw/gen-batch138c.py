#!/usr/bin/env python3
"""Batch-138 step 3: header rewrite + leg-6/7 selection/pure twins + reset/reload siblings."""
import pathlib

p = pathlib.Path("judges/multidoc/unfailednatc_route_doc_test.c")
s = p.read_text()

# ---------- header rewrite ----------
start = s.index("// ============================================================================")
end = s.index("#include <stdint.h>")
header = r'''// ============================================================================
// judges/multidoc/unfailednatc_route_doc_test.c — the per-document
//            UNFAILED image NATURAL COUNT resolve in the
//            named document (batch 138)
// ============================================================================
//
// WHY
//   #206 stage 1: every earlier batch routed a named-document read of
//   some per-document state, but the UNFAILED image natural count
//   (the records whose host decode stamp did not fail at nonzero
//   natural dims) has no aggregate read on the batch-16 numeric
//   multiplex. Batches 90-137 filled the gated image-ledger matrix:
//   the adopted gate (img_id+nat, ops 194/209/212/213/230/231), the
//   failed gate (ops 211/214/215/216/217/232/233/234/235/236/237/241),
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
//   against op 250), and its decoded-count twin (batch 137, op 259:
//   partitioning op 216 against op 251) —
//   but a host auditing image adoption can count the unfailed records
//   (op 256), weigh the unfailed records at natural dims (op 257),
//   weigh the unfailed records at decoded dims (op 258), count the
//   unfailed records at decoded dims (op 259), count ALL records at
//   natural dims (op 252), count the FAILED records at natural dims
//   (op 217), count the adopted records (op 209) and count the
//   with-img_id records (op 243) yet never how many records stand
//   UNFAILED at natural dims, because op 252 demands no failed term
//   and counts the failed records too (the complement separation:
//   once any record stands failed at natural dims, op 252 stands at
//   2 while this count stands at 1), op 217 counts the failed
//   complement instead (this count resolves
//   op 260 + op 217 == op 252 on every stamp — the partition
//   separation), op 209 demands an img_id and nonzero natural dims
//   (the adopted separation: a fresh unadopted record counts zero
//   here at load like everywhere, and an unfailed record restamped
//   to img_id 0 still counts here while falling out of op 209 —
//   pinned on the failed twin record below through the gate
//   terms), op 256 counts the unfailed records without asking for
//   natural dims (the dims separation: a fresh record counts there
//   at once at 2/1 while this count stands at 0/0), and op 257
//   weighs the unfailed natural bytes instead of counting the
//   records (the count/charge separation: the same stamps weigh
//   800 there while counting 1 here) yet never the unfailed natural
//   count under no other term. The figure rides the batch-16 numeric
//   document-state multiplex as one new op (no new export, no
//   widening of any pinned op, no signature change), keyed by nothing
//   (arg1/arg2/arg_bytes unused — the op-92/op-190 precedent):
//       numeric op 260 -> the UNFAILED image NATURAL COUNT of
//                         the document `doc_id` names (the count
//                         of records with failed == 0 AND
//                         nat_w != 0 && nat_h != 0 — NO img_id
//                         term, NO dec-nonzero terms; the
//                         natural-count twin of
//                         `unfailed_image_count` op 256,
//                         exactly as
//                         `failed_natural_image_count` op 217
//                         twins `failed_image_natural_bytes`
//                         op 214 on the count inside the failed
//                         family and this count twins op 217
//                         on the failed word — the fifth
//                         complement read in the family,
//                         arriving as the natural-count twin of
//                         batch 134's count twin)
//   Numeric op 260 is the next free slot after numeric op 259
//   (unfailed decoded image count, batch 137);
//   numeric ops 0-259 keep their exact semantics (pinned here
//   for ops
//   0/5/19/112/113/114/115/116/117/194/208/209/211/212/213/214/215/216/217/218/219/220/221/222/223/224/225/226/227/228/229/230/231/232/233/234/235/236/237/238/239/240/241/242/243/244/245/246/247/248/249/250/251/252/253/254/255/256/257/258/259).
//   The read is PURE (never a decode, restamp, format, or dirty
//   stamp — op 260 counts unfailed records at natural dims exactly
//   as the failed word op 117 reports per record (the img_id word
//   op 112 reports pins the adopted separation); probe-verified): a
//   fresh record at zero dims counts zero here while op 256 counts
//   it at once (the dims separation pinned below), a failed record
//   falls here while op 252 still counts it (the complement
//   separation pinned below), and an adopted not-failed record
//   counts here at once (pinned overlap with op 209's first 1).
//   No `img_id`/dec-nonzero term here: an unfailed record at
//   natural dims counts even at img_id 0 (the gate has no identity
//   term — stamped in the legs below on the failed twin's
//   restamps through op 217/op 252, and here whenever the
//   unfailed record stands).
//   Lifecycle (probe-verified,
//   docs/evidence/issue-206/raw/probe-batch138.c/.log):
//   `hokka_image_set_meta_decoded` (routed image op 4) stamps
//   fresh records at load (img_id/nat/dec all 0, failed 0), so
//   op 260 answers 0 on a fresh load (page 0, chrome 0, while
//   op 256 answers the record count 2/1); a stamp/restamp moves it
//   in the stamped document only; `dom_reset` clears `images`
//   outright, so a closed document answers gated 0 and only an
//   explicit reload restamps fresh records in that document.
//
// WHAT
//   Loads disjoint fixtures side by side (page: p + two <img> —
//   two unadopted records; chrome: p + one <img> — one unadopted
//   record; probe-verified in raw/probe-batch138.c/.log), then
//   requires, from EITHER selection:
//   - fresh-load pin: no record stamped into yet, op 260 answers
//     0/0 in BOTH documents (op 256 answers 2/1 — the dims
//     separation), and op 19 fuses the two cores exactly as
//     pinned (page core op 208 == 1376, chrome == 1278, fused
//     2654/1278);
//   - selection independence: each document's own title (text
//     op 0) names only itself; op 260 reads identically from
//     either selection;
//   - identity-overlap binding: routed image op 4 stamps page
//     idx 0 adopted not-failed nat 20x10 dec 5x8 (img 7) ->
//     op 260 page 1 at once (the unfailed record at natural dims
//     counts here; NO failed term changed) while op 209 pinned
//     1 (pinned overlap — the adopted gate counts the same first
//     record here and this count repeats it here; the failed
//     separations below separate them), op 211 pinned 0 (the
//     complement twin count), op 256 pinned 2 (the dims
//     separation), op 257 pinned 800 (count/charge separation),
//     op 253 pinned 1 (dims separation), op 255 pinned 160
//     (charge separation); chrome pinned at 0;
//   - gate-separation binding: page idx 1 failed nat 5x5
//     dec 3x7 (img 9) -> op 260 page 1 still with
//     op 217 pinned 1 (this count and op 217 partition op 252's
//     2 — the partition separation), op 211 pinned 1 (the
//     complement twin count, partition 1+1==2 on op 256),
//     op 209 pinned 2; idx 1 restamped failed img 0 nat 9x1
//     dec 2x3 -> op 260 page 1 still (the img_id-0 restamp
//     moves nothing here — NO img_id term; the adopted idx 0
//     stands unfailed at natural dims) with op 217 pinned
//     1 (the natural-count twin: the failed record counts
//     there while falling here) and op 209 pinned 1 — the
//     adopted separation; idx 1 restamped failed img 4 nat 0x5
//     dec 3x7 -> op 260 page 1 still (the nat terms move
//     nothing here on the failed record — the failed term
//     already dropped it; the adopted idx 0 stands unfailed at
//     natural dims) with op 217 pinned 0 and op 209 pinned 1 —
//     the adopted separation again through the nat terms; nat
//     5x0 likewise; idx 1 restamped failed nat 5x5 dec 0x9 ->
//     op 260 page 1 still (the dec terms move nothing here —
//     there is NO dec term) with op 217 pinned 1 and op 209
//     pinned 2 — the adopted separation through the dec terms'
//     zero charge; dec 3x0 likewise;
//   - restamp-failed mirror: page idx 0 restamped to failed
//     (img 7 kept, nat 20x10 dec 5x8) -> op 260 page 0
//     (every record stands failed now — both records drop
//     behind the failed term) with op 217 pinned 2 and op 252
//     pinned 2 (the complement and partition separations:
//     0 + 2 == 2), op 256 pinned 0 (the dims separation),
//     op 257 pinned 0 (the byte twin) and op 211 pinned 2,
//     op 5 pinned 2;
//   - chrome mirror + out-of-range refusal + pure-read control:
//     chrome idx 0 stamped failed nat 4x4 dec 2x6 (img 11) ->
//     op 260 chrome 0, page pinned exactly at 0; an
//     out-of-range stamp (idx 99) moves nothing; from EITHER
//     selection both documents answer their standing figures
//     (page 0, chrome 0); repeated reads (and a far-arg read)
//     move no image/node count, no accounted byte (op 19 both
//     selections + op 208 both documents), and no out_buf byte
//     (text op 50);
//   - reset pin: the routed lifecycle reset closes the NAMED
//     document only — op 260 falls to 0 there (the image records
//     cleared), chrome pins exactly at 0 (op 260); a reload
//     restamps only that document (fresh records stand at zero
//     natural dims: op 260 stays 0, op 256 back to 2, ops
//     211/217 back to 0, chrome pinned);
//   - legacy pin: numeric ops 5/19/112/113/114/115/116/117/194/
//     208/209/211/212/213/214/215/216/217/218/219/220/221/222/223/224/225/226/227/228/229/230/231/232/233/234/235/236/237/238/239/240/241/242/243/244/245/246/247/248/249/250/251/252/253/254/255/256/257/258/259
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

# ---------- leg-6/7 siblings + reset/reload disambiguation ----------
def after(label, block):
    global s
    i = s.find(label)
    assert i >= 0, f"not found: {label[:80]}"
    j = s.find('");\n', i)
    assert j >= 0
    j += len('");\n')
    s = s[:j] + block + s[j:]
    print("inserted after:", label[:60])

after("nonzero op 259 identical from chrome selection (far args ignored)",
'''        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_NAT_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_NAT_COUNT, DOC_PAGE, 4242u, 7u, 99ULL) == 0,
              "nonzero op 260 identical from chrome selection (far args ignored)");
''')

after("pure reads: op 259/counts/bytes/out_buf unmoved (page selection)",
'''        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_NAT_COUNT, DOC_CHROME, 0, 0, 0) == 0 &&
              slice_len(DOC_TEXT_OUT_BUF, DOC_PAGE, 0) == out_len,
              "pure reads: op 260/counts/bytes/out_buf unmoved (page selection)");
''')

# reset sibling: already-failed chrome counts 0 here; page cleared
after("page reset: op 259 falls to 0 with cleared records, chrome pinned 0",
'''        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_NAT_COUNT, DOC_CHROME, 0, 0, 0) == 0,
              "page reset: op 260 falls to 0 with cleared records, chrome pinned 0 (already-failed chrome record counts zero here)");
''')

# reload sibling: fresh records at zero natural dims count 0 while op 256 returns to 2
after("page reload restamps its records (fresh records stand at zero decoded dims: op 259 stays 0 while op 256 returns to 2 - the dims separation); chrome pinned 0",
'''        check(hokka_doc_state_op(DOC_IMAGE_UNFAILED_NAT_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_UNFAILED_NAT_COUNT, DOC_CHROME, 0, 0, 0) == 0,
              "page reload restamps its records (fresh records stand at zero natural dims: op 260 stays 0 while op 256 returns to 2 - the dims separation); chrome pinned 0");
''')

p.write_text(s)
print("step3 done, op260 refs:", s.count("DOC_IMAGE_UNFAILED_NAT_COUNT"))
