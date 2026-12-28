#!/usr/bin/env python3
"""Batch146 impl: add unfailed_id_natural_image_bytes helper (lifecycle,
after unfailed_natural_natural_image_bytes) + op 268 dispatch (hokka,
after op 267 line, before fallthrough 0)."""
import pathlib

lp = pathlib.Path("core/lifecycle.goose")
ls = lp.read_text()
anchor = """fn unfailed_natural_natural_image_bytes(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.failed == 0 && im.nat_w != 0 && im.nat_h != 0 {
            b += ((im.nat_w as u64) * (im.nat_h as u64)) * 4;
        }
    }
    b
}
"""
assert ls.count(anchor) == 1, ls.count(anchor)
helper = anchor + """// UNFAILED img_id-gated NATURAL image BYTES (RGBA8 per natural
// pixel): the sum of nat_w*nat_h*4 over every record whose host
// decode stamp did not fail (`failed == 0`, the word the
// per-record read reports) AND which carries a nonzero `img_id`
// (the identity word the per-record read reports op 112) — NO
// nat-nonzero terms, NO dec-nonzero terms — the
// img_id-gated-natural-bytes twin of `id_natural_image_bytes`
// op 244 on the failed word (batch 146, #206), exactly as
// `failed_id_natural_image_bytes` op 225 charges natural bytes
// on the failed img_id gate and this sum twins op 225 on the
// failed word — the thirteenth complement read in the family,
// arriving as the img_id-gated twin of batch 145's
// natural-gated natural-bytes twin. The complement separation
// from op 244 (once any record stands failed with an img_id,
// op 244 still weighs it at 900 total while this sum stands at
// 800; with the adopted record restamped failed op 244 stands
// at 900 while this sum stands at 0); the partition separation
// from op 225 (this sum resolves op 268 + op 225 == op 244 on
// EVERY stamp — pinned 800+100==900 with one record failed at
// nat 5x5 dec 3x7 img 9, 800+0==800 at img_id 0 — the partition
// HOLDS at the img_id-0 stamp, NO denial: the img_id-0 failed
// record weighing 0 under op 244 too falls both sums alike,
// unlike op 267 + op 241 == 836 == op 249 at the same stamp
// whose img_id-0 failed record weighs 36 under op 241/op 249
// while standing 0 under op 225/op 244 — the pinned img_id
// separation arriving from the failed side; 800+0==800 at
// nat_w 0 and nat_h 0 (zero-term stamps, again NO denial),
// 800+100==900 at dec_w 0 and dec_h 0, 0+900==900 with idx 0
// restamped failed, and 0+64==64 in chrome); the adopted
// separation from op 244 (the adopted idx 0 weighs the same
// 800 here at once — pinned overlap); the img_id separation
// from op 267 (identical figures on every stamp where the
// unfailed record carries an img_id at natural dims — separated
// structurally by the img_id term here against the natural-dims
// gate there, and pinned apart on the img_id-0 FAILED neighbour
// beside it: op 267 + op 241 == 836 == op 249 while
// op 268 + op 225 == 800 == op 244 at the same stamp); the gate
// twin overlap with op 257 (identical figures on every stamp in
// this judge where the unfailed record carries an img_id at
// natural dims — separated jointly, never by a figure alone
// here, by the img_id-gated op 225 twin here against the
// ungated charge op 257 beside it at the img_id-0 stamps);
// the count/charge separation from op 260 (the same stamps
// count 1 there while weighing 800 here); the charge separation
// from op 266's decoded twin (the idx 0 stamp weighs 160 there
// while weighing 800 here).
// This sum and op 225 partition the img_id-gated natural-byte
// total against the with-img_id parent op 244 — pinned equality
// of the partition on every stamp.
fn unfailed_id_natural_image_bytes(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.failed == 0 && im.img_id != 0 {
            b += ((im.nat_w as u64) * (im.nat_h as u64)) * 4;
        }
    }
    b
}
"""
ls = ls.replace(anchor, helper)
lp.write_text(ls)
print("lifecycle helper added")

hp = pathlib.Path("core/hokka.goose")
hs = hp.read_text()
line267 = "    if op == 267 { return unfailed_natural_natural_image_bytes(eng); }\n"
assert hs.count(line267) == 1
block = line267 + """    // Batch 146 (#206): the per-document UNFAILED image
    // IMG_ID-gated NATURAL BYTES, keyed by nothing
    // (arg1/arg2/arg_bytes unused — the op-92/op-190
    // precedent). Op 268 answers the sum of nat_w*nat_h*4
    // over records with `failed == 0` AND `img_id != 0`
    // — NO nat-nonzero terms, NO dec-nonzero terms: the
    // img_id-gated-natural-bytes twin of
    // `id_natural_image_bytes` op 244 on the failed word,
    // exactly as `failed_id_natural_image_bytes` op 225
    // charges natural bytes on the failed img_id gate and
    // this sum twins op 225 on the failed word — the
    // thirteenth complement read in the family, arriving
    // as the img_id-gated twin of batch 145's natural-gated
    // natural-bytes twin. Until op 268 a host auditing
    // image adoption could weigh the unfailed records at
    // natural dims without any identity term (op 267 — the
    // natural-gated twin: the same stamps weigh 800 there
    // while weighing 800 here — pinned overlap on every
    // stamp where the unfailed record carries an img_id at
    // natural dims; separated structurally by the img_id
    // term here against the natural-dims gate there, and
    // pinned apart on the img_id-0 FAILED neighbour beside
    // it: op 267 + op 241 == 836 == op 249 while
    // op 268 + op 225 == 800 == op 244 at the same stamp —
    // the img_id separation), weigh the FAILED records with
    // an img_id at natural dims (op 225 — the complement
    // itself: this sum resolves op 268 + op 225 against
    // op 244 on EVERY stamp, pinned 800+100==900 with one
    // record failed at nat 5x5 dec 3x7 img 9, 800+0==800 at
    // img_id 0 — the partition HOLDS, NO denial: the
    // img_id-0 failed record weighs 0 under op 244 too —
    // 800+0==800 at nat_w 0 and nat_h 0 (zero-term stamps,
    // again NO denial) — 800+100==900 at dec_w 0 and dec_h 0,
    // 0+900==900 with idx 0 restamped failed, and 0+64==64
    // in chrome), weigh the with-img_id natural bytes
    // (op 244 — the parent: the adopted idx 0 weighs the
    // same 800 here at once — pinned overlap; the img_id-0
    // failed record falls out of op 244 too, so the
    // partition holds where op 267's parent op 249 weighs
    // 836), weigh the unfailed records at natural dims
    // without an identity term (op 257 — the ungated twin:
    // identical figures on every stamp in this judge where
    // the unfailed record carries an img_id at natural dims;
    // separated jointly by the img_id-gated op 225 twin here
    // against the ungated charge there at the img_id-0
    // stamps), count the unfailed records at natural dims
    // (op 260 — the count twin: the same stamps count 1
    // there while weighing 800 here — the count/charge
    // separation), and weigh the unfailed records at
    // natural dims at decoded dims (op 266 — the charge
    // twin: the same stamps weigh 160 there while weighing
    // 800 here — the charge separation) yet never how many
    // NATURAL bytes the records stand UNFAILED WITH an
    // img_id weigh under no other term, because op 225
    // counts the failed complement, op 244 asks for no
    // failed word, op 267 asks for natural dims instead of
    // an identity, and op 257 asks for no identity term.
    // The read is PURE (never a decode, restamp, format, or
    // dirty stamp — op 268 sums unfailed records with an
    // img_id exactly as the failed word op 117 and the
    // img_id word op 112 report per record; values
    // probe-verified, probe-batch146.c/.log op 225/op 244
    // pins): a fresh record at img_id 0 weighs zero here
    // while op 256 counts it at once (the img_id separation
    // pinned below), a failed record falls here while op 244
    // still weighs it (the complement separation pinned
    // below), and an adopted not-failed record weighs here
    // at once (pinned overlap with op 244's first 800).
    // Lifecycle (probe-verified): a fresh load weighs zero
    // everywhere (img_id/nat/dec all 0, failed 0 — page 0,
    // chrome 0, while op 256 stands at 2/1); a routed
    // `hokka_image_set_meta_decoded` stamp (image op 4)
    // moves op 268 in the stamped document only (page
    // idx 0 adopted not-failed nat 20x10 dec 5x8 img 7:
    // 800 at once with op 244 pinned 800, op 225 pinned 0
    // and op 267 pinned 800 — the partition and twin
    // overlap; idx 1 failed nat 5x5 dec 3x7 img 9: 800
    // still with op 225 pinned 100 and op 244 pinned 900 —
    // the complement and partition separations; restamp
    // failed img 0 nat 9x1 dec 2x3: 800 still with op 225
    // pinned 0, op 244 pinned 800 and op 241 pinned 36 —
    // the partition HOLDS at img_id 0, NO denial, the pinned
    // img_id separation against op 267/op 249 beside it;
    // restamps at nat 0x5 / nat 5x0 on the failed record:
    // 800 still with op 225 pinned 0 and op 244 pinned 800 —
    // the partition holds at a zero term, NO denial;
    // restamps at dec 0x9 / dec 3x0: 800 still with op 225
    // pinned 100 and op 244 pinned 900 — the dec separation,
    // inverted (NO dec terms here); idx 0 restamp failed: 0
    // (no record stands unfailed with an img_id) with ops
    // 225/244 pinned 900/900 — the partition; chrome failed
    // nat 4x4 dec 2x6: 0 with ops 225/244 pinned 64/64;
    // out-of-range stamps move nothing); `dom_reset` clears
    // `images` outright, so a closed document answers gated
    // 0 and only an explicit reload restamps fresh records
    // in that document (back to the zero sum while op 256
    // returns to 2).
    // Ops 0-267 keep exact semantics (ops 225/241/244/249/257/260/266/267
    // keep their gates — pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 268 { return unfailed_id_natural_image_bytes(eng); }
"""
hs = hs.replace(line267, block)
hp.write_text(hs)
print("dispatch op268 added, op268 count:", hs.count("if op == 268"))
