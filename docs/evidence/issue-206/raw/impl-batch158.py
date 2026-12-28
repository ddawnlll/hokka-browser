#!/usr/bin/env python3
"""Batch158 implementation: lifecycle fn + hokka dispatch op280.
Placement: lifecycle fn after unfailed_id_natural_image_count
(append at end of image family, before tab_gpu_bytes_total);
dispatch after op279, before fallthrough 0."""
import pathlib

life = pathlib.Path("core/lifecycle.goose")
s = life.read_text()
anchor = """fn unfailed_id_natural_image_count(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.failed == 0 && im.img_id != 0 && im.nat_w != 0 && im.nat_h != 0 {
            b += 1;
        }
    }
    b
}
"""
assert s.count(anchor) == 1
new_fn = anchor + """// TOTAL decoded-gated NATURAL image BYTES (RGBA8 per natural
// pixel): the sum of nat_w*nat_h*4 over every record whose
// decoded dims are BOTH nonzero (`dec_w != 0` AND `dec_h != 0`,
// the words the per-record reads report ops 115/116) — NO failed
// term, NO img_id term, NO nat-nonzero terms — the ungated twin
// of `unfailed_decoded_natural_image_bytes` op 264 (batch 142,
// #206) and `failed_decoded_natural_image_bytes` op 235 on the
// same gate, exactly as `total_natural_image_bytes` op 249
// stands as the ungated parent inside the ungated family; this
// sum is the ungated parent of ops 235/247/264 and the
// decoded-gated natural-charge twin of the ungated family —
// arriving as the decoded-gated natural-bytes twin of the
// ungated totals (batch 158, #206). The failed-word separation
// from op 264 (once any record stands failed at decoded dims,
// op 264 falls to 800 total while this sum stands at 900; with
// the adopted record restamped failed op 264 stands at 0 while
// this sum stands at 800 — the failed toggle moves op 264 and
// leaves this sum untouched); the partition separation from
// ops 264/235 (this sum resolves op 264 + op 235 == op 280 on
// EVERY stamp — pinned 800+0==800 with the adopted record,
// 800+100==900 with one record failed at nat 5x5 dec 3x7 img
// 9, 800+36==836 at img_id 0 — the partition HOLDS at the
// img_id-0 stamp against op 247 at 800, the pinned img_id
// separation arriving from the ungated side: the img_id-0
// failed record weighs its 36 natural bytes here and under
// op 235 alone while standing 0 under the img_id-gated parent
// op 247, beside op 274 + op 242 == 800 == op 244 and op 275 +
// op 228 == 800 == op 230 partitioning at their parents at the
// same stamps — 800+0==800 at nat_w 0 and nat_h 0 (the
// nat-zero charge falls on ALL THREE alike as a zero term:
// op 235 falls to 0 and this sum falls to 800 while op 247
// HOLDS at 800 with the adopted record's charge — NO denial
// here, unlike batch144 op 266 + op 237 against op 250 where
// the nat-zero failed record's 84 decoded bytes weighed under
// the parent alone) — 800+0==800 at dec_w 0 and dec_h 0 (the
// dec gate drops the failed record here and in both split
// twins alike — beside op 276 + op 229 == 160 == op 231 at
// 160, the failed record still charging its natural bytes
// under op 249/op 242/op 244 there) — 0+800==800 with idx 0
// restamped failed (idx 0 failed at decoded dims still weighs
// here in full beside idx 1 behind dec_h 0 dropped by the dec
// gate) — and 0+64==64 in chrome); the adopted separation
// from op 249 (the adopted idx 0 weighs the same 800 here at
// once — pinned overlap; a record behind dec_w 0 still weighs
// its 100 natural bytes under op 249 while falling here — the
// dec-gate separation); the img_id separation from op 247
// (identical figures on every stamp where every dec-gated
// record carries an img_id — separated structurally by the
// img_id term there against the ungated gate here, and pinned
// apart at the img_id-0 stamp: op 247 falls to 800 while this
// sum holds at 836); the both-dims twin overlap with op 254
// (identical figures on every stamp where the records stand
// at both dims — separated structurally by the nat terms there
// against the dec terms here); the gate twin overlap with
// op 262 (identical figures on every stamp in this judge where
// the unfailed record stands at both dims — separated
// jointly, never by a figure alone here, by the failed-word
// twin op 235 here against the unfailed twin op 264 beside it
// at the restamp-failed stamp, where op 262 falls to 0 while
// this sum stands at 800); the count/charge separation from
// op 251 (the same stamps count 2 there while weighing 900
// here); the charge separation from op 250's decoded twin
// (the idx 0 stamp weighs 800 here while weighing 160 there).
// This sum and ops 264/235 partition the decoded-gated
// natural-byte total against the ungated parent itself —
// pinned equality of the partition on every stamp.
fn total_decoded_natural_image_bytes(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.dec_w != 0 && im.dec_h != 0 {
            b += ((im.nat_w as u64) * (im.nat_h as u64)) * 4;
        }
    }
    b
}
"""
s = s.replace(anchor, new_fn)
life.write_text(s)
print("lifecycle: total_decoded_natural_image_bytes added")

hok = pathlib.Path("core/hokka.goose")
h = hok.read_text()
old_tail = """    if op == 279 { return unfailed_id_natural_image_count(eng); }
    0
}
"""
assert h.count(old_tail) == 1
new_tail = """    if op == 279 { return unfailed_id_natural_image_count(eng); }
    // Batch 158 (#206): the per-document TOTAL decoded-gated
    // NATURAL image BYTES, keyed by nothing (arg1/arg2/arg_bytes
    // unused — the op-92/op-190 precedent). Op 280 answers the
    // sum of nat_w*nat_h*4 over records with decoded dims both
    // nonzero (NO failed term, NO img_id term, NO nat-nonzero
    // terms): the ungated twin of
    // `unfailed_decoded_natural_image_bytes` op 264 (batch 142)
    // and `failed_decoded_natural_image_bytes` op 235 on the
    // same gate — the ungated parent of ops 235/247/264,
    // exactly as `total_natural_image_bytes` op 249 stands as
    // the ungated parent inside the ungated family and this sum
    // twins op 264 on the failed word by dropping it.
    // Until op 280 a host auditing image adoption could weigh
    // the unfailed records at decoded dims at natural dims
    // (op 264 — the unfailed twin: the same stamps weigh 800
    // there while weighing 900 here once a failed record stands
    // at decoded dims), weigh the failed records at decoded
    // dims at natural dims (op 235 — the failed twin: the same
    // stamps weigh 100 there while weighing 900 here), weigh
    // every with-img_id record at decoded dims at natural dims
    // (op 247 — the img_id-gated twin: identical figures here
    // wherever every decoded-gated record carries an img_id,
    // separated at the img_id-0 stamp where op 247 falls to 800
    // while this sum holds at 836), weigh every record at
    // natural dims with no gate at all (op 249 — the ungated
    // parent: a record behind dec_w 0 still weighs its 100
    // natural bytes there while falling here), weigh every
    // record at both dims at natural dims (op 254 — additionally
    // demanding natural dims: a record at nat_w 0 charges a
    // zero term in both, separated structurally by the dec
    // terms here), and count the records at decoded dims
    // (op 251 — the count twin) yet never how many NATURAL
    // bytes the records at decoded dims weigh with no other
    // term, because op 264 drops the failed records, op 235
    // drops the unfailed records, op 247 demands an img_id,
    // op 249 asks for no decoded dims, and op 251 counts
    // records instead of weighing them.
    // The read is PURE (never a decode, restamp, format, or
    // dirty stamp — op 280 sums records at decoded dims weighing
    // natural bytes exactly as the nat dims words ops 113/114
    // and the dec dims words ops 115/116 report per record;
    // values probe-verified, probe-batch158.c/.log op 235/op
    // 247 pins): a fresh record at zero decoded dims weighs
    // zero here while op 249 weighs it at once at natural dims
    // (the dec-gate separation pinned below), a failed record
    // at decoded dims weighs here in full while op 264 drops
    // it (the failed-word separation pinned below), and an
    // adopted not-failed record at decoded dims weighs here at
    // once (pinned overlap with op 247's first 800).
    // Lifecycle (probe-verified): a fresh load weighs zero
    // everywhere (img_id/nat/dec all 0, failed 0 — page 0,
    // chrome 0, while op 256 stands at 2/1); a routed
    // `hokka_image_set_meta_decoded` stamp (image op 4) moves
    // op 280 in the stamped document only (page idx 0 adopted
    // not-failed nat 20x10 dec 5x8 img 7: 800 at once with
    // op 264 pinned 800, op 235 pinned 0 and op 247 pinned 800
    // — the partition 800+0==800; idx 1 failed nat 5x5 dec 3x7
    // img 9: 900 (800+100, the failed record weighing here in
    // full) with op 264 pinned 800, op 235 pinned 100 and
    // op 247 pinned 900 — the partition 800+100==900;
    // restamp failed img 0 nat 9x1 dec 2x3: 836 (800+36) with
    // op 235 pinned 36 and op 247 pinned 800 — the partition
    // HOLDS at img_id 0 against the img_id-gated parent, the
    // pinned img_id separation; restamps at nat 0x5 / nat 5x0
    // on the failed record: 800 still each (zero natural terms,
    // partition 800+0==800, op 247 holding at 800 — NO denial,
    // unlike batch144 op 266 on its decoded-charge parent);
    // restamps at dec 0x9 / dec 3x0 on the failed record: 800
    // still each (the dec gate drops the failed record here;
    // idx 0 alone weighs 800 — beside op 249 at 900 where the
    // record still weighs its 100 natural bytes ungated, the
    // dec separation); idx 0 restamp failed: 800 still (the
    // failed toggle moves nothing here: idx 0 failed at decoded
    // dims still weighs its 800 beside idx 1 behind dec_h 0
    // dropped by the dec gate) with op 264 pinned 0, op 235
    // pinned 800 and op 247 pinned 800 — the partition
    // 0+800==800; chrome failed nat 4x4 dec 2x6: 64 with
    // op 235 pinned 64, op 247 pinned 64 and op 264 pinned 0
    // (partition 0+64==64); out-of-range stamps move nothing);
    // `dom_reset` clears `images` outright, so a closed
    // document answers gated 0 and only an explicit reload
    // restamps fresh records in that document (back to the
    // zero sum while op 256 returns to 2, chrome still
    // weighing its failed record's 64 here — NO failed term).
    // Ops 0-279 keep exact semantics (ops
    // 226/227/228/229/230/231/235/236/239/240/241/242/243/244/245/247/248/249/250/251/253/254/255/256/257/258/259/260/261/262/263/264/265/266/267/268/269/270/271/272/273/274/275/276/277/278/279
    // keep their gates — pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 280 { return total_decoded_natural_image_bytes(eng); }
    0
}
"""
h = h.replace(old_tail, new_tail)
hok.write_text(h)
print("hokka: op280 dispatch added")
