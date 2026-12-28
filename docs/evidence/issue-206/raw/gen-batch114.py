import pathlib
src_p = pathlib.Path('judges/multidoc/fdecnat_route_doc_test.c')
s = src_p.read_text()

def rep(old, new):
    global s
    s = s.replace(old, new)

rep('fdecnat', 'fdecdec')
rep('probe-batch113', 'probe-batch114')
rep('batch 113', 'batch 114')
rep('Batch 113', 'Batch 114')
rep('op 235', 'op 236')
rep('Op 235', 'Op 236')
rep('op 234', 'op 235')
rep('Op 234', 'Op 235')
s = s.replace('numeric op 235 (failed both-dims decoded-image bytes, batch 112)',
              'numeric op 234 (failed both-dims decoded-image bytes, batch 112)')
s = s.replace('op 235 is the next free slot after numeric op 234',
              'op 236 is the next free slot after numeric op 235')
s = s.replace('Numeric op 235', 'Numeric op 236')
s = s.replace('numeric ops 0-234 keep', 'numeric ops 0-235 keep')
s = s.replace('failed DECODED-gated\n//            NATURAL-image BYTES', 'failed DECODED-gated\n//            DECODED-image BYTES')
s = s.replace('failed DECODED-gated NATURAL-image BYTES', 'failed DECODED-gated DECODED-image BYTES')
s = s.replace('''//       numeric op 236 -> the failed DECODED-gated NATURAL-image
//                         BYTES of the document `doc_id` names
//                         (sum of `nat_w*nat_h*4` over records with
//                         `failed != 0` AND `dec_w != 0` AND
//                         `dec_h != 0` — the EXACT
//                         `failed_image_count` gate op 211 counts by
//                         PLUS both decoded-dims terms; NO `img_id`
//                         term; NO nat-nonzero terms — a zero
//                         natural dim charges a zero term, exactly
//                         as ops 214/225 charge it; the
//                         natural-bytes twin of batch-94 op 216 on
//                         the failed gate, exactly as op 225 twins
//                         op 224 inside the failed-with-img_id
//                         family and op 233 twins op 234 on the
//                         both-dims gate)''',
'''//       numeric op 236 -> the failed DECODED-gated DECODED-image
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
//                         op 233 on the both-dims gate)''')
s = s.replace('''//   batch 93 the failed natural bytes (op 214: failed gate, NO dec
//   term — a record at dec_w 0 still charges there while falling
//   here: the dec separation), batch 94 the failed decoded count
//   (op 216: failed gate PLUS both dec terms), batch 110 the failed
//   both-dims count (op 232: PLUS both nat terms), batch 111 the
//   failed both-dims natural bytes (op 233) and batch 112 the failed
//   both-dims decoded bytes (op 235) — but neither document's failed
//   records standing at DECODED dims weighed at NATURAL dims under
//   the failed gate plus the decoded terms alone is answered
//   anywhere: a host auditing a failed decode can count the failed
//   decoded records (op 216), weigh the failed records at natural
//   dims (op 214 — NO dec term), weigh the failed both-dims records
//   at natural dims (op 233 — both nat-nonzero terms: a record at
//   nat_w 0 charges a zero term here while falling there) and weigh
//   the failed-with-img_id decoded records at natural dims (op 225
//   — the img_id term: a failed record at img_id 0 charges here
//   while falling there) yet never how many NATURAL bytes the
//   failed records with decoded pixels standing weigh, because op
//   214 demands no dec term, op 233 additionally demands both nat
//   dims nonzero, and op 225 additionally demands an adopted
//   identity.''',
'''//   batch 93 the failed natural bytes (op 214: failed gate, NO dec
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
//   op 235 charges natural dims instead.''')
s = s.replace('''//   record stamped with adopted-looking natural dims and nonzero
//   decoded dims weighs its natural bytes under ops 214/225/233
//   AND op 236 (the pinned overlap, here weighed at failed
//   decoded-gated natural dims for the first time), while a failed
//   record at `img_id` 0 still charges here (NO `img_id` term —
//   the img_id separation pinned against op 225 below) and a
//   failed record at `dec_w` 0 falls OUT of op 236 while still
//   charging op 214 (the dec separation pinned below).''',
'''//   record stamped with adopted-looking natural dims and nonzero
//   decoded dims weighs its decoded bytes under ops 215/224/234
//   AND op 236 (the pinned overlap, here weighed at failed
//   decoded-gated decoded dims for the first time), while a failed
//   record at `img_id` 0 still charges here (NO `img_id` term —
//   the img_id separation pinned against op 224 below) and a
//   failed record at `dec_w` 0 falls OUT of op 236 while op 215
//   drops to a zero term there (the dec separation pinned below).''')
s = s.replace('''//   - decoded-gated overlap binding: page idx 1 failed nat 5x5
//     dec 3x7 (img 9) -> op 236 page 100 with op 214/215/216
//     pinned at 100/84/1; idx 1 restamped failed img 0 nat 9x1
//     dec 2x3 -> op 236 page 36 WHILE op 225 falls to 0 (the
//     img_id separation — NO img_id term here) with op 214
//     pinned 36; idx 1 restamped failed img 4 nat 0x5 dec 3x7 ->
//     op 236 page 0 charging a zero term with op 216 pinned 1
//     and op 224 pinned 84 (the nat separation, NO nat-nonzero
//     term); nat 5x0 likewise; idx 1 restamped failed img 4
//     nat 5x5 dec 0x9 -> op 236 page 0 with op 214 pinned 100
//     (the dec separation — both dec terms pinned by the dec
//     3x0 restamp likewise);''',
'''//   - decoded-gated overlap binding: page idx 1 failed nat 5x5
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
//     dec terms pinned by the dec 3x0 restamp likewise);''')
s = s.replace('''//   - restamp-failed mirror: page idx 0 restamped to failed
//     (img 7 kept, nat 20x10 dec 5x8) -> op 236 page 800 (idx 0
//     decoded-gated, idx 1 stands at dec_h 0 and falls out —
//     the dec separation) with op 214 pinned 900;''',
'''//   - restamp-failed mirror: page idx 0 restamped to failed
//     (img 7 kept, nat 20x10 dec 5x8) -> op 236 page 160 (idx 0
//     decoded-gated at decoded dims, idx 1 stands at dec_h 0 and
//     falls out — the dec separation) with op 214 pinned 900 and
//     op 235 pinned 800;''')
s = s.replace('''//     chrome idx 0 stamped failed nat 4x4 dec 2x6 (img 11) ->
//     op 236 chrome 64, page pinned exactly at 800; an''',
'''//     chrome idx 0 stamped failed nat 4x4 dec 2x6 (img 11) ->
//     op 236 chrome 48, page pinned exactly at 160; an''')
s = s.replace('''//     selection both documents answer their standing figures
//     (page 800, chrome 64); repeated reads (and a far-arg read)''',
'''//     selection both documents answer their standing figures
//     (page 160, chrome 48); repeated reads (and a far-arg read)''')
s = s.replace('''//     document only — op 236 falls to 0 there (the image records
//     cleared), chrome pins exactly at 64 (op 236); a reload''',
'''//     document only — op 236 falls to 0 there (the image records
//     cleared), chrome pins exactly at 48 (op 236); a reload''')
s = s.replace('/233/234 0', '/233/234/235 0')
s = s.replace('/233/234)', '/233/234/235)')
s = s.replace('/233/234\n', '/233/234/235\n')
s = s.replace('#define DOC_IMAGE_FAILED_DEC_NAT_BYTES 235u', '#define DOC_IMAGE_FAILED_DEC_NAT_BYTES 235u\n\n// Batch-114 failed decoded-gated decoded-image bytes.\n#define DOC_IMAGE_FAILED_DEC_DEC_BYTES 236u')

pairs = []
def P(o, n):
    pairs.append((o, n))

P('''        check(hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "fresh loads: op 236 answers 0 in both documents (no failed record stands decoded)");''',
'''        check(hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "fresh loads: op 235 answers 0 in both documents (no failed record stands decoded)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "fresh loads: op 236 answers 0 in both documents (no failed record stands decoded)");''')
P('''        check(hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "op 236 identical from chrome selection (fresh figures)");''',
'''        check(hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "op 235 identical from chrome selection (fresh figures)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "op 236 identical from chrome selection (fresh figures)");''')
P('''        check(hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "op 236 identical from page selection (selection-independent)");''',
'''        check(hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "op 235 identical from page selection (selection-independent)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "op 236 identical from page selection (selection-independent)");''')
P('''        check(hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "page idx 0 adopted not-failed nat20x10 dec5x8 img7: op 236 page 0, op 214 pinned 0 (failed-term control), op 230 pinned 800");''',
'''        check(hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "page idx 0 adopted not-failed nat20x10 dec5x8 img7: op 235 page 0, op 214 pinned 0 (failed-term control), op 230 pinned 800");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "page idx 0 adopted not-failed nat20x10 dec5x8 img7: op 236 page 0, op 215 pinned 0 (failed-term control), op 231 pinned 160");''')
P('''        check(hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "page idx 1 failed nat5x5 dec3x7 img9: op 236 page 100 (failed decoded-gated natural bytes, NO img_id term), op 214/215/216 pinned 100/84/1");''',
'''        check(hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "page idx 1 failed nat5x5 dec3x7 img9: op 235 page 100 (failed decoded-gated natural bytes, NO img_id term), op 214/215/216 pinned 100/84/1");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "page idx 1 failed nat5x5 dec3x7 img9: op 236 page 84 (failed decoded-gated decoded bytes, NO img_id term), op 215/235 pinned 84/100");''')
P('''        check(hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "page idx 1 failed img0 nat9x1 dec2x3: op 236 page 36, op 225 falls to 0 (img_id separation - NO img_id term here), op 214 pinned 36");''',
'''        check(hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "page idx 1 failed img0 nat9x1 dec2x3: op 235 page 36, op 225 falls to 0 (img_id separation - NO img_id term here), op 214 pinned 36");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 24 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "page idx 1 failed img0 nat9x1 dec2x3: op 236 page 24, op 224 falls to 0 (img_id separation - NO img_id term here), op 215 pinned 24");''')
P('''        check(hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "page idx 1 failed img4 nat0x5 dec3x7: op 236 page 0 charging a zero term, op 216 pinned 1 (nat separation, NO nat-nonzero term here), op 224 pinned 84");''',
'''        check(hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "page idx 1 failed img4 nat0x5 dec3x7: op 235 page 0 charging a zero term, op 216 pinned 1 (nat separation, NO nat-nonzero term here), op 224 pinned 84");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "page idx 1 failed img4 nat0x5 dec3x7: op 236 page 84 standing in full, op 234 falls to 0 (nat separation, NO nat-nonzero term here), op 216 pinned 1");''')
P('''        check(hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "page idx 1 failed nat5x0: op 236 page 0 (nat_h 0 likewise, zero term), op 216 pinned 1");''',
'''        check(hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "page idx 1 failed nat5x0: op 235 page 0 (nat_h 0 likewise, zero term), op 216 pinned 1");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "page idx 1 failed nat5x0: op 236 page 84 (nat_h 0 likewise, decoded charge stands), op 216 pinned 1");''')
P('''        check(hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "page idx 1 failed img4 nat5x5 dec0x9: op 236 page 0, op 214 pinned 100 (dec separation)");''',
'''        check(hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "page idx 1 failed img4 nat5x5 dec0x9: op 235 page 0, op 214 pinned 100 (dec separation)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "page idx 1 failed img4 nat5x5 dec0x9: op 236 page 0, op 214 pinned 100 (dec separation)");''')
P('''        check(hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "page idx 1 failed img4 nat5x5 dec3x0: op 236 page 0 (dec_h 0 likewise), op 214 pinned 100");''',
'''        check(hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "page idx 1 failed img4 nat5x5 dec3x0: op 235 page 0 (dec_h 0 likewise), op 214 pinned 100");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "page idx 1 failed img4 nat5x5 dec3x0: op 236 page 0 (dec_h 0 likewise), op 214 pinned 100");''')
P('''        check(hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "page idx 0 restamped failed: op 236 page 800, op 214 pinned 900 (idx 0 decoded-gated at natural dims, idx 1 at dec_h 0 falls out - dec separation)");''',
'''        check(hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "page idx 0 restamped failed: op 235 page 800, op 214 pinned 900 (idx 0 decoded-gated at natural dims, idx 1 at dec_h 0 falls out - dec separation)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "page idx 0 restamped failed: op 236 page 160, op 215 pinned 160 (idx 0 decoded-gated at decoded dims, idx 1 at dec_h 0 falls out - dec separation), op 235 pinned 800");''')
P('''        check(hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64,
              "chrome idx 0 failed nat4x4 dec2x6: op 236 chrome 64, page pinned 800");''',
'''        check(hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64,
              "chrome idx 0 failed nat4x4 dec2x6: op 235 chrome 64, page pinned 800");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48,
              "chrome idx 0 failed nat4x4 dec2x6: op 236 chrome 48, page pinned 160");''')
P('''        check(hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64,
              "out-of-range stamp (idx 99) moves no failed decoded-gated natural bytes");''',
'''        check(hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64,
              "out-of-range stamp (idx 99) moves no failed decoded-gated natural bytes");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48,
              "out-of-range stamp (idx 99) moves no failed decoded-gated decoded bytes");''')
P('''        check(hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_NAT_BYTES, DOC_PAGE, 4242u, 7u, 99ULL) == 800,
              "nonzero op 236 identical from chrome selection (far args ignored)");''',
'''        check(hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_NAT_BYTES, DOC_PAGE, 4242u, 7u, 99ULL) == 800,
              "nonzero op 235 identical from chrome selection (far args ignored)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_DEC_BYTES, DOC_PAGE, 4242u, 7u, 99ULL) == 160,
              "nonzero op 236 identical from chrome selection (far args ignored)");''')
P('''        check(hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64 &&
              slice_len(DOC_TEXT_OUT_BUF, DOC_PAGE, 0) == out_len,
              "pure reads: op 236/counts/bytes/out_buf unmoved (page selection)");''',
'''        check(hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64 &&
              slice_len(DOC_TEXT_OUT_BUF, DOC_PAGE, 0) == out_len,
              "pure reads: op 235/counts/bytes/out_buf unmoved (page selection)");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48 &&
              slice_len(DOC_TEXT_OUT_BUF, DOC_PAGE, 0) == out_len,
              "pure reads: op 236/counts/bytes/out_buf unmoved (page selection)");''')
P('''        check(hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64,
              "page reset: op 236 falls to 0 with cleared records, chrome pinned 64");''',
'''        check(hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64,
              "page reset: op 235 falls to 0 with cleared records, chrome pinned 64");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48,
              "page reset: op 236 falls to 0 with cleared records, chrome pinned 48");''')
P('''        check(hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64,
              "page reload restamps its records (ops 211/214/215/216/217/218/219/220/221/222/223/224/225/226/227/228/229/230/231/232/233/234/235 0); chrome pinned 64");''',
'''        check(hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64,
              "page reload restamps its records (ops 211/214/215/216/217/218/219/220/221/222/223/224/225/226/227/228/229/230/231/232/233/234/235 0); chrome pinned 64");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 48,
              "page reload restamps its records (ops 211/214/215/216/217/218/219/220/221/222/223/224/225/226/227/228/229/230/231/232/233/234/235/236 0); chrome pinned 48");''')
P('''        const uint64_t page_failed_dec_nat_bytes = hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0);
        const uint64_t chrome_failed_dec_nat_bytes = hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_NAT_BYTES, DOC_CHROME, 0, 0, 0);''',
'''        const uint64_t page_failed_dec_nat_bytes = hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0);
        const uint64_t chrome_failed_dec_nat_bytes = hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_NAT_BYTES, DOC_CHROME, 0, 0, 0);
        const uint64_t page_failed_dec_dec_bytes = hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_DEC_BYTES, DOC_PAGE, 0, 0, 0);
        const uint64_t chrome_failed_dec_dec_bytes = hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_DEC_BYTES, DOC_CHROME, 0, 0, 0);''')
P('''                                check(hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_NAT_BYTES, DOC_UNKNOWN, 0, 0, 0) == 0,
                                      "op 236 with unknown doc_id answers 0");''',
'''                                check(hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_NAT_BYTES, DOC_UNKNOWN, 0, 0, 0) == 0,
                                      "op 235 with unknown doc_id answers 0");
                                check(hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_DEC_BYTES, DOC_UNKNOWN, 0, 0, 0) == 0,
                                      "op 236 with unknown doc_id answers 0");''')
P('''        check(hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_NAT_BYTES, DOC_PAGE, 4242u, 7u, 99ULL) == page_failed_dec_nat_bytes &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_NAT_BYTES, DOC_CHROME, 4242u, 7u, 99ULL) == chrome_failed_dec_nat_bytes,
              "arg1/arg2/arg_bytes ignored for op 236: far-out-of-range args still answer standing figures");''',
'''        check(hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_NAT_BYTES, DOC_PAGE, 4242u, 7u, 99ULL) == page_failed_dec_nat_bytes &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_NAT_BYTES, DOC_CHROME, 4242u, 7u, 99ULL) == chrome_failed_dec_nat_bytes,
              "arg1/arg2/arg_bytes ignored for op 235: far-out-of-range args still answer standing figures");
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_DEC_BYTES, DOC_PAGE, 4242u, 7u, 99ULL) == page_failed_dec_dec_bytes &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_DEC_BYTES, DOC_CHROME, 4242u, 7u, 99ULL) == chrome_failed_dec_dec_bytes,
              "arg1/arg2/arg_bytes ignored for op 236: far-out-of-range args still answer standing figures");''')
P('''              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == page_failed_dec_nat_bytes &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_NAT_BYTES, DOC_CHROME, 0, 0, 0) == chrome_failed_dec_nat_bytes &&
              slice_len(999, DOC_PAGE, 0) == 0,''',
'''              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == page_failed_dec_nat_bytes &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_NAT_BYTES, DOC_CHROME, 0, 0, 0) == chrome_failed_dec_nat_bytes &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_DEC_BYTES, DOC_PAGE, 0, 0, 0) == page_failed_dec_dec_bytes &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_DEC_DEC_BYTES, DOC_CHROME, 0, 0, 0) == chrome_failed_dec_dec_bytes &&
              slice_len(999, DOC_PAGE, 0) == 0,''')

for idx, (o, n) in enumerate(pairs):
    c = s.count(o)
    if c != 1:
        raise SystemExit(f'pair {idx} count {c}: {o[:100]!r}')
    s = s.replace(o, n, 1)

s = s.replace('229/230/231/232/233/234).', '229/230/231/232/233/234/235).')
s = s.replace('// 1. Fresh-load pin: no record stamped — op 224 answers 0 in', '// 1. Fresh-load pin: no record stamped — op 236 answers 0 in')
s = s.replace('//    only itself; op 222 answers identically from either', '//    only itself; op 236 answers identically from either')
s = s.replace('failed DECODED-gated NATURAL-image', 'failed DECODED-gated DECODED-image')

pathlib.Path('judges/multidoc/fdecdec_route_doc_test.c').write_text(s)
print('written', len(s))
print('DEC_DEC', s.count('DOC_IMAGE_FAILED_DEC_DEC_BYTES'), 'DEC_NAT', s.count('DOC_IMAGE_FAILED_DEC_NAT_BYTES'))
print('op236', s.count('op 236'), 'op235', s.count('op 235'))
