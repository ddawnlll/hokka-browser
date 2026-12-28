import pathlib

src_p = pathlib.Path('judges/multidoc/fiddecnat_route_doc_test.c')
s = src_p.read_text()
out_p = pathlib.Path('judges/multidoc/fiddecdec_route_doc_test.c')


def rep(old, new):
    global s
    c = s.count(old)
    if c == 0:
        raise SystemExit(f'zero-count rep: {old[:110]!r}')
    s = s.replace(old, new)
    print(f'rep x{c}: {old[:70]!r} -> {new[:70]!r}')


# --- generic fixture/title renames ---
rep('fiddecnat', 'fiddecdec')
rep('probe-batch116', 'probe-batch117')
rep('batch 116', 'batch 117')

# --- header: file title line (generic renames did not touch wording) ---
rep("""//   some per-document state, but the failed DECODED-gated
//   NATURAL-image BYTES have no aggregate read on the batch-16""",
    """//   some per-document state, but the failed-with-img_id
//   DECODED-gated DECODED-image BYTES have no aggregate read on
//   the batch-16""")

rep("""// judges/multidoc/fiddecdec_route_doc_test.c — the per-document
//            failed NATURAL-gated DECODED-image BYTES
//            resolve in the named document (batch 117)""",
    """// judges/multidoc/fiddecdec_route_doc_test.c — the per-document
//            failed-with-img_id DECODED-gated DECODED-image BYTES
//            resolve in the named document (batch 117)""")

# --- WHY paragraph: swap op-238 exposition for op 239 ---
rep("""//   `hokka_doc_state_op` sums nat_w*nat_h*4 over failed != 0 AND
//   img_id != 0 AND dec_w != 0 AND dec_h != 0 records (the exact gate of op 217
//   PLUS both natural-dims terms; NO `img_id`
//   term; NO dec-nonzero terms — a zero decoded
//   dim charges a zero term, exactly as op 215
//   charges it; the decoded-charge twin of
//   batch-94 op 217 on the natural gate,
//   exactly as op 215 twins op 214 on the
//   failed gate and op 234 twins op 233 on the
//   both-dims gate)""",
    """placeholder-nonexistent""") if False else None

rep("""//   (op 236), batch 115 the failed natural-gated decoded bytes
//   (op 237) — but neither document's failed-with-img_id records
//   standing at DECODED dims weighed at NATURAL dims under the
//   failed gate plus the img_id term plus the decoded terms alone
//   is answered anywhere: a host auditing a failed decode can count
//   the failed natural records (op 217), weigh the failed records
//   at decoded dims (op 215), weigh the failed records standing
//   decoded at natural dims (op 235 — NO img_id term: a failed
//   record at img_id 0 charges its natural bytes there while
//   falling here), weigh the failed-with-img_id records at natural
//   dims (op 225 — NO dec-nonzero terms: a record at dec_w 0 still
//   charges its natural bytes there while falling here), weigh
//   the failed-with-img_id records at decoded dims (op 224),
//   weigh the failed records standing natural at decoded dims
//   (op 237) and weigh the failed records at natural dims (op 214)
//   yet never how many NATURAL bytes the failed-with-img_id
//   records standing decoded weigh under the failed-with-img_id
//   gate plus the decoded terms alone, because op 235 demands no
//   img_id term, op 225 demands no dec-nonzero terms, op 228
//   additionally demands both natural dims nonzero, and op 224
//   charges decoded dims instead.""",
    """//   (op 236), batch 115 the failed natural-gated decoded bytes
//   (op 237) and batch 116 the failed-with-img_id decoded-gated
//   natural bytes (op 238) — but neither document's
//   failed-with-img_id records standing at DECODED dims weighed
//   at DECODED dims under the failed gate plus the img_id term
//   plus the decoded terms alone is answered anywhere: a host
//   auditing a failed decode can count the failed-with-img_id
//   decoded records (op 223), weigh the failed-with-img_id
//   records at decoded dims (op 224 — NO dec-nonzero terms: a
//   record at dec_w 0 charges a zero term there while falling
//   here), weigh the failed-with-img_id records standing decoded
//   at natural dims (op 238 — the natural charge: the same
//   records weigh 100 there while weighing 84 here), weigh the
//   failed records standing decoded at decoded dims (op 236 —
//   NO img_id term: a failed record at img_id 0 charges its
//   decoded bytes there while falling here), weigh the
//   failed-with-img_id both-dims records at decoded dims
//   (op 229 — both nat-nonzero terms additionally: a failed
//   record at nat_w 0 still charges its decoded bytes here
//   while falling out of op 229) and weigh the failed records
//   at decoded dims (op 215) yet never how many DECODED bytes
//   the failed-with-img_id records standing decoded weigh under
//   the failed-with-img_id gate plus the decoded terms alone,
//   because op 224 demands no dec-nonzero terms, op 238 charges
//   natural dims instead, op 236 demands no img_id term, and
//   op 229 additionally demands both natural dims nonzero.""")

# op line in the header multiplex list
rep("""//       numeric op 238 -> the failed-with-img_id DECODED-gated
//                         NATURAL-image BYTES of the document
//                         `doc_id` names (sum of `nat_w*nat_h*4`
//                         over records with `failed != 0` AND
//                         `img_id != 0` AND `dec_w != 0` AND
//                         `dec_h != 0` — the EXACT failed-with-img_id
//                         gate op 222 counts by PLUS both
//                         decoded-dims terms; NO nat-nonzero terms
//                         — a zero natural dim charges a zero term,
//                         exactly as op 225 charges it; the
//                         natural-charge twin of batch-113 op 235
//                         INSIDE the failed-with-img_id family,
//                         exactly as op 225 twins op 214 on the
//                         img_id gate and op 236 twins op 235 on
//                         the failed gate)""",
    """//       numeric op 239 -> the failed-with-img_id DECODED-gated
//                         DECODED-image BYTES of the document
//                         `doc_id` names (sum of `dec_w*dec_h*4`
//                         over records with `failed != 0` AND
//                         `img_id != 0` AND `dec_w != 0` AND
//                         `dec_h != 0` — the EXACT gate of op 223
//                         (failed-with-img_id decoded count) PLUS
//                         the decoded charge; NO nat-nonzero terms
//                         — a record at nat_w 0 still charges its
//                         decoded bytes here in full while falling
//                         out of op 229; the decoded-charge twin of
//                         batch-114 op 236 INSIDE the
//                         failed-with-img_id family, exactly as
//                         op 225 twins op 214 on the img_id gate
//                         and op 238 twins op 235 on the failed
//                         gate)""")

rep("""//   Numeric op 238 is the next free slot after numeric op 237
//   (failed natural-gated decoded-image bytes, batch 115);
//   numeric ops 0-237 keep their exact semantics (pinned here
//   for ops
//   0/5/19/112/113/114/115/116/117/194/208/209/211/212/213/214/215/216/217/218/219/220/221/222/223/224/225/226/227/228/229/230/231/232/233/234/235/236/237).""",
    """//   Numeric op 239 is the next free slot after numeric op 238
//   (failed-with-img_id decoded-gated natural-image bytes,
//   batch 116);
//   numeric ops 0-238 keep their exact semantics (pinned here
//   for ops
//   0/5/19/112/113/114/115/116/117/194/208/209/211/212/213/214/215/216/217/218/219/220/221/222/223/224/225/226/227/228/229/230/231/232/233/234/235/236/237/238).""")

# pure-read paragraph
rep("""//   stamp — op 238 sums the standing `failed`/`img_id`/
//   `nat_w`/`nat_h`/`dec_w`/`dec_h` words exactly as ops
//   117/112/113/114/115/116 report them; probe-verified): on a live
//   document a failed record stamped with an adopted identity and
//   nonzero decoded dims weighs its natural bytes under ops
//   225/235 AND op 238 (the pinned overlap, here weighed at
//   failed-with-img_id decoded-gated natural dims for the first
//   time), while a failed record at `img_id` 0 falls OUT of op 238
//   while op 235 stands in full (the img_id separation pinned
//   against op 235 below), a failed record at `dec_w` 0 falls OUT
//   of op 238 while op 225 stands in full (the dec separation
//   pinned below), and a failed record at `nat_w` 0 charges a zero
//   term here while falling out of op 228 (the nat separation
//   pinned below).""",
    """//   stamp — op 239 sums the standing `failed`/`img_id`/
//   `nat_w`/`nat_h`/`dec_w`/`dec_h` words exactly as ops
//   117/112/113/114/115/116 report them; probe-verified): on a live
//   document a failed record stamped with an adopted identity and
//   nonzero decoded dims weighs its decoded bytes under ops
//   224/236 AND op 239 (the pinned overlap, here weighed at
//   failed-with-img_id decoded-gated decoded dims for the first
//   time), while a failed record at `img_id` 0 falls OUT of op 239
//   while op 236 stands in full (the img_id separation pinned
//   against op 236 below), a failed record at `nat_w` 0 still
//   charges its decoded bytes here in full while falling out of
//   op 229 (the nat separation pinned below), and a failed record
//   at `dec_w` 0 falls OUT of op 239 while op 224 stands (charging
//   a zero term) (the dec separation pinned below).""")

rep("""//   `hokka_image_set_meta_decoded` (routed image op 4) stamps
//   fresh records at load (img_id/nat/dec all 0, failed 0), so
//   op 238 answers 0 on a fresh load; a stamp/restamp moves it""",
    """//   `hokka_image_set_meta_decoded` (routed image op 4) stamps
//   fresh records at load (img_id/nat/dec all 0, failed 0), so
//   op 239 answers 0 on a fresh load; a stamp/restamp moves it""")

# WHAT bullets
rep("""//   - fresh-load pin: no record stamped into yet, op 238 answers""",
    """//   - fresh-load pin: no record stamped into yet, op 239 answers""")

rep("""//   - selection independence: each document's own title (text
//     op 0) names only itself; op 238 reads identically from""",
    """//   - selection independence: each document's own title (text
//     op 0) names only itself; op 239 reads identically from""")

rep("""//   - adopted-control binding: routed image op 4 stamps page
//     idx 0 adopted not-failed nat 20x10 dec 5x8 (img 7) ->
//     op 238 stays 0 while op 194/209/212/213 pin at
//     800/1/160/1 (the failed-term control — an img_id-gated or
//     ungated sum repeats op 230's 800 here and fails
//     loudly); chrome pinned at 0;""",
    """//   - adopted-control binding: routed image op 4 stamps page
//     idx 0 adopted not-failed nat 20x10 dec 5x8 (img 7) ->
//     op 239 stays 0 while op 194/209/212/213 pin at
//     800/1/160/1 (the failed-term control — an img_id-gated or
//     ungated sum repeats op 231's 160 here and fails
//     loudly); chrome pinned at 0;""")

rep("""//   - decoded-gated overlap binding: page idx 1 failed nat 5x5
//     dec 3x7 (img 9) -> op 238 page 100 with op 214/215/217/235
//     pinned at 100/84/1/100; idx 1 restamped failed img 0 nat 9x1
//     dec 2x3 -> op 238 page 0 WHILE op 235 pinned 36 (the
//     img_id separation — the img_id term here) with op 215
//     pinned 24 and op 224 at 0; idx 1 restamped failed img 4 nat
//     0x5 dec 3x7 -> op 238 page 0 charging a zero term WHILE
//     op 236 pinned 84 and op 234 falls to 0 (the nat separation,
//     NO nat-nonzero terms here); nat 5x0 likewise; idx 1
//     restamped failed img 4 nat 5x5 dec 0x9 -> op 238 page 0
//     WHILE op 225 pinned 100 (the dec separation — both dec
//     terms here; dec 3x0 restamp likewise);""",
    """//   - decoded-gated overlap binding: page idx 1 failed nat 5x5
//     dec 3x7 (img 9) -> op 239 page 84 with op 214/215/217/238
//     pinned at 100/84/1/100; idx 1 restamped failed img 0 nat 9x1
//     dec 2x3 -> op 239 page 0 WHILE op 236 pinned 24 (the
//     img_id separation — the img_id term here) with op 215
//     pinned 24 and op 224 at 0; idx 1 restamped failed img 4 nat
//     0x5 dec 3x7 -> op 239 page 84 charging its decoded bytes
//     in full WHILE op 229 falls to 0 and op 238 stands at 0
//     (the nat separation, NO nat-nonzero terms here); nat 5x0
//     likewise; idx 1 restamped failed img 4 nat 5x5 dec 0x9 ->
//     op 239 page 0 (dec_w 0 drops the record, dec separation)
//     with op 224 standing at 0 (zero term there) and op 225
//     pinned 100; dec 3x0 restamp likewise;""")

rep("""//   - restamp-failed mirror: page idx 0 restamped to failed
//     (img 7 kept, nat 20x10 dec 5x8) -> op 238 page 800 (idx 0
//     decoded-gated at natural dims, idx 1 stands at dec_h 0 and
//     falls out — the dec separation) with op 214 pinned 900 and
//     op 235 pinned 800;""",
    """//   - restamp-failed mirror: page idx 0 restamped to failed
//     (img 7 kept, nat 20x10 dec 5x8) -> op 239 page 160 (idx 0
//     decoded-gated at decoded dims, idx 1 stands at dec_h 0 and
//     falls out — the dec separation; the same stamps weigh 800
//     under op 238's natural charge) with op 214 pinned 900 and
//     op 238 pinned 800;""")

rep("""//   - chrome mirror + out-of-range refusal + pure-read control:
//     chrome idx 0 stamped failed nat 4x4 dec 2x6 (img 11) ->
//     op 238 chrome 64, page pinned exactly at 800; an""",
    """//   - chrome mirror + out-of-range refusal + pure-read control:
//     chrome idx 0 stamped failed nat 4x4 dec 2x6 (img 11) ->
//     op 239 chrome 48, page pinned exactly at 160; an""")

rep("""//     selection both documents answer their standing figures
//     (page 800, chrome 64); repeated reads (and a far-arg read)""",
    """//     selection both documents answer their standing figures
//     (page 160, chrome 48); repeated reads (and a far-arg read)""")

rep("""//   - reset pin: the routed lifecycle reset closes the NAMED
//     document only — op 238 falls to 0 there (the image records
//     cleared), chrome pins exactly at 64 (op 238); a reload""",
    """//   - reset pin: the routed lifecycle reset closes the NAMED
//     document only — op 239 falls to 0 there (the image records
//     cleared), chrome pins exactly at 48 (op 239); a reload""")

rep("""//   - legacy pin: numeric ops 5/19/112/113/114/115/116/117/194/
//     208/209/211/212/213/214/215/216/217/218/219/220/221/222/223/224/225/226/227/228/229/230/231/232/233/234/235/236/237/238""",
    """//   - legacy pin: numeric ops 5/19/112/113/114/115/116/117/194/
//     208/209/211/212/213/214/215/216/217/218/219/220/221/222/223/224/225/226/227/228/229/230/231/232/233/234/235/236/237/238/239""")

s = s.replace('(probe-batch116)', '(probe-batch117)')

rep("""// Batch-116 failed-with-img_id decoded-gated natural-image bytes.
#define DOC_IMAGE_FAILED_ID_DEC_NAT_BYTES 238u""",
    """// Batch-116 failed-with-img_id decoded-gated natural-image bytes
// (pinned predecessor in this judge).
#define DOC_IMAGE_FAILED_ID_DEC_NAT_BYTES 238u

// Batch-117 failed-with-img_id decoded-gated decoded-image bytes.
#define DOC_IMAGE_FAILED_ID_DEC_DEC_BYTES 239u""")

out_p.write_text(s)
print(f'wrote {out_p} ({len(s.splitlines())} lines)')
