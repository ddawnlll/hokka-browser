#!/usr/bin/env python3
"""Batch145 impl: add unfailed_natural_natural_image_bytes helper (lifecycle)
+ op 267 dispatch (hokka). Mirrors op266 block shape."""
import pathlib

# --- lifecycle helper after unfailed_natural_decoded_image_bytes ---
lp = pathlib.Path("core/lifecycle.goose")
ls = lp.read_text()
anchor = "fn unfailed_natural_decoded_image_bytes(eng: Engine&) -> u64 {\n    var b: u64 = 0;\n    for i in eng.images.len {\n        let im .= eng.images[i];\n        if im.failed == 0 && im.nat_w != 0 && im.nat_h != 0 {\n            b += ((im.dec_w as u64) * (im.dec_h as u64)) * 4;\n        }\n    }\n    b\n}\n"
assert ls.count(anchor) == 1, ls.count(anchor)
helper = anchor + """// UNFAILED natural-gated NATURAL image BYTES (RGBA8 per natural
// pixel): the sum of nat_w*nat_h*4 over every record whose host
// decode stamp did not fail (`failed == 0`, the word the
// per-record read reports) AND whose natural dims are BOTH
// nonzero — NO img_id term, NO dec-nonzero terms — the
// natural-gated-natural-bytes twin of
// `unfailed_natural_image_count` op 260 (batch 145, #206),
// exactly as `failed_natural_natural_image_bytes` op 241
// charges natural bytes on the failed natural gate and this
// sum twins op 241 on the failed word — the twelfth complement
// read in the family, arriving as the natural-charge twin of
// batch 144's natural-gated decoded-bytes twin. The complement
// separation from op 249 (once any record stands failed at
// natural dims, op 249 still weighs it at 900 total while this
// sum stands at 800; with the adopted record restamped failed
// op 249 stands at 900 while this sum stands at 0); the
// partition separation from op 241 (this sum resolves
// op 267 + op 241 == op 249 on EVERY stamp — pinned
// 800+100==900 with one record failed at nat 5x5 dec 3x7
// img 9, 800+36==836 at img_id 0, 800+0==800 at nat_w 0 and
// nat_h 0 (the partition HOLDS at a zero term — the failed
// record's zero natural charge falls under both sums alike,
// NO denial here unlike op 266 + op 237 against op 250),
// 800+100==900 at dec_w 0 and dec_h 0, 0+900==900 with idx 0
// restamped failed, and 0+64==64 in chrome); the adopted
// separation from op 249 (the adopted idx 0 weighs the same
// 800 here at once — pinned overlap); the img_id separation
// from op 242 (the adopted idx 0 weighs the same 800 here at
// once — pinned overlap; the failed img_id-0 record charges
// 36 under op 241 while it and op 242 stand at 0 — the img_id
// separation on the failed side); the dims separation from
// op 257 (this sum additionally demands both natural dims
// nonzero — a record at nat_w 0 falls here while weighing a
// zero term there); the both-dims twin overlap with op 262
// (identical figures on every stamp where the unfailed record
// stands at both dims — separated structurally by the nat
// terms here against the both-dims gate there); the gate twin
// overlap with op 264 (identical figures on every stamp in
// this judge where the unfailed record stands at both dims —
// separated jointly, never by a figure alone here, by the
// nat-gated op 241 twin here against the dec-gated op 235
// beside it at the dec-zero stamps, where op 264 + op 235 ==
// 900 == op 247 still partitions while op 267 + op 241 == 900
// == op 249 also partitions — figures coincide, gates differ
// structurally); the count/charge separation from op 260
// (the same stamps count 1 there while weighing 800 here);
// the charge separation from op 266's decoded twin (the idx 0
// stamp weighs 160 there while weighing 800 here).
// This sum and op 241 partition the natural-gated natural-
// byte total against the ungated parent op 249 — pinned
// equality of the partition on every stamp.
fn unfailed_natural_natural_image_bytes(eng: Engine&) -> u64 {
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
ls = ls.replace(anchor, helper)
lp.write_text(ls)
print("lifecycle helper added")

# --- dispatch op 267 after op 266 line ---
hp = pathlib.Path("core/hokka.goose")
hs = hp.read_text()
line266 = "    if op == 266 { return unfailed_natural_decoded_image_bytes(eng); }\n"
assert hs.count(line266) == 1
block = line266 + """    // Batch 145 (#206): the per-document UNFAILED image
    // NATURAL-gated NATURAL BYTES, keyed by nothing
    // (arg1/arg2/arg_bytes unused — the op-92/op-190
    // precedent). Op 267 answers the sum of nat_w*nat_h*4
    // over records with `failed == 0` AND
    // `nat_w != 0 && nat_h != 0` — NO img_id term, NO
    // dec-nonzero terms: the natural-gated-natural-bytes
    // twin of `unfailed_natural_image_count` op 260,
    // exactly as `failed_natural_natural_image_bytes`
    // op 241 charges natural bytes on the failed natural
    // gate and this sum twins op 241 on the failed word —
    // the twelfth complement read in the family, arriving
    // as the natural-charge twin of batch 144's
    // natural-gated decoded-bytes twin. Until op 267 a
    // host auditing image adoption could weigh the unfailed
    // records at natural dims without natural terms
    // (op 257 — the dims twin: a record at nat_w 0 falls
    // here while weighing a zero term there — the nat
    // separation), count the unfailed records at natural dims
    // (op 260 — the count twin: the same stamps count 1
    // there while weighing 800 here — the count/charge
    // separation), weigh the unfailed records at both dims
    // at natural dims (op 262 — the both-dims twin: the
    // same stamps weigh 800 there while weighing 800 here —
    // pinned overlap on every stamp where the unfailed
    // record stands at both dims; separated structurally
    // by the nat terms here against the both-dims gate
    // there), weigh the unfailed records at decoded dims at
    // natural dims (op 264 — the gate twin: the same stamps
    // weigh 800 there while weighing 800 here — pinned
    // overlap on every stamp in this judge where the
    // unfailed record stands at both dims; separated
    // jointly, never by a figure alone here, by the
    // nat-gated op 241 twin below against the dec-gated
    // op 235 beside it at the dec-zero stamps, where
    // op 264 + op 235 == 900 == op 247 still partitions
    // while op 267 + op 241 == 900 == op 249 also
    // partitions), weigh the unfailed records at natural
    // dims at decoded dims (op 266 — the charge twin: the
    // same stamps weigh 160 there while weighing 800 here
    // — the charge separation), weigh the FAILED records
    // at natural dims at natural dims (op 241 — the
    // complement itself: this sum resolves op 267 + op 241
    // against op 249 on EVERY stamp, pinned 800+100==900
    // with one record failed at nat 5x5 dec 3x7 img 9,
    // 800+36==836 at img_id 0, 800+0==800 at nat_w 0 and
    // nat_h 0 — the partition HOLDS at a zero term, NO
    // denial here unlike op 266 + op 237 against op 250
    // at the same stamps — 800+100==900 at dec_w 0 and
    // dec_h 0, 0+900==900 with idx 0 restamped failed, and
    // 0+64==64 in chrome), and weigh the ungated total
    // natural bytes (op 249 — the parent: the adopted
    // idx 0 weighs the same 800 here at once — pinned
    // overlap; the nat-zero failed record charges a zero
    // term there too, so the partition holds) yet never
    // how many NATURAL bytes the records stand UNFAILED at
    // natural dims weigh under no other term, because
    // op 241 counts the failed complement, op 249 asks for
    // no natural dims, op 257 asks for no natural dims,
    // op 262 additionally demands decoded dims, and op 260
    // counts records instead of weighing them. The read is
    // PURE (never a decode, restamp, format, or dirty stamp
    // — op 267 sums unfailed records at natural dims
    // exactly as the failed word op 117 reports per record;
    // values probe-verified, probe-batch145.c/.log
    // op 241/op 242/op 249 pins): a fresh record at zero
    // dims weighs zero here while op 256 counts it at once
    // (the dims separation pinned below), a failed record
    // falls here while op 249 still weighs it (the
    // complement separation pinned below), and an adopted
    // not-failed record weighs here at once (pinned overlap
    // with op 249's first 800).
    // Lifecycle (probe-verified): a fresh load weighs zero
    // everywhere (img_id/nat/dec all 0, failed 0 — page 0,
    // chrome 0, while op 256 stands at 2/1); a routed
    // `hokka_image_set_meta_decoded` stamp (image op 4)
    // moves op 267 in the stamped document only (page
    // idx 0 adopted not-failed nat 20x10 dec 5x8 img 7:
    // 800 at once with op 249 pinned 800, ops 241/242
    // pinned 0/0 and op 262 pinned 800 — the partition and
    // twin overlap; idx 1 failed nat 5x5 dec 3x7 img 9:
    // 800 still with ops 241/242 pinned 100/100 and op 249
    // pinned 900 — the complement and partition
    // separations; restamp failed img 0 nat 9x1 dec 2x3:
    // 800 still with op 241 pinned 36, op 242 pinned 0 and
    // op 249 pinned 836 — the pinned img_id separation on
    // the failed side; restamps at nat 0x5 / nat 5x0 on
    // the failed record: 800 still with op 241 pinned 0
    // and op 249 pinned 800 — the partition holds at a
    // zero term, NO denial; restamps at dec 0x9 / dec
    // 3x0: 800 still with op 241 pinned 100 and op 249
    // pinned 900 — the dec separation, inverted (NO dec
    // terms here); idx 0 restamp failed: 0 (no record
    // stands unfailed at natural dims) with ops
    // 241/242/249 pinned 900/900/900 — the partition;
    // chrome failed nat 4x4 dec 2x6: 0 with ops
    // 241/242/249 pinned 64/64/64; out-of-range stamps
    // move nothing); `dom_reset` clears `images` outright,
    // so a closed document answers gated 0 and only an
    // explicit reload restamps fresh records in that
    // document (back to the zero sum while op 256 returns
    // to 2).
    // Ops 0-266 keep exact semantics (ops 241/242/249/257/260/262/264/266
    // keep their gates — pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 267 { return unfailed_natural_natural_image_bytes(eng); }
"""
hs = hs.replace(line266, block)
hp.write_text(hs)
print("dispatch op267 added, op267 count:", hs.count("if op == 267"))
