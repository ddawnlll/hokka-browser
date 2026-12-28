#!/usr/bin/env python3
"""Batch160 header rewrite: lines 1-161 (WHY/WHAT) -> op282 natural-gated natural bytes.
Asserts old header anchors; MISS fatal."""
import pathlib
p = pathlib.Path("judges/multidoc/totalnatnatb_route_doc_test.c")
lines = p.read_text().split("\n")
assert lines[2].startswith("//            TOTAL image DECODED-gated DECODED BYTES"), lines[2]
assert "batch 159" in lines[3], lines[3]
new_header = """// judges/multidoc/totalnatnatb_route_doc_test.c — the per-document
//            TOTAL image NATURAL-gated NATURAL BYTES resolve
//            in the named document (batch 160)""".split("\n")
lines[2:4] = new_header
s = "\n".join(lines)

def rep(old, new, cnt=1):
    global s
    c = s.count(old)
    assert c == cnt, f"count {c} != {cnt} for {old[:100]!r}"
    s = s.replace(old, new)
    print(f"header x{c}: {old[:70]!r}")

# WHY body
rep("""//   some per-document state, but the TOTAL image decoded-gated
//   decoded bytes (every record at nonzero decoded dims, weighed
//   at decoded dims, with no failed word and no identity term)""",
"""//   some per-document state, but the TOTAL image natural-gated
//   natural bytes (every record at nonzero natural dims, weighed
//   at natural dims, with no failed word and no identity term)""")
rep("""//   (ops 256-279), the total decoded-gated natural bytes
//   (batch 158, op 280) — but the ungated decoded-gated decoded
//   charge itself was never read: a host auditing image adoption
//   could weigh the unfailed records at decoded dims at decoded
//   dims (op 265 — the unfailed twin: the same stamps weigh 160
//   there while weighing 244 here once a failed record stands
//   at decoded dims), weigh the failed records at decoded dims
//   at decoded dims (op 236 — the failed twin: the same stamps
//   weigh 84 there while weighing 244 here), weigh every
//   with-img_id record at decoded dims at decoded dims
//   (op 248 — the img_id-gated twin: identical figures here
//   wherever every decoded-gated record carries an img_id,
//   separated at the img_id-0 stamp where op 248 falls to 160
//   while this sum holds at 184, its 24 decoded bytes counted
//   here alone), weigh every record at decoded dims with no
//   gate at all (op 250 — the ungated parent: a record behind
//   dec_w 0 charges a zero decoded term there while falling
//   here; a record at nat_w 0 still weighs its 84 decoded bytes
//   there and here alike), weigh every record at both dims at
//   decoded dims (op 255 — additionally demanding natural dims:
//   a record at nat_w 0 falls there while weighing here,
//   separated structurally by the nat terms there), weigh the
//   records at decoded dims at natural dims ungated
//   (op 280 — the natural-charge twin on this gate: the same
//   stamps weigh 800 there while weighing 160 here), and count
//   the records at decoded dims (op 251 — the count twin) yet
//   never how many DECODED bytes the records at decoded dims
//   weigh with no other term.""",
"""//   (ops 256-279), the total decoded-gated natural bytes
//   (batch 158, op 280), the total decoded-gated decoded bytes
//   (batch 159, op 281) — but the ungated natural-gated natural
//   charge itself was never read: a host auditing image adoption
//   could weigh the unfailed records at natural dims at natural
//   dims (op 267 — the unfailed twin: the same stamps weigh 800
//   there while weighing 900 here once a failed record stands
//   at natural dims), weigh the failed records at natural dims
//   at natural dims (op 241 — the failed twin: the same stamps
//   weigh 100 there while weighing 900 here), weigh every
//   with-img_id record at natural dims at natural dims
//   (op 242 — the img_id-gated twin: identical figures here
//   wherever every natural-gated record carries an img_id,
//   separated at the img_id-0 stamp where op 242 falls to 800
//   while this sum holds at 836, its 36 natural bytes counted
//   here alone), weigh every record at natural dims with no
//   gate at all (op 249 — the ungated parent: a record behind
//   nat_w 0 charges a zero natural term there while falling
//   here; a record at dec_w 0 still weighs its 100 natural bytes
//   there and here alike), weigh every record at both dims at
//   natural dims (op 254 — additionally demanding decoded dims:
//   a record at dec_w 0 falls there while weighing here,
//   separated structurally by the dec terms there), weigh the
//   records at decoded dims at natural dims ungated
//   (op 280 — the decoded-gated natural twin: the same stamps
//   weigh 800 there while weighing 900 here at dec-zero), weigh
//   the records at decoded dims at decoded dims ungated
//   (op 281 — the decoded-charge twin: the same stamps weigh
//   160 there while weighing 800 here at adopted), and count
//   the records at natural dims (op 252 — the count twin) yet
//   never how many NATURAL bytes the records at natural dims
//   weigh with no other term.""")
rep("""//   This sum resolves op 265 + op 236 == op 281 on EVERY stamp
//   (pinned 160+0==160 with the adopted record, 160+84==244
//   with one record failed at nat 5x5 dec 3x7 img 9,
//   160+24==184 at img_id 0 — the partition HOLDS there
//   against op 248 at 160, the pinned img_id separation: the
//   img_id-0 failed record weighs its 24 decoded bytes here
//   and under op 236 alone while standing 0 under the
//   img_id-gated parent — beside op 274 + op 242 == 800 ==
//   op 244 and op 280 == op 264 + op 235 == 800 == op 247
//   partitioning at their parents at the same stamps —
//   160+84==244 at nat_w 0 and nat_h 0 (NO nat term gates this
//   sum: the nat-zero failed record weighs its 84 decoded
//   bytes here in full beside op 280 falling to 800 on its
//   zero natural term — the nat separation) — 160+0==160 at
//   dec_w 0 and dec_h 0 (the dec gate drops the failed record
//   here and in both split twins alike, beside op 280 at 800
//   with idx 0 alone weighing there) — 0+160==160 with idx 0
//   restamped failed (idx 0 failed at decoded dims still
//   weighs here in full: NO failed term, beside op 265 at 0
//   and op 236 at 160; idx 1 behind dec_h 0 still falling
//   here by the dec gate, beside op 274 + op 242 ==
//   0+900==900 == op 244, op 280 pinned 800) — and 0+48==48
//   in chrome (the failed chrome record weighs here at
//   once)). Pure, keyed by nothing.""",
"""//   This sum resolves op 267 + op 241 == op 282 on EVERY stamp
//   (pinned 800+0==800 with the adopted record, 800+100==900
//   with one record failed at nat 5x5 dec 3x7 img 9,
//   800+36==836 at img_id 0 — the partition HOLDS there
//   against op 242 at 800, the pinned img_id separation: the
//   img_id-0 failed record weighs its 36 natural bytes here
//   and under op 241 alone while standing 0 under the
//   img_id-gated parent — beside op 274 + op 242 == 800 ==
//   op 244 and op 280 == op 264 + op 235 == 836 == op 249
//   partitioning at their parents at the same stamps —
//   800+0==800 at nat_w 0 and nat_h 0 (the nat gate drops the
//   nat-zero failed record here and in both split twins alike,
//   beside op 281 holding at 244 with its 84 decoded bytes —
//   the nat separation, inverse of batch159) — 800+100==900 at
//   dec_w 0 and dec_h 0 (NO dec term gates this sum: the
//   dec-zero failed record weighs its 100 natural bytes here
//   in full beside op 280 falling to 800 on its dec gate and
//   op 281 falling to 160 on its dec gate — the dec separation,
//   inverse of batch159) — 0+900==900 with idx 0 restamped
//   failed (idx 0 failed at natural dims still weighs here in
//   full: NO failed term, beside op 267 at 0 and op 241 at 900;
//   idx 1 behind dec_h 0 still counted here by the nat gate,
//   beside op 274 + op 242 == 0+900==900 == op 244, op 280
//   pinned 800, op 281 pinned 160) — and 0+64==64 in chrome
//   (the failed chrome record weighs here at once)). Pure,
//   keyed by nothing.""")
rep("""//       numeric op 281 -> the TOTAL image DECODED-gated
//                         DECODED BYTES of the document
//                         `doc_id` names (the sum of
//                         dec_w*dec_h*4 over records with
//                         dec_w != 0 AND dec_h != 0 — NO failed
//                         term, NO img_id term, NO nat-nonzero
//                         terms — the ungated twin of
//                         `unfailed_decoded_decoded_image_bytes`
//                         op 265 and
//                         `failed_decoded_decoded_image_bytes`
//                         op 236 on the same gate, exactly as
//                         `total_decoded_image_bytes` op 250
//                         stands as the ungated parent inside
//                         the ungated family; this sum is the
//                         ungated parent of ops 236/248/265 and
//                         the decoded-charge twin of batch
//                         158's op 280 on the same gate)""",
"""//       numeric op 282 -> the TOTAL image NATURAL-gated
//                         NATURAL BYTES of the document
//                         `doc_id` names (the sum of
//                         nat_w*nat_h*4 over records with
//                         nat_w != 0 AND nat_h != 0 — NO failed
//                         term, NO img_id term, NO dec-nonzero
//                         terms — the ungated twin of
//                         `unfailed_natural_natural_image_bytes`
//                         op 267 and
//                         `failed_natural_natural_image_bytes`
//                         op 241 on the same gate, exactly as
//                         `total_natural_image_bytes` op 249
//                         stands as the ungated parent inside
//                         the ungated family; this sum is the
//                         ungated parent of ops 241/249/267 and
//                         the natural-charge twin of batch
//                         158's op 280 (gate-swap) and batch
//                         159's op 281 (charge twin))""")
rep("""//   Numeric op 281 is the next free slot after numeric op 280
//   (total decoded-gated natural bytes, batch 158);
//   numeric ops 0-280 keep their exact semantics.""",
"""//   Numeric op 282 is the next free slot after numeric op 281
//   (total decoded-gated decoded bytes, batch 159);
//   numeric ops 0-281 keep their exact semantics.""")
rep("""//   stamp — op 281 sums records at decoded dims weighing decoded
//   bytes exactly as the dec dims words ops 115/116 report per
//   record; values probe-verified, probe-batch159.c/.log
//   op 236/op 248 pins): a fresh record at zero decoded dims
//   weighs zero here while op 250 weighs it at once at decoded
//   dims (the dec-gate separation pinned below), a failed record
//   at decoded dims weighs here in full while op 265 drops it
//   (the failed-word separation from the unfailed twin, pinned
//   below), and an adopted not-failed record at decoded dims
//   weighs here at once (pinned overlap with op 248's first
//   160).""",
"""//   stamp — op 282 sums records at natural dims weighing natural
//   bytes exactly as the nat dims words ops 113/114 report per
//   record; values probe-verified, probe-batch160.c/.log
//   op 241/op 249 pins): a fresh record at zero natural dims
//   weighs zero here while op 249 weighs it at once at natural
//   dims (the nat-gate separation pinned below), a failed record
//   at natural dims weighs here in full while op 267 drops it
//   (the failed-word separation from the unfailed twin, pinned
//   below), and an adopted not-failed record at natural dims
//   weighs here at once (pinned overlap with op 249's first
//   800).""")
rep("""//   No failed term here: an unfailed record at decoded dims
//   weighs here even beside a failed neighbour (the gate has no
//   failed word — the failed toggle at idx 0 moves this sum
//   nothing, pinned below).
//   No natural-nonzero terms here: a record at nat_w 0 still
//   weighs its decoded bytes here in full (pinned beside
//   op 280 falling to its zero natural term there).""",
"""//   No failed term here: an unfailed record at natural dims
//   weighs here even beside a failed neighbour (the gate has no
//   failed word — the failed toggle at idx 0 moves this sum
//   nothing, pinned below).
//   No decoded-nonzero terms here: a record at dec_w 0 still
//   weighs its natural bytes here in full (pinned beside
//   op 280/op 281 falling on their dec gates there).""")
rep("""//   Lifecycle (probe-verified, probe-batch159 — same stamps as
//   probe-batch158, partition op 265 + op 236 == op 281 with
//   the img_id-0 separation against op 248):""",
"""//   Lifecycle (probe-verified, probe-batch160 — same stamps as
//   probe-batch159, partition op 267 + op 241 == op 282 with
//   the img_id-0 separation against op 242):""")
rep("""//   op 281 answers 0 on a fresh load (page 0, chrome 0, while""",
"""//   op 282 answers 0 on a fresh load (page 0, chrome 0, while""")
# WHAT list
rep("""//   - fresh-load pin: op 281 answers 0/0; op 19 fuses cores as""",
"""//   - fresh-load pin: op 282 answers 0/0; op 19 fuses cores as""")
rep("""//   - idx 0 adopted not-failed nat 20x10 dec 5x8 (img 7) ->
//     op 281 page 160 at once, op 265 pinned 160, op 236
//     pinned 0, op 248 pinned 160 (partition 160+0==160),
//     op 280 pinned 800 (charge separation);
//   - idx 1 failed nat 5x5 dec 3x7 (img 9) -> op 281 page 244
//     (160+84: the failed record weighs here in full), op 265
//     pinned 160, op 236 pinned 84, op 248 pinned 244
//     (partition 160+84==244), op 280 pinned 900;
//   - img0 restamp on the failed record: op 281 184 (160+24:
//     the img_id-0 record's decoded bytes weigh here in full;
//     op236 24, op248 160 — the pinned img_id separation,
//     partition 160+24==184 against op 248 at 160, op 280 at
//     836 there); nat-zero restamps move op 281 nothing
//     (244 still in full — NO nat term; op280 falls to 800 on
//     its zero natural term beside it); dec-zero restamps
//     drop the failed record here by the dec gate (160 still
//     from idx 0 alone; op236/op248 fall with it — the dec
//     separation);
//   - idx 0 restamped failed -> op 281 page 160 still (the
//     failed toggle moves nothing here: idx 0 failed at
//     decoded dims still weighs its 160), op 265 pinned 0,
//     op 236 pinned 160, op 248 pinned 160 (partition
//     0+160==160; idx 1 behind dec_h 0 still falling here by
//     the dec gate, op 280 pinned 800);
//   - chrome failed nat 4x4 dec 2x6 -> op 281 chrome 48,
//     page pinned 160, op 236 chrome pinned 48, op 248 chrome
//     pinned 48, op 265 chrome pinned 0 (partition 0+48==48),
//     op 280 chrome pinned 64;""",
"""//   - idx 0 adopted not-failed nat 20x10 dec 5x8 (img 7) ->
//     op 282 page 800 at once, op 267 pinned 800, op 241
//     pinned 0, op 249 pinned 800 (partition 800+0==800),
//     op 281 pinned 160 (charge separation), op 280 pinned
//     800 (gate-swap overlap), op 254 pinned 800;
//   - idx 1 failed nat 5x5 dec 3x7 (img 9) -> op 282 page 900
//     (800+100: the failed record weighs here in full), op 267
//     pinned 800, op 241 pinned 100, op 249 pinned 900
//     (partition 800+100==900), op 281 pinned 244, op 280
//     pinned 900, op 254 pinned 900;
//   - img0 restamp on the failed record: op 282 836 (800+36:
//     the img_id-0 record's natural bytes weigh here in full;
//     op241 36, op242 0 — the pinned img_id separation,
//     partition 800+36==836 against op 244/op 249 at 800/836,
//     op 281 at 184 there, op 280 at 836 there); nat-zero
//     restamps drop the failed record here by the nat gate
//     (800 still from idx 0 alone; op241 falls to 0 — the nat
//     separation, inverse of batch159; op281 holds at 244);
//     dec-zero restamps move op 282 nothing (900 still in
//     full — NO dec term; op280/op281 fall on their dec gates
//     beside it — the dec separation, inverse of batch159);
//   - idx 0 restamped failed -> op 282 page 900 still (the
//     failed toggle moves nothing here: idx 0 failed at
//     natural dims still weighs its 800 beside idx 1 behind
//     dec_h 0 still counted here by the nat gate), op 267
//     pinned 0, op 241 pinned 900, op 249 pinned 900 (partition
//     0+900==900; op 280 pinned 800, op 281 pinned 160 — the
//     gate separations);
//   - chrome failed nat 4x4 dec 2x6 -> op 282 chrome 64,
//     page pinned 900, op 241 chrome pinned 64, op 249 chrome
//     pinned 64, op 267 chrome pinned 0 (partition 0+64==64),
//     op 281 chrome pinned 48, op 280 chrome pinned 64;""")
# fixture comment probe ref + fresh-core comment (lines ~505-526 area, still batch159 text)
rep("raw/probe-batch159.c", "raw/probe-batch160.c")
rep("fresh cores page 1382", "fresh cores page 1376")
p.write_text(s)
print("header done; op281 remaining:", s.count("op 281"), "op282:", s.count("op 282"))
