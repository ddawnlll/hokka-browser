#!/usr/bin/env python3
"""Batch161 implementation: lifecycle fn + hokka dispatch op283.
Placement: lifecycle fn after total_natural_natural_image_bytes;
dispatch after op282, before fallthrough 0."""
import pathlib

life = pathlib.Path("core/lifecycle.goose")
s = life.read_text()
anchor = """fn total_natural_natural_image_bytes(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.nat_w != 0 && im.nat_h != 0 {
            b += ((im.nat_w as u64) * (im.nat_h as u64)) * 4;
        }
    }
    b
}
"""
assert s.count(anchor) == 1
new_fn = anchor + """// TOTAL natural-gated DECODED image BYTES (RGBA8 per decoded
// pixel): the sum of dec_w*dec_h*4 over every record whose
// natural dims are BOTH nonzero (`nat_w != 0` AND `nat_h != 0`,
// the words the per-record reads report ops 113/114) — NO
// failed term, NO img_id term, NO dec-nonzero terms — the
// ungated twin of `unfailed_natural_decoded_image_bytes`
// op 266 and `failed_natural_decoded_image_bytes` op 237 on
// the same gate, exactly as `total_decoded_image_bytes`
// op 250 stands as the ungated decoded parent inside the
// ungated family; this sum is the ungated parent of ops
// 237/250/266, the decoded-charge twin of
// `total_natural_natural_image_bytes` op 282 (batch 160) on
// the same gate and the gate-swap twin of
// `total_decoded_decoded_image_bytes` op 281 (batch 159)
// (batch 161, #206).
// The failed-word separation from op 266 (once any record
// stands failed at natural dims, op 266 falls to 160 total
// while this sum stands at 244; with the adopted record
// restamped failed op 266 stands at 0 while this sum stands
// at 160 — the failed toggle moves op 266 and leaves this
// sum untouched); the partition separation from ops
// 266/237 (this sum resolves op 266 + op 237 == op 283 on
// EVERY stamp — pinned 160+0==160 with the adopted record,
// 160+84==244 with one record failed at nat 5x5 dec 3x7 img
// 9, 160+24==184 at img_id 0 — the partition HOLDS at the
// img_id-0 stamp against op 240 at 160, the pinned img_id
// separation arriving from the ungated side: the img_id-0
// failed record weighs its 24 decoded bytes here and under
// op 237 alone while standing 0 under the img_id-gated twin
// op 240, beside op 274 + op 242 == 800 == op 244 and
// op 280 == op 264 + op 235 == 836 == op 249 partitioning at
// their parents at the same stamps — 160+0==160 at nat_w 0
// and nat_h 0 (the nat gate drops the nat-zero failed record
// here and in both split twins alike: this sum falls to 160,
// op 237 falls to 0, op 242 holds at 800 with the adopted
// record's charge — the nat separation, inverse of batch160
// where no nat term gated op 281 and the nat-zero record
// weighed its decoded bytes in full beside op 280 at 800) —
// 160+0==160 at dec_w 0 and dec_h 0 (NO dec-nonzero term
// gates this sum: the dec-zero failed record stands under
// the nat gate here at a zero decoded charge beside op 280
// falling to 800 on its dec gate and op 281 falling to 160
// on its dec gate and op 282 holding at 900 — the dec
// separation, inverse of batch160) — 0+160==160 with idx 0
// restamped failed (idx 0 failed at natural dims still
// weighs its 160 decoded bytes here in full beside idx 1
// behind dec_h 0 still standing under the nat gate here at
// a zero decoded charge) — and 0+48==48 in chrome); the
// adopted separation from op 250 (the adopted idx 0 weighs
// the same 160 here at once — pinned overlap; a record
// behind nat_w 0 still weighs its decoded bytes under op 250
// while falling here — the nat-gate separation); the img_id
// separation from op 240 (identical figures on every stamp
// where every nat-gated record carries an img_id — separated
// structurally by the img_id term there against the ungated
// gate here, and pinned apart at the img_id-0 stamp: op 240
// falls to 160 while this sum holds at 184); the both-dims
// twin overlap with op 255 (identical figures on every stamp
// where the records stand at both dims — separated
// structurally by the dec terms there against the nat terms
// here, and pinned apart at the dec-zero stamps: op 255
// falls to 160 while this sum holds at 160 by its zero term
// — separated jointly, never by a figure alone here);
// the gate twin overlap with op 281 (identical figures on
// every stamp where the records stand at natural dims —
// separated structurally by the nat terms here against the
// dec terms there, and pinned apart at the nat-zero stamps:
// op 281 holds at 244 while this sum falls to 160); the
// count/charge separation from op 252 (the same stamps
// count 2 there while weighing 244 here); the charge
// separation from op 282's natural twin (the idx 0 stamp
// weighs 160 here while weighing 800 there). This sum and
// ops 266/237 partition the natural-gated decoded-byte
// total against the ungated decoded parent op 250 itself —
// pinned equality of the partition on every stamp.
fn total_natural_decoded_image_bytes(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.nat_w != 0 && im.nat_h != 0 {
            b += ((im.dec_w as u64) * (im.dec_h as u64)) * 4;
        }
    }
    b
}
"""
s = s.replace(anchor, new_fn)
life.write_text(s)
print("lifecycle: total_natural_decoded_image_bytes added")

hok = pathlib.Path("core/hokka.goose")
h = hok.read_text()
old_tail = """    if op == 282 { return total_natural_natural_image_bytes(eng); }
    0
}
"""
assert h.count(old_tail) == 1
new_tail = """    if op == 282 { return total_natural_natural_image_bytes(eng); }
    // Batch 161 (#206): the per-document TOTAL natural-gated
    // DECODED image BYTES, keyed by nothing (arg1/arg2/
    // arg_bytes unused — the op-92/op-190 precedent). Op 283
    // answers the sum of dec_w*dec_h*4 over records with
    // natural dims both nonzero (NO failed term, NO img_id
    // term, NO dec-nonzero terms): the ungated twin of
    // `unfailed_natural_decoded_image_bytes` op 266 and
    // `failed_natural_decoded_image_bytes` op 237 on the
    // same gate — the ungated parent of ops 237/250/266,
    // exactly as `total_decoded_image_bytes` op 250 stands
    // as the ungated decoded parent inside the ungated
    // family; this sum is the decoded-charge twin of batch
    // 160's `total_natural_natural_image_bytes` op 282 on
    // the same gate and the gate-swap twin of batch 159's
    // `total_decoded_decoded_image_bytes` op 281.
    // Until op 283 a host auditing image adoption could weigh
    // the unfailed records at natural dims at decoded dims
    // (op 266 — the unfailed twin: the same stamps weigh 160
    // there while weighing 244 here once a failed record
    // stands at natural dims), weigh the failed records at
    // natural dims at decoded dims (op 237 — the failed twin:
    // the same stamps weigh 84 there while weighing 244
    // here), weigh every with-img_id record at natural dims
    // at decoded dims (op 240 — the img_id-gated twin:
    // identical figures here wherever every natural-gated
    // record carries an img_id, separated at the img_id-0
    // stamp where op 240 falls to 160 while this sum holds
    // at 184), weigh every record at decoded dims with no
    // gate at all (op 250 — the ungated decoded parent: a
    // record behind nat_w 0 still weighs its 84 decoded bytes
    // there while falling here), weigh every record at both
    // dims at decoded dims (op 255 — additionally demanding
    // decoded dims: a record at dec_w 0 falls there at a
    // zero charge while standing under the nat gate here),
    // weigh the records at natural dims at natural dims
    // ungated (op 282 — the natural-charge twin: the same
    // stamps weigh 800 there while weighing 160 here), weigh
    // the records at decoded dims at decoded dims ungated
    // (op 281 — the decoded-gated twin: the same stamps weigh
    // 244 there while weighing 160 here at nat-zero), and
    // count the records at natural dims (op 252) yet never
    // how many DECODED bytes the records at natural dims
    // weigh with no other term, because op 266 drops the
    // failed records, op 237 drops the unfailed records,
    // op 240 demands an img_id, op 250 asks for no natural
    // dims, and op 252 counts records instead of weighing them.
    // The read is PURE (never a decode, restamp, format, or
    // dirty stamp — op 283 sums records at natural dims
    // weighing decoded bytes exactly as the dec dims words
    // ops 115/116 report per record; values probe-verified,
    // probe-batch161.c/.log op 237/op 250 pins): a fresh
    // record at zero natural dims weighs zero here while
    // op 250 weighs it at once at decoded dims (the nat-gate
    // separation pinned below), a failed record at natural
    // dims weighs here in full while op 266 drops it (the
    // failed-word separation pinned below), and an adopted
    // not-failed record at natural dims weighs here at once
    // (pinned overlap with op 240's first 160).
    // Lifecycle (probe-verified): a fresh load weighs zero
    // everywhere (img_id/nat/dec all 0, failed 0 — page 0,
    // chrome 0, while op 256 stands at 2/1); a routed
    // `hokka_image_set_meta_decoded` stamp (image op 4) moves
    // op 283 in the stamped document only (page idx 0 adopted
    // not-failed nat 20x10 dec 5x8 img 7: 160 at once with
    // op 266 pinned 160, op 237 pinned 0 and op 250 pinned
    // 160 — the partition 160+0==160, op 282 pinned 800,
    // op 281 pinned 160; idx 1 failed nat 5x5 dec 3x7 img 9:
    // 244 (160+84, the failed record weighing here in full)
    // with op 266 pinned 160, op 237 pinned 84 and op 250
    // pinned 244 — the partition 160+84==244, op 282 pinned
    // 900, op 281 pinned 244; restamp failed img 0 nat 9x1
    // dec 2x3: 184 (160+24) with op 237 pinned 24 and op 240
    // pinned 160 — the partition HOLDS at img_id 0 against
    // the img_id-gated twin, the pinned img_id separation,
    // op 281 pinned 184 and op 282 pinned 836 there;
    // restamps at nat 0x5 / nat 5x0 on the failed record: 160
    // still each (the nat gate drops the failed record here;
    // idx 0 alone weighs 160 — op 237 pinned 0, op 240 holding
    // at 160, op 281 holding at 244 there — the nat
    // separation, inverse of batch160); restamps at dec 0x9 /
    // dec 3x0 on the failed record: 160 still each (NO
    // dec-nonzero term gates this sum: the dec-zero failed
    // record stands under the nat gate here at a zero decoded
    // charge beside op 280 falling to 800 and op 281 falling
    // to 160 on their dec gates and op 282 holding at 900 —
    // the dec separation, inverse of batch160); idx 0 restamp
    // failed: 160 still (the failed toggle moves nothing
    // here: idx 0 failed at natural dims still weighs its 160
    // beside idx 1 behind dec_h 0 still standing under the
    // nat gate here at a zero decoded charge) with op 266
    // pinned 0, op 237 pinned 160 and op 250 pinned 160 — the
    // partition 0+160==160, op 280 pinned 800, op 281 pinned
    // 160, op 282 pinned 900; chrome failed nat 4x4 dec 2x6:
    // 48 with op 237 pinned 48, op 250 pinned 48 and op 266
    // pinned 0 (partition 0+48==48), op 281 pinned 48, op 282
    // pinned 64, op 280 pinned 64; out-of-range stamps move
    // nothing); `dom_reset` clears `images` outright, so a
    // closed document answers gated 0 and only an explicit
    // reload restamps fresh records in that document (back to
    // the zero sum while op 256 returns to 2, chrome still
    // weighing its failed record's 48 here — NO failed term,
    // op 281 pinned 48 and op 282 pinned 64 there).
    // Ops 0-282 keep exact semantics (ops
    // 226/227/228/229/230/231/235/236/237/239/240/241/242/243/244/245/247/248/249/250/251/253/254/255/256/257/258/259/260/261/262/263/264/265/266/267/268/269/270/271/272/273/274/275/276/277/278/279/280/281/282
    // keep their gates — pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 283 { return total_natural_decoded_image_bytes(eng); }
    0
}
"""
h = h.replace(old_tail, new_tail)
hok.write_text(h)
print("hokka: op283 dispatch added")
