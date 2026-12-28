import pathlib
import re

src_p = pathlib.Path('judges/multidoc/fidnatnatb_route_doc_test.c')
s = src_p.read_text()
out_p = pathlib.Path('judges/multidoc/imgidcnt_route_doc_test.c')


def rep(old, new):
    global s
    c = s.count(old)
    if c == 0:
        raise SystemExit(f'zero-count rep: {old[:110]!r}')
    s = s.replace(old, new)
    print(f'rep x{c}: {old[:70]!r} -> {new[:70]!r}')


def rep_re(pat, new, name):
    global s
    s2, n = re.subn(pat, new.replace('\\', '\\\\'), s, count=1, flags=re.S)
    if n == 0:
        raise SystemExit(f'zero-count regex rep: {name}')
    s = s2
    print(f'rexrep {name}')


# --- generic fixture/title/core renames (probe-verified cores 1372/1274) ---
rep('fidnatnatb', 'imgidcnt')
rep('1374', '1372')
rep('1276', '1274')
rep('2650', '2646')
rep('probe-batch120', 'probe-batch121')

# --- header: file title line ---
rep("""// judges/multidoc/imgidcnt_route_doc_test.c — the per-document
//            failed-with-img_id NATURAL-gated NATURAL-image BYTES
//            resolve in the named document (batch 120)""",
    """// judges/multidoc/imgidcnt_route_doc_test.c — the per-document
//            with-img_id image RECORD count
//            resolve in the named document (batch 121)""")

rep("""//   some per-document state, but the failed-with-img_id
//   NATURAL-gated NATURAL-image BYTES have no aggregate read on""",
    """//   some per-document state, but the with-img_id image
//   RECORD count has no aggregate read on""")

# --- WHY enumeration paragraph ---
rep("""//   but neither document's failed-with-img_id records standing at
//   NATURAL dims weighed at NATURAL dims under the
//   failed-with-img_id gate plus the natural terms alone is
//   answered anywhere: a host auditing a failed decode can
//   count the failed-with-img_id natural records (op 226),
//   weigh the failed-with-img_id records at natural dims
//   (op 225 — NO nat-nonzero terms: a record at nat_w 0
//   charges a zero term there while falling here), weigh
//   the failed records standing natural at natural dims
//   (op 241 — NO img_id term: a failed record at img_id 0
//   weighs its natural bytes there in full at 36 while
//   falling here), weigh the failed-with-img_id records
//   standing natural at decoded dims (op 240 — the decoded
//   charge: the same records weigh 84 there while weighing
//   100 here), weigh the failed-with-img_id both-dims
//   records at natural dims (op 228 — dec-nonzero terms
//   additionally: a failed record at dec_w 0 drops out of
//   op 228 while weighing its natural bytes here in full)
//   and weigh the failed both-dims records at natural dims
//   (op 233) yet never how many NATURAL bytes the
//   failed-with-img_id records standing natural weigh under
//   the failed-with-img_id gate plus the natural terms
//   alone, because op 225 demands no nat-nonzero terms,
//   op 241 demands no img_id term, op 240 charges decoded
//   dims instead, and op 228 additionally demands both
//   decoded dims nonzero.""",
    """//   but neither document's records carrying an adopted
//   identity is answered anywhere: a host auditing image
//   adoption can count the adopted records (op 209 —
//   nat-nonzero terms: a record at nat_w 0 still carries
//   its img_id here while falling out of op 209 — the nat
//   separation), count the failed records (op 211 — the
//   failed term: a failed record at img_id 0 counts there
//   while falling here — the img_id separation), count the
//   failed-with-img_id records (op 222 — ALSO the failed
//   term: an adopted not-failed record counts here at
//   once while op 222 stands at 0 — the failed separation,
//   inverted), count the failed-with-img_id decoded
//   records (op 223) and count the failed-with-img_id
//   natural records (op 226) yet never how many records
//   carry a nonzero `img_id` under no other gate term,
//   because op 209 additionally demands both natural dims
//   nonzero, op 211 counts the failed term instead, and
//   op 222 demands the failed term too.""")

# --- multiplex op line ---
rep_re(r"//       numeric op 242 -> the failed-with-img_id NATURAL-gated.*?//                         the img_id gate\)",
       """//       numeric op 243 -> the with-img_id image RECORD count
//                         of the document `doc_id` names
//                         (count of records with `img_id != 0`
//                         — NO failed term, NO nat-nonzero
//                         terms, NO dec-nonzero terms; the
//                         EXACT `img_id`-only gate: an
//                         adopted not-failed record counts
//                         here at once while op 222 stands
//                         at 0 — the identity-gate parent of
//                         batch-90 op 209 (adopted count,
//                         nat terms added) and batch-100
//                         op 222 (the failed term added),
//                         exactly as op 211 is the
//                         failed-gate parent)""",
       'op243 line')

rep("""//   Numeric op 242 is the next free slot after numeric op 241
//   (failed natural-gated natural-image bytes, batch 119);
//   numeric ops 0-241 keep their exact semantics (pinned here
//   for ops
//   0/5/19/112/113/114/115/116/117/194/208/209/211/212/213/214/215/216/217/218/219/220/221/222/223/224/225/226/227/228/229/230/231/232/233/234/235/236/237/238/239/240/241).""",
    """//   Numeric op 243 is the next free slot after numeric op 242
//   (failed-with-img_id natural-gated natural-image bytes,
//   batch 120);
//   numeric ops 0-242 keep their exact semantics (pinned here
//   for ops
//   0/5/19/112/113/114/115/116/117/194/208/209/211/212/213/214/215/216/217/218/219/220/221/222/223/224/225/226/227/228/229/230/231/232/233/234/235/236/237/238/239/240/241/242).""")

# --- pure-read paragraph ---
rep_re(r"//   stamp — op 242 sums the standing `failed`/`img_id`/.*?pinned below\)\.\n//   Lifecycle",
       """//   stamp — op 243 sums the standing `img_id` word exactly
//   as op 112 reports it (the failed/nat/dec words ops
//   117/113/114/115/116 report pin the separations);
//   probe-verified): on a live document an adopted
//   not-failed record carrying an `img_id` counts under
//   ops 209 AND op 243 (the pinned overlap, here counted
//   at the img_id-only gate for the first time), while a
//   failed record at `img_id` 0 falls OUT of op 243 while
//   op 211 stands in full (the img_id separation pinned
//   below), a failed record at `nat_w` 0 still counts here
//   while falling out of op 209 (the nat separation pinned
//   below), and a record at `dec_w` 0 still counts here
//   while falling out of op 213 (the dec separation pinned
//   below). No `failed` term here: an adopted not-failed
//   record counts at once (pinned below).
//   Lifecycle""",
       'pure paragraph')

# op-number mentions in lifecycle tail of header
rep("""//   `hokka_image_set_meta_decoded` (routed image op 4) stamps
//   fresh records at load (img_id/nat/dec all 0, failed 0), so
//   op 242 answers 0 on a fresh load; a stamp/restamp moves it""",
    """//   `hokka_image_set_meta_decoded` (routed image op 4) stamps
//   fresh records at load (img_id/nat/dec all 0, failed 0), so
//   op 243 answers 0 on a fresh load; a stamp/restamp moves it""")

# --- WHAT bullets ---
rep("""//   - fresh-load pin: no record stamped into yet, op 242 answers""",
    """//   - fresh-load pin: no record stamped into yet, op 243 answers""")

rep("""//     op 0) names only itself; op 242 reads identically from""",
    """//     op 0) names only itself; op 243 reads identically from""")

rep("""//   - adopted-control binding: routed image op 4 stamps page
//     idx 0 adopted not-failed nat 20x10 dec 5x8 (img 7) ->
//     op 242 stays 0 while op 194/209/212/213 pin at
//     800/1/160/1 (the failed-term control — an img_id-gated or
//     ungated sum repeats op 231's 160 here and fails
//     loudly); chrome pinned at 0;""",
    """//   - identity-overlap binding: routed image op 4 stamps page
//     idx 0 adopted not-failed nat 20x10 dec 5x8 (img 7) ->
//     op 243 page 1 at once (NO failed term, NO nat term
//     here) while op 209/211 pin at 1/0 and op 194/212/213
//     pin at 800/160/1 (the img_id-only gate — a
//     failed-gated count repeats op 222's 0 here and fails
//     loudly); chrome pinned at 0;""")

rep_re(r"//   - natural-gated overlap binding: page idx 1 failed nat 5x5.*?//     dec 3x0 likewise;",
       """//   - gate-separation binding: page idx 1 failed nat 5x5
//     dec 3x7 (img 9) -> op 243 page 2 with op 209/222 pinned
//     at 2/1; idx 1 restamped failed img 0 nat 9x1 dec 2x3 ->
//     op 243 page 1 (the img_id term here: idx 1 falls, the
//     adopted idx 0 stands) with op 241 pinned 36 and op 209
//     pinned 1; idx 1 restamped failed img 4 nat 0x5 dec 3x7
//     -> op 243 page 2 (NO nat-nonzero terms here, nat
//     separation) while op 218 pinned 0 and op 222 pinned 1;
//     nat 5x0 likewise; idx 1 restamped failed nat 5x5 dec
//     0x9 -> op 243 page 2 (NO dec-nonzero terms here, dec
//     separation) with op 213 pinned 1; dec 3x0 likewise;""",
       'overlap bullet')

rep_re(r"//   - restamp-failed mirror: page idx 0 restamped to failed.*?//     with op 225 pinned 900 and op 241 pinned 900;",
       """//   - restamp-failed mirror: page idx 0 restamped to failed
//     (img 7 kept, nat 20x10 dec 5x8) -> op 243 page 2 (the
//     failed toggle moves nothing here — NO failed term; the
//     same stamps count 2 under op 209 and 2 under op 222)
//     with op 211 pinned 2 and op 222 pinned 2;""",
       'restamp bullet')

rep("""//     op 242 chrome 64, page pinned exactly at 900; an""",
    """//     op 243 chrome 1, page pinned exactly at 2; an""")

rep("""//     (page 900, chrome 64); repeated reads (and a far-arg read)""",
    """//     (page 2, chrome 1); repeated reads (and a far-arg read)""")

rep("""//     document only — op 242 falls to 0 there (the image records
//     cleared), chrome pins exactly at 64 (op 242); a reload""",
    """//     document only — op 243 falls to 0 there (the image records
//     cleared), chrome pins exactly at 1 (op 243); a reload""")

rep("""//     208/209/211/212/213/214/215/216/217/218/219/220/221/222/223/224/225/226/227/228/229/230/231/232/233/234/235/236/237/238/239/240/241/242""",
    """//     208/209/211/212/213/214/215/216/217/218/219/220/221/222/223/224/225/226/227/228/229/230/231/232/233/234/235/236/237/238/239/240/241/242/243""")

# --- define for the new op ---
rep("""// Batch-120 failed-with-img_id natural-gated natural-image bytes.
#define DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES 242u""",
    """// Batch-120 failed-with-img_id natural-gated natural-image bytes
// (pinned predecessor in this judge).
#define DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES 242u

// Batch-121 with-img_id image record count.
#define DOC_IMAGE_ID_COUNT 243u""")

out_p.write_text(s)
print(f'wrote {out_p} ({len(s.splitlines())} lines)')
