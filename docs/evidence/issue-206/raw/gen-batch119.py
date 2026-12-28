import pathlib

src_p = pathlib.Path('judges/multidoc/fidnatdec_route_doc_test.c')
s = src_p.read_text()
out_p = pathlib.Path('judges/multidoc/fnatnatb_route_doc_test.c')


def rep(old, new):
    global s
    c = s.count(old)
    if c == 0:
        raise SystemExit(f'zero-count rep: {old[:110]!r}')
    s = s.replace(old, new)
    print(f'rep x{c}: {old[:70]!r} -> {new[:70]!r}')


# --- generic fixture/title renames ---
rep('fidnatdec', 'fnatnatb')
rep('probe-batch118', 'probe-batch119')
rep('batch 118', 'batch 119')
rep('1373', '1372')
rep('1275', '1274')
rep('2648', '2646')

# --- header: file title line ---
rep("""// judges/multidoc/fnatnatb_route_doc_test.c — the per-document
//            failed-with-img_id NATURAL-gated DECODED-image BYTES
//            resolve in the named document (batch 119)""",
    """// judges/multidoc/fnatnatb_route_doc_test.c — the per-document
//            failed NATURAL-gated NATURAL-image BYTES
//            resolve in the named document (batch 119)""")

# --- WHY tail paragraph ---
rep("""//   some per-document state, but the failed-with-img_id
//   NATURAL-gated DECODED-image BYTES have no aggregate read on""",
    """//   some per-document state, but the failed
//   NATURAL-gated NATURAL-image BYTES have no aggregate read on""")

rep("""//   natural bytes (op 238), batch 117 the failed-with-img_id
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
//   demands both decoded dims nonzero.""",
    """//   natural bytes (op 238), batch 117 the failed-with-img_id
//   decoded-gated decoded bytes (op 239) and batch 118 the
//   failed-with-img_id natural-gated decoded bytes (op 240) —
//   but neither document's failed records standing at NATURAL
//   dims weighed at NATURAL dims under the failed gate plus
//   the natural terms alone is answered anywhere: a host
//   auditing a failed decode can count the failed natural
//   records (op 217), weigh the failed records at natural
//   dims (op 214 — NO nat-nonzero terms: a record at nat_w 0
//   charges a zero term there while falling here), weigh the
//   failed records standing natural at decoded dims (op 237 —
//   the decoded charge: the same records weigh 84 there while
//   weighing 100 here), weigh the failed-with-img_id records
//   standing natural at natural dims (op 225 — the img_id
//   term: a failed record at img_id 0 charges its natural
//   bytes there while falling here), weigh the failed
//   both-dims records at natural dims (op 233 — dec-nonzero
//   terms additionally: a failed record at dec_w 0 drops out
//   of op 233 while weighing its natural bytes here in full)
//   and weigh the failed-with-img_id natural-gated records at
//   decoded dims (op 240) yet never how many NATURAL bytes
//   the failed records standing natural weigh under the
//   failed gate plus the natural terms alone, because op 214
//   demands no nat-nonzero terms, op 237 charges decoded dims
//   instead, op 225 demands an img_id term, and op 233
//   additionally demands both decoded dims nonzero.""")

# op line in the header multiplex list
rep("""//       numeric op 240 -> the failed-with-img_id NATURAL-gated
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
//                         the failed gate)""",
    """//       numeric op 241 -> the failed NATURAL-gated
//                         NATURAL-image BYTES of the document
//                         `doc_id` names (sum of `nat_w*nat_h*4`
//                         over records with `failed != 0` AND
//                         `nat_w != 0` AND `nat_h != 0` — the
//                         EXACT gate of op 217 (failed natural
//                         count) PLUS the natural charge; NO
//                         img_id term — a failed record at
//                         img_id 0 still weighs its natural
//                         bytes here in full while falling out
//                         of op 225; NO dec-nonzero terms — a
//                         record at dec_w 0 still weighs its
//                         natural bytes here in full while
//                         falling out of op 233; the
//                         natural-charge twin of batch-115
//                         op 237 on the same gate, exactly as
//                         op 240 twins op 237 on the img_id
//                         gate and op 225 twins op 214 on the
//                         img_id gate)""")

rep("""//   Numeric op 240 is the next free slot after numeric op 239
//   (failed-with-img_id decoded-gated decoded-image bytes,
//   batch 117);
//   numeric ops 0-239 keep their exact semantics (pinned here
//   for ops
//   0/5/19/112/113/114/115/116/117/194/208/209/211/212/213/214/215/216/217/218/219/220/221/222/223/224/225/226/227/228/229/230/231/232/233/234/235/236/237/238/239).""",
    """//   Numeric op 241 is the next free slot after numeric op 240
//   (failed-with-img_id natural-gated decoded-image bytes,
//   batch 118);
//   numeric ops 0-240 keep their exact semantics (pinned here
//   for ops
//   0/5/19/112/113/114/115/116/117/194/208/209/211/212/213/214/215/216/217/218/219/220/221/222/223/224/225/226/227/228/229/230/231/232/233/234/235/236/237/238/239/240).""")

# pure-read paragraph
rep("""//   stamp — op 240 sums the standing `failed`/`img_id`/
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
//   separation pinned below).""",
    """//   stamp — op 241 sums the standing `failed`/`img_id`/
//   `nat_w`/`nat_h`/`dec_w`/`dec_h` words exactly as ops
//   117/112/113/114/115/116 report them; probe-verified): on a live
//   document a failed record stamped with nonzero natural dims
//   weighs its natural bytes under ops 214/233 AND op 241 (the
//   pinned overlap, here weighed at failed natural-gated natural
//   dims for the first time), while a failed record at `img_id` 0
//   still weighs its natural bytes here in full while op 225
//   falls (the img_id separation pinned against op 225 below), a
//   failed record at `nat_w` 0 falls OUT of op 241 while op 214
//   stands (charging a zero term) (the nat separation pinned
//   below), and a failed record at `dec_w` 0 still weighs its
//   natural bytes here in full while falling out of op 233 (the
//   dec separation pinned below).""")

rep("""//   `hokka_image_set_meta_decoded` (routed image op 4) stamps
//   fresh records at load (img_id/nat/dec all 0, failed 0), so
//   op 240 answers 0 on a fresh load; a stamp/restamp moves it""",
    """//   `hokka_image_set_meta_decoded` (routed image op 4) stamps
//   fresh records at load (img_id/nat/dec all 0, failed 0), so
//   op 241 answers 0 on a fresh load; a stamp/restamp moves it""")

# WHAT bullets
rep("""//   - fresh-load pin: no record stamped into yet, op 240 answers""",
    """//   - fresh-load pin: no record stamped into yet, op 241 answers""")

rep("""//   - selection independence: each document's own title (text
//     op 0) names only itself; op 240 reads identically from""",
    """//   - selection independence: each document's own title (text
//     op 0) names only itself; op 241 reads identically from""")

rep("""//   - adopted-control binding: routed image op 4 stamps page
//     idx 0 adopted not-failed nat 20x10 dec 5x8 (img 7) ->
//     op 240 stays 0 while op 194/209/212/213 pin at
//     800/1/160/1 (the failed-term control — an img_id-gated or
//     ungated sum repeats op 231's 160 here and fails
//     loudly); chrome pinned at 0;""",
    """//   - adopted-control binding: routed image op 4 stamps page
//     idx 0 adopted not-failed nat 20x10 dec 5x8 (img 7) ->
//     op 241 stays 0 while op 194/209/212/213 pin at
//     800/1/160/1 (the failed-term control — an img_id-gated or
//     ungated sum repeats op 231's 160 here and fails
//     loudly); chrome pinned at 0;""")

rep("""//   - natural-gated overlap binding: page idx 1 failed nat 5x5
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
//     falling to 0 while op 225 pinned 100; dec 3x0 likewise;""",
    """//   - natural-gated overlap binding: page idx 1 failed nat 5x5
//     dec 3x7 (img 9) -> op 241 page 100 with op 214/225/233/237
//     pinned at 100/100/100/84; idx 1 restamped failed img 0 nat 9x1
//     dec 2x3 -> op 241 page 36 in full WHILE op 225 falls to 0
//     (the img_id separation, NO img_id term here) with op 214
//     pinned 36 and op 224 at 0; idx 1 restamped failed img 4 nat
//     0x5 dec 3x7 -> op 241 page 0 (nat_w 0 drops the record, nat
//     separation) WHILE op 224 pinned 84 and op 239 pinned 84;
 //     nat 5x0 likewise; idx 1 restamped failed nat 5x5 dec 0x9 ->
//     op 241 page 100 in full (NO dec-nonzero terms here, dec
//     separation) with op 233 falling to 0 and op 225 pinned 100;
 //     dec 3x0 likewise;""")

rep("""//   - restamp-failed mirror: page idx 0 restamped to failed
//     (img 7 kept, nat 20x10 dec 5x8) -> op 240 page 160 (idx 0
//     natural-gated at decoded dims, idx 1 stands at dec_h 0
//     charging a zero term here — the dec separation, NO
//     dec-nonzero terms; the same stamps weigh 800 under
//     op 238's natural charge and 160 under op 239) with
//     op 214 pinned 900 and op 238 pinned 800;""",
    """//   - restamp-failed mirror: page idx 0 restamped to failed
//     (img 7 kept, nat 20x10 dec 5x8) -> op 241 page 900 (idx 0
//     natural-gated at natural dims, idx 1 stands at dec_h 0
//     still weighing its natural bytes here in full — the dec
//     separation, NO dec-nonzero terms; the same stamps weigh
//     160 under op 240's decoded charge and 800 under op 233)
//     with op 214 pinned 900 and op 237 pinned 160;""")

rep("""//   - chrome mirror + out-of-range refusal + pure-read control:
//     chrome idx 0 stamped failed nat 4x4 dec 2x6 (img 11) ->
//     op 240 chrome 48, page pinned exactly at 160; an""",
    """//   - chrome mirror + out-of-range refusal + pure-read control:
//     chrome idx 0 stamped failed nat 4x4 dec 2x6 (img 11) ->
//     op 241 chrome 64, page pinned exactly at 900; an""")

rep("""//     selection both documents answer their standing figures
//     (page 160, chrome 48); repeated reads (and a far-arg read)""",
    """//     selection both documents answer their standing figures
//     (page 900, chrome 64); repeated reads (and a far-arg read)""")

rep("""//   - reset pin: the routed lifecycle reset closes the NAMED
//     document only — op 240 falls to 0 there (the image records
//     cleared), chrome pins exactly at 48 (op 240); a reload""",
    """//   - reset pin: the routed lifecycle reset closes the NAMED
//     document only — op 241 falls to 0 there (the image records
//     cleared), chrome pins exactly at 64 (op 241); a reload""")

rep("""//   - legacy pin: numeric ops 5/19/112/113/114/115/116/117/194/
//     208/209/211/212/213/214/215/216/217/218/219/220/221/222/223/224/225/226/227/228/229/230/231/232/233/234/235/236/237/238/239/240""",
    """//   - legacy pin: numeric ops 5/19/112/113/114/115/116/117/194/
//     208/209/211/212/213/214/215/216/217/218/219/220/221/222/223/224/225/226/227/228/229/230/231/232/233/234/235/236/237/238/239/240/241""")

s = s.replace('(probe-batch118)', '(probe-batch119)')

rep("""// Batch-118 failed-with-img_id natural-gated decoded-image bytes.
#define DOC_IMAGE_FAILED_ID_NAT_DEC_BYTES 240u""",
    """// Batch-118 failed-with-img_id natural-gated decoded-image bytes
// (pinned predecessor in this judge).
#define DOC_IMAGE_FAILED_ID_NAT_DEC_BYTES 240u

// Batch-119 failed natural-gated natural-image bytes.
#define DOC_IMAGE_FAILED_NAT_NAT_BYTES 241u""")

out_p.write_text(s)
print(f'wrote {out_p} ({len(s.splitlines())} lines)')
