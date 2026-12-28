#!/usr/bin/env python3
"""Batch160 implementation: lifecycle fn + hokka dispatch op282.
Placement: lifecycle fn after total_decoded_decoded_image_bytes;
dispatch after op281, before fallthrough 0."""
import pathlib

life = pathlib.Path("core/lifecycle.goose")
s = life.read_text()
anchor = """fn total_decoded_decoded_image_bytes(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.dec_w != 0 && im.dec_h != 0 {
            b += ((im.dec_w as u64) * (im.dec_h as u64)) * 4;
        }
    }
    b
}
"""
assert s.count(anchor) == 1
new_fn = anchor + """// TOTAL natural-gated NATURAL image BYTES (RGBA8 per natural
// pixel): the sum of nat_w*nat_h*4 over every record whose
// natural dims are BOTH nonzero (`nat_w != 0` AND `nat_h != 0`,
// the words the per-record reads report ops 113/114) — NO
// failed term, NO img_id term, NO dec-nonzero terms — the
// ungated twin of `unfailed_natural_natural_image_bytes`
// op 267 and `failed_natural_natural_image_bytes` op 241 on
// the same gate, exactly as `total_natural_image_bytes`
// op 249 stands as the ungated parent inside the ungated
// family; this sum is the ungated parent of ops 241/249/267,
// the natural-charge twin of `total_both_natural_image_bytes`
// op 254's gate-swap and `total_decoded_natural_image_bytes`
// op 280 (batch 158) on the swapped gate, and the
// natural-gated twin of `total_decoded_decoded_image_bytes`
// op 281 (batch 159) on the swapped gate (batch 160, #206).
// The failed-word separation from op 267 (once any record
// stands failed at natural dims, op 267 falls to 800 total
// while this sum stands at 900; with the adopted record
// restamped failed op 267 stands at 0 while this sum stands
// at 900 — the failed toggle moves op 267 and leaves this
// sum untouched); the partition separation from ops
// 267/241 (this sum resolves op 267 + op 241 == op 282 on
// EVERY stamp — pinned 800+0==800 with the adopted record,
// 800+100==900 with one record failed at nat 5x5 dec 3x7 img
// 9, 800+36==836 at img_id 0 — the partition HOLDS at the
// img_id-0 stamp against op 242 at 800, the pinned img_id
// separation arriving from the ungated side: the img_id-0
// failed record weighs its 36 natural bytes here and under
// op 241 alone while standing 0 under the img_id-gated twin
// op 242, beside op 274 + op 242 == 800 == op 244 and
// op 280 == op 264 + op 235 == 836 == op 249 partitioning at
// their parents at the same stamps — 800+0==800 at nat_w 0
// and nat_h 0 (the nat gate drops the nat-zero failed record
// here and in both split twins alike: this sum falls to 800,
// op 241 falls to 0, op 242 holds at 800 with the adopted
// record's charge — the nat separation, inverse of batch159
// where no nat term gated op 281 and the nat-zero record
// weighed its decoded bytes in full beside op 280 at 800) —
// 800+100==900 at dec_w 0 and dec_h 0 (NO dec term gates this
// sum: the dec-zero failed record weighs its 100 natural
// bytes here in full beside op 280 falling to 800 on its dec
// gate and op 281 falling to 160 on its dec gate — the dec
// separation, inverse of batch159) — 0+900==900 with idx 0
// restamped failed (idx 0 failed at natural dims still weighs
// here in full beside idx 1 behind dec_h 0 still counted here
// by the nat gate) — and 0+64==64 in chrome); the adopted
// separation from op 249 (the adopted idx 0 weighs the same
// 800 here at once — pinned overlap; a record behind nat_w 0
// charges a zero natural term under op 249 while falling
// here — the nat-gate separation); the img_id separation
// from op 242 (identical figures on every stamp where every
// nat-gated record carries an img_id — separated structurally
// by the img_id term there against the ungated gate here, and
// pinned apart at the img_id-0 stamp: op 242 falls to 800
// while this sum holds at 836); the both-dims twin overlap
// with op 254 (identical figures on every stamp where the
// records stand at both dims — separated structurally by the
// dec terms there against the nat terms here, and pinned
// apart at the dec-zero stamps: op 254 falls to 800 while
// this sum holds at 900); the gate twin overlap with op 280
// (identical figures on every stamp where the records stand
// at decoded dims — separated structurally by the dec terms
// there against the nat terms here, and pinned apart at the
// dec-zero stamps: op 280 falls to 800 while this sum holds
// at 900; and at the nat-zero stamps: op 280 charges its
// zero natural term at 800 while this sum falls to 800 by the
// gate — separated jointly, never by a figure alone here);
// the count/charge separation from op 252 (the same stamps
// count 2 there while weighing 900 here); the charge
// separation from op 281's decoded twin (the idx 0 stamp
// weighs 800 here while weighing 160 there). This sum and
// ops 267/241 partition the natural-gated natural-byte total
// against the ungated parent itself — pinned equality of the
// partition on every stamp.
fn total_natural_natural_image_bytes(eng: Engine&) -> u64 {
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
s = s.replace(anchor, new_fn)
life.write_text(s)
print("lifecycle: total_natural_natural_image_bytes added")

hok = pathlib.Path("core/hokka.goose")
h = hok.read_text()
old_tail = """    if op == 281 { return total_decoded_decoded_image_bytes(eng); }
    0
}
"""
assert h.count(old_tail) == 1
new_tail = """    if op == 281 { return total_decoded_decoded_image_bytes(eng); }
    // Batch 160 (#206): the per-document TOTAL natural-gated
    // NATURAL image BYTES, keyed by nothing (arg1/arg2/
    // arg_bytes unused — the op-92/op-190 precedent). Op 282
    // answers the sum of nat_w*nat_h*4 over records with
    // natural dims both nonzero (NO failed term, NO img_id
    // term, NO dec-nonzero terms): the ungated twin of
    // `unfailed_natural_natural_image_bytes` op 267 and
    // `failed_natural_natural_image_bytes` op 241 on the
    // same gate — the ungated parent of ops 241/249/267,
    // exactly as `total_natural_image_bytes` op 249 stands as
    // the ungated parent inside the ungated family; this sum
    // is the natural-gated twin of batch 159's
    // `total_decoded_decoded_image_bytes` op 281 on the
    // swapped gate and the gate-swap twin of batch 158's
    // `total_decoded_natural_image_bytes` op 280.
    // Until op 282 a host auditing image adoption could weigh
    // the unfailed records at natural dims at natural dims
    // (op 267 — the unfailed twin: the same stamps weigh 800
    // there while weighing 900 here once a failed record
    // stands at natural dims), weigh the failed records at
    // natural dims at natural dims (op 241 — the failed twin:
    // the same stamps weigh 100 there while weighing 900
    // here), weigh every with-img_id record at natural dims
    // at natural dims (op 242 — the img_id-gated twin:
    // identical figures here wherever every natural-gated
    // record carries an img_id, separated at the img_id-0
    // stamp where op 242 falls to 800 while this sum holds
    // at 836), weigh every record at natural dims with no
    // gate at all (op 249 — the ungated parent: a record
    // behind nat_w 0 charges a zero natural term there while
    // falling here), weigh every record at both dims at
    // natural dims (op 254 — additionally demanding decoded
    // dims: a record at dec_w 0 falls there while weighing
    // here), weigh the records at decoded dims at natural
    // dims ungated (op 280 — the decoded-gated twin: the same
    // stamps weigh 800 there while weighing 900 here at
    // dec-zero), weigh the records at decoded dims at decoded
    // dims ungated (op 281 — the decoded-charge twin: the
    // same stamps weigh 160 there while weighing 800 here),
    // and count the records at natural dims (op 252) yet
    // never how many NATURAL bytes the records at natural
    // dims weigh with no other term, because op 267 drops
    // the failed records, op 241 drops the unfailed records,
    // op 242 demands an img_id, op 249 asks for no natural
    // dims, and op 252 counts records instead of weighing them.
    // The read is PURE (never a decode, restamp, format, or
    // dirty stamp — op 282 sums records at natural dims
    // weighing natural bytes exactly as the nat dims words
    // ops 113/114 report per record; values probe-verified,
    // probe-batch160.c/.log op 241/op 249 pins): a fresh
    // record at zero natural dims weighs zero here while
    // op 249 weighs it at once at natural dims (the nat-gate
    // separation pinned below), a failed record at natural
    // dims weighs here in full while op 267 drops it (the
    // failed-word separation pinned below), and an adopted
    // not-failed record at natural dims weighs here at once
    // (pinned overlap with op 242's first 800).
    // Lifecycle (probe-verified): a fresh load weighs zero
    // everywhere (img_id/nat/dec all 0, failed 0 — page 0,
    // chrome 0, while op 256 stands at 2/1); a routed
    // `hokka_image_set_meta_decoded` stamp (image op 4) moves
    // op 282 in the stamped document only (page idx 0 adopted
    // not-failed nat 20x10 dec 5x8 img 7: 800 at once with
    // op 267 pinned 800, op 241 pinned 0 and op 249 pinned
    // 800 — the partition 800+0==800, op 280 pinned 800,
    // op 281 pinned 160; idx 1 failed nat 5x5 dec 3x7 img 9:
    // 900 (800+100, the failed record weighing here in full)
    // with op 267 pinned 800, op 241 pinned 100 and op 249
    // pinned 900 — the partition 800+100==900, op 280 pinned
    // 900, op 281 pinned 244; restamp failed img 0 nat 9x1
    // dec 2x3: 836 (800+36) with op 241 pinned 36 and op 242
    // pinned 800 — the partition HOLDS at img_id 0 against
    // the img_id-gated twin, the pinned img_id separation,
    // op 281 pinned 184 and op 280 pinned 836 there;
    // restamps at nat 0x5 / nat 5x0 on the failed record: 800
    // still each (the nat gate drops the failed record here;
    // idx 0 alone weighs 800 — op 241 pinned 0, op 242 holding
    // at 800, op 281 holding at 244 there — the nat
    // separation, inverse of batch159); restamps at dec 0x9 /
    // dec 3x0 on the failed record: 900 still each in full
    // (NO dec term gates this sum: the dec-zero failed record
    // weighs its 100 natural bytes here beside op 280 falling
    // to 800 and op 281 falling to 160 on their dec gates —
    // the dec separation, inverse of batch159); idx 0 restamp
    // failed: 900 still (the failed toggle moves nothing
    // here: idx 0 failed at natural dims still weighs its 800
    // beside idx 1 behind dec_h 0 still counted here by the
    // nat gate) with op 267 pinned 0, op 241 pinned 900 and
    // op 249 pinned 900 — the partition 0+900==900, op 280
    // pinned 800, op 281 pinned 160; chrome failed nat 4x4
    // dec 2x6: 64 with op 241 pinned 64, op 249 pinned 64 and
    // op 267 pinned 0 (partition 0+64==64), op 281 pinned 48,
    // op 280 pinned 64; out-of-range stamps move nothing);
    // `dom_reset` clears `images` outright, so a closed
    // document answers gated 0 and only an explicit reload
    // restamps fresh records in that document (back to the
    // zero sum while op 256 returns to 2, chrome still
    // weighing its failed record's 64 here — NO failed term,
    // op 281 pinned 48 and op 280 pinned 64 there).
    // Ops 0-281 keep exact semantics (ops
    // 226/227/228/229/230/231/235/236/239/240/241/242/243/244/245/247/248/249/250/251/253/254/255/256/257/258/259/260/261/262/263/264/265/266/267/268/269/270/271/272/273/274/275/276/277/278/279/280/281
    // keep their gates — pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 282 { return total_natural_natural_image_bytes(eng); }
    0
}
"""
h = h.replace(old_tail, new_tail)
hok.write_text(h)
print("hokka: op282 dispatch added")
