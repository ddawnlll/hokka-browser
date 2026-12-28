import pathlib

src_p = pathlib.Path('judges/multidoc/fiddecdec_route_doc_test.c')
s = src_p.read_text()
out_p = pathlib.Path('judges/multidoc/fidnatdec_route_doc_test.c')


def rep(old, new):
    global s
    c = s.count(old)
    if c == 0:
        raise SystemExit(f'zero-count rep: {old[:110]!r}')
    s = s.replace(old, new)
    print(f'rep x{c}: {old[:70]!r} -> {new[:70]!r}')


# --- generic fixture/title renames ---
rep('fiddecdec', 'fidnatdec')
rep('probe-batch117', 'probe-batch118')
rep('batch 117', 'batch 118')

# --- header: file title line ---
rep("""// judges/multidoc/fidnatdec_route_doc_test.c — the per-document
//            failed-with-img_id DECODED-gated DECODED-image BYTES
//            resolve in the named document (batch 118)""",
    """// judges/multidoc/fidnatdec_route_doc_test.c — the per-document
//            failed-with-img_id NATURAL-gated DECODED-image BYTES
//            resolve in the named document (batch 118)""")

# --- WHY tail paragraph ---
rep("""//   some per-document state, but the failed-with-img_id
//   DECODED-gated DECODED-image BYTES have no aggregate read on""",
    """//   some per-document state, but the failed-with-img_id
//   NATURAL-gated DECODED-image BYTES have no aggregate read on""")

rep("""//   natural bytes (op 238) — but neither document's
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
//   op 229 additionally demands both natural dims nonzero.""",
    """//   natural bytes (op 238), batch 117 the failed-with-img_id
//   decoded-gated decoded bytes (op 239) — but neither
//   document's failed-with-img_id records standing at NATURAL
//   dims weighed at DECODED dims under the failed gate plus
//   the img_id term plus the natural terms alone is answered
//   anywhere: a host auditing a failed decode can count the
//   failed-with-img_id natural records (op 226), weigh the
//   failed-with-img_id records at decoded dims (op 224 — NO
//   nat-nonzero terms: a record at nat_w 0 charges its decoded
//   bytes there in full while falling here), weigh the failed
//   records standing natural at decoded dims (op 237 — NO
//   img_id term: a failed record at img_id 0 charges its
//   decoded bytes there while falling here), weigh the
//   failed-with-img_id records standing decoded at decoded
//   dims (op 239 — the decoded gate: a record at dec_w 0
//   falls there while charging a zero term here), weigh the
//   failed-with-img_id both-dims records at decoded dims
//   (op 229 — dec-nonzero terms additionally: a failed record
//   at dec_w 0 drops out of op 229 while charging a zero term
//   here) and weigh the failed records at decoded dims
//   (op 215) yet never how many DECODED bytes the
//   failed-with-img_id records standing natural weigh under
//   the failed-with-img_id gate plus the natural terms alone,
//   because op 224 demands no nat-nonzero terms, op 237
//   demands no img_id term, op 239 demands decoded-nonzero
//   terms instead of natural terms, and op 229 additionally
//   demands both decoded dims nonzero.""")

# op line in the header multiplex list
rep("""//       numeric op 239 -> the failed-with-img_id DECODED-gated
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
//                         gate)""",
    """//       numeric op 240 -> the failed-with-img_id NATURAL-gated
//                         DECODED-image BYTES of the document
//                         `doc_id` names (sum of `dec_w*dec_h*4`
//                         over records with `failed != 0` AND
//                         `img_id != 0` AND `nat_w != 0` AND
//                         `nat_h != 0` — the EXACT gate of op 226
//                         (failed-with-img_id natural count) PLUS
//                         the decoded charge; NO dec-nonzero terms
//                         — a record at dec_w 0 charges a zero term
//                         here while falling out of op 229; the
//                         decoded-charge twin of batch-115 op 237
//                         INSIDE the failed-with-img_id family,
//                         exactly as op 225 twins op 214 on the
//                         img_id gate and op 239 twins op 238 on
//                         the failed gate)""")

rep("""//   Numeric op 239 is the next free slot after numeric op 238
//   (failed-with-img_id decoded-gated natural-image bytes,
//   batch 116);
//   numeric ops 0-238 keep their exact semantics (pinned here
//   for ops
//   0/5/19/112/113/114/115/116/117/194/208/209/211/212/213/214/215/216/217/218/219/220/221/222/223/224/225/226/227/228/229/230/231/232/233/234/235/236/237/238).""",
    """//   Numeric op 240 is the next free slot after numeric op 239
//   (failed-with-img_id decoded-gated decoded-image bytes,
//   batch 117);
//   numeric ops 0-239 keep their exact semantics (pinned here
//   for ops
//   0/5/19/112/113/114/115/116/117/194/208/209/211/212/213/214/215/216/217/218/219/220/221/222/223/224/225/226/227/228/229/230/231/232/233/234/235/236/237/238/239).""")

# pure-read paragraph
rep("""//   stamp — op 239 sums the standing `failed`/`img_id`/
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
//   a zero term) (the dec separation pinned below).""",
    """//   stamp — op 240 sums the standing `failed`/`img_id`/
//   `nat_w`/`nat_h`/`dec_w`/`dec_h` words exactly as ops
//   117/112/113/114/115/116 report them; probe-verified): on a live
//   document a failed record stamped with an adopted identity and
//   nonzero natural dims weighs its decoded bytes under ops
//   224/237 AND op 240 (the pinned overlap, here weighed at
//   failed-with-img_id natural-gated decoded dims for the first
//   time), while a failed record at `img_id` 0 falls OUT of op 240
//   while op 237 stands in full (the img_id separation pinned
//   against op 237 below), a failed record at `nat_w` 0 falls OUT
//   of op 240 while op 224 stands in full (the nat separation
//   pinned below), and a failed record at `dec_w` 0 charges a
//   zero term here while falling out of op 239 (the dec
//   separation pinned below).""")

rep("""//   `hokka_image_set_meta_decoded` (routed image op 4) stamps
//   fresh records at load (img_id/nat/dec all 0, failed 0), so
//   op 239 answers 0 on a fresh load; a stamp/restamp moves it""",
    """//   `hokka_image_set_meta_decoded` (routed image op 4) stamps
//   fresh records at load (img_id/nat/dec all 0, failed 0), so
//   op 240 answers 0 on a fresh load; a stamp/restamp moves it""")

# WHAT bullets
rep("""//   - fresh-load pin: no record stamped into yet, op 239 answers""",
    """//   - fresh-load pin: no record stamped into yet, op 240 answers""")

rep("""//   - selection independence: each document's own title (text
//     op 0) names only itself; op 239 reads identically from""",
    """//   - selection independence: each document's own title (text
//     op 0) names only itself; op 240 reads identically from""")

rep("""//   - adopted-control binding: routed image op 4 stamps page
//     idx 0 adopted not-failed nat 20x10 dec 5x8 (img 7) ->
//     op 239 stays 0 while op 194/209/212/213 pin at
//     800/1/160/1 (the failed-term control — an img_id-gated or
//     ungated sum repeats op 231's 160 here and fails
//     loudly); chrome pinned at 0;""",
    """//   - adopted-control binding: routed image op 4 stamps page
//     idx 0 adopted not-failed nat 20x10 dec 5x8 (img 7) ->
//     op 240 stays 0 while op 194/209/212/213 pin at
//     800/1/160/1 (the failed-term control — an img_id-gated or
//     ungated sum repeats op 231's 160 here and fails
//     loudly); chrome pinned at 0;""")

rep("""//   - decoded-gated overlap binding: page idx 1 failed nat 5x5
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
//     pinned 100; dec 3x0 restamp likewise;""",
    """//   - natural-gated overlap binding: page idx 1 failed nat 5x5
//     dec 3x7 (img 9) -> op 240 page 84 with op 214/215/237/239
//     pinned at 100/84/84/84; idx 1 restamped failed img 0 nat 9x1
//     dec 2x3 -> op 240 page 0 WHILE op 237 pinned 24 (the
//     img_id separation — the img_id term here) with op 215
//     pinned 24 and op 224 at 0; idx 1 restamped failed img 4 nat
//     0x5 dec 3x7 -> op 240 page 0 (nat_w 0 drops the record, nat
//     separation) WHILE op 224 pinned 84 and op 239 pinned 84;
 //     nat 5x0 likewise; idx 1 restamped failed nat 5x5 dec 0x9 ->
//     op 240 page 0 charging a zero term (NO dec-nonzero terms
//     here, dec separation) with op 239 falling to 0 and op 229
//     falling to 0 while op 225 pinned 100; dec 3x0 likewise;""")

rep("""//   - restamp-failed mirror: page idx 0 restamped to failed
//     (img 7 kept, nat 20x10 dec 5x8) -> op 239 page 160 (idx 0
//     decoded-gated at decoded dims, idx 1 stands at dec_h 0 and
//     falls out — the dec separation; the same stamps weigh 800
//     under op 238's natural charge) with op 214 pinned 900 and
//     op 238 pinned 800;""",
    """//   - restamp-failed mirror: page idx 0 restamped to failed
//     (img 7 kept, nat 20x10 dec 5x8) -> op 240 page 160 (idx 0
//     natural-gated at decoded dims, idx 1 stands at dec_h 0
//     charging a zero term here — the dec separation, NO
//     dec-nonzero terms; the same stamps weigh 800 under
//     op 238's natural charge and 160 under op 239) with
//     op 214 pinned 900 and op 238 pinned 800;""")

rep("""//   - chrome mirror + out-of-range refusal + pure-read control:
//     chrome idx 0 stamped failed nat 4x4 dec 2x6 (img 11) ->
//     op 239 chrome 48, page pinned exactly at 160; an""",
    """//   - chrome mirror + out-of-range refusal + pure-read control:
//     chrome idx 0 stamped failed nat 4x4 dec 2x6 (img 11) ->
//     op 240 chrome 48, page pinned exactly at 160; an""")

rep("""//     selection both documents answer their standing figures
//     (page 160, chrome 48); repeated reads (and a far-arg read)""",
    """//     selection both documents answer their standing figures
//     (page 160, chrome 48); repeated reads (and a far-arg read)""")

rep("""//   - reset pin: the routed lifecycle reset closes the NAMED
//     document only — op 239 falls to 0 there (the image records
//     cleared), chrome pins exactly at 48 (op 239); a reload""",
    """//   - reset pin: the routed lifecycle reset closes the NAMED
//     document only — op 240 falls to 0 there (the image records
//     cleared), chrome pins exactly at 48 (op 240); a reload""")

rep("""//   - legacy pin: numeric ops 5/19/112/113/114/115/116/117/194/
//     208/209/211/212/213/214/215/216/217/218/219/220/221/222/223/224/225/226/227/228/229/230/231/232/233/234/235/236/237/238/239""",
    """//   - legacy pin: numeric ops 5/19/112/113/114/115/116/117/194/
//     208/209/211/212/213/214/215/216/217/218/219/220/221/222/223/224/225/226/227/228/229/230/231/232/233/234/235/236/237/238/239/240""")

s = s.replace('(probe-batch117)', '(probe-batch118)')

rep("""// Batch-117 failed-with-img_id decoded-gated decoded-image bytes.
#define DOC_IMAGE_FAILED_ID_DEC_DEC_BYTES 239u""",
    """// Batch-117 failed-with-img_id decoded-gated decoded-image bytes
// (pinned predecessor in this judge).
#define DOC_IMAGE_FAILED_ID_DEC_DEC_BYTES 239u

// Batch-118 failed-with-img_id natural-gated decoded-image bytes.
#define DOC_IMAGE_FAILED_ID_NAT_DEC_BYTES 240u""")

out_p.write_text(s)
print(f'wrote {out_p} ({len(s.splitlines())} lines)')
