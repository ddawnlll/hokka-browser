import pathlib
src_p = pathlib.Path('judges/multidoc/fdecdec_route_doc_test.c')
s = src_p.read_text()

def rep(old, new):
    global s
    c = s.count(old)
    if c == 0:
        raise SystemExit(f'zero-count rep: {old[:90]!r}')
    s = s.replace(old, new)
    print(f'rep x{c}: {old[:70]!r} -> {new[:70]!r}')

# fixture/title renaming (probe-batch115 carries its own fixtures)
rep('fdecdec', 'fnatdec')
rep('probe-batch114', 'probe-batch115')
rep('batch 114', 'batch 115')

# header: op 236 description -> op 237 (failed NATURAL-gated DECODED bytes).
# Order matters: 237 first, then 236->235 shifts guarded by unique context.
rep('''//       numeric op 236 -> the failed DECODED-gated DECODED-image
//                         BYTES of the document `doc_id` names
//                         (sum of `dec_w*dec_h*4` over records with
//                         `failed != 0` AND `dec_w != 0` AND
//                         `dec_h != 0` — the EXACT
//                         `failed_image_count` gate op 211 counts by
//                         PLUS both decoded-dims terms; NO `img_id`
//                         term; NO nat-nonzero terms — a zero
//                         natural dim still passes the gate and the
//                         decoded charge stands in full (the nat
//                         separation); the decoded-bytes twin of
//                         batch-113 op 235 on the decoded gate,
//                         exactly as op 224 twins op 225 inside the
//                         failed-with-img_id family and op 234 twins
//                         op 233 on the both-dims gate)''',
'''//       numeric op 237 -> the failed NATURAL-gated DECODED-image
//                         BYTES of the document `doc_id` names
//                         (sum of `dec_w*dec_h*4` over records with
//                         `failed != 0` AND `nat_w != 0` AND
//                         `nat_h != 0` — the EXACT
//                         `failed_image_count` gate op 211 counts by
//                         PLUS both natural-dims terms; NO `img_id`
//                         term; NO dec-nonzero terms — a zero decoded
//                         dim charges a zero term, exactly as op 215
//                         charges it; the decoded-charge twin of
//                         batch-94 op 217 on the natural gate,
//                         exactly as op 215 twins op 214 on the
//                         failed gate and op 234 twins op 233 on the
//                         both-dims gate)''')
rep('''//   batch 93 the failed natural bytes (op 214: failed gate, NO dec
//   term — a record at dec_w 0 still charges there while falling
//   here: the dec separation), batch 94 the failed decoded count
//   (op 216: failed gate PLUS both dec terms), batch 110 the failed
//   both-dims count (op 232: PLUS both nat terms), batch 111 the
//   failed both-dims natural bytes (op 233), batch 112 the failed
//   both-dims decoded bytes (op 234) and batch 113 the failed
//   decoded-gated natural bytes (op 235) — but neither document's
//   failed records standing at DECODED dims weighed at DECODED dims
//   under the failed gate plus the decoded terms alone is answered
//   anywhere: a host auditing a failed decode can count the failed
//   decoded records (op 216), weigh the failed records at decoded
//   dims (op 215 — NO dec-nonzero terms: a record at dec_w 0
//   charges a zero term there while falling here), weigh the failed
//   both-dims records at decoded dims (op 234 — both nat-nonzero
//   terms: a record at nat_w 0 still charges its decoded bytes here
//   while falling there), weigh the failed-with-img_id decoded
//   records at decoded dims (op 224 — the img_id term: a failed
//   record at img_id 0 charges here while falling there) and weigh
//   the failed records standing decoded at NATURAL dims (op 235)
//   yet never how many DECODED bytes the failed records with
//   decoded pixels standing weigh, because op 215 demands no
//   dec-nonzero terms, op 234 additionally demands both nat dims
//   nonzero, op 224 additionally demands an adopted identity, and
//   op 235 charges natural dims instead. The figure rides the batch-16 numeric''',
'''//   batch 93 the failed natural bytes (op 214: failed gate, NO nat
//   term — a record at nat_w 0 still charges a zero term there
//   while falling here: the nat separation), batch 94 the failed
//   decoded count (op 216: failed gate PLUS both dec terms),
//   batch 96 the failed natural count (op 217: failed gate PLUS
//   both nat terms), batch 110 the failed both-dims count (op 232:
//   PLUS both nat terms), batch 111 the failed both-dims natural
//   bytes (op 233), batch 112 the failed both-dims decoded bytes
//   (op 234), batch 113 the failed decoded-gated natural bytes
//   (op 235) and batch 114 the failed decoded-gated decoded bytes
//   (op 236) — but neither document's failed records standing at
//   NATURAL dims weighed at DECODED dims under the failed gate plus
//   the natural terms alone is answered anywhere: a host auditing a
//   failed decode can count the failed natural records (op 217),
//   weigh the failed records at decoded dims (op 215 — NO
//   nat-nonzero terms: a record at nat_w 0 still charges its
//   decoded bytes there while falling here), weigh the failed
//   both-dims records at decoded dims (op 234 — both dec-nonzero
//   terms: a record at dec_w 0 charges a zero term here while
//   falling there), weigh the failed-with-img_id decoded records
//   at decoded dims (op 224 — the img_id term: a failed record at
//   img_id 0 charges here while falling there), weigh the failed
//   records standing decoded at decoded dims (op 236 — both
//   dec-nonzero terms likewise) and weigh the failed records at
//   natural dims (op 214) yet never how many DECODED bytes the
//   failed records with natural pixels standing weigh, because
//   op 215 demands no nat-nonzero terms, op 234/op 236 additionally
//   demand both dec dims nonzero, op 224 additionally demands an
//   adopted identity, and op 214 charges natural dims instead.
//   The figure rides the batch-16 numeric''')
rep('''//   Numeric op 236 is the next free slot after numeric op 235
//   (failed both-dims decoded-image bytes, batch 112);
//   numeric ops 0-235 keep their exact semantics (pinned here
//   for ops
//   0/5/19/112/113/114/115/116/117/194/208/209/211/212/213/214/215/216/217/218/219/220/221/222/223/224/225/226/227/228/229/230/231/232/233/234/235).''',
'''//   Numeric op 237 is the next free slot after numeric op 236
//   (failed decoded-gated decoded-image bytes, batch 114);
//   numeric ops 0-236 keep their exact semantics (pinned here
//   for ops
//   0/5/19/112/113/114/115/116/117/194/208/209/211/212/213/214/215/216/217/218/219/220/221/222/223/224/225/226/227/228/229/230/231/232/233/234/235/236).''')
rep('''//   `dec_w`/`dec_h` words exactly as ops 117/113/114/115/116
//   report them; probe-verified): on a live document a failed
//   record stamped with adopted-looking natural dims and nonzero
//   decoded dims weighs its decoded bytes under ops 215/224/234
//   AND op 236 (the pinned overlap, here weighed at failed
//   decoded-gated decoded dims for the first time), while a failed
//   record at `img_id` 0 still charges here (NO `img_id` term —
//   the img_id separation pinned against op 224 below) and a
//   failed record at `dec_w` 0 falls OUT of op 236 while op 215
//   drops to a zero term there (the dec separation pinned below).''',
'''//   `dec_w`/`dec_h` words exactly as ops 117/113/114/115/116
//   report them; probe-verified): on a live document a failed
//   record stamped with adopted-looking natural dims and nonzero
//   decoded dims weighs its decoded bytes under ops 215/224/234
//   AND op 237 (the pinned overlap, here weighed at failed
//   natural-gated decoded dims for the first time), while a failed
//   record at `img_id` 0 still charges here (NO `img_id` term —
//   the img_id separation pinned against op 224 below), a failed
//   record at `nat_w` 0 falls OUT of op 237 while op 236 stands
//   in full (the nat separation pinned below), and a failed record
//   at `dec_w` 0 charges a zero term here while falling out of
//   op 236 (the dec separation pinned below).''')
rep('''//   - decoded-gated overlap binding: page idx 1 failed nat 5x5
//     dec 3x7 (img 9) -> op 236 page 84 with op 214/215/216/235
//     pinned at 100/84/1/100; idx 1 restamped failed img 0 nat 9x1
//     dec 2x3 -> op 236 page 24 WHILE op 224 falls to 0 (the
//     img_id separation — NO img_id term here) with op 215
//     pinned 24; idx 1 restamped failed img 4 nat 0x5 dec 3x7 ->
//     op 236 page 84 standing in full with op 216 pinned 1 and
//     op 224 pinned 84 WHILE op 234 falls to 0 (the nat
//     separation, NO nat-nonzero term here); nat 5x0 likewise;
//     idx 1 restamped failed img 4 nat 5x5 dec 0x9 -> op 236
//     page 0 with op 214 pinned 100 (the dec separation — both
//     dec terms pinned by the dec 3x0 restamp likewise);''',
'''//   - natural-gated overlap binding: page idx 1 failed nat 5x5
//     dec 3x7 (img 9) -> op 237 page 84 with op 214/215/217/236
//     pinned at 100/84/1/84; idx 1 restamped failed img 0 nat 9x1
//     dec 2x3 -> op 237 page 24 WHILE op 224 falls to 0 (the
//     img_id separation — NO img_id term here) with op 215
//     pinned 24; idx 1 restamped failed img 4 nat 0x5 dec 3x7 ->
//     op 237 page 0 WHILE op 236 pinned 84 and op 234 falls to 0
//     (the nat separation, NO dec-nonzero terms here); nat 5x0
//     likewise; idx 1 restamped failed img 4 nat 5x5 dec 0x9 ->
//     op 237 page 0 charging a zero term with op 217 pinned 1
//     and op 214 pinned 100 WHILE op 236 falls to 0 (the dec
//     separation — NO dec-nonzero terms here; dec 3x0 restamp
//     likewise);''')
rep('''//   - restamp-failed mirror: page idx 0 restamped to failed
//     (img 7 kept, nat 20x10 dec 5x8) -> op 236 page 160 (idx 0
//     decoded-gated at decoded dims, idx 1 stands at dec_h 0 and
//     falls out — the dec separation) with op 214 pinned 900 and
//     op 235 pinned 800;''',
'''//   - restamp-failed mirror: page idx 0 restamped to failed
//     (img 7 kept, nat 20x10 dec 5x8) -> op 237 page 160 (idx 0
//     natural-gated at decoded dims, idx 1 stands at dec_h 0 and
//     also passes the natural gate charging a zero term — the
//     dec separation) with op 214 pinned 900 and op 236 pinned
//     160;''')
rep('''//     chrome idx 0 stamped failed nat 4x4 dec 2x6 (img 11) ->
//     op 236 chrome 48, page pinned exactly at 160; an''',
'''//     chrome idx 0 stamped failed nat 4x4 dec 2x6 (img 11) ->
//     op 237 chrome 48, page pinned exactly at 160; an''')
rep('''//     selection both documents answer their standing figures
//     (page 160, chrome 48); repeated reads (and a far-arg read)''',
'''//     selection both documents answer their standing figures
//     (page 160, chrome 48); repeated reads (and a far-arg read)''')
rep('''//   - reset pin: the routed lifecycle reset closes the NAMED
//     document only — op 236 falls to 0 there (the image records
//     cleared), chrome pins exactly at 48 (op 236); a reload
//     restamps only that document (fresh unadopted records: ops
//     211 and op 236 back to 0, chrome pinned);''',
'''//   - reset pin: the routed lifecycle reset closes the NAMED
//     document only — op 237 falls to 0 there (the image records
//     cleared), chrome pins exactly at 48 (op 237); a reload
//     restamps only that document (fresh unadopted records: ops
//     211 and op 237 back to 0, chrome pinned);''')
rep('''//     208/209/211/212/213/214/215/216/217/218/219/220/221/222/223/224/225/226/227/228/229/230/231/232/233/234/235
//     and text op 0 stand untouched; op 19 decomposes on the''',
'''//     208/209/211/212/213/214/215/216/217/218/219/220/221/222/223/224/225/226/227/228/229/230/231/232/233/234/235/236
//     and text op 0 stand untouched; op 19 decomposes on the''')

# defines: add 237 after 236
rep('''// Batch-114 failed decoded-gated decoded-image bytes.
#define DOC_IMAGE_FAILED_DEC_DEC_BYTES 236u''',
'''// Batch-114 failed decoded-gated decoded-image bytes (pinned
// predecessor in this judge).
#define DOC_IMAGE_FAILED_DEC_DEC_BYTES 236u

// Batch-115 failed natural-gated decoded-image bytes.
#define DOC_IMAGE_FAILED_NAT_DEC_BYTES 237u''')

pairs = []
def P(o, n):
    pairs.append((o, n))

P('''        check(hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "fresh loads: op 236 answers 0 in both documents (no failed record stands decoded)");''',
'''        check(hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "fresh loads: op 236 answers 0 in both documents (no failed record stands decoded)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "fresh loads: op 237 answers 0 in both documents (no failed record stands natural)");''')
# remaining op-236 strings in check labels become op 237 where they refer to
# the new op; handled by targeted pair replacements below (label-only).
P('''              "op 236 identical from chrome selection (fresh figures)");''',
'''              "op 237 identical from chrome selection (fresh figures)");''')
P('''              "op 236 identical from page selection (selection-independent)");''',
'''              "op 237 identical from page selection (selection-independent)");''')
P('''              "page idx 0 adopted not-failed nat20x10 dec5x8 img7: op 236 page 0, op 215 pinned 0 (failed-term control), op 231 pinned 160");''',
'''              "page idx 0 adopted not-failed nat20x10 dec5x8 img7: op 237 page 0, op 215 pinned 0 (failed-term control), op 231 pinned 160");''')
P('''              "page idx 1 failed nat5x5 dec3x7 img9: op 236 page 84 (failed decoded-gated decoded bytes, NO img_id term), op 215/235 pinned 84/100");''',
'''              "page idx 1 failed nat5x5 dec3x7 img9: op 237 page 84 (failed natural-gated decoded bytes, NO img_id term), op 215/236 pinned 84/84");''')
P('''              "page idx 1 failed img0 nat9x1 dec2x3: op 236 page 24, op 224 falls to 0 (img_id separation - NO img_id term here), op 215 pinned 24");''',
'''              "page idx 1 failed img0 nat9x1 dec2x3: op 237 page 24, op 224 falls to 0 (img_id separation - NO img_id term here), op 215 pinned 24");''')
P('''              "page idx 1 failed img4 nat0x5 dec3x7: op 236 page 84 standing in full, op 234 falls to 0 (nat separation, NO nat-nonzero term here), op 216 pinned 1");''',
'''              "page idx 1 failed img4 nat0x5 dec3x7: op 237 page 0, op 234 falls to 0 (nat separation), op 236 pinned 84 (no dec-nonzero terms separate it there)");''')
P('''              "page idx 1 failed nat5x0: op 236 page 84 (nat_h 0 likewise, decoded charge stands), op 216 pinned 1");''',
'''              "page idx 1 failed nat5x0: op 237 page 0 (nat_h 0 likewise), op 236 pinned 84");''')
P('''              "page idx 1 failed img4 nat5x5 dec0x9: op 236 page 0, op 214 pinned 100 (dec separation)");''',
'''              "page idx 1 failed img4 nat5x5 dec0x9: op 237 page 0 charging a zero term, op 217 pinned 1 (dec separation - NO dec-nonzero term here), op 214 pinned 100, op 236 falls to 0");''')
P('''              "page idx 1 failed img4 nat5x5 dec3x0: op 236 page 0 (dec_h 0 likewise), op 214 pinned 100");''',
'''              "page idx 1 failed img4 nat5x5 dec3x0: op 237 page 0 (dec_h 0 likewise, zero term), op 217 pinned 1, op 214 pinned 100");''')
P('''              "page idx 0 restamped failed: op 236 page 160, op 215 pinned 160 (idx 0 decoded-gated at decoded dims, idx 1 at dec_h 0 falls out - dec separation), op 235 pinned 800");''',
'''              "page idx 0 restamped failed: op 237 page 160, op 215 pinned 160 (idx 0 natural-gated at decoded dims, idx 1 at dec_h 0 also passes charging a zero term - dec separation), op 236 pinned 160");''')
P('''              "chrome idx 0 failed nat4x4 dec2x6: op 236 chrome 48, page pinned 160");''',
'''              "chrome idx 0 failed nat4x4 dec2x6: op 237 chrome 48, page pinned 160");''')
P('''              "out-of-range stamp (idx 99) moves no failed decoded-gated decoded bytes");''',
'''              "out-of-range stamp (idx 99) moves no failed natural-gated decoded bytes");''')
P('''              "nonzero op 236 identical from chrome selection (far args ignored)");''',
'''              "nonzero op 237 identical from chrome selection (far args ignored)");''')
P('''              "pure reads: op 236/counts/bytes/out_buf unmoved (page selection)");''',
'''              "pure reads: op 237/counts/bytes/out_buf unmoved (page selection)");''')
P('''              "page reset: op 236 falls to 0 with cleared records, chrome pinned 48");''',
'''              "page reset: op 237 falls to 0 with cleared records, chrome pinned 48");''')
P('''              "page reload restamps its records (ops 211/214/215/216/217/218/219/220/221/222/223/224/225/226/227/228/229/230/231/232/233/234/235/236 0); chrome pinned 48");''',
'''              "page reload restamps its records (ops 211/214/215/216/217/218/219/220/221/222/223/224/225/226/227/228/229/230/231/232/233/234/235/236/237 0); chrome pinned 48");''')
P('''                                      "op 236 with unknown doc_id answers 0");''',
'''                                      "op 237 with unknown doc_id answers 0");''')
P('''              "arg1/arg2/arg_bytes ignored for op 236: far-out-of-range args still answer standing figures");''',
'''              "arg1/arg2/arg_bytes ignored for op 237: far-out-of-range args still answer standing figures");''')

for idx, (o, n) in enumerate(pairs):
    c = s.count(o)
    if c != 1:
        raise SystemExit(f'pair {idx} count {c}: {o[:100]!r}')
    s = s.replace(o, n, 1)

# identifier swap DEC_DEC -> NAT_DEC for the new-op checks (236 pins keep
# DEC_DEC). Do it per-check-block: replace the new-op identifier usages.
# Strategy: first rename the new check identifier occurrences by context:
# every DOC_IMAGE_FAILED_DEC_DEC_BYTES that is followed (in its check label)
# by the new label texts above. Simpler: swap all, then restore the pinned
# 236 occurrences inside multi-op checks by re-pinning texts.
# Count them first.
print('DEC_DEC before swap:', s.count('DOC_IMAGE_FAILED_DEC_DEC_BYTES'))
s = s.replace('DOC_IMAGE_FAILED_DEC_DEC_BYTES', 'DOC_IMAGE_FAILED_NAT_DEC_BYTES')
# restore pinned-op236 reads: fresh-load second check, nat0/nat5x0 checks,
# restamp pinned op236 (label text), dec0 fall check, consts, unknown/far.
# Fresh-load: the FIRST DEC_DEC check (now NAT_DEC) is the 236 pin; second is 237.
s = s.replace('''        check(hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "fresh loads: op 236 answers 0 in both documents (no failed record stands decoded)");''',
'''        check(hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "fresh loads: op 236 answers 0 in both documents (no failed record stands decoded)");''', 1)
# const declarations: add 237 consts after 236 pair
s = s.replace('''        const uint64_t page_failed_dec_dec_bytes = hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_DEC_BYTES, DOC_PAGE, 0, 0, 0);
        const uint64_t chrome_failed_dec_dec_bytes = hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_DEC_BYTES, DOC_CHROME, 0, 0, 0);''',
'''        const uint64_t page_failed_dec_dec_bytes = hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_DEC_BYTES, DOC_PAGE, 0, 0, 0);
        const uint64_t chrome_failed_dec_dec_bytes = hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_DEC_BYTES, DOC_CHROME, 0, 0, 0);
        const uint64_t page_failed_nat_dec_bytes = hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_DEC_BYTES, DOC_PAGE, 0, 0, 0);
        const uint64_t chrome_failed_nat_dec_bytes = hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_DEC_BYTES, DOC_CHROME, 0, 0, 0);''', 1)
# remaining pinned-op236 identifier reads inside the big final conjunction and
# unknown/far checks keep old variable names (page_failed_dec_dec_bytes);
# their op identifier must stay DEC_DEC (236). Restore by variable context:
s = s.replace('hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_DEC_BYTES, DOC_UNKNOWN, 0, 0, 0) == 0,\n                                      "op 237 with unknown doc_id answers 0")',
              'hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_DEC_BYTES, DOC_UNKNOWN, 0, 0, 0) == 0,\n                                      "op 237 with unknown doc_id answers 0")', 1)
# The final conjunction references page_failed_dec_dec_bytes twice; append 237 pins.
s = s.replace('''              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_DEC_BYTES, DOC_PAGE, 0, 0, 0) == page_failed_dec_dec_bytes &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_DEC_BYTES, DOC_CHROME, 0, 0, 0) == chrome_failed_dec_dec_bytes &&''',
'''              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_DEC_BYTES, DOC_PAGE, 0, 0, 0) == page_failed_dec_dec_bytes &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_DEC_BYTES, DOC_CHROME, 0, 0, 0) == chrome_failed_dec_dec_bytes &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_DEC_BYTES, DOC_PAGE, 0, 0, 0) == page_failed_nat_dec_bytes &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_DEC_BYTES, DOC_CHROME, 0, 0, 0) == chrome_failed_nat_dec_bytes &&''', 1)
# far-arg check: first pair is 236 (var dec_dec) -> restore DEC_DEC there
s = s.replace('''        check(hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_DEC_BYTES, DOC_PAGE, 4242u, 7u, 99ULL) == page_failed_dec_dec_bytes &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_DEC_BYTES, DOC_CHROME, 4242u, 7u, 99ULL) == chrome_failed_dec_dec_bytes,
              "arg1/arg2/arg_bytes ignored for op 237: far-out-of-range args still answer standing figures");''',
'''        check(hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_DEC_BYTES, DOC_PAGE, 4242u, 7u, 99ULL) == page_failed_dec_dec_bytes &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_DEC_BYTES, DOC_CHROME, 4242u, 7u, 99ULL) == chrome_failed_dec_dec_bytes,
              "arg1/arg2/arg_bytes ignored for op 236: far-out-of-range args still answer standing figures");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_DEC_BYTES, DOC_PAGE, 4242u, 7u, 99ULL) == page_failed_nat_dec_bytes &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_NAT_DEC_BYTES, DOC_CHROME, 4242u, 7u, 99ULL) == chrome_failed_nat_dec_bytes,
              "arg1/arg2/arg_bytes ignored for op 237: far-out-of-range args still answer standing figures");''', 1)

# comments: op-236 references that describe the NEW op -> 237 (header DONE above;
# step comments / titles in body)
s = s.replace('// 1. Fresh-load pin: no record stamped — op 236 answers 0 in', '// 1. Fresh-load pin: no record stamped — op 237 answers 0 in')
s = s.replace('//    only itself; op 236 answers identically from either', '//    only itself; op 237 answers identically from either')
s = s.replace('failed DECODED-gated DECODED-image', 'failed NATURAL-gated DECODED-image')
s = s.replace('229/230/231/232/233/234/235).', '229/230/231/232/233/234/235/236).')

pathlib.Path('judges/multidoc/fnatdec_route_doc_test.c').write_text(s)
print('written', len(s))
print('NAT_DEC', s.count('DOC_IMAGE_FAILED_NAT_DEC_BYTES'), 'DEC_DEC', s.count('DOC_IMAGE_FAILED_DEC_DEC_BYTES'))
print('op237', s.count('op 237'), 'op236', s.count('op 236'))
