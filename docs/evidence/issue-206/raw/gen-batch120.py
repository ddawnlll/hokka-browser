import pathlib
import re

src_p = pathlib.Path('judges/multidoc/fnatnatb_route_doc_test.c')
s = src_p.read_text()
out_p = pathlib.Path('judges/multidoc/fidnatnatb_route_doc_test.c')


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


# --- generic fixture/title/core renames (probe-verified cores 1374/1276) ---
rep('fnatnatb', 'fidnatnatb')
rep('1372', '1374')
rep('1274', '1276')
rep('2646', '2650')
rep('probe-batch119', 'probe-batch120')

# --- header: file title line ---
rep("""// judges/multidoc/fidnatnatb_route_doc_test.c — the per-document
//            failed NATURAL-gated NATURAL-image BYTES
//            resolve in the named document (batch 119)""",
    """// judges/multidoc/fidnatnatb_route_doc_test.c — the per-document
//            failed-with-img_id NATURAL-gated NATURAL-image BYTES
//            resolve in the named document (batch 120)""")

# --- WHY enumeration paragraph ---
rep("""//   but neither document's failed records standing at NATURAL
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
//   additionally demands both decoded dims nonzero.""",
    """//   but neither document's failed-with-img_id records standing at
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
//   decoded dims nonzero.""")

rep("""//   some per-document state, but the failed
//   NATURAL-gated NATURAL-image BYTES have no aggregate read on""",
    """//   some per-document state, but the failed-with-img_id
//   NATURAL-gated NATURAL-image BYTES have no aggregate read on""")

# --- multiplex op line ---
rep_re(r"//       numeric op 241 -> the failed NATURAL-gated.*?//                         op 237 on the same gate, exactly as\n//                         op 240 twins op 237 on the img_id\n//                         gate and op 225 twins op 214 on the\n//                         img_id gate\)",
       """//       numeric op 242 -> the failed-with-img_id NATURAL-gated
//                         NATURAL-image BYTES of the document
//                         `doc_id` names (sum of `nat_w*nat_h*4`
//                         over records with `failed != 0` AND
//                         `img_id != 0` AND `nat_w != 0` AND
//                         `nat_h != 0` — the EXACT gate of op 226
//                         (failed-with-img_id natural count) PLUS
//                         the natural charge; NO dec-nonzero
//                         terms — a record at dec_w 0 still
//                         weighs its natural bytes here in full
//                         while falling out of op 228; the
//                         natural-charge twin of batch-118
//                         op 240 on the same FI+nat gate,
//                         exactly as op 241 twins op 237 on the
//                         failed gate and op 225 twins op 214 on
//                         the img_id gate)""",
       'op242 line')

rep("""//   Numeric op 241 is the next free slot after numeric op 240
//   (failed-with-img_id natural-gated decoded-image bytes,
//   batch 118);
//   numeric ops 0-240 keep their exact semantics (pinned here
//   for ops
//   0/5/19/112/113/114/115/116/117/194/208/209/211/212/213/214/215/216/217/218/219/220/221/222/223/224/225/226/227/228/229/230/231/232/233/234/235/236/237/238/239/240).""",
    """//   Numeric op 242 is the next free slot after numeric op 241
//   (failed natural-gated natural-image bytes, batch 119);
//   numeric ops 0-241 keep their exact semantics (pinned here
//   for ops
//   0/5/19/112/113/114/115/116/117/194/208/209/211/212/213/214/215/216/217/218/219/220/221/222/223/224/225/226/227/228/229/230/231/232/233/234/235/236/237/238/239/240/241).""")

# --- pure-read paragraph ---
rep_re(r"//   stamp — op 241 sums the standing `failed`/`img_id`/.*?pinned below\)\.\n//   Lifecycle",
       """//   stamp — op 242 sums the standing `failed`/`img_id`/
//   `nat_w`/`nat_h`/`dec_w`/`dec_h` words exactly as ops
//   117/112/113/114/115/116 report them; probe-verified): on a live
//   document a failed-with-img_id record stamped with nonzero
//   natural dims weighs its natural bytes under ops 225/241 AND
//   op 242 (the pinned overlap, here weighed at
//   failed-with-img_id natural-gated natural dims for the first
//   time), while a failed record at `img_id` 0 falls OUT of
//   op 242 while op 241 stands in full (the img_id separation
//   pinned against op 241 below), a failed record at `nat_w` 0
//   falls OUT of op 242 while op 225 stands (charging a zero
//   term) (the nat separation pinned below), and a failed
//   record at `dec_w` 0 still weighs its natural bytes here in
//   full while falling out of op 228 (the dec separation
//   pinned below).
//   Lifecycle""",
       'pure paragraph')

# op-number mentions in lifecycle tail of header
rep("""//   `hokka_image_set_meta_decoded` (routed image op 4) stamps
//   fresh records at load (img_id/nat/dec all 0, failed 0), so
//   op 241 answers 0 on a fresh load; a stamp/restamp moves it""",
    """//   `hokka_image_set_meta_decoded` (routed image op 4) stamps
//   fresh records at load (img_id/nat/dec all 0, failed 0), so
//   op 242 answers 0 on a fresh load; a stamp/restamp moves it""")

# --- WHAT bullets ---
rep("""//   - fresh-load pin: no record stamped into yet, op 241 answers""",
    """//   - fresh-load pin: no record stamped into yet, op 242 answers""")

rep("""//     op 0) names only itself; op 241 reads identically from""",
    """//     op 0) names only itself; op 242 reads identically from""")

rep("""//     op 241 stays 0 while op 194/209/212/213 pin at""",
    """//     op 242 stays 0 while op 194/209/212/213 pin at""")

rep_re(r"//   - natural-gated overlap binding: page idx 1 failed nat 5x5.*? //     dec 3x0 likewise;",
       """//   - natural-gated overlap binding: page idx 1 failed nat 5x5
//     dec 3x7 (img 9) -> op 242 page 100 with op 225/228/241/240
//     pinned at 100/100/100/84; idx 1 restamped failed img 0 nat 9x1
//     dec 2x3 -> op 242 page 0 WHILE op 241 pinned 36 (the img_id
//     separation — the img_id term here) with op 225 at 0 and
//     op 237 pinned 24; idx 1 restamped failed img 4 nat
//     0x5 dec 3x7 -> op 242 page 0 (nat_w 0 drops the record, nat
//     separation) WHILE op 224 pinned 84 and op 239 pinned 84;
 //     nat 5x0 likewise; idx 1 restamped failed nat 5x5 dec 0x9 ->
//     op 242 page 100 in full (NO dec-nonzero terms here, dec
//     separation) with op 228 falling to 0 and op 225 pinned 100;
 //     dec 3x0 likewise;""",
       'overlap bullet')

rep_re(r"//   - restamp-failed mirror: page idx 0 restamped to failed.*?//     with op 214 pinned 900 and op 237 pinned 160;",
       """//   - restamp-failed mirror: page idx 0 restamped to failed
//     (img 7 kept, nat 20x10 dec 5x8) -> op 242 page 900 (idx 0
//     natural-gated at natural dims, idx 1 stands at dec_h 0
//     still weighing its natural bytes here in full — the dec
//     separation, NO dec-nonzero terms; the same stamps weigh
//     160 under op 240's decoded charge and 800 under op 228)
//     with op 225 pinned 900 and op 241 pinned 900;""",
       'restamp bullet')

rep("""//     op 241 chrome 64, page pinned exactly at 900; an""",
    """//     op 242 chrome 64, page pinned exactly at 900; an""")

rep("""//     document only — op 241 falls to 0 there (the image records
//     cleared), chrome pins exactly at 64 (op 241); a reload""",
    """//     document only — op 242 falls to 0 there (the image records
//     cleared), chrome pins exactly at 64 (op 242); a reload""")

rep("""//     208/209/211/212/213/214/215/216/217/218/219/220/221/222/223/224/225/226/227/228/229/230/231/232/233/234/235/236/237/238/239/240/241""",
    """//     208/209/211/212/213/214/215/216/217/218/219/220/221/222/223/224/225/226/227/228/229/230/231/232/233/234/235/236/237/238/239/240/241/242""")

# --- define for the new op ---
rep("""// Batch-119 failed natural-gated natural-image bytes.
#define DOC_IMAGE_FAILED_NAT_NAT_BYTES 241u""",
    """// Batch-119 failed natural-gated natural-image bytes
// (pinned predecessor in this judge).
#define DOC_IMAGE_FAILED_NAT_NAT_BYTES 241u

// Batch-120 failed-with-img_id natural-gated natural-image bytes.
#define DOC_IMAGE_FAILED_ID_NAT_NAT_BYTES 242u""")

out_p.write_text(s)
print(f'wrote {out_p} ({len(s.splitlines())} lines)')
