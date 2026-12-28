#!/usr/bin/env python3
"""Batch147 impl: add unfailed_id_decoded_image_bytes helper (lifecycle,
after unfailed_id_natural_image_bytes) + op 269 dispatch (hokka, after
op 268 line, before fallthrough 0)."""
import pathlib

lp = pathlib.Path("core/lifecycle.goose")
ls = lp.read_text()
anchor = """fn unfailed_id_natural_image_bytes(eng: Engine&) -> u64 {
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
assert ls.count(anchor) == 1, ls.count(anchor)
helper = anchor + """// UNFAILED img_id-gated DECODED image BYTES (RGBA8 per decoded
// pixel): the sum of dec_w*dec_h*4 over every record whose host
// decode stamp did not fail (`failed == 0`, the word the
// per-record read reports) AND which carries a nonzero `img_id`
// (the identity word the per-record read reports op 112) — NO
// nat-nonzero terms, NO dec-nonzero terms — the
// img_id-gated-decoded-bytes twin of `id_decoded_image_bytes`
// op 245 on the failed word (batch 147, #206), exactly as
// `failed_id_decoded_image_bytes` op 224 charges decoded bytes
// on the failed img_id gate and this sum twins op 224 on the
// failed word — the fourteenth complement read in the family,
// arriving as the decoded-charge twin of batch 146's
// img_id-gated natural-bytes twin. The complement separation
// from op 245 (once any record stands failed with an img_id,
// op 245 still weighs it at 244 total while this sum stands at
// 160; with the adopted record restamped failed op 245 stands
// at 160 while this sum stands at 0); the partition separation
// from op 224 (this sum resolves op 269 + op 224 == op 245 on
// EVERY stamp — pinned 160+84==244 with one record failed at
// nat 5x5 dec 3x7 img 9, 160+0==160 at img_id 0 — the partition
// HOLDS at the img_id-0 stamp, NO denial: the img_id-0 failed
// record weighing 0 under op 245 too falls both sums alike (its
// 24 decoded bytes weigh under op 236/op 250 — 24/184 — while
// standing 0 here), unlike op 266 + op 237 against op 250 at
// the same stamp (160 stays, the failed record's 24 decoded
// bytes weigh under op 237/op 250 while falling out of both
// op 266 and op 237's complement pairing) — the pinned img_id
// separation arriving from the failed side; 160+0==160 at
// dec_w 0 and dec_h 0 (zero-term stamps, again NO denial),
// 160+84==244 at nat_w 0 and nat_h 0 (NO nat terms — the
// complement stands in full at 84 under op 224/op 245 beside
// op 268 + op 225 == 800 == op 244 partitioning at 800),
// 0+160==160 with idx 0 restamped failed, and 0+48==48 in
// chrome); the adopted separation from op 245 (the adopted
// idx 0 weighs the same 160 here at once — pinned overlap);
// the img_id separation from op 266 (identical figures on every
// stamp where the unfailed record carries an img_id at natural
// dims — separated structurally by the img_id term here against
// the natural-dims gate there, and pinned apart on the img_id-0
// FAILED neighbour beside it: op 266 + op 237 == 160 against
// op 250 at 184 (denial) while op 269 + op 224 == 160 == op 245
// at 160 (partition holds), and on the nat-zero restamps:
// op 266 falls to 160 pinned-overlap while op 269 + op 224 ==
// 244 == op 245 stands in full at 244); the gate twin overlap
// with op 258 (identical figures on every stamp in this judge
// where the unfailed record carries an img_id at natural dims —
// separated jointly, never by a figure alone here, by the
// img_id-gated op 224 twin here against the ungated charge
// op 258 beside it at the img_id-0 stamps); the count/charge
// separation from op 259 (the same stamps count 1 there while
// weighing 160 here); the charge separation from op 268's
// natural twin (the idx 0 stamp weighs 800 there while weighing
// 160 here).
// This sum and op 224 partition the img_id-gated decoded-byte
// total against the with-img_id parent op 245 — pinned equality
// of the partition on every stamp.
fn unfailed_id_decoded_image_bytes(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.failed == 0 && im.img_id != 0 {
            b += ((im.dec_w as u64) * (im.dec_h as u64)) * 4;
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
line268 = "    if op == 268 { return unfailed_id_natural_image_bytes(eng); }\n"
assert hs.count(line268) == 1
block = line268 + """    // Batch 147 (#206): the per-document UNFAILED image
    // IMG_ID-gated DECODED BYTES, keyed by nothing
    // (arg1/arg2/arg_bytes unused — the op-92/op-190
    // precedent). Op 269 answers the sum of dec_w*dec_h*4
    // over records with `failed == 0` AND `img_id != 0`
    // — NO nat-nonzero terms, NO dec-nonzero terms: the
    // img_id-gated-decoded-bytes twin of
    // `id_decoded_image_bytes` op 245 on the failed word,
    // exactly as `failed_id_decoded_image_bytes` op 224
    // charges decoded bytes on the failed img_id gate and
    // this sum twins op 224 on the failed word — the
    // fourteenth complement read in the family, arriving
    // as the decoded-charge twin of batch 146's
    // img_id-gated natural-bytes twin. Until op 269 a host
    // auditing image adoption could weigh the unfailed
    // records at natural dims at decoded dims (op 266 — the
    // natural-gated twin: the same stamps weigh 160 there
    // while weighing 160 here — pinned overlap on every
    // stamp where the unfailed record carries an img_id at
    // natural dims; separated structurally by the img_id
    // term here against the natural-dims gate there, and
    // pinned apart on the img_id-0 FAILED neighbour: op 266
    // + op 237 == 160 against op 250 at 184 (denial) while
    // op 269 + op 224 == 160 == op 245 at 160 (partition
    // holds), and on the nat-zero restamps: op 269 + op 224
    // == 244 == op 245 stands in full at 244 while op 266
    // stands at 160), weigh the unfailed records with an
    // img_id at natural dims (op 268 — the charge twin: the
    // same stamps weigh 800 there while weighing 160 here —
    // the charge separation), weigh the FAILED records with
    // an img_id at decoded dims (op 224 — the complement
    // itself: this sum resolves op 269 + op 224 against
    // op 245 on EVERY stamp, pinned 160+84==244 with one
    // record failed at nat 5x5 dec 3x7 img 9, 160+0==160 at
    // img_id 0 — the partition HOLDS, NO denial: the
    // img_id-0 failed record weighs 0 under op 245 too (its
    // 24 decoded bytes weigh under op 236/op 250 — 24/184 —
    // while standing 0 here) — 160+84==244 at nat_w 0 and
    // nat_h 0 (NO nat terms — the complement stands in full)
    // — 160+0==160 at dec_w 0 and dec_h 0 (zero-term stamps,
    // again NO denial) — 0+160==160 with idx 0 restamped
    // failed, and 0+48==48 in chrome), weigh the with-img_id
    // decoded bytes (op 245 — the parent: the adopted idx 0
    // weighs the same 160 here at once — pinned overlap; the
    // img_id-0 failed record falls out of op 245 too, so the
    // partition holds where op 266's parent op 250 weighs
    // 184), weigh the unfailed records at decoded dims
    // without an identity term (op 258 — the ungated twin:
    // identical figures on every stamp in this judge where
    // the unfailed record carries an img_id at natural dims;
    // separated jointly by the img_id-gated op 224 twin here
    // against the ungated charge there at the img_id-0
    // stamps), count the unfailed records at decoded dims
    // (op 259 — the count twin: the same stamps count 1
    // there while weighing 160 here — the count/charge
    // separation), and weigh the unfailed records with an
    // img_id at natural dims (op 268 — see above) yet never
    // how many DECODED bytes the records stand UNFAILED WITH
    // an img_id weigh under no other term, because op 224
    // counts the failed complement, op 245 asks for no
    // failed word, op 266 asks for natural dims instead of
    // an identity, and op 258 asks for no identity term.
    // The read is PURE (never a decode, restamp, format, or
    // dirty stamp — op 269 sums unfailed records with an
    // img_id exactly as the failed word op 117 and the
    // img_id word op 112 report per record; values
    // probe-verified, probe-batch147.c/.log op 224/op 245
    // pins): a fresh record at img_id 0 weighs zero here
    // while op 256 counts it at once (the img_id separation
    // pinned below), a failed record falls here while op 245
    // still weighs it (the complement separation pinned
    // below), and an adopted not-failed record weighs here
    // at once (pinned overlap with op 245's first 160).
    // Lifecycle (probe-verified): a fresh load weighs zero
    // everywhere (img_id/nat/dec all 0, failed 0 — page 0,
    // chrome 0, while op 256 stands at 2/1); a routed
    // `hokka_image_set_meta_decoded` stamp (image op 4)
    // moves op 269 in the stamped document only (page
    // idx 0 adopted not-failed nat 20x10 dec 5x8 img 7:
    // 160 at once with op 245 pinned 160, op 224 pinned 0
    // and op 268 pinned 800 — the partition, twin overlap
    // and charge separation; idx 1 failed nat 5x5 dec 3x7
    // img 9: 160 still with op 224 pinned 84 and op 245
    // pinned 244 — the complement and partition
    // separations; restamp failed img 0 nat 9x1 dec 2x3:
    // 160 still with op 224 pinned 0, op 245 pinned 160 and
    // op 241 pinned 36 — the partition HOLDS at img_id 0,
    // NO denial, the pinned img_id separation against
    // op 266/op 250 beside it; restamps at nat 0x5 / nat 5x0
    // on the failed record: 160 still in full with op 224
    // pinned 84 and op 245 pinned 244 — the partition holds
    // and the complement stands (NO nat terms here);
    // restamps at dec 0x9 / dec 3x0: 160 still with op 224
    // pinned 0 and op 245 pinned 160 — the partition holds
    // at a zero term, NO denial (the dec-zero charge falls
    // on the complement, not here); idx 0 restamp failed: 0
    // (no record stands unfailed with an img_id) with ops
    // 224/245 pinned 160/160 — the partition; chrome failed
    // nat 4x4 dec 2x6: 0 with ops 224/245 pinned 48/48;
    // out-of-range stamps move nothing); `dom_reset` clears
    // `images` outright, so a closed document answers gated
    // 0 and only an explicit reload restamps fresh records
    // in that document (back to the zero sum while op 256
    // returns to 2).
    // Ops 0-268 keep exact semantics (ops 224/236/241/245/249/250/258/259/263/265/266/268
    // keep their gates — pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 269 { return unfailed_id_decoded_image_bytes(eng); }
"""
hs = hs.replace(line268, block)
hp.write_text(hs)
print("dispatch op269 added, op269 count:", hs.count("if op == 269"))
