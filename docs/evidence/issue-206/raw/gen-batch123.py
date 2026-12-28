import pathlib
import re

src_p = pathlib.Path('judges/multidoc/idnatb_route_doc_test.c')
s = src_p.read_text()
out_p = pathlib.Path('judges/multidoc/iddecb_route_doc_test.c')


def rep(old, new):
    global s
    c = s.count(old)
    if c == 0:
        raise SystemExit(f'zero-count rep: {old[:110]!r}')
    s = s.replace(old, new)
    print(f'rep x{c}: {old[:70]!r} -> {new[:70]!r}')


def rep_re(pat, new, name):
    global s
    s2, n = re.subn(pat, lambda m: new, s, count=1, flags=re.S)
    if n == 0:
        raise SystemExit(f'zero-count regex rep: {name}')
    s = s2
    print(f'rexrep {name}')


# --- generic fixture/title renames (probe-verified cores 1370/1272, unchanged) ---
rep('idnatb', 'iddecb')
rep('probe-batch122', 'probe-batch123')

# --- header: file title line ---
rep("""// judges/multidoc/iddecb_route_doc_test.c — the per-document
//            with-img_id NATURAL-image BYTES
//            resolve in the named document (batch 122)""",
    """// judges/multidoc/iddecb_route_doc_test.c — the per-document
//            with-img_id DECODED-image BYTES
//            resolve in the named document (batch 123)""")

rep("""//   some per-document state, but the with-img_id
//   NATURAL-image BYTES have no aggregate read on""",
    """//   some per-document state, but the with-img_id
//   DECODED-image BYTES have no aggregate read on""")

# --- WHY enumeration paragraph ---
rep("""//   but neither document's records weighing their
//   natural bytes under the img_id gate alone is
//   answered anywhere: a host auditing image adoption can
//   weigh the adopted records (op 194 — nat-nonzero terms:
//   a record at nat_w 0 drops out there while charging a
//   zero term here), count the with-img_id records
//   (op 243 — the count twin: the same stamps count 2
//   there while weighing 900 here), weigh the
//   failed-with-img_id records (op 225 — ALSO the failed
//   term: an adopted not-failed record weighs here at
//   once at 800 while op 225 stands at 0 — the failed
//   separation, inverted) and weigh the failed records
//   at natural dims (op 214 — the failed term, NO img_id
//   term: a failed record at img_id 0 weighs 36 there
//   while falling here) yet never how many natural bytes
//   the records carrying a nonzero `img_id` weigh under
//   no other gate term, because op 194 additionally
//   demands both natural dims nonzero, op 243 counts
//   records instead, and op 225 demands the failed term
//   too.""",
    """//   but neither document's records weighing their
//   decoded bytes under the img_id gate alone is
//   answered anywhere: a host auditing image adoption can
//   weigh the adopted records at decoded dims (op 212 —
//   nat-nonzero terms: a record at nat_w 0 still carries
//   its decoded pixels here while falling out of op 212 —
//   the nat separation), count the with-img_id records
//   (op 243 — the count twin: the same stamps count 2
//   there while weighing 244 here), weigh the
//   with-img_id records at natural dims (op 244 — the
//   natural charge: the same stamps weigh 900 there
//   while weighing 244 here — the charge separation),
//   weigh the failed-with-img_id records at decoded dims
//   (op 224 — ALSO the failed term: an adopted
//   not-failed record weighs here at once at 160 while
//   op 224 stands at 0 — the failed separation,
//   inverted) and weigh the failed records at decoded
//   dims (op 215 — the failed term, NO img_id term: a
//   failed record at img_id 0 weighs 24 there while
//   falling here) yet never how many decoded bytes the
//   records carrying a nonzero `img_id` weigh under no
//   other gate term, because op 212 additionally
//   demands both natural dims nonzero, op 243 counts
//   records instead, op 244 charges natural dims, and
//   op 224 demands the failed term too.""")

# --- multiplex op line ---
rep("""//       numeric op 244 -> the with-img_id NATURAL-image BYTES
//                         of the document `doc_id` names
//                         (RGBA8 per natural pixel over records
//                         with `img_id != 0` — NO failed term,
//                         NO nat-nonzero terms, NO dec-nonzero
//                         terms; the EXACT `img_id`-only gate
//                         charging nat_w*nat_h*4: an adopted
//                         not-failed record weighs here at once
//                         at 800 while op 225 stands at 0 — the
//                         identity-gate parent of batch-90
//                         op 194 (adopted bytes, nat terms
//                         added) and batch-103 op 225 (the
//                         failed term added), exactly as op 214
//                         is on the failed gate)""",
    """//       numeric op 245 -> the with-img_id DECODED-image BYTES
//                         of the document `doc_id` names
//                         (RGBA8 per decoded pixel over records
//                         with `img_id != 0` — NO failed term,
//                         NO nat-nonzero terms, NO dec-nonzero
//                         terms; the EXACT `img_id`-only gate
//                         charging dec_w*dec_h*4: an adopted
//                         not-failed record weighs here at once
//                         at 160 while op 224 stands at 0 — the
//                         identity-gate parent of batch-92
//                         op 212 (decoded bytes, nat terms
//                         added) and batch-102 op 224 (the
//                         failed term added), exactly as op 215
//                         is on the failed gate; the decoded
//                         twin of batch-122 op 244)""")

rep("""//   Numeric op 244 is the next free slot after numeric op 243
//   (with-img_id image record count, batch 121);""",
    """//   Numeric op 245 is the next free slot after numeric op 244
//   (with-img_id natural-image bytes, batch 122);""")

rep("//   numeric ops 0-243 keep their exact semantics (pinned here",
    "//   numeric ops 0-244 keep their exact semantics (pinned here")

rep("239/240/241/242/243).", "239/240/241/242/243/244).")
rep("""240/241/242/243/244
//     and text op 0 stand untouched;""",
    """240/241/242/243/244/245
//     and text op 0 stand untouched;""")

# --- pure-read paragraph ---
rep("""//   stamp — op 244 sums nat_w*nat_h*4 over the standing
//   `img_id` word exactly as op 112 reports it (the
//   failed/nat/dec words ops 117/113/114/115/116 report
//   pin the separations); probe-verified): on a live
//   document an adopted not-failed record carrying an
//   `img_id` weighs under ops 194 AND op 244 (the pinned
//   overlap, here weighed at the img_id-only gate for
//   the first time), while a failed record at `img_id` 0
//   falls OUT of op 244 while op 214 stands in full
//   (the img_id separation pinned below), a failed
//   record at `nat_w` 0 charges a zero term here while
//   falling out of op 194 (the nat separation pinned
//   below), and a record at `dec_w` 0 still weighs its
//   natural bytes here in full while falling out of
//   op 228 (the dec separation pinned below). No
//   `failed` term here: an adopted not-failed record
//   weighs at once (pinned below).""",
    """//   stamp — op 245 sums dec_w*dec_h*4 over the standing
//   `img_id` word exactly as op 112 reports it (the
//   failed/nat/dec words ops 117/113/114/115/116 report
//   pin the separations); probe-verified): on a live
//   document an adopted not-failed record carrying an
//   `img_id` weighs under ops 212 AND op 245 (the pinned
//   overlap, here weighed at the img_id-only gate for
//   the first time), while a failed record at `img_id` 0
//   falls OUT of op 245 while op 215 stands in full
//   (the img_id separation pinned below), a failed
//   record at `nat_w` 0 still weighs its decoded bytes
//   here in full while falling out of op 212 (the nat
//   separation pinned below), and a record at `dec_w` 0
//   charges a zero term here while falling out of
//   op 224 (the dec separation pinned below). No
//   `failed` term here: an adopted not-failed record
//   weighs at once (pinned below).""")

# op-number mention in lifecycle sentence of header
rep("//   op 244 answers 0 on a fresh load; a stamp/restamp moves it",
    "//   op 245 answers 0 on a fresh load; a stamp/restamp moves it")

# --- WHAT bullets ---
rep("""//   - fresh-load pin: no record stamped into yet, op 244 answers""",
    """//   - fresh-load pin: no record stamped into yet, op 245 answers""")

rep("""//     op 0) names only itself; op 244 reads identically from""",
    """//     op 0) names only itself; op 245 reads identically from""")

rep("""//   - identity-overlap binding: routed image op 4 stamps page
//     idx 0 adopted not-failed nat 20x10 dec 5x8 (img 7) ->
//     op 244 page 800 at once (NO failed term here; the
//     img_id-only gate charging nat_w*nat_h*4) while
//     op 194/209/211/212/213 pin at 800/1/0/160/1 (pinned
//     overlap with op 194 — a nat-gated sum repeats
//     op 194 here and a failed-gated sum repeats op 225's
//     0 here; the nat separation below separates them);
//     chrome pinned at 0;""",
    """//   - identity-overlap binding: routed image op 4 stamps page
//     idx 0 adopted not-failed nat 20x10 dec 5x8 (img 7) ->
//     op 245 page 160 at once (NO failed term here; the
//     img_id-only gate charging dec_w*dec_h*4) while
//     op 212/213/211/224/244 pin at 160/1/0/0/800 (pinned
//     overlap with op 212 — a nat-gated sum repeats
//     op 212 here and a failed-gated sum repeats op 224's
//     0 here; the nat separation below separates them);
//     chrome pinned at 0;""")

rep("""//   - gate-separation binding: page idx 1 failed nat 5x5
//     dec 3x7 (img 9) -> op 244 page 900 with op 194/222
//     pinned at 900/1; idx 1 restamped failed img 0
//     nat 9x1 dec 2x3 -> op 244 page 800 (the img_id term
//     here: idx 1 falls, the adopted idx 0 stands at 800)
//     with op 214 pinned 36, op 241 pinned 36 and op 194
//     pinned 800; idx 1 restamped failed img 4 nat 0x5
//     dec 3x7 -> op 244 page 800 (idx 1 charges a zero
//     term — NO nat-nonzero terms here, nat separation)
//     while op 225 pinned 0 and op 218 pinned 0; nat 5x0
//     likewise; idx 1 restamped failed nat 5x5 dec 0x9 ->
//     op 244 page 900 in full (NO dec-nonzero terms here,
//     dec separation) with op 228 pinned 0 and op 225
//     pinned 100; dec 3x0 likewise;""",
    """//   - gate-separation binding: page idx 1 failed nat 5x5
//     dec 3x7 (img 9) -> op 245 page 244 with op 212/222
//     pinned at 244/1; idx 1 restamped failed img 0
//     nat 9x1 dec 2x3 -> op 245 page 160 (the img_id term
//     here: idx 1 falls, the adopted idx 0 stands at 160)
//     with op 215 pinned 24, op 224 pinned 0 and op 212
//     pinned 160; idx 1 restamped failed img 4 nat 0x5
//     dec 3x7 -> op 245 page 244 in full (NO nat-nonzero
//     terms here, nat separation) while op 212 pinned
//     160 and op 221 pinned 0; nat 5x0 likewise; idx 1
//     restamped failed nat 5x5 dec 0x9 -> op 245 page 160
//     (idx 1 charges a zero term — NO dec-nonzero terms
//     here, dec separation) with op 224 pinned 0 and
//     op 244 pinned 900; dec 3x0 likewise;""")

rep("""//   - restamp-failed mirror: page idx 0 restamped to failed
//     (img 7 kept, nat 20x10 dec 5x8) -> op 244 page 900
//     (the failed toggle moves nothing here — NO failed
//     term; the same stamps weigh 900 under op 194 and
//     900 under op 225)
//     with op 211 pinned 2 and op 222 pinned 2;""",
    """//   - restamp-failed mirror: page idx 0 restamped to failed
//     (img 7 kept, nat 20x10 dec 5x8) -> op 245 page 160
//     (the failed toggle moves nothing here — NO failed
//     term; the same stamps weigh 160 under op 212 and
//     160 under op 224)
//     with op 211 pinned 2 and op 222 pinned 2;""")

rep("""//     op 244 chrome 64, page pinned exactly at 900; an""",
    """//     op 245 chrome 48, page pinned exactly at 160; an""")

rep("""//     (page 900, chrome 64); repeated reads (and a far-arg read)""",
    """//     (page 160, chrome 48); repeated reads (and a far-arg read)""")

rep("""//     document only — op 244 falls to 0 there (the image records
//     cleared), chrome pins exactly at 64 (op 244); a reload""",
    """//     document only — op 245 falls to 0 there (the image records
//     cleared), chrome pins exactly at 48 (op 245); a reload""")

# --- define for the new op ---
rep("""// Batch-122 with-img_id natural-image bytes.
#define DOC_IMAGE_ID_NAT_BYTES 244u""",
    """// Batch-122 with-img_id natural-image bytes (pinned predecessor
// in this judge).
#define DOC_IMAGE_ID_NAT_BYTES 244u

// Batch-123 with-img_id decoded-image bytes.
#define DOC_IMAGE_ID_DEC_BYTES 245u""")

out_p.write_text(s)
print(f'wrote {out_p} ({len(s.splitlines())} lines)')
