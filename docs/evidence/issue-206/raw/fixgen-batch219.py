#!/usr/bin/env python3
"""Append op341 to core. Transposes op340 blocks (owned_id_both_natural_image_bytes):
lifecycle fn after owned_id_both_natural_image_bytes, hokka dispatch after
`if op == 340`. Charge dec_w*dec_h*4; partition 329/335; inside 311.
NO failed term. Closes plain owned img_id+both family (339/340/341)."""
import pathlib
ROOT = pathlib.Path.cwd()
lp = ROOT / "core/lifecycle.goose"
s = lp.read_text()
anchor = """fn owned_id_both_natural_image_bytes(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.dom_dense != NONE_U32 && im.img_id != 0 &&
           im.nat_w != 0 && im.nat_h != 0 && im.dec_w != 0 && im.dec_h != 0 {
            b += ((im.nat_w as u64) * (im.nat_h as u64)) * 4;
        }
    }
    b
}
"""
assert s.count(anchor) == 1, s.count(anchor)
new_fn = anchor + """// Owned-image IMG_ID+BOTH-GATED DECODED BYTES (RGBA8 per
// decoded pixel): every record whose `dom_dense` is NOT
// NONE_U32 (4294967295) — the parse-time owner word for
// `<img>`-owned records (`css_compute_styles` in
// core/css.goose stamps NONE_U32 only on CSS
// background-image resources, which no `<img>` node owns)
// — AND which carries a nonzero `img_id` (the identity word
// op 112 reports) — AND whose natural AND decoded dims are
// ALL nonzero (`nat_w != 0` AND `nat_h != 0` AND `dec_w != 0`
// AND `dec_h != 0`, the words ops 113/114/115/116 report) —
// each charging dec_w*dec_h*4, with NO failed term. The
// decoded-bytes twin of
// `owned_id_both_natural_image_bytes` op 340 (batch 218,
// #206) on the charge, exactly as
// `owned_both_decoded_image_bytes` op 311 (batch 189) twins
// `owned_both_natural_image_bytes` op 310 (batch 188) on
// the charge and this sum twins op 311 on the img_id term —
// the decoded-bytes twin of op 340, completing the plain
// owned img_id+both family (339 count / 340 natural / this
// decoded sum; the owned mirror of the plain background
// family 336/337/338). This sum twins
// `unfailed_owned_id_both_decoded_image_bytes` op 329
// (batch 207) on the failed gate and
// `failed_owned_id_both_decoded_image_bytes` op 335
// (batch 213) on the failed gate. This sum and op 329/op
// 335 partition op 311's img_id slice — pinned equality of
// the partition on every stamp (0==0+0 fresh, 160==160+0 at
// the owned adopted stamp, 244==160+84 with the owned
// record itself stamp-failed at img 9, 244==160+84 with the
// background record failed at img 0 — the owner gate drops
// it here while op 330 still holds at 0 and op 314 weighs
// it at 24 — 244==160+84 with the background record adopted
// not-failed at img 77 — the owner gate holds it out here
// while op 326 weighs it at 24 — 244==160+84 with the
// background record adopted not-failed at img 0 —
// 244==160+84 with the background record failed at img 77
// — 244==160+84 with the background record failed at
// img 0 again — 244==160+84 with the background record at
// dec_w 0 / dec_h 0 / nat_w 0 / nat_h 0 — 84==0+84 at the
// owned zero-dims stamps beside the surviving failed owned
// record — 244==160+84 at the owned restored stamps —
// 244==0+244 with the second owned record stamp-failed at
// img 7 — 84==0+84 with that record re-stamped failed at
// img_id 0 — the img_id gate drops it here while op 311
// still weighs 244 — 48==0+48 in chrome with the failed
// owned record beside the background record failed at
// img 5 — 48==0+48 in chrome with the background record
// adopted not-failed at img 5).
// The img_id separation from op 311 (an owned record
// restamped failed at img_id 0 drops here to 84 while
// op 311 holds at 244 — the img_id separation rides the
// owned gate); the owner separation from op 338's plain
// background img_id+both decoded bytes (a background
// adopted record weighs there at 24 while this sum stands
// at 244 from the owned records pinned beside it at the
// background-adopted stamp — the owner word drops the
// background record here and its img_id stamps move
// nothing here); the failed separation from op 329/op 335
// (an owned record restamped failed moves between op 329
// and op 335 while this sum holds at 244 — pinned
// 160==160+0 at the adopted stamp and 244==160+84 at the
// failed stamp — the failed word drops nothing here); the
// dec terms separate it from op 305's owned natural-gated
// decoded bytes (an owned record restamped at dec_w 0 or
// dec_h 0 drops here to 84 while op 305 holds — the dec
// separation rides the both gate); the nat terms separate
// it from op 311's owned decoded-gated decoded bytes (an
// owned record restamped at nat_w 0 or nat_h 0 drops here
// to 84 while op 311 holds — the nat separation); the
// charge separation from op 340's natural bytes on the same
// gate (the pinned stamps weigh 244 here while weighing
// 900 there — the count/charge separation); this sum sits
// inside op 311 (every weighed record is an owned
// both-gated record — pinned 160<=160 at the
// owned-adopted stamp, 244<=244 at the owned-failed
// stamps, 84<=244 at the owned img_id-0 stamp, 0<=0 fresh,
// 48<=48 in chrome).
fn owned_id_both_decoded_image_bytes(eng: Engine&) -> u64 {
    var b: u64 = 0;
    for i in eng.images.len {
        let im .= eng.images[i];
        if im.dom_dense != NONE_U32 && im.img_id != 0 &&
           im.nat_w != 0 && im.nat_h != 0 && im.dec_w != 0 && im.dec_h != 0 {
            b += ((im.dec_w as u64) * (im.dec_h as u64)) * 4;
        }
    }
    b
}
"""
lp.write_text(s.replace(anchor, new_fn))

hp = ROOT / "core/hokka.goose"
h = hp.read_text()
old_ledger = """    // Ops 0-339 keep exact semantics (op 339 keeps its count
    // — pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 340 { return owned_id_both_natural_image_bytes(eng); }
"""
assert h.count(old_ledger) == 1, h.count(old_ledger)
new_block = """    // Ops 0-340 keep exact semantics (op 340 keeps its natural
    // bytes — pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 340 { return owned_id_both_natural_image_bytes(eng); }
// Owned-image IMG_ID+BOTH-GATED DECODED BYTES (batch 219, #206):
    // the per-document owned adopted both-gated decoded
    // bytes, keyed by nothing (arg1/arg2/arg_bytes unused —
    // the op-92/op-190 precedent). Op 341 sums
    // dec_w*dec_h*4 over records with `dom_dense !=
    // NONE_U32` AND `img_id != 0` AND `nat_w != 0` AND
    // `nat_h != 0` AND `dec_w != 0` AND `dec_h != 0` — the
    // `<img>`-owned resources behind the both gate that the
    // host has adopted with an identity — with NO failed
    // term. The decoded-bytes twin of
    // `owned_id_both_natural_image_bytes` op 340 (batch
    // 218, #206) on the charge, exactly as
    // `owned_both_decoded_image_bytes` op 311 (batch 189)
    // twins `owned_both_natural_image_bytes` op 310 (batch
    // 188) on the charge and this sum twins op 311 on the
    // img_id term — the decoded-bytes twin of op 340,
    // completing the plain owned img_id+both family (339
    // count / 340 natural / this decoded sum; the owned
    // mirror of the plain background family 336/337/338).
    // This sum twins op 329 and op 335 on the failed gate.
    // This sum partitions op 311's img_id slice with op 329
    // and op 335 on every stamp (pinned 0==0+0 fresh,
    // 160==160+0 at the owned adopted stamp, 244==160+84
    // with the owned record itself stamp-failed at img 9,
    // 244==160+84 with the background record failed at
    // img 0 — the owner gate drops it here while op 330
    // still holds at 0 and op 314 weighs it at 24 —
    // 244==160+84 with the background record adopted
    // not-failed at img 77 — the owner gate holds it out
    // here while op 326 weighs it at 24 — 244==160+84 with
    // the background record adopted not-failed at img 0 —
    // 244==160+84 with the background record failed at
    // img 77 — 244==160+84 with the background record
    // failed at img 0 again — 244==160+84 with the
    // background record at dec_w 0 / dec_h 0 / nat_w 0 /
    // nat_h 0 — 84==0+84 at the owned zero-dims stamps
    // beside the surviving failed owned record —
    // 244==160+84 at the owned restored stamps —
    // 244==0+244 with the second owned record stamp-failed
    // at img 7 — 84==0+84 with that record re-stamped
    // failed at img_id 0 — the img_id gate drops it here
    // while op 311 still weighs 244 — 48==0+48 in chrome
    // with the failed owned record beside the background
    // record failed at img 5 — 48==0+48 in chrome with the
    // background record adopted not-failed at img 5).
    // Until op 341 a host auditing owned resources could
    // weigh the unfailed owned records at both dims by
    // decoded bytes with an identity (op 329 — the same
    // stamps weigh 160 there while weighing 160 here at the
    // adopted stamps), weigh the failed owned records at
    // both dims by decoded bytes with an identity (op 335 —
    // the same stamps weigh 84 there while the plain sum
    // holds at 244 at the failed-owned stamps), weigh the
    // owned records at both dims by decoded bytes without
    // the img_id split (op 311 — the same stamp weighs 244
    // there while weighing 84 here at the img_id-0 stamp),
    // weigh the background records at both dims by decoded
    // bytes with an identity (op 338 — the same stamps
    // weigh 0 here), weigh the natural bytes at both dims
    // with an identity (op 340 — the same stamps weigh 900
    // there while weighing 244 here), and read one record's
    // raw `dec_w`/`dec_h`/`img_id`/`dom_dense` words (ops
    // 115/116/112/118 — the per-record parents) yet never
    // how many DECODED BYTES the OWNED records stand at
    // ADOPTED AT BOTH DIMS in the document without an
    // op-112/115/116/118 scan.
    // The read is PURE (never a decode, restamp, format, or
    // dirty stamp — op 341 sums dec_w*dec_h*4 over the
    // records whose `dom_dense` word op 118 reports as not
    // NONE_U32, whose `img_id` word op 112 reports as
    // nonzero, and whose nat/dec words ops 113/114/115/116
    // report as nonzero; values derived from
    // probe-batch211.c/.log per-record words,
    // derive-batch219-decoded.py): a fresh owned record
    // weighs 0 here (page 0 / chrome 0 at load, behind zero
    // dims), a background record never weighs here (the
    // owner gate — pinned at the background stamps below),
    // an owned record at img_id 0 never weighs here (the
    // img_id gate — pinned at the img_id-0 stamp below), and
    // an owned record weighs here only while its img_id AND
    // both dims all stand, failed or not.
    // Lifecycle (probe-verified via probe-batch211): a routed
    // `hokka_image_set_meta_decoded` stamp (image op 4)
    // moves op 341 in the stamped document only when the
    // restamped record stands owned, adopted, and at both
    // dims; `dom_reset` clears `images` outright, so a
    // closed document answers gated 0 (with op 118
    // answering 0 at the at-length index, never NONE_U32)
    // and only an explicit reload re-registers the owned
    // records in that document.
    // Ops 0-340 keep exact semantics (op 340 keeps its natural
    // bytes — pinned, with the legacy ledger).
    // No `__hk_*` prim exposes `hokka_doc_state_op` (#19).
    if op == 341 { return owned_id_both_decoded_image_bytes(eng); }
"""
h = h.replace(old_ledger, new_block)
hp.write_text(h)
print("op341 appended; lifecycle fn:", "fn owned_id_both_decoded_image_bytes" in lp.read_text(),
      "; dispatch:", "if op == 341" in hp.read_text())
