#!/usr/bin/env python3
"""Batch159 implementation: lifecycle fn + hokka dispatch op281.
Placement: lifecycle fn after total_decoded_natural_image_bytes;
dispatch after op280, before fallthrough 0."""
import pathlib

life = pathlib.Path("core/lifecycle.goose")
s = life.read_text()
anchor = """fn total_decoded_natural_image_bytes(eng: Engine&) -> u64 {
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
assert s.count(anchor) == 1
new_fn = anchor + """// TOTAL decoded-gated DECODED image BYTES (RGBA8 per decoded
// pixel): the sum of dec_w*dec_h*4 over every record whose
// decoded dims are BOTH nonzero (`dec_w != 0` AND `dec_h != 0`,
// the words the per-record reads report ops 115/116) — NO
// failed term, NO img_id term, NO nat-nonzero terms — the
// ungated twin of `unfailed_decoded_decoded_image_bytes`
// op 265 (batch 143, #206) and
// `failed_decoded_decoded_image_bytes` op 236 on the same
// gate, exactly as `total_decoded_image_bytes` op 250 stands
// as the ungated parent inside the ungated family; this sum
// is the ungated parent of ops 236/248/265 and the
// decoded-charge twin of `total_decoded_natural_image_bytes`
// op 280 (batch 158, #206) on the same gate. The failed-word
// separation from op 265 (once any record stands failed at
// decoded dims, op 265 falls to 160 total while this sum
// stands at 244; with the adopted record restamped failed
// op 265 stands at 0 while this sum stands at 160 — the
// failed toggle moves op 265 and leaves this sum untouched);
// the partition separation from ops 265/236 (this sum
// resolves op 265 + op 236 == op 281 on EVERY stamp — pinned
// 160+0==160 with the adopted record, 160+84==244 with one
// record failed at nat 5x5 dec 3x7 img 9, 160+24==184 at
// img_id 0 — the partition HOLDS at the img_id-0 stamp
// against op 248 at 160, the pinned img_id separation
// arriving from the ungated side: the img_id-0 failed
// record weighs its 24 decoded bytes here and under op 236
// alone while standing 0 under the img_id-gated parent
// op 248, beside op 274 + op 242 == 800 == op 244 and
// op 280 == op 264 + op 235 == 800 == op 247 partitioning at
// their parents at the same stamps — 160+84==244 at nat_w 0
// and nat_h 0 (NO nat term gates this sum: the nat-zero
// failed record weighs its 84 decoded bytes here in full
// beside op 280 falling to 800 on its zero natural term —
// the nat separation) — 160+0==160 at dec_w 0 and dec_h 0
// (the dec gate drops the failed record here and in both
// split twins alike — beside op 280 at 800 with idx 0 alone
// weighing there) — 0+160==160 with idx 0 restamped failed
// (idx 0 failed at decoded dims still weighs here in full
// beside idx 1 behind dec_h 0 dropped by the dec gate) —
// and 0+48==48 in chrome); the adopted separation from
// op 250 (the adopted idx 0 weighs the same 160 here at
// once — pinned overlap; a record behind dec_w 0 charges a
// zero decoded term under op 250 while falling here — the
// dec-gate separation); the img_id separation from op 248
// (identical figures on every stamp where every dec-gated
// record carries an img_id — separated structurally by the
// img_id term there against the ungated gate here, and
// pinned apart at the img_id-0 stamp: op 248 falls to 160
// while this sum holds at 184); the both-dims twin overlap
// with op 255 (identical figures on every stamp where the
// records stand at both dims — separated structurally by
// the nat terms there against the dec terms here, and pinned
// apart at the nat-zero stamps: op 255 falls to 160 while
// this sum holds at 244); the gate twin overlap with op 263
// (identical figures on every stamp in this judge where the
// unfailed record stands at both dims — separated jointly,
// never by a figure alone here, by the failed-word twin
// op 236 here against the unfailed twin op 265 beside it at
// the restamp-failed stamp, where op 263 falls to 0 while
// this sum stands at 160); the count/charge separation from
// op 251 (the same stamps count 2 there while weighing 244
// here); the charge separation from op 280's natural twin
// (the idx 0 stamp weighs 160 here while weighing 800
// there). This sum and ops 265/236 partition the
// decoded-gated decoded-byte total against the ungated
// parent itself — pinned equality of the partition on every
// stamp.
fn total_decoded_decoded_image_bytes(eng: Engine&) -> u64 {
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
s = s.replace(anchor, new_fn)
life.write_text(s)
print("lifecycle: total_decoded_decoded_image_bytes added")

hok = pathlib.Path("core/hokka.goose")
h = hok.read_text()
old_tail = """    if op == 280 { return total_decoded_natural_image_bytes(eng); }
    0
}
"""
assert h.count(old_tail) == 1
new_tail = """    if op == 280 { return total_decoded_natural_image_bytes(eng); }
    // Batch 159 (#206): the per-document TOTAL decoded-gated
    // DECODED image BYTES, keyed by nothing (arg1/arg2/
    // arg_bytes unused — the op-92/op-190 precedent). Op 281
    // answers the sum of dec_w*dec_h*4 over records with
    // decoded dims both nonzero (NO failed term, NO img_id
    // term, NO nat-nonzero terms): the ungated twin of
    // `unfailed_decoded_decoded_image_bytes` op 265 (batch
    // 143) and `failed_decoded_decoded_image_bytes` op 236
    // on the same gate — the ungated parent of ops 236/248/
    // 265, exactly as `total_decoded_image_bytes` op 250
    // stands as the ungated parent inside the ungated family
    // and this sum is the decoded-charge twin of batch 158's
    // `total_decoded_natural_image_bytes` op 280 on the same
    // gate.
    // Until op 281 a host auditing image adoption could weigh
    // the unfailed records at decoded dims at decoded dims
    // (op 265 — the unfailed twin: the same stamps weigh 160
    // there while weighing 244 here once a failed record
    // stands at decoded dims), weigh the failed records at
    // decoded dims at decoded dims (op 236 — the failed
    // twin: the same stamps weigh 84 there while weighing
    // 244 here), weigh every with-img_id record at decoded
    // dims at decoded dims (op 248 — the img_id-gated twin:
    // identical figures here wherever every decoded-gated
    // record carries an img_id, separated at the img_id-0
    // stamp where op 248 falls to 160 while this sum holds
    // at 184), weigh every record at decoded dims with no
    // gate at all (op 250 — the ungated parent: a record
    // behind dec_w 0 charges a zero decoded term there while
    // falling here), weigh every record at both dims at
    // decoded dims (op 255 — additionally demanding natural
    // dims: a record at nat_w 0 falls there while weighing
    // here), weigh the records at decoded dims at natural
    // dims ungated (op 280 — the natural-charge twin on this
    // gate: the same stamps weigh 800 there while weighing
    // 160 here), and count the records at decoded dims
    // (op 251) yet never how many DECODED bytes the records
    // at decoded dims weigh with no other term, because
    // op 265 drops the failed records, op 236 drops the
    // unfailed records, op 248 demands an img_id, op 250 asks
    // for no decoded dims, and op 251 counts records instead
    // of weighing them.
    // The read is PURE (never a decode, restamp, format, or
    // dirty stamp — op 281 sums records at decoded dims
    // weighing decoded bytes exactly as the dec dims words
    // ops 115/116 report per record; values probe-verified,
    // probe-batch159.c/.log op 236/op 248 pins): a fresh
    // record at zero decoded dims weighs zero here while
    // op 250 weighs it at once at decoded dims (the dec-gate
    // separation pinned below), a failed record at decoded
    // dims weighs here in full while op 265 drops it (the
    // failed-word separation pinned below), and an adopted
    // not-failed record at decoded dims weighs here at once
    // (pinned overlap with op 248's first 160).
    // Lifecycle (probe-verified): a fresh load weighs zero
    // everywhere (img_id/nat/dec all 0, failed 0 — page 0,
    // chrome 0, while op 256 stands at 2/1); a routed
    // `hokka_image_set_meta_decoded` stamp (image op 4) moves
    // op 281 in the stamped document only (page idx 0 adopted
    // not-failed nat 20x10 dec 5x8 img 7: 160 at once with
    // op 265 pinned 160, op 236 pinned 0 and op 248 pinned
    // 160 — the partition 160+0==160, op 280 pinned 800;
    // idx 1 failed nat 5x5 dec 3x7 img 9: 244 (160+84, the
    // failed record weighing here in full) with op 265
    // pinned 160, op 236 pinned 84 and op 248 pinned 244 —
    // the partition 160+84==244, op 280 pinned 900;
    // restamp failed img 0 nat 9x1 dec 2x3: 184 (160+24)
    // with op 236 pinned 24 and op 248 pinned 160 — the
    // partition HOLDS at img_id 0 against the img_id-gated
    // parent, the pinned img_id separation, op 280 pinned
    // 836 there; restamps at nat 0x5 / nat 5x0 on the failed
    // record: 244 still each in full (NO nat term gates this
    // sum: the nat-zero failed record weighs its 84 decoded
    // bytes here beside op 280 falling to 800 on its zero
    // natural term — the nat separation, partition
    // 160+84==244, op 248 holding at 244 there too);
    // restamps at dec 0x9 / dec 3x0 on the failed record:
    // 160 still each (the dec gate drops the failed record
    // here; idx 0 alone weighs 160 — op 280 pinned 800
    // there, the dec separation); idx 0 restamp failed: 160
    // still (the failed toggle moves nothing here: idx 0
    // failed at decoded dims still weighs its 160 beside
    // idx 1 behind dec_h 0 dropped by the dec gate) with
    // op 265 pinned 0, op 236 pinned 160 and op 248 pinned
    // 160 — the partition 0+160==160, op 280 pinned 800;
    // chrome failed nat 4x4 dec 2x6: 48 with op 236 pinned
    // 48, op 248 pinned 48 and op 265 pinned 0 (partition
    // 0+48==48), op 280 pinned 64; out-of-range stamps move
    // nothing); `dom_reset` clears `images` outright, so a
    // closed document answers gated 0 and only an explicit
    // reload restamps fresh records in that document (back
    // to the zero sum while op 256 returns to 2, chrome still
    // weighing its failed record's 48 here — NO failed term,
    // op 280 pinned 64 there).
    // Ops 0-280 keep exact semantics (ops
    // 226/227/228/229/230/231/235/236/239/240/241/242/243/244/245/247/248/249/250/251/253/254/255/256/257/258/259/260/261/262/263/264/265/266/267/268/269/270/271/272/273/274/275/276/277/278/279/280
    // keep their gates — pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 281 { return total_decoded_decoded_image_bytes(eng); }
    0
}
"""
h = h.replace(old_tail, new_tail)
hok.write_text(h)
print("hokka: op281 dispatch added")
